#!/usr/bin/env python3
"""
Companion GUI (GTK 3) for Live Wallpaper Widgets (Linux).
Dark-mode control center exposing all wallpaper, media, terminal, workspace (0-9),
color/gradient, keyword downloader, and profile load/save features.
"""

from __future__ import annotations

import argparse
import json
import signal
import subprocess
import sys
import threading
import urllib.parse
import urllib.request
from pathlib import Path
from typing import Any

import gi

gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
from gi.repository import Gdk, GLib, Gtk  # noqa: E402


REPO_ROOT = Path(__file__).resolve().parents[2]
LINUX_DIR = REPO_ROOT / "linux"
DEFAULT_CONFIG_PATH = LINUX_DIR / "config" / "default_config.json"
PROFILES_DIR = LINUX_DIR / "config" / "profiles"
LAST_PROFILE_STATE = LINUX_DIR / "config" / ".last_profile.json"
DEFAULT_BINARY_PATH = LINUX_DIR / "build" / "live_wallpaper_widgets"
DEFAULT_2048_PATH = REPO_ROOT / "2048.py"


def _rgba_to_hex(rgba: Gdk.RGBA) -> str:
    return "#{:02x}{:02x}{:02x}".format(
        int(round(rgba.red * 255)),
        int(round(rgba.green * 255)),
        int(round(rgba.blue * 255)),
    )


def _hex_to_rgba(hex_color: str) -> Gdk.RGBA:
    rgba = Gdk.RGBA()
    if not rgba.parse(hex_color):
        rgba.parse("#0f141e")
    return rgba


class CompanionWindow(Gtk.Window):
    def __init__(self, config_path: Path, binary_path: Path) -> None:
        super().__init__(title="Live Wallpaper Widgets — Control Center")
        self.set_default_size(840, 700)
        self.set_border_width(12)

        self.config_path = config_path
        self.binary_path = binary_path
        self.process: subprocess.Popen[bytes] | None = None
        self.config_data: dict[str, Any] = self._load_config(self.config_path)
        self.current_ws_key = "0"
        self._loading_ws = False

        # Enable Dark Mode by default + uniform thin checkboxes across the whole GUI
        settings = Gtk.Settings.get_default()
        if settings is not None:
            settings.set_property("gtk-application-prefer-dark-theme", bool(self.config_data.get("dark_mode", True)))

        css = Gtk.CssProvider()
        css.load_from_data(b"""
            checkbutton check {
                min-width: 14px;
                min-height: 14px;
                padding: 0px;
                margin: 2px;
                border-width: 1px;
            }
        """)
        Gtk.StyleContext.add_provider_for_screen(
            Gdk.Screen.get_default(), css, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION
        )

        root_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        self.add(root_box)

        # Top Action Bar
        header = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self.status_label = Gtk.Label(label=f"Profile: {self.config_path.name}  |  Stopped")
        self.status_label.set_xalign(0.0)
        header.pack_start(self.status_label, True, True, 0)

        load_btn = Gtk.Button(label="Load Profile...")
        load_btn.connect("clicked", self.on_load_profile_clicked)
        header.pack_start(load_btn, False, False, 0)

        save_as_btn = Gtk.Button(label="Save As...")
        save_as_btn.connect("clicked", self.on_save_as_clicked)
        header.pack_start(save_as_btn, False, False, 0)

        save_btn = Gtk.Button(label="Save")
        save_btn.connect("clicked", self.on_save_clicked)
        header.pack_start(save_btn, False, False, 0)

        reset_all_btn = Gtk.Button(label="Reset All")
        reset_all_btn.connect("clicked", self.on_reset_all_clicked)
        header.pack_start(reset_all_btn, False, False, 0)

        start_btn = Gtk.Button(label="Start / Restart")
        start_btn.get_style_context().add_class("suggested-action")
        start_btn.connect("clicked", self.on_start_clicked)
        header.pack_start(start_btn, False, False, 0)

        stop_btn = Gtk.Button(label="Stop")
        stop_btn.get_style_context().add_class("destructive-action")
        stop_btn.connect("clicked", self.on_stop_clicked)
        header.pack_start(stop_btn, False, False, 0)
        root_box.pack_start(header, False, False, 0)

        # Tabs
        notebook = Gtk.Notebook()
        root_box.pack_start(notebook, True, True, 0)

        notebook.append_page(self._build_general_tab(), Gtk.Label(label="General & Features"))
        notebook.append_page(self._build_workspaces_tab(), Gtk.Label(label="Workspaces (0–9)"))
        notebook.append_page(self._build_downloader_tab(), Gtk.Label(label="Wallpaper Downloader"))
        notebook.append_page(self._build_widgets_tab(), Gtk.Label(label="Widgets & Quotes"))

        self._load_general_into_ui()
        self._load_downloader_into_ui()
        self._load_widgets_into_ui()
        self._load_workspace_into_ui("0")
        self._refresh_ws_visibility()

        GLib.timeout_add(1000, self._poll_process_status)
        self.connect("destroy", self.on_destroy)

    def _load_config(self, path: Path) -> dict[str, Any]:
        if path.exists():
            try:
                return json.loads(path.read_text(encoding="utf-8"))
            except json.JSONDecodeError:
                pass
        return {
            "dark_mode": True,
            "workspace_mode": "per_workspace",
            "max_workspaces": 10,
            "media_folders": ["~/Pictures"],
            "shuffle": True,
            "shuffle_interval_seconds": 300,
            "recursive": True,
            "pause_when_covered": True,
            "mute_video": True,
            "terminal_alpha": 95,
            "global_input": True,
            "global_input_start_active": False,
            "workspaces": {},
        }

    # ---------------- Tab 1: General ----------------
    def _build_general_tab(self) -> Gtk.Widget:
        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)

        grid = Gtk.Grid(column_spacing=12, row_spacing=10)
        grid.set_border_width(14)
        scroll.add(grid)

        row = 0
        self.dark_mode_switch = self._add_switch_row(grid, row, "Dark Mode UI:")
        self.dark_mode_switch.connect("state-set", self._on_dark_mode_toggled)
        row += 1

        grid.attach(Gtk.Label(label="Workspace Mode:", xalign=0), 0, row, 1, 1)
        self.ws_mode_combo = Gtk.ComboBoxText()
        for mode_id, label in [
            ("per_workspace", "Per Workspace (0–9 rules)"),
            ("shuffle_on_switch", "Shuffle on Workspace Switch"),
            ("same", "Same Wallpaper Everywhere"),
        ]:
            self.ws_mode_combo.append(mode_id, label)
        grid.attach(self.ws_mode_combo, 1, row, 2, 1)
        row += 1

        # Multiple Default Media Folders
        grid.attach(Gtk.Label(label="Default Media Folders:", xalign=0, yalign=0), 0, row, 1, 1)
        folders_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        self.gen_folders_list = Gtk.ListBox()
        self.gen_folders_list.set_selection_mode(Gtk.SelectionMode.SINGLE)
        fr = Gtk.Frame()
        fr.set_size_request(-1, 95)
        sc = Gtk.ScrolledWindow()
        sc.add(self.gen_folders_list)
        fr.add(sc)
        folders_box.pack_start(fr, True, True, 0)

        f_btns = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        add_f = Gtk.Button(label="Add Folder...")
        add_f.connect("clicked", lambda _: self._add_folder_to_listbox(self.gen_folders_list))
        rem_f = Gtk.Button(label="Remove Selected")
        rem_f.connect("clicked", lambda _: self._remove_selected_from_listbox(self.gen_folders_list))
        f_btns.pack_start(add_f, False, False, 0)
        f_btns.pack_start(rem_f, False, False, 0)
        folders_box.pack_start(f_btns, False, False, 0)
        grid.attach(folders_box, 1, row, 2, 1)
        row += 1

        self.shuffle_switch = self._add_switch_row(grid, row, "Shuffle Media Playlist:")
        row += 1

        grid.attach(Gtk.Label(label="Change Wallpaper Every (sec):", xalign=0), 0, row, 1, 1)
        self.interval_spin = Gtk.SpinButton.new_with_range(5, 86400, 10)
        grid.attach(self.interval_spin, 1, row, 1, 1)
        row += 1

        self.recursive_switch = self._add_switch_row(grid, row, "Scan Subfolders Recursively:")
        row += 1
        self.pause_covered_switch = self._add_switch_row(grid, row, "Pause When Covered by Fullscreen:")
        row += 1
        self.mute_switch = self._add_switch_row(grid, row, "Mute Videos:")
        row += 1

        grid.attach(Gtk.Label(label="Wallpaper Scaling / Fit:", xalign=0), 0, row, 1, 1)
        self.scale_mode_combo = Gtk.ComboBoxText()
        for sid, sname in [
            ("fill", "Fill / Zoom (Crop to fill screen)"),
            ("fit", "Fit (Keep aspect, no crop)"),
            ("stretch", "Stretch (Fill without aspect)"),
            ("center", "Center (Original size)"),
            ("smart_center", "Smart Center (Fit if bigger, original if smaller)"),
            ("parallax", "Mouse Parallax (Pan/zoom with cursor)"),
            ("collage", "Collage Fill (Center + random surrounding photos)"),
        ]:
            self.scale_mode_combo.append(sid, sname)
        grid.attach(self.scale_mode_combo, 1, row, 2, 1)
        row += 1

        # Parallax Controls Frame
        p_frame = Gtk.Frame(label="Mouse Parallax Parameters (for Parallax scaling mode)")
        p_grid = Gtk.Grid(column_spacing=10, row_spacing=6)
        p_grid.set_border_width(8)
        p_frame.add(p_grid)

        p_grid.attach(Gtk.Label(label="Small Image Move Strength:", xalign=0), 0, 0, 1, 1)
        self.p_small_spin = Gtk.SpinButton.new_with_range(0.01, 0.30, 0.01)
        self.p_small_spin.set_digits(2)
        p_grid.attach(self.p_small_spin, 1, 0, 1, 1)

        p_grid.attach(Gtk.Label(label="Equal Image Zoom:", xalign=0), 2, 0, 1, 1)
        self.p_eq_zoom_spin = Gtk.SpinButton.new_with_range(0.0, 0.50, 0.02)
        self.p_eq_zoom_spin.set_digits(2)
        p_grid.attach(self.p_eq_zoom_spin, 3, 0, 1, 1)

        p_grid.attach(Gtk.Label(label="Equal Image Move Strength:", xalign=0), 0, 1, 1, 1)
        self.p_eq_str_spin = Gtk.SpinButton.new_with_range(0.01, 0.35, 0.01)
        self.p_eq_str_spin.set_digits(2)
        p_grid.attach(self.p_eq_str_spin, 1, 1, 1, 1)

        p_grid.attach(Gtk.Label(label="Big Image Move Strength:", xalign=0), 2, 1, 1, 1)
        self.p_big_spin = Gtk.SpinButton.new_with_range(0.05, 0.80, 0.02)
        self.p_big_spin.set_digits(2)
        p_grid.attach(self.p_big_spin, 3, 1, 1, 1)

        p_grid.attach(Gtk.Label(label="Smoothness (0.01=slow, 1=instant):", xalign=0), 0, 2, 1, 1)
        self.p_smooth_spin = Gtk.SpinButton.new_with_range(0.01, 1.0, 0.01)
        self.p_smooth_spin.set_digits(2)
        p_grid.attach(self.p_smooth_spin, 1, 2, 1, 1)

        p_grid.attach(Gtk.Label(label="Movement Curve:", xalign=0), 2, 2, 1, 1)
        self.p_easing_combo = Gtk.ComboBoxText()
        self.p_easing_combo.append("ease_out", "Ease Out (Fast start, slow end)")
        self.p_easing_combo.append("ease_in", "Ease In (Slow start, fast end)")
        self.p_easing_combo.append("linear", "Linear (Constant speed)")
        p_grid.attach(self.p_easing_combo, 3, 2, 1, 1)

        blank_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self.p_allow_blank_cb = Gtk.CheckButton(label="Allow blank edges up to:")
        self.p_blank_val_spin = Gtk.SpinButton.new_with_range(0.0, 500.0, 1.0)
        self.p_blank_val_spin.set_digits(1)
        self.p_blank_unit_combo = Gtk.ComboBoxText()
        self.p_blank_unit_combo.append("percent", "%")
        self.p_blank_unit_combo.append("pixels", "px")
        blank_box.pack_start(self.p_allow_blank_cb, False, False, 0)
        blank_box.pack_start(self.p_blank_val_spin, False, False, 0)
        blank_box.pack_start(self.p_blank_unit_combo, False, False, 0)
        p_grid.attach(blank_box, 0, 3, 4, 1)

        grid.attach(p_frame, 0, row, 3, 1)
        row += 1

        # Edge Fill Effects Frame
        e_frame = Gtk.Frame(label="Blank Edge Fill Effects (starts where picture ends)")
        e_grid = Gtk.Grid(column_spacing=10, row_spacing=6)
        e_grid.set_border_width(8)
        e_frame.add(e_grid)

        self.e_fade_cb = Gtk.CheckButton(label="Edge Color Fade to Black")
        e_grid.attach(self.e_fade_cb, 0, 0, 1, 1)
        e_grid.attach(Gtk.Label(label="Fade Size (px):", xalign=0), 1, 0, 1, 1)
        self.e_fade_px_spin = Gtk.SpinButton.new_with_range(10, 800, 10)
        e_grid.attach(self.e_fade_px_spin, 2, 0, 1, 1)

        self.e_mirror_cb = Gtk.CheckButton(label="Mirror Edges + Fade to Black")
        e_grid.attach(self.e_mirror_cb, 0, 1, 1, 1)
        e_grid.attach(Gtk.Label(label="Mirror Fade (px):", xalign=0), 1, 1, 1, 1)
        self.e_mirror_px_spin = Gtk.SpinButton.new_with_range(10, 800, 10)
        e_grid.attach(self.e_mirror_px_spin, 2, 1, 1, 1)
        e_grid.attach(Gtk.Label(label="Opacity:", xalign=0), 3, 1, 1, 1)
        self.e_mirror_opacity_spin = Gtk.SpinButton.new_with_range(0.0, 1.0, 0.05)
        self.e_mirror_opacity_spin.set_digits(2)
        e_grid.attach(self.e_mirror_opacity_spin, 4, 1, 1, 1)

        grid.attach(e_frame, 0, row, 3, 1)
        row += 1

        grid.attach(Gtk.Label(label="Default Terminal Opacity (0–255):", xalign=0), 0, row, 1, 1)
        self.alpha_scale = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, 0, 255, 5)
        self.alpha_scale.set_hexpand(True)
        grid.attach(self.alpha_scale, 1, row, 2, 1)
        row += 1

        self.global_input_switch = self._add_switch_row(grid, row, "Enable Global evdev Input:")
        row += 1
        self.global_start_switch = self._add_switch_row(grid, row, "Start Global Input Active:")
        row += 1

        hotkeys_info = Gtk.Label(
            label="Global Hotkeys (GNOME Xorg):  Ctrl+Alt+G = Toggle Game Input   |   "
                  "Ctrl+Alt+N = Next Wallpaper   |   Ctrl+Alt+P = Pause/Play   |   Ctrl+Alt+Q = Next Quote",
            xalign=0,
        )
        hotkeys_info.set_line_wrap(True)
        grid.attach(hotkeys_info, 0, row, 3, 1)
        row += 1

        reset_gen_btn = Gtk.Button(label="Reset General to Defaults")
        reset_gen_btn.connect("clicked", self.on_reset_general_clicked)
        grid.attach(reset_gen_btn, 0, row, 1, 1)

        return scroll

    # ---------------- Tab 2: Workspaces (0-9) ----------------
    def _build_workspaces_tab(self) -> Gtk.Widget:
        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)

        outer = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        outer.set_border_width(14)
        scroll.add(outer)

        top = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        top.pack_start(Gtk.Label(label="Select Workspace:"), False, False, 0)
        self.ws_selector = Gtk.ComboBoxText()
        for i in range(10):
            self.ws_selector.append(str(i), f"Workspace {i + 1} (index {i})")
        self.ws_selector.append("default", "Default (fallback)")
        self.ws_selector.set_active_id("0")
        self.ws_selector.connect("changed", self.on_ws_selected)
        top.pack_start(self.ws_selector, False, False, 0)
        reset_ws_btn = Gtk.Button(label="Reset This Workspace")
        reset_ws_btn.connect("clicked", self.on_reset_workspace_clicked)
        top.pack_end(reset_ws_btn, False, False, 0)
        outer.pack_start(top, False, False, 0)

        grid = Gtk.Grid(column_spacing=12, row_spacing=10)
        outer.pack_start(grid, True, True, 0)

        row = 0
        self.ws_adopt_switch = self._add_switch_row(grid, row, "Adopt Global Workspace Mode:")
        row += 1

        grid.attach(Gtk.Label(label="Scene Type:", xalign=0), 0, row, 1, 1)
        self.ws_type_combo = Gtk.ComboBoxText()
        self.ws_type_combo.append("media", "Media (Image / Video)")
        self.ws_type_combo.append("terminal", "Interactive Terminal (over Media)")
        self.ws_type_combo.append("terminal_only", "Just Terminal (No Media)")
        self.ws_type_combo.append("color", "Solid Color or Gradient")
        self.ws_type_combo.connect("changed", lambda _: self._refresh_ws_visibility())
        grid.attach(self.ws_type_combo, 1, row, 2, 1)
        row += 1

        # Media Options Box
        self.ws_media_frame = Gtk.Frame(label="Media Settings")
        m_grid = Gtk.Grid(column_spacing=10, row_spacing=8)
        m_grid.set_border_width(10)
        self.ws_media_frame.add(m_grid)

        m_row = 0
        src_checks = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12)
        self.ws_use_general_cb = Gtk.CheckButton(label="Use General Media Folders")
        self.ws_use_general_cb.set_active(True)
        self.ws_use_ws_cb = Gtk.CheckButton(label="Use This Workspace's Own Media")
        self.ws_use_ws_cb.set_active(True)
        src_checks.pack_start(self.ws_use_general_cb, False, False, 0)
        src_checks.pack_start(self.ws_use_ws_cb, False, False, 0)
        m_grid.attach(src_checks, 0, m_row, 3, 1)
        m_row += 1

        m_grid.attach(Gtk.Label(label="Media Selection:", xalign=0), 0, m_row, 1, 1)
        self.ws_media_mode_combo = Gtk.ComboBoxText()
        self.ws_media_mode_combo.append("folder", "From Folder(s)")
        self.ws_media_mode_combo.append("single", "Single Specific Picture / Video")
        self.ws_media_mode_combo.append("multi", "Multiple Specific Files (Ordered or Shuffled)")
        self.ws_media_mode_combo.connect("changed", lambda _: self._refresh_ws_visibility())
        m_grid.attach(self.ws_media_mode_combo, 1, m_row, 2, 1)
        m_row += 1

        # Folder(s) box
        self.ws_folders_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        self.ws_folders_list = Gtk.ListBox()
        sc_f = Gtk.ScrolledWindow()
        sc_f.set_size_request(-1, 80)
        sc_f.add(self.ws_folders_list)
        fr_f = Gtk.Frame()
        fr_f.add(sc_f)
        self.ws_folders_box.pack_start(fr_f, True, True, 0)
        fb = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        b_add_f = Gtk.Button(label="Add Folder...")
        b_add_f.connect("clicked", lambda _: self._add_folder_to_listbox(self.ws_folders_list))
        b_rem_f = Gtk.Button(label="Remove")
        b_rem_f.connect("clicked", lambda _: self._remove_selected_from_listbox(self.ws_folders_list))
        fb.pack_start(b_add_f, False, False, 0)
        fb.pack_start(b_rem_f, False, False, 0)
        self.ws_folders_box.pack_start(fb, False, False, 0)
        m_grid.attach(self.ws_folders_box, 0, m_row, 3, 1)
        m_row += 1

        # Single file box
        self.ws_single_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self.ws_single_entry = Gtk.Entry()
        self.ws_single_box.pack_start(self.ws_single_entry, True, True, 0)
        b_single = Gtk.Button(label="Choose File...")
        b_single.connect("clicked", lambda _: self._choose_single_file(self.ws_single_entry))
        self.ws_single_box.pack_start(b_single, False, False, 0)
        m_grid.attach(self.ws_single_box, 0, m_row, 3, 1)
        m_row += 1

        # Multi files box (with Up/Down for specific order)
        self.ws_multi_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        self.ws_files_list = Gtk.ListBox()
        sc_m = Gtk.ScrolledWindow()
        sc_m.set_size_request(-1, 90)
        sc_m.add(self.ws_files_list)
        fr_m = Gtk.Frame()
        fr_m.add(sc_m)
        self.ws_multi_box.pack_start(fr_m, True, True, 0)
        mb = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        b_add_m = Gtk.Button(label="Add Files...")
        b_add_m.connect("clicked", lambda _: self._add_files_to_listbox(self.ws_files_list))
        b_rem_m = Gtk.Button(label="Remove")
        b_rem_m.connect("clicked", lambda _: self._remove_selected_from_listbox(self.ws_files_list))
        b_up_m = Gtk.Button(label="Move Up")
        b_up_m.connect("clicked", lambda _: self._move_listbox_row(self.ws_files_list, -1))
        b_dn_m = Gtk.Button(label="Move Down")
        b_dn_m.connect("clicked", lambda _: self._move_listbox_row(self.ws_files_list, 1))
        for b in (b_add_m, b_rem_m, b_up_m, b_dn_m):
            mb.pack_start(b, False, False, 0)
        self.ws_multi_box.pack_start(mb, False, False, 0)
        m_grid.attach(self.ws_multi_box, 0, m_row, 3, 1)
        m_row += 1

        self.ws_shuffle_switch = self._add_switch_row(m_grid, m_row, "Shuffle (Off = Specific Order):")
        m_row += 1
        m_grid.attach(Gtk.Label(label="Change Wallpaper Every (sec):", xalign=0), 0, m_row, 1, 1)
        self.ws_interval_spin = Gtk.SpinButton.new_with_range(5, 86400, 10)
        m_grid.attach(self.ws_interval_spin, 1, m_row, 1, 1)
        m_row += 1
        m_grid.attach(Gtk.Label(label="Scaling / Fit:", xalign=0), 0, m_row, 1, 1)
        self.ws_scale_combo = Gtk.ComboBoxText()
        for sid, sname in [
            ("fill", "Fill / Zoom"),
            ("fit", "Fit"),
            ("stretch", "Stretch"),
            ("center", "Center"),
            ("smart_center", "Smart Center"),
            ("parallax", "Mouse Parallax"),
            ("collage", "Collage Fill"),
        ]:
            self.ws_scale_combo.append(sid, sname)
        m_grid.attach(self.ws_scale_combo, 1, m_row, 2, 1)

        grid.attach(self.ws_media_frame, 0, row, 3, 1)
        row += 1

        # Color / Gradient Frame
        self.ws_color_frame = Gtk.Frame(label="Color / Gradient Settings")
        c_grid = Gtk.Grid(column_spacing=10, row_spacing=8)
        c_grid.set_border_width(10)
        self.ws_color_frame.add(c_grid)

        self.ws_gradient_switch = self._add_switch_row(c_grid, 0, "Use Gradient (Off = Single Color):")
        c_grid.attach(Gtk.Label(label="Color 1:", xalign=0), 0, 1, 1, 1)
        self.ws_color1_btn = Gtk.ColorButton()
        c_grid.attach(self.ws_color1_btn, 1, 1, 1, 1)
        c_grid.attach(Gtk.Label(label="Color 2 (Gradient):", xalign=0), 0, 2, 1, 1)
        self.ws_color2_btn = Gtk.ColorButton()
        c_grid.attach(self.ws_color2_btn, 1, 2, 1, 1)

        grid.attach(self.ws_color_frame, 0, row, 3, 1)
        row += 1

        # Terminal Frame
        self.ws_term_frame = Gtk.Frame(label="Terminal Settings")
        t_grid = Gtk.Grid(column_spacing=10, row_spacing=8)
        t_grid.set_border_width(10)
        self.ws_term_frame.add(t_grid)

        t_grid.attach(Gtk.Label(label="Terminal Command:", xalign=0), 0, 0, 1, 1)
        self.ws_cmd_entry = Gtk.Entry()
        self.ws_cmd_entry.connect("changed", lambda _: self._refresh_ws_visibility())
        t_grid.attach(self.ws_cmd_entry, 1, 0, 2, 1)

        presets = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        presets.pack_start(Gtk.Label(label="Presets:"), False, False, 0)
        for label, cmd in [
            ("btop", "btop"),
            ("2048.py", f"python3 {DEFAULT_2048_PATH}"),
            ("cmatrix", "cmatrix"),
        ]:
            btn = Gtk.Button(label=label)
            btn.connect("clicked", lambda _, c=cmd: self._apply_preset(c))
            presets.pack_start(btn, False, False, 0)
        t_grid.attach(presets, 1, 1, 2, 1)

        self.ws_alpha_label = Gtk.Label(label="Terminal Opacity (0–255):", xalign=0)
        t_grid.attach(self.ws_alpha_label, 0, 2, 1, 1)
        self.ws_alpha_scale = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, 0, 255, 5)
        self.ws_alpha_scale.set_hexpand(True)
        t_grid.attach(self.ws_alpha_scale, 1, 2, 2, 1)

        # Mouse-to-Arrows ONLY shown when command is 2048
        self.ws_mouse_label = Gtk.Label(label="Mouse Movement/Click → Arrows (2048):", xalign=0)
        t_grid.attach(self.ws_mouse_label, 0, 3, 1, 1)
        self.ws_mouse_arrows_switch = Gtk.Switch()
        self.ws_mouse_arrows_switch.set_halign(Gtk.Align.START)
        t_grid.attach(self.ws_mouse_arrows_switch, 1, 3, 1, 1)

        grid.attach(self.ws_term_frame, 0, row, 3, 1)

        return scroll

    # ---------------- Tab 3: Wallpaper Downloader ----------------
    def _build_downloader_tab(self) -> Gtk.Widget:
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        box.set_border_width(14)

        kw_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        kw_row.pack_start(Gtk.Label(label="Keywords (comma-separated):"), False, False, 0)
        self.dl_keywords_entry = Gtk.Entry()
        self.dl_keywords_entry.set_text("cyberpunk, minimal space, dark forest")
        kw_row.pack_start(self.dl_keywords_entry, True, True, 0)
        guide_btn = Gtk.Button(label="? Guide & Examples")
        guide_btn.connect("clicked", self._show_downloader_guide)
        kw_row.pack_start(guide_btn, False, False, 0)
        box.pack_start(kw_row, False, False, 0)

        dest_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        dest_row.pack_start(Gtk.Label(label="Save to Folder:"), False, False, 0)
        self.dl_folder_entry = Gtk.Entry()
        self.dl_folder_entry.set_text(str(Path.home() / "Pictures" / "lww-downloads"))
        dest_row.pack_start(self.dl_folder_entry, True, True, 0)
        browse_dl = Gtk.Button(label="Browse...")
        browse_dl.connect("clicked", lambda _: self._choose_folder(self.dl_folder_entry))
        dest_row.pack_start(browse_dl, False, False, 0)
        box.pack_start(dest_row, False, False, 0)

        # Aspect ratio checkboxes (with close-ratio tolerance) + Orientation fallback
        ratio_frame = Gtk.Frame(label="Aspect Ratio & Orientation Filter")
        r_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        r_box.set_border_width(8)
        ratio_frame.add(r_box)

        checks_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12)
        checks_row.pack_start(Gtk.Label(label="Allowed Scales (±12% close match):"), False, False, 0)
        self.dl_ratio_checks: dict[str, tuple[Gtk.CheckButton, float]] = {}
        for label, target in [("16:9", 16 / 9), ("16:10", 16 / 10), ("21:9", 21 / 9), ("4:3", 4 / 3), ("3:2", 3 / 2)]:
            cb = Gtk.CheckButton(label=label)
            cb.set_active(label == "16:9")
            checks_row.pack_start(cb, False, False, 0)
            self.dl_ratio_checks[label] = (cb, target)
        r_box.pack_start(checks_row, False, False, 0)

        orient_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        orient_row.pack_start(Gtk.Label(label="When all scales unchecked, orientation:"), False, False, 0)
        self.dl_orient_combo = Gtk.ComboBoxText()
        self.dl_orient_combo.append("horizontal", "Horizontal (Landscape) only")
        self.dl_orient_combo.append("vertical", "Vertical (Portrait) only")
        self.dl_orient_combo.append("any", "Any orientation")
        self.dl_orient_combo.set_active_id("horizontal")
        orient_row.pack_start(self.dl_orient_combo, False, False, 0)
        r_box.pack_start(orient_row, False, False, 0)
        box.pack_start(ratio_frame, False, False, 0)

        # Schedule & count row
        sched_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
        sched_row.pack_start(Gtk.Label(label="Per keyword:"), False, False, 0)
        self.dl_count_spin = Gtk.SpinButton.new_with_range(1, 15, 1)
        self.dl_count_spin.set_value(3)
        sched_row.pack_start(self.dl_count_spin, False, False, 0)

        self.dl_auto_switch = Gtk.Switch()
        sched_row.pack_start(Gtk.Label(label="Auto-download every:"), False, False, 0)
        sched_row.pack_start(self.dl_auto_switch, False, False, 0)
        self.dl_auto_spin = Gtk.SpinButton.new_with_range(1, 1000, 1)
        self.dl_auto_spin.set_value(60)
        sched_row.pack_start(self.dl_auto_spin, False, False, 0)
        self.dl_auto_unit_combo = Gtk.ComboBoxText()
        for uid, uname in [
            ("min", "Minutes"),
            ("hours", "Hours"),
            ("days", "Days"),
            ("weeks", "Weeks"),
            ("months", "Months"),
        ]:
            self.dl_auto_unit_combo.append(uid, uname)
        self.dl_auto_unit_combo.set_active_id("min")
        sched_row.pack_start(self.dl_auto_unit_combo, False, False, 0)
        self.dl_auto_switch.connect("state-set", self._on_auto_dl_toggled)

        reset_dl_btn = Gtk.Button(label="Reset Downloader")
        reset_dl_btn.connect("clicked", self.on_reset_downloader_clicked)
        sched_row.pack_end(reset_dl_btn, False, False, 0)

        self.dl_btn = Gtk.Button(label="Download Now")
        self.dl_btn.get_style_context().add_class("suggested-action")
        self.dl_btn.connect("clicked", self.on_download_clicked)
        sched_row.pack_end(self.dl_btn, False, False, 0)
        box.pack_start(sched_row, False, False, 0)

        self.dl_log = Gtk.TextView()
        self.dl_log.set_editable(False)
        sc = Gtk.ScrolledWindow()
        sc.add(self.dl_log)
        box.pack_start(sc, True, True, 0)

        self._auto_dl_source_id: int | None = None
        self._dl_running = False
        return box

    # ---------------- Tab 4: Widgets & Quotes ----------------
    def _default_widget_style(self, key: str) -> dict[str, Any]:
        defaults: dict[str, dict[str, Any]] = {
            "time": {"enabled": False, "x": 3.0, "y": 4.0, "pos_unit": "percent", "width": 240, "height": 84, "font_family": "Sans", "font_size": 30, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
            "date": {"enabled": False, "x": 3.0, "y": 14.0, "pos_unit": "percent", "width": 240, "height": 56, "font_family": "Sans", "font_size": 14, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
            "weekday": {"enabled": False, "x": 50.0, "y": 50.0, "pos_unit": "percent", "width": 560, "height": 120, "font_family": "Sans", "font_size": 54, "text_color": "#f2f6fc", "bg_color": "#0e121a", "bg_alpha": 0, "border_color": "#ffffff", "border_alpha": 0, "border_thickness": 0, "corner_radius": 14},
            "stats": {"enabled": False, "x": 80.0, "y": 4.0, "pos_unit": "percent", "width": 270, "height": 115, "font_family": "Monospace", "font_size": 12, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14, "visual_effect": "none", "display_style": "bar", "accent_color": "#38bdf8"},
            "net_guard": {"enabled": False, "x": 80.0, "y": 20.0, "pos_unit": "percent", "width": 280, "height": 88, "font_family": "Monospace", "font_size": 11, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14, "visual_effect": "none", "display_style": "box", "accent_color": "#38bdf8"},
            "net_speed": {"enabled": False, "x": 80.0, "y": 34.0, "pos_unit": "percent", "width": 260, "height": 80, "font_family": "Monospace", "font_size": 11, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14, "visual_effect": "none", "display_style": "box", "accent_color": "#38bdf8"},
            "quote": {"enabled": False, "x": 50.0, "y": 85.0, "pos_unit": "percent", "width": 580, "height": 100, "font_family": "Sans", "font_size": 14, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
            "tasks_widget": {"enabled": False, "x": 3.0, "y": 24.0, "pos_unit": "percent", "width": 290, "height": 180, "font_family": "Sans", "font_size": 11, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
        }
        return dict(defaults.get(key, defaults["time"]))

    def _build_widgets_tab(self) -> Gtk.Widget:
        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)

        outer = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        outer.set_border_width(14)
        scroll.add(outer)

        self.current_widget_key = "time"
        self._loading_widget = False

        top = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        top.pack_start(Gtk.Label(label="Customize Widget:"), False, False, 0)
        self.w_selector = Gtk.ComboBoxText()
        for wid, wname in [
            ("time", "Time"),
            ("date", "Date"),
            ("weekday", "Weekday (Conky-Style)"),
            ("stats", "System Stats (CPU / RAM / GPU)"),
            ("net_guard", "Net-Guard (Internet & VPN)"),
            ("net_speed", "Network Speed (DL / UL)"),
            ("quote", "Quotes (Ctrl+Alt+Q to skip)"),
            ("tasks_widget", "Task Checklist"),
        ]:
            self.w_selector.append(wid, wname)
        self.w_selector.set_active_id("time")
        self.w_selector.connect("changed", self._on_widget_selected)
        top.pack_start(self.w_selector, False, False, 0)

        self.w_enabled_switch = Gtk.Switch()
        top.pack_end(self.w_enabled_switch, False, False, 0)
        top.pack_end(Gtk.Label(label="Enabled:"), False, False, 0)
        self.w_fps_combo = Gtk.ComboBoxText()
        for fps_id, fps_lbl in [
            ("0", "Off / Slow"),
            ("30", "30 FPS (Desktop Focused)"),
            ("60", "60 FPS (Desktop Focused)"),
            ("90", "90 FPS (Desktop Focused)"),
            ("120", "120 FPS (Desktop Focused)"),
            ("144", "144 FPS (Desktop Focused)"),
        ]:
            self.w_fps_combo.append(fps_id, fps_lbl)
        top.pack_end(self.w_fps_combo, False, False, 6)
        top.pack_end(Gtk.Label(label="Live Contrast:"), False, False, 0)
        outer.pack_start(top, False, False, 0)

        # Universal Position & Style Frame
        st_frame = Gtk.Frame(label="Position, Size & Style (Applies to Selected Widget)")
        g = Gtk.Grid(column_spacing=10, row_spacing=8)
        g.set_border_width(10)
        st_frame.add(g)

        g.attach(Gtk.Label(label="X:", xalign=0), 0, 0, 1, 1)
        self.w_x_spin = Gtk.SpinButton.new_with_range(0, 4000, 1)
        self.w_x_spin.set_digits(1)
        g.attach(self.w_x_spin, 1, 0, 1, 1)
        g.attach(Gtk.Label(label="Y:", xalign=0), 2, 0, 1, 1)
        self.w_y_spin = Gtk.SpinButton.new_with_range(0, 4000, 1)
        self.w_y_spin.set_digits(1)
        g.attach(self.w_y_spin, 3, 0, 1, 1)
        g.attach(Gtk.Label(label="Unit:", xalign=0), 4, 0, 1, 1)
        self.w_unit_combo = Gtk.ComboBoxText()
        self.w_unit_combo.append("percent", "%")
        self.w_unit_combo.append("pixels", "px")
        g.attach(self.w_unit_combo, 5, 0, 1, 1)

        g.attach(Gtk.Label(label="Width (px):", xalign=0), 0, 1, 1, 1)
        self.w_width_spin = Gtk.SpinButton.new_with_range(60, 3840, 10)
        g.attach(self.w_width_spin, 1, 1, 1, 1)
        g.attach(Gtk.Label(label="Height (px):", xalign=0), 2, 1, 1, 1)
        self.w_height_spin = Gtk.SpinButton.new_with_range(36, 2160, 10)
        g.attach(self.w_height_spin, 3, 1, 1, 1)
        g.attach(Gtk.Label(label="Corner Radius:", xalign=0), 4, 1, 1, 1)
        self.w_radius_spin = Gtk.SpinButton.new_with_range(0, 48, 2)
        g.attach(self.w_radius_spin, 5, 1, 1, 1)

        g.attach(Gtk.Label(label="Font:", xalign=0), 0, 2, 1, 1)
        self.w_font_btn = Gtk.FontButton()
        self.w_font_btn.set_use_font(True)
        self.w_font_btn.set_show_size(False)
        g.attach(self.w_font_btn, 1, 2, 1, 1)
        g.attach(Gtk.Label(label="Font Size:", xalign=0), 2, 2, 1, 1)
        self.w_font_size_spin = Gtk.SpinButton.new_with_range(6, 160, 1)
        g.attach(self.w_font_size_spin, 3, 2, 1, 1)
        g.attach(Gtk.Label(label="Word Spacing:", xalign=0), 4, 2, 1, 1)
        self.w_word_spacing_spin = Gtk.SpinButton.new_with_range(-20, 100, 1)
        self.w_word_spacing_spin.set_digits(1)
        g.attach(self.w_word_spacing_spin, 5, 2, 1, 1)

        g.attach(Gtk.Label(label="Text Color:", xalign=0), 0, 3, 1, 1)
        self.w_text_col_btn = Gtk.ColorButton()
        g.attach(self.w_text_col_btn, 1, 3, 1, 1)
        self.w_adaptive_col_cb = Gtk.CheckButton(label="Adapt Color to Background")
        g.attach(self.w_adaptive_col_cb, 2, 3, 2, 1)
        g.attach(Gtk.Label(label="Box Color:", xalign=0), 4, 3, 1, 1)
        self.w_bg_col_btn = Gtk.ColorButton()
        g.attach(self.w_bg_col_btn, 5, 3, 1, 1)

        g.attach(Gtk.Label(label="Box Opacity:", xalign=0), 0, 4, 1, 1)
        self.w_bg_alpha_spin = Gtk.SpinButton.new_with_range(0, 255, 5)
        g.attach(self.w_bg_alpha_spin, 1, 4, 1, 1)
        g.attach(Gtk.Label(label="Border Color:", xalign=0), 2, 4, 1, 1)
        self.w_border_col_btn = Gtk.ColorButton()
        g.attach(self.w_border_col_btn, 3, 4, 1, 1)
        g.attach(Gtk.Label(label="Border Alpha:", xalign=0), 4, 4, 1, 1)
        self.w_border_alpha_spin = Gtk.SpinButton.new_with_range(0, 255, 5)
        g.attach(self.w_border_alpha_spin, 5, 4, 1, 1)

        g.attach(Gtk.Label(label="Border Thick (px):", xalign=0), 0, 5, 1, 1)
        self.w_border_thick_spin = Gtk.SpinButton.new_with_range(0, 12, 1)
        g.attach(self.w_border_thick_spin, 1, 5, 1, 1)
        g.attach(Gtk.Label(label="Letter Spacing:", xalign=0), 2, 5, 1, 1)
        self.w_letter_spacing_spin = Gtk.SpinButton.new_with_range(-10, 80, 1)
        self.w_letter_spacing_spin.set_digits(1)
        g.attach(self.w_letter_spacing_spin, 3, 5, 1, 1)
        g.attach(Gtk.Label(label="Contrast Mode:", xalign=0), 4, 5, 1, 1)
        self.w_adaptive_mode_combo = Gtk.ComboBoxText()
        for mid, mname in [
            ("difference", "Difference (Photoshop Invert)"),
            ("exclusion", "Exclusion (Soft Invert)"),
            ("overlay", "Overlay"),
            ("soft_light", "Soft Light"),
            ("hard_light", "Hard Light"),
            ("screen", "Screen"),
            ("multiply", "Multiply"),
            ("color_dodge", "Color Dodge"),
            ("color_burn", "Color Burn"),
            ("per_pixel", "Split Black/White (1:1)"),
            ("per_widget", "Whole Box Contrast"),
        ]:
            self.w_adaptive_mode_combo.append(mid, mname)
        g.attach(self.w_adaptive_mode_combo, 5, 5, 1, 1)

        g.attach(Gtk.Label(label="Visual Effect:", xalign=0), 0, 6, 1, 1)
        self.w_effect_combo = Gtk.ComboBoxText()
        for eid, ename in [
            ("none", "None"),
            ("glass", "Glass Frosted"),
            ("neon", "Neon Lights"),
            ("water", "Animated Water"),
            ("lightning", "Lightning Arcs"),
        ]:
            self.w_effect_combo.append(eid, ename)
        g.attach(self.w_effect_combo, 1, 6, 1, 1)

        g.attach(Gtk.Label(label="Apply Effect To:", xalign=0), 2, 6, 1, 1)
        self.w_effect_target_combo = Gtk.ComboBoxText()
        for tid, tname in [
            ("all", "Everything"),
            ("box", "Box Only"),
            ("text", "Text Only"),
            ("bar_ring", "Bars & Rings Only"),
        ]:
            self.w_effect_target_combo.append(tid, tname)
        g.attach(self.w_effect_target_combo, 3, 6, 1, 1)

        g.attach(Gtk.Label(label="Text Effect:", xalign=0), 4, 6, 1, 1)
        self.w_text_effect_combo = Gtk.ComboBoxText()
        for teid, tename in [
            ("none", "None"),
            ("shadow", "Drop Shadow"),
            ("outline", "Outline Stroke"),
            ("neon_glow", "Neon Text Glow"),
        ]:
            self.w_text_effect_combo.append(teid, tename)
        g.attach(self.w_text_effect_combo, 5, 6, 1, 1)

        g.attach(Gtk.Label(label="Display Style:", xalign=0), 0, 7, 1, 1)
        self.w_display_combo = Gtk.ComboBoxText()
        for did, dname in [
            ("box", "Text Box"),
            ("bar", "Smooth Bars"),
            ("led_bar", "LED Segments (Green→Yellow→Red)"),
            ("ring", "Circular Rings"),
        ]:
            self.w_display_combo.append(did, dname)
        g.attach(self.w_display_combo, 1, 7, 1, 1)

        g.attach(Gtk.Label(label="Accent Color:", xalign=0), 2, 7, 1, 1)
        self.w_accent_col_btn = Gtk.ColorButton()
        g.attach(self.w_accent_col_btn, 3, 7, 1, 1)

        bar_cfg_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=4)
        bar_cfg_box.pack_start(Gtk.Label(label="Segs:"), False, False, 0)
        self.w_bar_segs_spin = Gtk.SpinButton.new_with_range(3, 30, 1)
        bar_cfg_box.pack_start(self.w_bar_segs_spin, False, False, 0)
        bar_cfg_box.pack_start(Gtk.Label(label="BarH:"), False, False, 0)
        self.w_bar_thick_spin = Gtk.SpinButton.new_with_range(3, 24, 1)
        bar_cfg_box.pack_start(self.w_bar_thick_spin, False, False, 0)
        bar_cfg_box.pack_start(Gtk.Label(label="RingW:"), False, False, 0)
        self.w_ring_thick_spin = Gtk.SpinButton.new_with_range(2, 20, 1)
        bar_cfg_box.pack_start(self.w_ring_thick_spin, False, False, 0)
        g.attach(bar_cfg_box, 4, 7, 2, 1)

        outer.pack_start(st_frame, False, False, 0)

        # Widget-specific options frame
        sp_frame = Gtk.Frame(label="Widget-Specific Options")
        sp = Gtk.Grid(column_spacing=10, row_spacing=8)
        sp.set_border_width(10)
        sp_frame.add(sp)

        self.w_clock_24h_cb = Gtk.CheckButton(label="Time: 24-Hour Format")
        sp.attach(self.w_clock_24h_cb, 0, 0, 1, 1)

        self.w_date_fmt_lbl = Gtk.Label(label="Date Format:", xalign=0)
        self.w_date_fmt_entry = Gtk.Entry()
        sp.attach(self.w_date_fmt_lbl, 1, 0, 1, 1)
        sp.attach(self.w_date_fmt_entry, 2, 0, 1, 1)

        self.w_weekday_adapt_cb = Gtk.CheckButton(label="Weekday: Adaptive Contrast Color (from wallpaper)")
        sp.attach(self.w_weekday_adapt_cb, 0, 1, 3, 1)

        self.w_quote_click_cb = Gtk.CheckButton(label="Quotes: Allow Click to Skip")
        sp.attach(self.w_quote_click_cb, 0, 2, 1, 1)
        sp.attach(Gtk.Label(label="Rotate (sec):", xalign=0), 1, 2, 1, 1)
        self.w_quote_interval = Gtk.SpinButton.new_with_range(5, 86400, 10)
        sp.attach(self.w_quote_interval, 2, 2, 1, 1)

        sp.attach(Gtk.Label(label="Quote Category:", xalign=0), 0, 3, 1, 1)
        self.w_quote_cat = Gtk.ComboBoxText()
        for cid, cname in [
            ("all", "All Categories"),
            ("productivity", "Productivity"),
            ("coding", "Coding"),
            ("stoicism", "Stoicism"),
            ("design", "Design"),
            ("online", "Online Fetched"),
        ]:
            self.w_quote_cat.append(cid, cname)
        sp.attach(self.w_quote_cat, 1, 3, 1, 1)

        fetch_q_btn = Gtk.Button(label="Fetch Online Quotes (dummyjson)")
        fetch_q_btn.connect("clicked", self._on_fetch_quotes_clicked)
        sp.attach(fetch_q_btn, 2, 3, 1, 1)

        sp.attach(Gtk.Label(label="Custom Quotes (one per line):", xalign=0, yalign=0), 0, 4, 1, 1)
        self.w_custom_quotes = Gtk.TextView()
        sc_q = Gtk.ScrolledWindow()
        sc_q.set_size_request(-1, 65)
        sc_q.add(self.w_custom_quotes)
        fr_q = Gtk.Frame()
        fr_q.add(sc_q)
        sp.attach(fr_q, 1, 4, 2, 1)

        sp.attach(Gtk.Label(label="Tasks (one per line):", xalign=0, yalign=0), 0, 5, 1, 1)
        self.w_tasks_view = Gtk.TextView()
        sc_t = Gtk.ScrolledWindow()
        sc_t.set_size_request(-1, 75)
        sc_t.add(self.w_tasks_view)
        fr_t = Gtk.Frame()
        fr_t.add(sc_t)
        sp.attach(fr_t, 1, 5, 2, 1)

        net_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        net_box.pack_start(Gtk.Label(label="Net-Guard Style:"), False, False, 0)
        self.w_net_style_combo = Gtk.ComboBoxText()
        self.w_net_style_combo.append("ping_list", "Ping List (ms)")
        self.w_net_style_combo.append("compact", "Compact")
        net_box.pack_start(self.w_net_style_combo, False, False, 0)
        net_box.pack_start(Gtk.Label(label="Ctrl+Alt+S Corner:"), False, False, 0)
        self.w_net_peek_pos = Gtk.ComboBoxText()
        for pid, pname in [("top_right", "Top Right"), ("top_left", "Top Left"), ("bottom_right", "Bottom Right"), ("bottom_left", "Bottom Left")]:
            self.w_net_peek_pos.append(pid, pname)
        net_box.pack_start(self.w_net_peek_pos, False, False, 0)
        net_box.pack_start(Gtk.Label(label="Duration (s):"), False, False, 0)
        self.w_net_peek_sec = Gtk.SpinButton.new_with_range(1, 60, 1)
        net_box.pack_start(self.w_net_peek_sec, False, False, 0)
        sp.attach(net_box, 0, 6, 3, 1)

        outer.pack_start(sp_frame, True, True, 0)
        return scroll

    def _on_fetch_quotes_clicked(self, btn: Gtk.Button) -> None:
        btn.set_sensitive(False)
        def worker() -> None:
            quotes_file = LINUX_DIR / "config" / "quotes.json"
            existing = []
            if quotes_file.exists():
                try:
                    existing = json.loads(quotes_file.read_text(encoding="utf-8"))
                except Exception:  # noqa: BLE001
                    existing = []
            seen = {q.get("text", "") for q in existing if isinstance(q, dict)}
            added = 0
            try:
                req = urllib.request.Request(
                    "https://dummyjson.com/quotes?limit=30",
                    headers={"User-Agent": "LiveWallpaperWidgets/1.0"},
                )
                with urllib.request.urlopen(req, timeout=12) as resp:
                    data = json.loads(resp.read().decode("utf-8"))
                for item in data.get("quotes", []):
                    txt = str(item.get("quote", "")).strip()
                    auth = str(item.get("author", "Unknown")).strip()
                    if txt and txt not in seen:
                        seen.add(txt)
                        existing.append({"text": txt, "author": auth, "category": "online"})
                        added += 1
                quotes_file.write_text(json.dumps(existing, indent=2) + "\n", encoding="utf-8")
                GLib.idle_add(self.status_label.set_text, f"Fetched {added} new online quotes!")
            except Exception as exc:  # noqa: BLE001
                GLib.idle_add(self.status_label.set_text, f"Quote fetch error: {exc}")
            GLib.idle_add(btn.set_sensitive, True)

        threading.Thread(target=worker, daemon=True).start()

    def _on_widget_selected(self, combo: Gtk.ComboBoxText) -> None:
        if self._loading_widget:
            return
        self._save_selected_widget(self.current_widget_key)
        self.current_widget_key = combo.get_active_id() or "time"
        self._load_selected_widget(self.current_widget_key)

    def _load_selected_widget(self, key: str) -> None:
        self._loading_widget = True
        w = self.config_data.setdefault("widgets", {})
        s = w.get(key, self._default_widget_style(key))
        d = self._default_widget_style(key)
        self.w_enabled_switch.set_active(bool(s.get("enabled", d["enabled"])))
        self.w_x_spin.set_value(float(s.get("x", d["x"])))
        self.w_y_spin.set_value(float(s.get("y", d["y"])))
        self.w_unit_combo.set_active_id(s.get("pos_unit", d["pos_unit"]))
        self.w_width_spin.set_value(int(s.get("width", d["width"])))
        self.w_height_spin.set_value(int(s.get("height", d["height"])))
        self.w_radius_spin.set_value(int(s.get("corner_radius", d["corner_radius"])))
        self.w_font_btn.set_font(f"{s.get('font_family', d['font_family'])} {int(s.get('font_size', d['font_size']))}")
        self.w_font_size_spin.set_value(int(s.get("font_size", d["font_size"])))
        self.w_letter_spacing_spin.set_value(float(s.get("letter_spacing", 0.0)))
        self.w_word_spacing_spin.set_value(float(s.get("word_spacing", 0.0)))
        self.w_adaptive_col_cb.set_active(bool(s.get("adaptive_color", key == "weekday")))
        self.w_adaptive_mode_combo.set_active_id(s.get("adaptive_mode", "difference"))
        self.w_text_col_btn.set_rgba(_hex_to_rgba(s.get("text_color", d["text_color"])))
        self.w_bg_col_btn.set_rgba(_hex_to_rgba(s.get("bg_color", d["bg_color"])))
        self.w_bg_alpha_spin.set_value(int(s.get("bg_alpha", d["bg_alpha"])))
        self.w_border_col_btn.set_rgba(_hex_to_rgba(s.get("border_color", d["border_color"])))
        self.w_border_alpha_spin.set_value(int(s.get("border_alpha", d["border_alpha"])))
        self.w_border_thick_spin.set_value(int(s.get("border_thickness", d["border_thickness"])))
        self.w_effect_combo.set_active_id(s.get("visual_effect", d.get("visual_effect", "none")))
        self.w_effect_target_combo.set_active_id(s.get("effect_target", d.get("effect_target", "all")))
        self.w_text_effect_combo.set_active_id(s.get("text_effect", d.get("text_effect", "none")))
        self.w_display_combo.set_active_id(s.get("display_style", d.get("display_style", "box")))
        self.w_bar_segs_spin.set_value(int(s.get("bar_segments", 10)))
        self.w_bar_thick_spin.set_value(int(s.get("bar_thickness", 8)))
        self.w_ring_thick_spin.set_value(int(s.get("ring_thickness", 6)))
        self.w_accent_col_btn.set_rgba(_hex_to_rgba(s.get("accent_color", d.get("accent_color", "#38bdf8"))))
        self._loading_widget = False

    def _save_selected_widget(self, key: str) -> None:
        w = self.config_data.setdefault("widgets", {})
        entry = w.get(key, {})
        entry.update({
            "enabled": self.w_enabled_switch.get_active(),
            "x": round(self.w_x_spin.get_value(), 1),
            "y": round(self.w_y_spin.get_value(), 1),
            "pos_unit": self.w_unit_combo.get_active_id() or "percent",
            "width": int(self.w_width_spin.get_value()),
            "height": int(self.w_height_spin.get_value()),
            "corner_radius": int(self.w_radius_spin.get_value()),
            "font_family": self.w_font_btn.get_font_desc().get_family() if self.w_font_btn.get_font_desc() else "Sans",
            "font_size": int(self.w_font_size_spin.get_value()),
            "letter_spacing": round(self.w_letter_spacing_spin.get_value(), 1),
            "word_spacing": round(self.w_word_spacing_spin.get_value(), 1),
            "adaptive_color": self.w_adaptive_col_cb.get_active(),
            "adaptive_mode": self.w_adaptive_mode_combo.get_active_id() or "difference",
            "text_color": _rgba_to_hex(self.w_text_col_btn.get_rgba()),
            "bg_color": _rgba_to_hex(self.w_bg_col_btn.get_rgba()),
            "bg_alpha": int(self.w_bg_alpha_spin.get_value()),
            "border_color": _rgba_to_hex(self.w_border_col_btn.get_rgba()),
            "border_alpha": int(self.w_border_alpha_spin.get_value()),
            "border_thickness": int(self.w_border_thick_spin.get_value()),
            "visual_effect": self.w_effect_combo.get_active_id() or "none",
            "effect_target": self.w_effect_target_combo.get_active_id() or "all",
            "text_effect": self.w_text_effect_combo.get_active_id() or "none",
            "display_style": self.w_display_combo.get_active_id() or "box",
            "bar_segments": int(self.w_bar_segs_spin.get_value()),
            "bar_thickness": int(self.w_bar_thick_spin.get_value()),
            "ring_thickness": int(self.w_ring_thick_spin.get_value()),
            "accent_color": _rgba_to_hex(self.w_accent_col_btn.get_rgba()),
        })
        w[key] = entry

    def _show_downloader_guide(self, _btn: Gtk.Button) -> None:
        dialog = Gtk.MessageDialog(
            transient_for=self,
            flags=0,
            message_type=Gtk.MessageType.INFO,
            buttons=Gtk.ButtonsType.OK,
            text="Keyword Wallpaper Downloader Guide",
        )
        dialog.format_secondary_text(
            "Enter one or more search keywords separated by commas (,).\n\n"
            "Examples:\n"
            "  • cyberpunk, minimal space, dark forest\n"
            "  • anime landscape, neon city, abstract 4k\n"
            "  • nature mountains, ocean night\n\n"
            "Each keyword will download matching high-resolution wallpapers into your chosen folder. "
            "You can then add that folder to any workspace or the General Media Folders list!"
        )
        dialog.run()
        dialog.destroy()

    def _on_auto_dl_toggled(self, _sw: Gtk.Switch, state: bool) -> bool:
        if self._auto_dl_source_id is not None:
            GLib.source_remove(self._auto_dl_source_id)
            self._auto_dl_source_id = None
        if state:
            unit_secs = {
                "min": 60,
                "hours": 3600,
                "days": 86400,
                "weeks": 7 * 86400,
                "months": 30 * 86400,
            }
            unit = self.dl_auto_unit_combo.get_active_id() or "min"
            val = int(self.dl_auto_spin.get_value())
            secs = max(60, val * unit_secs.get(unit, 60))
            self._auto_dl_source_id = GLib.timeout_add_seconds(secs, self._on_auto_dl_tick)
            self._append_dl_log(f"Auto-download scheduled every {val} {unit}.")
        return False

    def _on_auto_dl_tick(self) -> bool:
        if not self._dl_running:
            self.on_download_clicked(self.dl_btn)
        return True

    def on_download_clicked(self, _btn: Gtk.Button) -> None:
        if self._dl_running:
            return
        raw_kw = self.dl_keywords_entry.get_text().strip()
        keywords = [k.strip() for k in raw_kw.split(",") if k.strip()]
        if not keywords:
            self._append_dl_log("Please enter at least one keyword.")
            return

        dest_dir = Path(self.dl_folder_entry.get_text().strip()).expanduser()
        per_kw = int(self.dl_count_spin.get_value())
        selected_ratios = [target for cb, target in self.dl_ratio_checks.values() if cb.get_active()]
        orient = self.dl_orient_combo.get_active_id() or "horizontal"

        self._dl_running = True
        self.dl_btn.set_sensitive(False)
        self._append_dl_log(f"Starting download to {dest_dir} for: {', '.join(keywords)}")

        threading.Thread(
            target=self._download_worker,
            args=(keywords, dest_dir, per_kw, selected_ratios, orient),
            daemon=True,
        ).start()

    def _matches_scale(self, w: int, h: int, selected_ratios: list[float], orient: str) -> bool:
        if w <= 0 or h <= 0:
            return False
        ratio = w / h
        if selected_ratios:
            # Accept within +-12% of any checked aspect ratio (close match without quality loss)
            return any(abs(ratio - target) / target <= 0.12 for target in selected_ratios)
        if orient == "horizontal":
            return w > h
        if orient == "vertical":
            return h > w
        return True

    def _download_worker(
        self,
        keywords: list[str],
        dest_dir: Path,
        per_kw: int,
        selected_ratios: list[float],
        orient: str,
    ) -> None:
        dest_dir.mkdir(parents=True, exist_ok=True)
        history_file = dest_dir / ".downloaded_ids.json"
        seen_ids: set[str] = set()
        if history_file.exists():
            try:
                seen_ids = set(json.loads(history_file.read_text(encoding="utf-8")))
            except Exception:  # noqa: BLE001
                seen_ids = set()

        total = 0
        for kw in keywords:
            GLib.idle_add(self._append_dl_log, f"Searching '{kw}'...")
            try:
                q = urllib.parse.quote(kw)
                url = f"https://wallhaven.cc/api/v1/search?q={q}&sorting=relevance&purity=100&atleast=1920x1080"
                req = urllib.request.Request(url, headers={"User-Agent": "LiveWallpaperWidgets/1.0"})
                with urllib.request.urlopen(req, timeout=15) as resp:
                    payload = json.loads(resp.read().decode("utf-8"))

                saved_for_kw = 0
                for item in payload.get("data", []):
                    if saved_for_kw >= per_kw:
                        break
                    img_id = str(item.get("id", ""))
                    img_url = item.get("path")
                    w = int(item.get("dimension_x") or 0)
                    h = int(item.get("dimension_y") or 0)
                    if not img_url or not img_id or img_id in seen_ids:
                        continue
                    if not self._matches_scale(w, h, selected_ratios, orient):
                        continue

                    ext = Path(urllib.parse.urlparse(img_url).path).suffix or ".jpg"
                    safe_kw = "".join(c if c.isalnum() else "_" for c in kw.lower())
                    out_file = dest_dir / f"{safe_kw}_{img_id}{ext}"
                    if out_file.exists():
                        seen_ids.add(img_id)
                        continue

                    img_req = urllib.request.Request(img_url, headers={"User-Agent": "LiveWallpaperWidgets/1.0"})
                    with urllib.request.urlopen(img_req, timeout=25) as ir:
                        out_file.write_bytes(ir.read())
                    seen_ids.add(img_id)
                    saved_for_kw += 1
                    total += 1
                    GLib.idle_add(self._append_dl_log, f"  Saved ({w}x{h}): {out_file.name}")
            except Exception as exc:  # noqa: BLE001
                GLib.idle_add(self._append_dl_log, f"  Error for '{kw}': {exc}")

        try:
            history_file.write_text(json.dumps(sorted(seen_ids), indent=2), encoding="utf-8")
        except Exception:  # noqa: BLE001
            pass

        GLib.idle_add(self._append_dl_log, f"Done! Downloaded {total} new wallpaper(s).")
        GLib.idle_add(self._finish_dl)

    def _finish_dl(self) -> None:
        self._dl_running = False
        self.dl_btn.set_sensitive(True)

    def _append_dl_log(self, msg: str) -> None:
        buf = self.dl_log.get_buffer()
        end_iter = buf.get_end_iter()
        buf.insert(end_iter, msg + "\n")

    # ---------------- Helpers ----------------
    def _add_switch_row(self, grid: Gtk.Grid, row: int, label_text: str) -> Gtk.Switch:
        grid.attach(Gtk.Label(label=label_text, xalign=0), 0, row, 1, 1)
        sw = Gtk.Switch()
        sw.set_halign(Gtk.Align.START)
        grid.attach(sw, 1, row, 1, 1)
        return sw

    def _on_dark_mode_toggled(self, _sw: Gtk.Switch, state: bool) -> bool:
        settings = Gtk.Settings.get_default()
        if settings is not None:
            settings.set_property("gtk-application-prefer-dark-theme", state)
        return False

    def _set_listbox_items(self, listbox: Gtk.ListBox, items: list[str]) -> None:
        for child in listbox.get_children():
            listbox.remove(child)
        for item in items:
            row = Gtk.ListBoxRow()
            lbl = Gtk.Label(label=item, xalign=0)
            lbl.set_margin_start(6)
            lbl.set_margin_end(6)
            row.add(lbl)
            listbox.add(row)
        listbox.show_all()

    def _get_listbox_items(self, listbox: Gtk.ListBox) -> list[str]:
        items: list[str] = []
        for row in listbox.get_children():
            lbl = row.get_child()
            if isinstance(lbl, Gtk.Label):
                items.append(lbl.get_text())
        return items

    def _add_folder_to_listbox(self, listbox: Gtk.ListBox) -> None:
        dialog = Gtk.FileChooserDialog(
            title="Add Media Folder", parent=self, action=Gtk.FileChooserAction.SELECT_FOLDER
        )
        dialog.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if dialog.run() == Gtk.ResponseType.OK and dialog.get_filename():
            items = self._get_listbox_items(listbox)
            if dialog.get_filename() not in items:
                items.append(dialog.get_filename())
                self._set_listbox_items(listbox, items)
        dialog.destroy()

    def _add_files_to_listbox(self, listbox: Gtk.ListBox) -> None:
        dialog = Gtk.FileChooserDialog(
            title="Select Pictures / Videos", parent=self, action=Gtk.FileChooserAction.OPEN
        )
        dialog.set_select_multiple(True)
        dialog.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if dialog.run() == Gtk.ResponseType.OK:
            items = self._get_listbox_items(listbox)
            for f in dialog.get_filenames():
                if f not in items:
                    items.append(f)
            self._set_listbox_items(listbox, items)
        dialog.destroy()

    def _choose_single_file(self, entry: Gtk.Entry) -> None:
        dialog = Gtk.FileChooserDialog(
            title="Select Picture or Video", parent=self, action=Gtk.FileChooserAction.OPEN
        )
        dialog.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if dialog.run() == Gtk.ResponseType.OK and dialog.get_filename():
            entry.set_text(dialog.get_filename())
        dialog.destroy()

    def _choose_folder(self, entry: Gtk.Entry) -> None:
        dialog = Gtk.FileChooserDialog(
            title="Select Folder", parent=self, action=Gtk.FileChooserAction.SELECT_FOLDER
        )
        dialog.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if dialog.run() == Gtk.ResponseType.OK and dialog.get_filename():
            entry.set_text(dialog.get_filename())
        dialog.destroy()

    def _remove_selected_from_listbox(self, listbox: Gtk.ListBox) -> None:
        row = listbox.get_selected_row()
        if row is not None:
            listbox.remove(row)

    def _move_listbox_row(self, listbox: Gtk.ListBox, delta: int) -> None:
        row = listbox.get_selected_row()
        if row is None:
            return
        idx = row.get_index()
        items = self._get_listbox_items(listbox)
        new_idx = idx + delta
        if 0 <= new_idx < len(items):
            items[idx], items[new_idx] = items[new_idx], items[idx]
            self._set_listbox_items(listbox, items)
            listbox.select_row(listbox.get_row_at_index(new_idx))

    def _refresh_ws_visibility(self) -> None:
        scene_type = self.ws_type_combo.get_active_id() or "media"
        media_mode = self.ws_media_mode_combo.get_active_id() or "folder"
        cmd_text = self.ws_cmd_entry.get_text().lower()

        show_media = scene_type in ("media", "terminal")
        show_color = scene_type == "color"
        show_term = scene_type in ("terminal", "terminal_only")

        self.ws_media_frame.set_visible(show_media)
        self.ws_folders_box.set_visible(media_mode == "folder")
        self.ws_single_box.set_visible(media_mode == "single")
        self.ws_multi_box.set_visible(media_mode == "multi")

        self.ws_color_frame.set_visible(show_color)
        self.ws_term_frame.set_visible(show_term)

        # Opacity slider only meaningful when terminal overlays media
        self.ws_alpha_label.set_visible(scene_type == "terminal")
        self.ws_alpha_scale.set_visible(scene_type == "terminal")

        # Mouse-to-arrows ONLY visible for 2048
        is_2048 = "2048" in cmd_text
        self.ws_mouse_label.set_visible(show_term and is_2048)
        self.ws_mouse_arrows_switch.set_visible(show_term and is_2048)

    def _apply_preset(self, cmd: str) -> None:
        if (self.ws_type_combo.get_active_id() or "") not in ("terminal", "terminal_only"):
            self.ws_type_combo.set_active_id("terminal")
        self.ws_cmd_entry.set_text(cmd)
        if "2048" in cmd:
            self.ws_mouse_arrows_switch.set_active(True)
        self._refresh_ws_visibility()

    def _load_general_into_ui(self) -> None:
        self.dark_mode_switch.set_active(bool(self.config_data.get("dark_mode", True)))
        self.ws_mode_combo.set_active_id(self.config_data.get("workspace_mode", "per_workspace"))
        folders = self.config_data.get("media_folders") or [self.config_data.get("media_folder", "~/Pictures")]
        self._set_listbox_items(self.gen_folders_list, folders)
        self.shuffle_switch.set_active(bool(self.config_data.get("shuffle", True)))
        self.interval_spin.set_value(int(self.config_data.get("shuffle_interval_seconds", 300)))
        self.recursive_switch.set_active(bool(self.config_data.get("recursive", True)))
        self.pause_covered_switch.set_active(bool(self.config_data.get("pause_when_covered", True)))
        self.mute_switch.set_active(bool(self.config_data.get("mute_video", True)))
        self.scale_mode_combo.set_active_id(self.config_data.get("scale_mode", "fill"))
        self.p_small_spin.set_value(float(self.config_data.get("parallax_small_strength", 0.06)))
        self.p_eq_zoom_spin.set_value(float(self.config_data.get("parallax_equal_zoom", 0.15)))
        self.p_eq_str_spin.set_value(float(self.config_data.get("parallax_equal_strength", 0.08)))
        self.p_big_spin.set_value(float(self.config_data.get("parallax_big_strength", 0.35)))
        self.p_smooth_spin.set_value(float(self.config_data.get("parallax_smoothness", 0.06)))
        self.p_easing_combo.set_active_id(self.config_data.get("parallax_easing", "ease_out"))
        self.p_allow_blank_cb.set_active(bool(self.config_data.get("parallax_allow_blank", False)))
        self.p_blank_val_spin.set_value(float(self.config_data.get("parallax_blank_value", 5.0)))
        self.p_blank_unit_combo.set_active_id(self.config_data.get("parallax_blank_unit", "percent"))
        self.e_fade_cb.set_active(bool(self.config_data.get("edge_fade_enabled", False)))
        self.e_fade_px_spin.set_value(int(self.config_data.get("edge_fade_size_px", 120)))
        self.e_mirror_cb.set_active(bool(self.config_data.get("edge_mirror_enabled", False)))
        self.e_mirror_px_spin.set_value(int(self.config_data.get("edge_mirror_fade_px", 160)))
        self.e_mirror_opacity_spin.set_value(float(self.config_data.get("edge_mirror_opacity", 0.85)))
        self.alpha_scale.set_value(int(self.config_data.get("terminal_alpha", 95)))
        self.global_input_switch.set_active(bool(self.config_data.get("global_input", True)))
        self.global_start_switch.set_active(bool(self.config_data.get("global_input_start_active", False)))

    def _save_general_from_ui(self) -> None:
        folders = self._get_listbox_items(self.gen_folders_list) or ["~/Pictures"]
        self.config_data["dark_mode"] = self.dark_mode_switch.get_active()
        self.config_data["workspace_mode"] = self.ws_mode_combo.get_active_id() or "per_workspace"
        self.config_data["max_workspaces"] = 10
        self.config_data["media_folders"] = folders
        self.config_data["media_folder"] = folders[0]
        self.config_data["shuffle"] = self.shuffle_switch.get_active()
        self.config_data["shuffle_interval_seconds"] = int(self.interval_spin.get_value())
        self.config_data["recursive"] = self.recursive_switch.get_active()
        self.config_data["pause_when_covered"] = self.pause_covered_switch.get_active()
        self.config_data["mute_video"] = self.mute_switch.get_active()
        self.config_data["scale_mode"] = self.scale_mode_combo.get_active_id() or "fill"
        self.config_data["parallax_small_strength"] = round(self.p_small_spin.get_value(), 3)
        self.config_data["parallax_equal_zoom"] = round(self.p_eq_zoom_spin.get_value(), 3)
        self.config_data["parallax_equal_strength"] = round(self.p_eq_str_spin.get_value(), 3)
        self.config_data["parallax_big_strength"] = round(self.p_big_spin.get_value(), 3)
        self.config_data["parallax_smoothness"] = round(self.p_smooth_spin.get_value(), 3)
        self.config_data["parallax_easing"] = self.p_easing_combo.get_active_id() or "ease_out"
        self.config_data["parallax_allow_blank"] = self.p_allow_blank_cb.get_active()
        self.config_data["parallax_blank_value"] = round(self.p_blank_val_spin.get_value(), 1)
        self.config_data["parallax_blank_unit"] = self.p_blank_unit_combo.get_active_id() or "percent"
        self.config_data["edge_fade_enabled"] = self.e_fade_cb.get_active()
        self.config_data["edge_fade_size_px"] = int(self.e_fade_px_spin.get_value())
        self.config_data["edge_mirror_enabled"] = self.e_mirror_cb.get_active()
        self.config_data["edge_mirror_fade_px"] = int(self.e_mirror_px_spin.get_value())
        self.config_data["edge_mirror_opacity"] = round(self.e_mirror_opacity_spin.get_value(), 2)

    def _load_downloader_into_ui(self) -> None:
        dl = self.config_data.get("downloader", {})
        self.dl_keywords_entry.set_text(dl.get("keywords", "cyberpunk, minimal space, dark forest"))
        self.dl_folder_entry.set_text(dl.get("folder", str(Path.home() / "Pictures" / "lww-downloads")))
        self.dl_count_spin.set_value(int(dl.get("per_keyword", 3)))
        self.dl_auto_spin.set_value(int(dl.get("auto_interval", 60)))
        self.dl_auto_unit_combo.set_active_id(dl.get("auto_unit", "min"))
        self.dl_auto_switch.set_active(bool(dl.get("auto_enabled", False)))
        allowed = dl.get("allowed_scales", ["16:9"])
        for label, (cb, _) in self.dl_ratio_checks.items():
            cb.set_active(label in allowed)
        self.dl_orient_combo.set_active_id(dl.get("orientation", "horizontal"))

    def _load_widgets_into_ui(self) -> None:
        w = self.config_data.setdefault("widgets", {})
        fps = w.get("live_contrast_fps", 30 if w.get("live_contrast_high_fps", False) else 0)
        self.w_fps_combo.set_active_id(str(fps) if str(fps) in ("0", "30", "60", "90", "120", "144") else "30")
        self.w_net_style_combo.set_active_id(w.get("net_guard_style", "ping_list"))
        self.w_net_peek_pos.set_active_id(w.get("net_peek_position", "top_right"))
        self.w_net_peek_sec.set_value(max(1, int(w.get("net_peek_duration_ms", 5000)) // 1000))
        self._load_selected_widget(self.current_widget_key)

        t_cfg = w.get("time", {})
        self.w_clock_24h_cb.set_active(bool(t_cfg.get("clock_24h", w.get("clock_24h", True))))

        d_cfg = w.get("date", {})
        self.w_date_fmt_entry.set_text(d_cfg.get("date_format", "dddd, MMM d"))

        wd_cfg = w.get("weekday", {})
        self.w_weekday_adapt_cb.set_active(bool(wd_cfg.get("adaptive_color", True)))

        q_cfg = w.get("quote", {})
        self.w_quote_click_cb.set_active(bool(q_cfg.get("click_to_skip", True)))
        self.w_quote_interval.set_value(int(q_cfg.get("interval_seconds", w.get("quote_interval_seconds", 60))))
        self.w_quote_cat.set_active_id(q_cfg.get("category", w.get("quote_category", "all")))
        self.w_custom_quotes.get_buffer().set_text("\n".join(q_cfg.get("custom_quotes", w.get("custom_quotes", []))))

        task_lines = []
        for t in w.get("tasks", []):
            if isinstance(t, dict):
                task_lines.append(t.get("text", ""))
            elif isinstance(t, str):
                task_lines.append(t)
        self.w_tasks_view.get_buffer().set_text("\n".join(line for line in task_lines if line))

    def _save_widgets_from_ui(self) -> None:
        self._save_selected_widget(self.current_widget_key)
        w = self.config_data.setdefault("widgets", {})
        w["live_contrast_fps"] = int(self.w_fps_combo.get_active_id() or "30")
        w["net_guard_style"] = self.w_net_style_combo.get_active_id() or "ping_list"
        w["net_peek_position"] = self.w_net_peek_pos.get_active_id() or "top_right"
        w["net_peek_duration_ms"] = int(self.w_net_peek_sec.get_value()) * 1000

        w.setdefault("time", {})["clock_24h"] = self.w_clock_24h_cb.get_active()
        w.setdefault("date", {})["date_format"] = self.w_date_fmt_entry.get_text().strip() or "dddd, MMM d"
        w.setdefault("weekday", {})["adaptive_color"] = self.w_weekday_adapt_cb.get_active()

        q_buf = self.w_custom_quotes.get_buffer()
        q_text = q_buf.get_text(q_buf.get_start_iter(), q_buf.get_end_iter(), False)
        custom_quotes = [ln.strip() for ln in q_text.splitlines() if ln.strip()]

        q_entry = w.setdefault("quote", {})
        q_entry["click_to_skip"] = self.w_quote_click_cb.get_active()
        q_entry["interval_seconds"] = int(self.w_quote_interval.get_value())
        q_entry["category"] = self.w_quote_cat.get_active_id() or "all"
        q_entry["custom_quotes"] = custom_quotes

        t_buf = self.w_tasks_view.get_buffer()
        t_text = t_buf.get_text(t_buf.get_start_iter(), t_buf.get_end_iter(), False)
        w["tasks"] = [{"text": ln.strip(), "done": False} for ln in t_text.splitlines() if ln.strip()]

    def _save_downloader_from_ui(self) -> None:
        self.config_data["downloader"] = {
            "keywords": self.dl_keywords_entry.get_text().strip(),
            "folder": self.dl_folder_entry.get_text().strip(),
            "per_keyword": int(self.dl_count_spin.get_value()),
            "auto_enabled": self.dl_auto_switch.get_active(),
            "auto_interval": int(self.dl_auto_spin.get_value()),
            "auto_unit": self.dl_auto_unit_combo.get_active_id() or "min",
            "allowed_scales": [lbl for lbl, (cb, _) in self.dl_ratio_checks.items() if cb.get_active()],
            "orientation": self.dl_orient_combo.get_active_id() or "horizontal",
        }
        self.config_data["terminal_alpha"] = int(self.alpha_scale.get_value())
        self.config_data["global_input"] = self.global_input_switch.get_active()
        self.config_data["global_input_start_active"] = self.global_start_switch.get_active()

    def _load_workspace_into_ui(self, ws_key: str) -> None:
        self._loading_ws = True
        workspaces = self.config_data.setdefault("workspaces", {})
        default_folders = self.config_data.get("media_folders") or [self.config_data.get("media_folder", "~/Pictures")]
        scene = workspaces.get(ws_key, {"type": "media", "folders": default_folders})

        self.ws_adopt_switch.set_active(bool(scene.get("adopt_workspace_mode", True)))
        self.ws_use_general_cb.set_active(bool(scene.get("use_general_folders", True)))
        self.ws_use_ws_cb.set_active(bool(scene.get("use_workspace_folders", True)))
        scene_type = scene.get("type", "media")
        if scene_type == "media_folder":
            scene_type = "media"
        self.ws_type_combo.set_active_id(scene_type)

        self.ws_media_mode_combo.set_active_id(scene.get("media_selection_mode", "folder"))
        ws_folders = scene.get("folders") or ([scene["folder"]] if scene.get("folder") else default_folders)
        self._set_listbox_items(self.ws_folders_list, ws_folders)
        self.ws_single_entry.set_text(scene.get("single_media_path", ""))
        self._set_listbox_items(self.ws_files_list, scene.get("media_files", []))
        self.ws_shuffle_switch.set_active(bool(scene.get("shuffle", True)))
        self.ws_interval_spin.set_value(int(scene.get("shuffle_interval_seconds", self.config_data.get("shuffle_interval_seconds", 300))))
        self.ws_scale_combo.set_active_id(scene.get("scale_mode", self.config_data.get("scale_mode", "fill")))

        self.ws_gradient_switch.set_active(bool(scene.get("use_gradient", True)))
        self.ws_color1_btn.set_rgba(_hex_to_rgba(scene.get("color1", "#0f141e")))
        self.ws_color2_btn.set_rgba(_hex_to_rgba(scene.get("color2", "#1e293b")))

        self.ws_cmd_entry.set_text(scene.get("command", ""))
        self.ws_alpha_scale.set_value(int(scene.get("terminal_alpha", self.config_data.get("terminal_alpha", 95))))
        self.ws_mouse_arrows_switch.set_active(bool(scene.get("mouse_to_arrows", False)))
        self._loading_ws = False
        self._refresh_ws_visibility()

    def _save_workspace_from_ui(self, ws_key: str) -> None:
        workspaces = self.config_data.setdefault("workspaces", {})
        folders = self._get_listbox_items(self.ws_folders_list) or ["~/Pictures"]
        scene_type = self.ws_type_combo.get_active_id() or "media"
        cmd = self.ws_cmd_entry.get_text().strip()

        scene: dict[str, Any] = {
            "type": scene_type,
            "adopt_workspace_mode": self.ws_adopt_switch.get_active(),
            "use_general_folders": self.ws_use_general_cb.get_active(),
            "use_workspace_folders": self.ws_use_ws_cb.get_active(),
            "media_selection_mode": self.ws_media_mode_combo.get_active_id() or "folder",
            "folders": folders,
            "folder": folders[0],
            "single_media_path": self.ws_single_entry.get_text().strip(),
            "media_files": self._get_listbox_items(self.ws_files_list),
            "shuffle": self.ws_shuffle_switch.get_active(),
            "shuffle_interval_seconds": int(self.ws_interval_spin.get_value()),
            "scale_mode": self.ws_scale_combo.get_active_id() or "fill",
        }
        if scene_type == "color":
            scene["use_gradient"] = self.ws_gradient_switch.get_active()
            scene["color1"] = _rgba_to_hex(self.ws_color1_btn.get_rgba())
            scene["color2"] = _rgba_to_hex(self.ws_color2_btn.get_rgba())
        if scene_type in ("terminal", "terminal_only"):
            scene["command"] = cmd
            scene["terminal_alpha"] = int(self.ws_alpha_scale.get_value())
            scene["mouse_to_arrows"] = self.ws_mouse_arrows_switch.get_active() if "2048" in cmd.lower() else False

        workspaces[ws_key] = scene

    def on_ws_selected(self, combo: Gtk.ComboBoxText) -> None:
        if self._loading_ws:
            return
        self._save_workspace_from_ui(self.current_ws_key)
        self.current_ws_key = combo.get_active_id() or "0"
        self._load_workspace_into_ui(self.current_ws_key)

    def _save_last_profile_state(self) -> None:
        try:
            LAST_PROFILE_STATE.parent.mkdir(parents=True, exist_ok=True)
            LAST_PROFILE_STATE.write_text(json.dumps({"last_profile": str(self.config_path)}), encoding="utf-8")
        except Exception:  # noqa: BLE001
            pass

    def _prompt_new_profile_name(self) -> Path | None:
        dialog = Gtk.Dialog(
            title="Name New Profile",
            transient_for=self,
            flags=0,
        )
        dialog.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_SAVE, Gtk.ResponseType.OK)
        box = dialog.get_content_area()
        box.set_border_width(12)
        box.set_spacing(8)
        box.add(Gtk.Label(label="You are editing the default profile.\nEnter a name for your new profile:"))
        entry = Gtk.Entry()
        entry.set_text("my_profile")
        entry.set_activates_default(True)
        dialog.set_default_response(Gtk.ResponseType.OK)
        box.add(entry)
        dialog.show_all()
        resp = dialog.run()
        name = entry.get_text().strip()
        dialog.destroy()
        if resp == Gtk.ResponseType.OK and name:
            safe_name = "".join(c if (c.isalnum() or c in "-_") else "_" for c in name)
            PROFILES_DIR.mkdir(parents=True, exist_ok=True)
            return PROFILES_DIR / f"{safe_name}.json"
        return None

    def _write_config(self) -> None:
        self._save_general_from_ui()
        self._save_downloader_from_ui()
        self._save_widgets_from_ui()
        self._save_workspace_from_ui(self.current_ws_key)
        self.config_path.parent.mkdir(parents=True, exist_ok=True)
        self.config_path.write_text(json.dumps(self.config_data, indent=2) + "\n", encoding="utf-8")
        self._save_last_profile_state()

    def on_load_profile_clicked(self, _btn: Gtk.Button) -> None:
        dialog = Gtk.FileChooserDialog(
            title="Load Profile JSON", parent=self, action=Gtk.FileChooserAction.OPEN
        )
        if PROFILES_DIR.exists():
            dialog.set_current_folder(str(PROFILES_DIR))
        dialog.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if dialog.run() == Gtk.ResponseType.OK and dialog.get_filename():
            self.config_path = Path(dialog.get_filename())
            self.config_data = self._load_config(self.config_path)
            self._load_general_into_ui()
            self._load_downloader_into_ui()
            self._load_widgets_into_ui()
            self._load_workspace_into_ui(self.current_ws_key)
            self._save_last_profile_state()
            self.status_label.set_text(f"Profile: {self.config_path.name}  |  Loaded")
        dialog.destroy()

    def on_save_as_clicked(self, _btn: Gtk.Button) -> None:
        dialog = Gtk.FileChooserDialog(
            title="Save Profile As", parent=self, action=Gtk.FileChooserAction.SAVE
        )
        PROFILES_DIR.mkdir(parents=True, exist_ok=True)
        dialog.set_current_folder(str(PROFILES_DIR))
        dialog.set_do_overwrite_confirmation(True)
        dialog.set_current_name("my_profile.json")
        dialog.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_SAVE, Gtk.ResponseType.OK)
        if dialog.run() == Gtk.ResponseType.OK and dialog.get_filename():
            self.config_path = Path(dialog.get_filename())
            self._write_config()
            self.status_label.set_text(f"Profile: {self.config_path.name}  |  Saved")
        dialog.destroy()

    def on_save_clicked(self, _btn: Gtk.Button) -> None:
        if self.config_path.resolve() == DEFAULT_CONFIG_PATH.resolve():
            new_path = self._prompt_new_profile_name()
            if new_path is None:
                return
            self.config_path = new_path
        self._write_config()
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  Saved")

    def on_reset_all_clicked(self, _btn: Gtk.Button) -> None:
        self.config_data = self._load_config(Path("/nonexistent"))
        self._load_general_into_ui()
        self._load_workspace_into_ui(self.current_ws_key)
        self.on_reset_downloader_clicked(_btn)
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  All settings reset to defaults")

    def on_reset_general_clicked(self, _btn: Gtk.Button) -> None:
        defaults = self._load_config(Path("/nonexistent"))
        for k in (
            "dark_mode", "workspace_mode", "media_folders", "media_folder",
            "shuffle", "shuffle_interval_seconds", "recursive", "pause_when_covered",
            "mute_video", "scale_mode", "terminal_alpha", "global_input", "global_input_start_active",
        ):
            self.config_data[k] = defaults[k]
        self._load_general_into_ui()
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  General settings reset")

    def on_reset_workspace_clicked(self, _btn: Gtk.Button) -> None:
        self.config_data.setdefault("workspaces", {}).pop(self.current_ws_key, None)
        self._load_workspace_into_ui(self.current_ws_key)
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  Workspace {self.current_ws_key} reset")

    def on_reset_downloader_clicked(self, _btn: Gtk.Button) -> None:
        self.dl_keywords_entry.set_text("cyberpunk, minimal space, dark forest")
        self.dl_folder_entry.set_text(str(Path.home() / "Pictures" / "lww-downloads"))
        self.dl_count_spin.set_value(3)
        self.dl_auto_switch.set_active(False)
        self.dl_auto_spin.set_value(60)
        self.dl_auto_unit_combo.set_active_id("min")
        for label, (cb, _) in self.dl_ratio_checks.items():
            cb.set_active(label == "16:9")
        self.dl_orient_combo.set_active_id("horizontal")

    def on_start_clicked(self, _btn: Gtk.Button) -> None:
        self._write_config()
        self._stop_process()
        if not self.binary_path.exists():
            self.status_label.set_text("Binary not found — run ./linux/install.sh")
            return
        self.process = subprocess.Popen([str(self.binary_path), "--config", str(self.config_path)])
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  Running (PID {self.process.pid})")

    def on_stop_clicked(self, _btn: Gtk.Button) -> None:
        self._stop_process()
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  Stopped")

    def _stop_process(self) -> None:
        if self.process and self.process.poll() is None:
            self.process.send_signal(signal.SIGTERM)
            try:
                self.process.wait(timeout=2)
            except subprocess.TimeoutExpired:
                self.process.kill()
        self.process = None

    def _poll_process_status(self) -> bool:
        if self.process is not None and self.process.poll() is not None:
            code = self.process.returncode
            self.process = None
            self.status_label.set_text(f"Profile: {self.config_path.name}  |  Exited (code {code})")
        return True

    def on_destroy(self, _win: Gtk.Window) -> None:
        self._stop_process()
        Gtk.main_quit()


def main() -> int:
    parser = argparse.ArgumentParser(description="Live Wallpaper Widgets Companion GUI")
    parser.add_argument("-c", "--config", type=Path, default=None)
    parser.add_argument("-b", "--binary", type=Path, default=DEFAULT_BINARY_PATH)
    args = parser.parse_args()

    config_path = args.config
    if config_path is None:
        if LAST_PROFILE_STATE.exists():
            try:
                last = Path(json.loads(LAST_PROFILE_STATE.read_text(encoding="utf-8")).get("last_profile", ""))
                if last.exists():
                    config_path = last
            except Exception:  # noqa: BLE001
                pass
        if config_path is None:
            config_path = DEFAULT_CONFIG_PATH

    win = CompanionWindow(config_path, args.binary)
    win.show_all()
    win._refresh_ws_visibility()
    Gtk.main()
    return 0


if __name__ == "__main__":
    sys.exit(main())
