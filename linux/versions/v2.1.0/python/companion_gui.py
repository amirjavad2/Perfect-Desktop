#!/usr/bin/env python3
"""
Live Wallpaper Widgets v2.0.0 — Studio Control Center (GTK 3)
Sidebar-driven layout with stackable multi-effect checkboxes (Box, Text, Bars/Rings)
and real-time Live Desktop Sync.
"""

from __future__ import annotations
import os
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


class FxPanel:
    """Reusable stackable multi-effect UI panel for Box, Text, or Bars/Rings."""

    def __init__(self, mode: str, on_change: Any) -> None:
        self.mode = mode  # "box", "text", or "bar"
        self.on_change = on_change
        self.root = Gtk.ScrolledWindow()
        self.root.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)

        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        box.set_border_width(10)
        self.root.add(box)

        # Neon
        self.neon_cb = Gtk.CheckButton(label="Neon Glow")
        self.neon_col = Gtk.ColorButton()
        self.neon_rad = Gtk.SpinButton.new_with_range(2, 30, 1)
        self.neon_int = Gtk.SpinButton.new_with_range(20, 255, 10)
        self.neon_pulse = Gtk.CheckButton(label="Pulse")
        self.neon_follow_grad = Gtk.CheckButton(label="Follow Gradient")
        neon_params: list[tuple[str, Gtk.Widget]] = [
            ("Color:", self.neon_col), ("Radius:", self.neon_rad),
            ("Power:", self.neon_int), ("", self.neon_pulse),
        ]
        if mode == "bar":
            neon_params.append(("", self.neon_follow_grad))
        box.pack_start(self._row(self.neon_cb, neon_params), False, False, 0)

        # Gradient (supports 2+ colors & static full-bar reveal)
        self.grad_cb = Gtk.CheckButton(label="Gradient Fill")
        self.grad_c1 = Gtk.ColorButton()
        self.grad_c2 = Gtk.ColorButton()
        self.grad_ang = Gtk.SpinButton.new_with_range(0, 360, 15)
        self.grad_full_span_cb = Gtk.CheckButton(label="Full-Bar Reveal")
        self.grad_colors_entry = Gtk.Entry()
        self.grad_colors_entry.set_placeholder_text("Extra stops e.g. #38bdf8, #a855f7, #ec4899")
        self.grad_colors_entry.connect("changed", lambda _: self.on_change())
        self.grad_add_col = Gtk.ColorButton()
        add_stop_btn = Gtk.Button(label="+ Color")
        add_stop_btn.connect("clicked", self._on_add_grad_stop)
        box.pack_start(self._row(self.grad_cb, [
            ("From:", self.grad_c1), ("To:", self.grad_c2), ("Angle:", self.grad_ang),
            ("", self.grad_full_span_cb),
        ]), False, False, 0)
        stop_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        stop_row.pack_start(Gtk.Label(label="Multi-Stop Colors:"), False, False, 4)
        stop_row.pack_start(self.grad_colors_entry, True, True, 0)
        stop_row.pack_start(self.grad_add_col, False, False, 0)
        stop_row.pack_start(add_stop_btn, False, False, 0)
        box.pack_start(stop_row, False, False, 0)

        # Glass (box only)
        self.glass_cb = Gtk.CheckButton(label="Frosted Glass Blur")
        self.glass_blur = Gtk.SpinButton.new_with_range(2, 40, 2)
        self.glass_tint = Gtk.SpinButton.new_with_range(0, 240, 10)
        if mode == "box":
            box.pack_start(self._row(self.glass_cb, [
                ("Blur:", self.glass_blur), ("Tint Alpha:", self.glass_tint),
            ]), False, False, 0)

        # Water (box & bar)
        self.water_cb = Gtk.CheckButton(label="Animated Water Waves")
        self.water_col = Gtk.ColorButton()
        self.water_spd = Gtk.SpinButton.new_with_range(0.1, 5.0, 0.2)
        self.water_spd.set_digits(1)
        self.water_h = Gtk.SpinButton.new_with_range(1.0, 24.0, 1.0)
        self.water_h.set_digits(1)
        self.water_op = Gtk.SpinButton.new_with_range(10, 255, 10)
        if mode in ("box", "bar"):
            box.pack_start(self._row(self.water_cb, [
                ("Color:", self.water_col), ("Speed:", self.water_spd),
                ("WaveH:", self.water_h), ("Alpha:", self.water_op),
            ]), False, False, 0)

        # Lightning (text & bar only, not box)
        self.light_cb = Gtk.CheckButton(label="Lightning Arcs")
        self.light_col = Gtk.ColorButton()
        self.light_int = Gtk.SpinButton.new_with_range(20, 255, 15)
        if mode in ("text", "bar"):
            box.pack_start(self._row(self.light_cb, [
                ("Color:", self.light_col), ("Intensity:", self.light_int),
            ]), False, False, 0)

        # Shadow (box & text)
        self.shad_cb = Gtk.CheckButton(label="Drop Shadow")
        self.shad_col = Gtk.ColorButton()
        self.shad_x = Gtk.SpinButton.new_with_range(-20, 20, 1)
        self.shad_y = Gtk.SpinButton.new_with_range(-20, 20, 1)
        self.shad_a = Gtk.SpinButton.new_with_range(10, 255, 10)
        if mode in ("box", "text"):
            box.pack_start(self._row(self.shad_cb, [
                ("Color:", self.shad_col), ("X:", self.shad_x), ("Y:", self.shad_y), ("Alpha:", self.shad_a),
            ]), False, False, 0)

        # Outline & Chromatic (text)
        self.out_cb = Gtk.CheckButton(label="Outline Stroke")
        self.out_col = Gtk.ColorButton()
        self.out_w = Gtk.SpinButton.new_with_range(0.5, 8.0, 0.5)
        self.out_w.set_digits(1)
        self.chrom_cb = Gtk.CheckButton(label="Chromatic RGB Split")
        self.chrom_off = Gtk.SpinButton.new_with_range(1, 10, 1)
        if mode == "text":
            box.pack_start(self._row(self.out_cb, [
                ("Color:", self.out_col), ("Width:", self.out_w),
            ]), False, False, 0)
            box.pack_start(self._row(self.chrom_cb, [
                ("Offset (px):", self.chrom_off),
            ]), False, False, 0)

    def _on_add_grad_stop(self, _btn: Gtk.Button) -> None:
        hx = _rgba_to_hex(self.grad_add_col.get_rgba())
        cur = [x.strip() for x in self.grad_colors_entry.get_text().split(",") if x.strip()]
        if not cur:
            cur = [_rgba_to_hex(self.grad_c1.get_rgba()), _rgba_to_hex(self.grad_c2.get_rgba())]
        cur.append(hx)
        self.grad_colors_entry.set_text(", ".join(cur))
        self.on_change()

    def _row(self, cb: Gtk.CheckButton, params: list[tuple[str, Gtk.Widget]]) -> Gtk.Widget:
        frame = Gtk.Frame()
        hb = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        hb.set_border_width(6)
        frame.add(hb)
        cb.connect("toggled", lambda _: self.on_change())
        hb.pack_start(cb, False, False, 0)
        for lbl, w in params:
            if lbl:
                hb.pack_start(Gtk.Label(label=lbl), False, False, 0)
            if isinstance(w, Gtk.SpinButton):
                w.connect("value-changed", lambda _: self.on_change())
            elif isinstance(w, Gtk.ColorButton):
                w.connect("color-set", lambda _: self.on_change())
            elif isinstance(w, Gtk.CheckButton):
                w.connect("toggled", lambda _: self.on_change())
            hb.pack_start(w, False, False, 0)
        return frame

    def load(self, d: dict[str, Any]) -> None:
        self.neon_cb.set_active(bool(d.get("neon_enabled", False)))
        self.neon_col.set_rgba(_hex_to_rgba(d.get("neon_color", "#38bdf8")))
        self.neon_rad.set_value(int(d.get("neon_radius", 8)))
        self.neon_int.set_value(int(d.get("neon_intensity", 200)))
        self.neon_pulse.set_active(bool(d.get("neon_pulse", False)))
        self.neon_follow_grad.set_active(bool(d.get("neon_follow_gradient", False)))

        self.grad_cb.set_active(bool(d.get("gradient_enabled", False)))
        self.grad_c1.set_rgba(_hex_to_rgba(d.get("gradient_color1", "#38bdf8")))
        self.grad_c2.set_rgba(_hex_to_rgba(d.get("gradient_color2", "#a855f7")))
        self.grad_ang.set_value(int(d.get("gradient_angle", 45)))
        self.grad_full_span_cb.set_active(bool(d.get("gradient_full_span", True)))
        self.grad_colors_entry.set_text(", ".join(d.get("gradient_colors", [])))

        self.glass_cb.set_active(bool(d.get("glass_enabled", False)))
        self.glass_blur.set_value(int(d.get("glass_blur_radius", 14)))
        self.glass_tint.set_value(int(d.get("glass_tint_alpha", 90)))

        self.water_cb.set_active(bool(d.get("water_enabled", False)))
        self.water_col.set_rgba(_hex_to_rgba(d.get("water_color", "#0ea5e9")))
        self.water_spd.set_value(float(d.get("water_speed", 1.0)))
        self.water_h.set_value(float(d.get("water_wave_height", 6.0)))
        self.water_op.set_value(int(d.get("water_opacity", 130)))

        self.light_cb.set_active(bool(d.get("lightning_enabled", False)))
        self.light_col.set_rgba(_hex_to_rgba(d.get("lightning_color", "#7dd3fc")))
        self.light_int.set_value(int(d.get("lightning_intensity", 210)))

        self.shad_cb.set_active(bool(d.get("shadow_enabled", False)))
        self.shad_col.set_rgba(_hex_to_rgba(d.get("shadow_color", "#000000")))
        self.shad_x.set_value(int(d.get("shadow_offset_x", 3)))
        self.shad_y.set_value(int(d.get("shadow_offset_y", 3)))
        self.shad_a.set_value(int(d.get("shadow_alpha", 180)))

        self.out_cb.set_active(bool(d.get("outline_enabled", False)))
        self.out_col.set_rgba(_hex_to_rgba(d.get("outline_color", "#000000")))
        self.out_w.set_value(float(d.get("outline_width", 1.5)))

        self.chrom_cb.set_active(bool(d.get("chromatic_enabled", False)))
        self.chrom_off.set_value(int(d.get("chromatic_offset", 2)))

    def save(self) -> dict[str, Any]:
        return {
            "neon_enabled": self.neon_cb.get_active(),
            "neon_color": _rgba_to_hex(self.neon_col.get_rgba()),
            "neon_radius": int(self.neon_rad.get_value()),
            "neon_intensity": int(self.neon_int.get_value()),
            "neon_pulse": self.neon_pulse.get_active(),
            "neon_follow_gradient": self.neon_follow_grad.get_active(),
            "gradient_enabled": self.grad_cb.get_active(),
            "gradient_color1": _rgba_to_hex(self.grad_c1.get_rgba()),
            "gradient_color2": _rgba_to_hex(self.grad_c2.get_rgba()),
            "gradient_colors": [x.strip() for x in self.grad_colors_entry.get_text().split(",") if x.strip()],
            "gradient_full_span": self.grad_full_span_cb.get_active(),
            "gradient_angle": int(self.grad_ang.get_value()),
            "glass_enabled": self.glass_cb.get_active(),
            "glass_blur_radius": int(self.glass_blur.get_value()),
            "glass_tint_alpha": int(self.glass_tint.get_value()),
            "water_enabled": self.water_cb.get_active(),
            "water_color": _rgba_to_hex(self.water_col.get_rgba()),
            "water_speed": round(self.water_spd.get_value(), 2),
            "water_wave_height": round(self.water_h.get_value(), 1),
            "water_opacity": int(self.water_op.get_value()),
            "lightning_enabled": self.light_cb.get_active(),
            "lightning_color": _rgba_to_hex(self.light_col.get_rgba()),
            "lightning_intensity": int(self.light_int.get_value()),
            "shadow_enabled": self.shad_cb.get_active(),
            "shadow_color": _rgba_to_hex(self.shad_col.get_rgba()),
            "shadow_offset_x": int(self.shad_x.get_value()),
            "shadow_offset_y": int(self.shad_y.get_value()),
            "shadow_alpha": int(self.shad_a.get_value()),
            "outline_enabled": self.out_cb.get_active(),
            "outline_color": _rgba_to_hex(self.out_col.get_rgba()),
            "outline_width": round(self.out_w.get_value(), 1),
            "chromatic_enabled": self.chrom_cb.get_active(),
            "chromatic_offset": int(self.chrom_off.get_value()),
        }


class CompanionWindow(Gtk.Window):
    def __init__(self, config_path: Path, binary_path: Path) -> None:
        super().__init__(title="Perfect Desktop v2.1.0 — Studio")
        self.set_default_size(1020, 740)
        self.set_border_width(10)

        self.config_path = config_path
        self.binary_path = binary_path
        self.process: subprocess.Popen[bytes] | None = None
        self.config_data: dict[str, Any] = self._load_config(self.config_path)
        self.current_ws_key = "0"
        self.current_widget_key = "time"
        self._loading = False
        self._live_sync_source: int | None = None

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

        root_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        self.add(root_box)

        # Top Studio Header Bar
        header = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self.status_label = Gtk.Label(label=f"Profile: {self.config_path.name}  |  Stopped")
        self.status_label.set_xalign(0.0)
        header.pack_start(self.status_label, True, True, 0)

        self.live_sync_cb = Gtk.CheckButton(label="Live Desktop Sync")
        self.live_sync_cb.set_active(True)
        header.pack_start(self.live_sync_cb, False, False, 6)

        for label, cb in [
            ("Load Profile...", self.on_load_profile_clicked),
            ("Save As...", self.on_save_as_clicked),
            ("Save", self.on_save_clicked),
            ("Reset All", self.on_reset_all_clicked),
        ]:
            b = Gtk.Button(label=label)
            b.connect("clicked", cb)
            header.pack_start(b, False, False, 0)

        start_btn = Gtk.Button(label="Start / Restart")
        start_btn.get_style_context().add_class("suggested-action")
        start_btn.connect("clicked", self.on_start_clicked)
        header.pack_start(start_btn, False, False, 0)

        stop_btn = Gtk.Button(label="Stop")
        stop_btn.get_style_context().add_class("destructive-action")
        stop_btn.connect("clicked", self.on_stop_clicked)
        header.pack_start(stop_btn, False, False, 0)
        root_box.pack_start(header, False, False, 0)

        # Studio Sidebar + Stack
        body = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=10)
        root_box.pack_start(body, True, True, 0)

        self.stack = Gtk.Stack()
        self.stack.set_transition_type(Gtk.StackTransitionType.CROSSFADE)
        self.stack.set_transition_duration(120)

        sidebar = Gtk.StackSidebar()
        sidebar.set_stack(self.stack)
        sidebar.set_size_request(195, -1)
        body.pack_start(sidebar, False, False, 0)
        body.pack_start(self.stack, True, True, 0)

        self.stack.add_titled(self._build_wallpapers_page(), "wallpapers", "Wallpapers & Scaling")
        self.stack.add_titled(self._build_workspaces_page(), "workspaces", "Workspaces (0–9)")
        self.stack.add_titled(self._build_widgets_page(), "widgets", "Widgets & Studio FX")
        self.stack.add_titled(self._build_downloader_page(), "downloader", "Wallpaper Downloader")
        self.stack.add_titled(self._build_hotkeys_page(), "hotkeys", "Input & Hotkeys")

        self._load_all_into_ui()
        self._refresh_ws_visibility()
        self._restore_gnome_bg_if_needed()

        GLib.timeout_add(1000, self._poll_process_status)
        self.connect("destroy", self.on_destroy)

    def _schedule_live_sync(self) -> None:
        if self._loading or not self.live_sync_cb.get_active():
            return
        if self._running_daemon_pid() is None:
            return
        if self.config_path.resolve() == DEFAULT_CONFIG_PATH.resolve():
            return
        if self._live_sync_source is not None:
            GLib.source_remove(self._live_sync_source)
        self._live_sync_source = GLib.timeout_add(120, self._flush_live_sync)

    def _flush_live_sync(self) -> bool:
        self._live_sync_source = None
        self._write_config()
        return False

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
            "scale_mode": "fill",
            "terminal_alpha": 95,
            "global_input": True,
            "global_input_start_active": False,
            "workspaces": {},
            "widgets": {},
        }

    # ---------------- Page 1: Wallpapers & Scaling ----------------
    def _build_wallpapers_page(self) -> Gtk.Widget:
        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        grid = Gtk.Grid(column_spacing=12, row_spacing=10)
        grid.set_border_width(12)
        scroll.add(grid)

        row = 0
        self.dark_mode_switch = self._add_switch_row(grid, row, "Dark Mode UI:")
        self.dark_mode_switch.connect("state-set", self._on_dark_mode_toggled)
        row += 1

        grid.attach(Gtk.Label(label="Default Media Folders:", xalign=0, yalign=0), 0, row, 1, 1)
        f_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6)
        self.gen_folders_list = Gtk.ListBox()
        sc = Gtk.ScrolledWindow()
        sc.set_size_request(-1, 85)
        sc.add(self.gen_folders_list)
        fr = Gtk.Frame()
        fr.add(sc)
        f_box.pack_start(fr, True, True, 0)
        fb = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        b1 = Gtk.Button(label="Add Folder...")
        b1.connect("clicked", lambda _: self._add_folder_to_listbox(self.gen_folders_list))
        b2 = Gtk.Button(label="Remove Selected")
        b2.connect("clicked", lambda _: self._remove_selected_from_listbox(self.gen_folders_list))
        fb.pack_start(b1, False, False, 0)
        fb.pack_start(b2, False, False, 0)
        f_box.pack_start(fb, False, False, 0)
        grid.attach(f_box, 1, row, 2, 1)
        row += 1

        self.shuffle_switch = self._add_switch_row(grid, row, "Shuffle Media Playlist:")
        row += 1

        grid.attach(Gtk.Label(label="Change Wallpaper Every (sec):", xalign=0), 0, row, 1, 1)
        self.interval_spin = Gtk.SpinButton.new_with_range(5, 86400, 10)
        self.interval_spin.connect("value-changed", lambda _: self._schedule_live_sync())
        grid.attach(self.interval_spin, 1, row, 1, 1)
        row += 1

        self.recursive_switch = self._add_switch_row(grid, row, "Scan Subfolders Recursively:")
        row += 1
        self.pause_covered_switch = self._add_switch_row(grid, row, "Pause When Covered by Fullscreen:")
        row += 1
        self.mute_switch = self._add_switch_row(grid, row, "Mute Videos:")
        row += 1
        self.keep_alive_switch = self._add_switch_row(grid, row, "Keep Wallpaper Running When Settings Closed:")
        row += 1
        self.autostart_switch = self._add_switch_row(grid, row, "Start Wallpaper Automatically on Login:")
        row += 1
        self.disable_gnome_bg_switch = self._add_switch_row(grid, row, "Disable GNOME Background While Active:")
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
        self.scale_mode_combo.connect("changed", lambda _: self._schedule_live_sync())
        grid.attach(self.scale_mode_combo, 1, row, 2, 1)
        row += 1

        # Parallax Frame
        p_frame = Gtk.Frame(label="Mouse Parallax Parameters")
        p_grid = Gtk.Grid(column_spacing=10, row_spacing=6)
        p_grid.set_border_width(8)
        p_frame.add(p_grid)

        self.p_small_spin = Gtk.SpinButton.new_with_range(0.01, 0.30, 0.01); self.p_small_spin.set_digits(2)
        self.p_eq_zoom_spin = Gtk.SpinButton.new_with_range(0.0, 0.50, 0.02); self.p_eq_zoom_spin.set_digits(2)
        self.p_eq_str_spin = Gtk.SpinButton.new_with_range(0.01, 0.35, 0.01); self.p_eq_str_spin.set_digits(2)
        self.p_big_spin = Gtk.SpinButton.new_with_range(0.05, 0.80, 0.02); self.p_big_spin.set_digits(2)
        self.p_smooth_spin = Gtk.SpinButton.new_with_range(0.01, 1.0, 0.01); self.p_smooth_spin.set_digits(2)
        self.p_easing_combo = Gtk.ComboBoxText()
        for eid, ename in [("ease_out", "Ease Out"), ("ease_in", "Ease In"), ("linear", "Linear")]:
            self.p_easing_combo.append(eid, ename)

        p_grid.attach(Gtk.Label(label="Small Strength:", xalign=0), 0, 0, 1, 1); p_grid.attach(self.p_small_spin, 1, 0, 1, 1)
        p_grid.attach(Gtk.Label(label="Equal Zoom:", xalign=0), 2, 0, 1, 1); p_grid.attach(self.p_eq_zoom_spin, 3, 0, 1, 1)
        p_grid.attach(Gtk.Label(label="Equal Strength:", xalign=0), 0, 1, 1, 1); p_grid.attach(self.p_eq_str_spin, 1, 1, 1, 1)
        p_grid.attach(Gtk.Label(label="Big Strength:", xalign=0), 2, 1, 1, 1); p_grid.attach(self.p_big_spin, 3, 1, 1, 1)
        p_grid.attach(Gtk.Label(label="Smoothness:", xalign=0), 0, 2, 1, 1); p_grid.attach(self.p_smooth_spin, 1, 2, 1, 1)
        p_grid.attach(Gtk.Label(label="Curve:", xalign=0), 2, 2, 1, 1); p_grid.attach(self.p_easing_combo, 3, 2, 1, 1)

        blank_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self.p_allow_blank_cb = Gtk.CheckButton(label="Allow blank edges up to:")
        self.p_blank_val_spin = Gtk.SpinButton.new_with_range(0.0, 500.0, 1.0); self.p_blank_val_spin.set_digits(1)
        self.p_blank_unit_combo = Gtk.ComboBoxText()
        self.p_blank_unit_combo.append("percent", "%"); self.p_blank_unit_combo.append("pixels", "px")
        blank_box.pack_start(self.p_allow_blank_cb, False, False, 0)
        blank_box.pack_start(self.p_blank_val_spin, False, False, 0)
        blank_box.pack_start(self.p_blank_unit_combo, False, False, 0)
        p_grid.attach(blank_box, 0, 3, 4, 1)
        grid.attach(p_frame, 0, row, 3, 1)
        row += 1

        # Edge Fill Frame
        e_frame = Gtk.Frame(label="Blank Edge Fill Effects (starts where picture ends)")
        e_grid = Gtk.Grid(column_spacing=10, row_spacing=6)
        e_grid.set_border_width(8)
        e_frame.add(e_grid)
        self.e_fade_cb = Gtk.CheckButton(label="Edge Color Fade to Black")
        self.e_fade_px_spin = Gtk.SpinButton.new_with_range(10, 800, 10)
        self.e_mirror_cb = Gtk.CheckButton(label="Mirror Edges + Round Fade")
        self.e_mirror_px_spin = Gtk.SpinButton.new_with_range(10, 800, 10)
        self.e_mirror_opacity_spin = Gtk.SpinButton.new_with_range(0.0, 1.0, 0.05); self.e_mirror_opacity_spin.set_digits(2)
        self.trans_cb = Gtk.CheckButton(label="Switch Transition (Fade to Black → Next)")
        self.trans_ms_spin = Gtk.SpinButton.new_with_range(100, 3000, 50)
        e_grid.attach(self.e_fade_cb, 0, 0, 1, 1); e_grid.attach(Gtk.Label(label="Size (px):"), 1, 0, 1, 1); e_grid.attach(self.e_fade_px_spin, 2, 0, 1, 1)
        e_grid.attach(self.e_mirror_cb, 0, 1, 1, 1); e_grid.attach(Gtk.Label(label="Fade (px):"), 1, 1, 1, 1); e_grid.attach(self.e_mirror_px_spin, 2, 1, 1, 1)
        e_grid.attach(Gtk.Label(label="Opacity:"), 3, 1, 1, 1); e_grid.attach(self.e_mirror_opacity_spin, 4, 1, 1, 1)
        e_grid.attach(self.trans_cb, 0, 2, 2, 1); e_grid.attach(Gtk.Label(label="Duration (ms):"), 2, 2, 1, 1); e_grid.attach(self.trans_ms_spin, 3, 2, 1, 1)
        self.trans_cb.connect("toggled", lambda _: self._schedule_live_sync())
        self.trans_ms_spin.connect("value-changed", lambda _: self._schedule_live_sync())
        grid.attach(e_frame, 0, row, 3, 1)
        row += 1

        reset_gen_btn = Gtk.Button(label="Reset Wallpapers & General")
        reset_gen_btn.connect("clicked", self.on_reset_general_clicked)
        grid.attach(reset_gen_btn, 0, row, 1, 1)
        return scroll

    # ---------------- Page 2: Workspaces (0-9) ----------------
    def _build_workspaces_page(self) -> Gtk.Widget:
        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        outer = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        outer.set_border_width(12)
        scroll.add(outer)

        mode_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        mode_row.pack_start(Gtk.Label(label="Global Workspace Mode:"), False, False, 0)
        self.ws_mode_combo = Gtk.ComboBoxText()
        for mid, mlbl in [
            ("per_workspace", "Per Workspace (0–9 rules)"),
            ("shuffle_on_switch", "Shuffle on Workspace Switch"),
            ("same", "Same Wallpaper Everywhere"),
        ]:
            self.ws_mode_combo.append(mid, mlbl)
        self.ws_mode_combo.connect("changed", lambda _: self._schedule_live_sync())
        mode_row.pack_start(self.ws_mode_combo, False, False, 0)
        outer.pack_start(mode_row, False, False, 0)

        top = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        top.pack_start(Gtk.Label(label="Edit Workspace:"), False, False, 0)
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

        grid = Gtk.Grid(column_spacing=10, row_spacing=8)
        outer.pack_start(grid, True, True, 0)

        self.ws_adopt_switch = self._add_switch_row(grid, 0, "Adopt Global Workspace Mode:")
        grid.attach(Gtk.Label(label="Scene Type:", xalign=0), 0, 1, 1, 1)
        self.ws_type_combo = Gtk.ComboBoxText()
        for tid, tname in [
            ("media", "Media (Image / Video)"),
            ("terminal", "Interactive Terminal (over Media)"),
            ("terminal_only", "Just Terminal (No Media)"),
            ("color", "Solid Color or Gradient"),
        ]:
            self.ws_type_combo.append(tid, tname)
        self.ws_type_combo.connect("changed", lambda _: (self._refresh_ws_visibility(), self._schedule_live_sync()))
        grid.attach(self.ws_type_combo, 1, 1, 2, 1)

        # Media frame
        self.ws_media_frame = Gtk.Frame(label="Media Settings")
        mg = Gtk.Grid(column_spacing=8, row_spacing=6)
        mg.set_border_width(8)
        self.ws_media_frame.add(mg)

        src_checks = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12)
        self.ws_use_general_cb = Gtk.CheckButton(label="Use General Media Folders")
        self.ws_use_ws_cb = Gtk.CheckButton(label="Use This Workspace's Own Media")
        src_checks.pack_start(self.ws_use_general_cb, False, False, 0)
        src_checks.pack_start(self.ws_use_ws_cb, False, False, 0)
        mg.attach(src_checks, 0, 0, 3, 1)

        mg.attach(Gtk.Label(label="Selection:", xalign=0), 0, 1, 1, 1)
        self.ws_media_mode_combo = Gtk.ComboBoxText()
        for mmid, mmname in [
            ("folder", "From Folder(s)"),
            ("single", "Single Specific Picture / Video"),
            ("multi", "Multiple Specific Files"),
        ]:
            self.ws_media_mode_combo.append(mmid, mmname)
        self.ws_media_mode_combo.connect("changed", lambda _: self._refresh_ws_visibility())
        mg.attach(self.ws_media_mode_combo, 1, 1, 2, 1)

        self.ws_folders_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4)
        self.ws_folders_list = Gtk.ListBox()
        sc_f = Gtk.ScrolledWindow(); sc_f.set_size_request(-1, 70); sc_f.add(self.ws_folders_list)
        fr_f = Gtk.Frame(); fr_f.add(sc_f)
        self.ws_folders_box.pack_start(fr_f, True, True, 0)
        fb = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        b_af = Gtk.Button(label="Add Folder..."); b_af.connect("clicked", lambda _: self._add_folder_to_listbox(self.ws_folders_list))
        b_rf = Gtk.Button(label="Remove"); b_rf.connect("clicked", lambda _: self._remove_selected_from_listbox(self.ws_folders_list))
        fb.pack_start(b_af, False, False, 0); fb.pack_start(b_rf, False, False, 0)
        self.ws_folders_box.pack_start(fb, False, False, 0)
        mg.attach(self.ws_folders_box, 0, 2, 3, 1)

        self.ws_single_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        self.ws_single_entry = Gtk.Entry()
        b_s = Gtk.Button(label="Choose File..."); b_s.connect("clicked", lambda _: self._choose_single_file(self.ws_single_entry))
        self.ws_single_box.pack_start(self.ws_single_entry, True, True, 0); self.ws_single_box.pack_start(b_s, False, False, 0)
        mg.attach(self.ws_single_box, 0, 3, 3, 1)

        self.ws_multi_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4)
        self.ws_files_list = Gtk.ListBox()
        sc_m = Gtk.ScrolledWindow(); sc_m.set_size_request(-1, 75); sc_m.add(self.ws_files_list)
        fr_m = Gtk.Frame(); fr_m.add(sc_m)
        self.ws_multi_box.pack_start(fr_m, True, True, 0)
        mb = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        for lbl, fn in [
            ("Add Files...", lambda _: self._add_files_to_listbox(self.ws_files_list)),
            ("Remove", lambda _: self._remove_selected_from_listbox(self.ws_files_list)),
            ("Up", lambda _: self._move_listbox_row(self.ws_files_list, -1)),
            ("Down", lambda _: self._move_listbox_row(self.ws_files_list, 1)),
        ]:
            bt = Gtk.Button(label=lbl); bt.connect("clicked", fn); mb.pack_start(bt, False, False, 0)
        self.ws_multi_box.pack_start(mb, False, False, 0)
        mg.attach(self.ws_multi_box, 0, 4, 3, 1)

        self.ws_shuffle_switch = self._add_switch_row(mg, 5, "Shuffle (Off = Specific Order):")
        mg.attach(Gtk.Label(label="Change Every (sec):", xalign=0), 0, 6, 1, 1)
        self.ws_interval_spin = Gtk.SpinButton.new_with_range(5, 86400, 10)
        mg.attach(self.ws_interval_spin, 1, 6, 1, 1)
        mg.attach(Gtk.Label(label="Scaling / Fit:", xalign=0), 0, 7, 1, 1)
        self.ws_scale_combo = Gtk.ComboBoxText()
        for sid, sname in [
            ("fill", "Fill / Zoom"), ("fit", "Fit"), ("stretch", "Stretch"), ("center", "Center"),
            ("smart_center", "Smart Center"), ("parallax", "Mouse Parallax"), ("collage", "Collage Fill"),
        ]:
            self.ws_scale_combo.append(sid, sname)
        mg.attach(self.ws_scale_combo, 1, 7, 2, 1)
        grid.attach(self.ws_media_frame, 0, 2, 3, 1)

        # Color frame
        self.ws_color_frame = Gtk.Frame(label="Color / Gradient Settings")
        cg = Gtk.Grid(column_spacing=10, row_spacing=6); cg.set_border_width(8)
        self.ws_color_frame.add(cg)
        self.ws_gradient_switch = self._add_switch_row(cg, 0, "Use Gradient:")
        cg.attach(Gtk.Label(label="Color 1:", xalign=0), 0, 1, 1, 1); self.ws_color1_btn = Gtk.ColorButton(); cg.attach(self.ws_color1_btn, 1, 1, 1, 1)
        cg.attach(Gtk.Label(label="Color 2:", xalign=0), 0, 2, 1, 1); self.ws_color2_btn = Gtk.ColorButton(); cg.attach(self.ws_color2_btn, 1, 2, 1, 1)
        grid.attach(self.ws_color_frame, 0, 3, 3, 1)

        # Terminal frame
        self.ws_term_frame = Gtk.Frame(label="Terminal Settings")
        tg = Gtk.Grid(column_spacing=10, row_spacing=6); tg.set_border_width(8)
        self.ws_term_frame.add(tg)
        tg.attach(Gtk.Label(label="Command:", xalign=0), 0, 0, 1, 1)
        self.ws_cmd_entry = Gtk.Entry()
        self.ws_cmd_entry.connect("changed", lambda _: self._refresh_ws_visibility())
        tg.attach(self.ws_cmd_entry, 1, 0, 2, 1)
        presets = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=6)
        for lbl, cmd in [("btop", "btop"), ("2048.py", f"python3 {DEFAULT_2048_PATH}"), ("cmatrix", "cmatrix")]:
            bt = Gtk.Button(label=lbl); bt.connect("clicked", lambda _, c=cmd: self._apply_preset(c)); presets.pack_start(bt, False, False, 0)
        tg.attach(presets, 1, 1, 2, 1)
        self.ws_alpha_label = Gtk.Label(label="Opacity (0–255):", xalign=0)
        self.ws_alpha_scale = Gtk.Scale.new_with_range(Gtk.Orientation.HORIZONTAL, 0, 255, 5); self.ws_alpha_scale.set_hexpand(True)
        tg.attach(self.ws_alpha_label, 0, 2, 1, 1); tg.attach(self.ws_alpha_scale, 1, 2, 2, 1)
        self.ws_mouse_label = Gtk.Label(label="Mouse → Arrows (2048):", xalign=0)
        self.ws_mouse_arrows_switch = Gtk.Switch(); self.ws_mouse_arrows_switch.set_halign(Gtk.Align.START)
        tg.attach(self.ws_mouse_label, 0, 3, 1, 1); tg.attach(self.ws_mouse_arrows_switch, 1, 3, 1, 1)
        grid.attach(self.ws_term_frame, 0, 4, 3, 1)

        return scroll

    # ---------------- Page 3: Widgets & Studio FX ----------------
    def _default_widget_style(self, key: str) -> dict[str, Any]:
        defaults: dict[str, dict[str, Any]] = {
            "time": {"enabled": False, "x": 3.0, "y": 4.0, "pos_unit": "percent", "width": 240, "height": 84, "font_family": "Sans", "font_size": 30, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
            "date": {"enabled": False, "x": 3.0, "y": 14.0, "pos_unit": "percent", "width": 240, "height": 56, "font_family": "Sans", "font_size": 14, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
            "weekday": {"enabled": False, "x": 50.0, "y": 50.0, "pos_unit": "percent", "width": 560, "height": 120, "font_family": "Sans", "font_size": 54, "text_color": "#f2f6fc", "bg_color": "#0e121a", "bg_alpha": 0, "border_color": "#ffffff", "border_alpha": 0, "border_thickness": 0, "corner_radius": 14},
            "stats": {"enabled": False, "x": 80.0, "y": 4.0, "pos_unit": "percent", "width": 270, "height": 115, "font_family": "Monospace", "font_size": 12, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14, "display_style": "bar"},
            "cpu": {"enabled": False, "x": 74.0, "y": 4.0, "pos_unit": "percent", "width": 300, "height": 200, "font_family": "Monospace", "font_size": 11, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14, "display_style": "bar"},
            "ram": {"enabled": False, "x": 74.0, "y": 26.0, "pos_unit": "percent", "width": 300, "height": 140, "font_family": "Monospace", "font_size": 11, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14, "display_style": "bar"},
            "gpu": {"enabled": False, "x": 74.0, "y": 42.0, "pos_unit": "percent", "width": 300, "height": 170, "font_family": "Monospace", "font_size": 11, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14, "display_style": "bar"},
            "net_guard": {"enabled": False, "x": 80.0, "y": 20.0, "pos_unit": "percent", "width": 280, "height": 88, "font_family": "Monospace", "font_size": 11, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
            "net_speed": {"enabled": False, "x": 80.0, "y": 34.0, "pos_unit": "percent", "width": 260, "height": 80, "font_family": "Monospace", "font_size": 11, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
            "quote": {"enabled": False, "x": 50.0, "y": 85.0, "pos_unit": "percent", "width": 580, "height": 100, "font_family": "Sans", "font_size": 14, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
            "tasks_widget": {"enabled": False, "x": 3.0, "y": 24.0, "pos_unit": "percent", "width": 290, "height": 180, "font_family": "Sans", "font_size": 11, "text_color": "#ebf0f8", "bg_color": "#0e121a", "bg_alpha": 165, "border_color": "#ffffff", "border_alpha": 45, "border_thickness": 1, "corner_radius": 14},
            "hotkey_sheet_popup": {"enabled": True, "x": 50.0, "y": 50.0, "pos_unit": "percent", "width": 480, "height": 270, "font_family": "Monospace", "font_size": 11, "sub_font_size": 13, "text_color": "#ebf2fa", "bg_color": "#0c1018", "bg_alpha": 235, "border_color": "#38bdf8", "border_alpha": 200, "border_thickness": 2, "corner_radius": 14},
            "net_peek_popup": {"enabled": True, "x": 98.0, "y": 4.0, "pos_unit": "percent", "width": 420, "height": 200, "font_family": "Monospace", "font_size": 11, "sub_font_size": 12, "text_color": "#e6ecf4", "bg_color": "#0c1018", "bg_alpha": 235, "border_color": "#38bdf8", "border_alpha": 200, "border_thickness": 2, "corner_radius": 14},
        }
        return dict(defaults.get(key, defaults["time"]))

    def _build_widgets_page(self) -> Gtk.Widget:
        outer = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        outer.set_border_width(10)

        top = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        top.pack_start(Gtk.Label(label="Widget:"), False, False, 0)
        self.w_selector = Gtk.ComboBoxText()
        for wid, wname in [
            ("time", "Time"), ("date", "Date"), ("weekday", "Weekday (Conky-Style)"),
            ("cpu", "CPU Monitor (Detailed)"), ("ram", "RAM & Swap Monitor"), ("gpu", "GPU Monitor (Detailed)"),
            ("stats", "Legacy Combined Stats"), ("net_guard", "Net-Guard (Internet & VPN)"),
            ("net_speed", "Network Speed (DL / UL)"), ("quote", "Quotes"),
            ("tasks_widget", "Task Checklist"),
            ("hotkey_sheet_popup", "Popup: Hotkey Cheat Sheet (Hold)"),
            ("net_peek_popup", "Popup: Net-Guard & Speed Peek"),
        ]:
            self.w_selector.append(wid, wname)
        self.w_selector.set_active_id("time")
        self.w_selector.connect("changed", self._on_widget_selected)
        top.pack_start(self.w_selector, False, False, 0)

        sync_hw_btn = Gtk.Button(label="Apply Style to All HW (CPU/RAM/GPU)")
        sync_hw_btn.set_tooltip_text("Copy font, colors, box/text/bar FX & display style from the current widget to CPU, RAM, and GPU")
        sync_hw_btn.connect("clicked", self._on_sync_hw_styles_clicked)
        top.pack_start(sync_hw_btn, False, False, 0)

        self.w_enabled_switch = Gtk.Switch()
        self.w_enabled_switch.connect("state-set", lambda *_: self._schedule_live_sync())
        top.pack_end(self.w_enabled_switch, False, False, 0)
        top.pack_end(Gtk.Label(label="Enabled:"), False, False, 0)
        outer.pack_start(top, False, False, 0)

        nb = Gtk.Notebook()
        outer.pack_start(nb, True, True, 0)

        # Sub-tab 1: Position, Size & Base Style
        g = Gtk.Grid(column_spacing=10, row_spacing=8); g.set_border_width(12)
        self.w_x_spin = Gtk.SpinButton.new_with_range(0, 4000, 1); self.w_x_spin.set_digits(1)
        self.w_y_spin = Gtk.SpinButton.new_with_range(0, 4000, 1); self.w_y_spin.set_digits(1)
        self.w_unit_combo = Gtk.ComboBoxText(); self.w_unit_combo.append("percent", "%"); self.w_unit_combo.append("pixels", "px")
        self.w_width_spin = Gtk.SpinButton.new_with_range(60, 3840, 10)
        self.w_height_spin = Gtk.SpinButton.new_with_range(36, 2160, 10)
        self.w_radius_spin = Gtk.SpinButton.new_with_range(0, 48, 2)
        self.w_bg_col_btn = Gtk.ColorButton()
        self.w_bg_alpha_spin = Gtk.SpinButton.new_with_range(0, 255, 5)
        self.w_border_col_btn = Gtk.ColorButton()
        self.w_border_alpha_spin = Gtk.SpinButton.new_with_range(0, 255, 5)
        self.w_border_thick_spin = Gtk.SpinButton.new_with_range(0, 12, 1)

        g.attach(Gtk.Label(label="X:", xalign=0), 0, 0, 1, 1); g.attach(self.w_x_spin, 1, 0, 1, 1)
        g.attach(Gtk.Label(label="Y:", xalign=0), 2, 0, 1, 1); g.attach(self.w_y_spin, 3, 0, 1, 1)
        g.attach(Gtk.Label(label="Unit:", xalign=0), 4, 0, 1, 1); g.attach(self.w_unit_combo, 5, 0, 1, 1)
        g.attach(Gtk.Label(label="Width:", xalign=0), 0, 1, 1, 1); g.attach(self.w_width_spin, 1, 1, 1, 1)
        g.attach(Gtk.Label(label="Height:", xalign=0), 2, 1, 1, 1); g.attach(self.w_height_spin, 3, 1, 1, 1)
        g.attach(Gtk.Label(label="Radius:", xalign=0), 4, 1, 1, 1); g.attach(self.w_radius_spin, 5, 1, 1, 1)
        g.attach(Gtk.Label(label="Box Color:", xalign=0), 0, 2, 1, 1); g.attach(self.w_bg_col_btn, 1, 2, 1, 1)
        g.attach(Gtk.Label(label="Box Opacity:", xalign=0), 2, 2, 1, 1); g.attach(self.w_bg_alpha_spin, 3, 2, 1, 1)
        g.attach(Gtk.Label(label="Border Color:", xalign=0), 0, 3, 1, 1); g.attach(self.w_border_col_btn, 1, 3, 1, 1)
        g.attach(Gtk.Label(label="Border Alpha:", xalign=0), 2, 3, 1, 1); g.attach(self.w_border_alpha_spin, 3, 3, 1, 1)
        g.attach(Gtk.Label(label="Border Thick:", xalign=0), 4, 3, 1, 1); g.attach(self.w_border_thick_spin, 5, 3, 1, 1)
        for w in (self.w_x_spin, self.w_y_spin, self.w_width_spin, self.w_height_spin, self.w_radius_spin,
                  self.w_bg_alpha_spin, self.w_border_alpha_spin, self.w_border_thick_spin):
            w.connect("value-changed", lambda _: self._schedule_live_sync())
        nb.append_page(g, Gtk.Label(label="Position & Box"))

        # Sub-tab 2: Box FX
        self.box_fx_panel = FxPanel("box", self._schedule_live_sync)
        nb.append_page(self.box_fx_panel.root, Gtk.Label(label="Box FX"))

        # Sub-tab 3: Typography & Text FX
        t_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        tg = Gtk.Grid(column_spacing=10, row_spacing=8); tg.set_border_width(10)
        self.w_font_btn = Gtk.FontButton(); self.w_font_btn.set_use_font(True); self.w_font_btn.set_show_size(False)
        self.w_font_size_spin = Gtk.SpinButton.new_with_range(6, 160, 1)
        self.w_sub_font_btn = Gtk.FontButton(); self.w_sub_font_btn.set_use_font(True); self.w_sub_font_btn.set_show_size(False)
        self.w_sub_font_size_spin = Gtk.SpinButton.new_with_range(0, 160, 1)
        self.w_sub_font_size_spin.set_tooltip_text("0 = same size as primary font (applies to Quote Author / Tasks Title)")
        self.w_letter_spacing_spin = Gtk.SpinButton.new_with_range(-10, 80, 1); self.w_letter_spacing_spin.set_digits(1)
        self.w_word_spacing_spin = Gtk.SpinButton.new_with_range(-20, 100, 1); self.w_word_spacing_spin.set_digits(1)
        self.w_text_col_btn = Gtk.ColorButton()
        self.w_adaptive_col_cb = Gtk.CheckButton(label="Adapt Color to Background")
        self.w_adaptive_mode_combo = Gtk.ComboBoxText()
        for mid, mname in [
            ("difference", "Difference (Photoshop Invert)"), ("exclusion", "Exclusion"),
            ("overlay", "Overlay"), ("soft_light", "Soft Light"), ("hard_light", "Hard Light"),
            ("screen", "Screen"), ("multiply", "Multiply"), ("color_dodge", "Color Dodge"),
            ("color_burn", "Color Burn"), ("per_pixel", "Split Black/White"), ("per_widget", "Whole Box"),
        ]:
            self.w_adaptive_mode_combo.append(mid, mname)
        tg.attach(Gtk.Label(label="Font:", xalign=0), 0, 0, 1, 1); tg.attach(self.w_font_btn, 1, 0, 1, 1)
        tg.attach(Gtk.Label(label="Size:", xalign=0), 2, 0, 1, 1); tg.attach(self.w_font_size_spin, 3, 0, 1, 1)
        tg.attach(Gtk.Label(label="Text Color:", xalign=0), 4, 0, 1, 1); tg.attach(self.w_text_col_btn, 5, 0, 1, 1)
        tg.attach(Gtk.Label(label="Title/Author Font:", xalign=0), 0, 1, 1, 1); tg.attach(self.w_sub_font_btn, 1, 1, 1, 1)
        tg.attach(Gtk.Label(label="Title/Author Size:", xalign=0), 2, 1, 1, 1); tg.attach(self.w_sub_font_size_spin, 3, 1, 1, 1)
        tg.attach(Gtk.Label(label="Letter Space:", xalign=0), 0, 2, 1, 1); tg.attach(self.w_letter_spacing_spin, 1, 2, 1, 1)
        tg.attach(Gtk.Label(label="Word Space:", xalign=0), 2, 2, 1, 1); tg.attach(self.w_word_spacing_spin, 3, 2, 1, 1)
        tg.attach(self.w_adaptive_col_cb, 0, 3, 2, 1)
        tg.attach(Gtk.Label(label="Blend Mode:", xalign=0), 2, 3, 1, 1); tg.attach(self.w_adaptive_mode_combo, 3, 3, 3, 1)
        for w in (self.w_font_size_spin, self.w_sub_font_size_spin, self.w_letter_spacing_spin, self.w_word_spacing_spin):
            w.connect("value-changed", lambda _: self._schedule_live_sync())
        self.w_font_btn.connect("font-set", self._on_font_btn_set)
        self.w_sub_font_btn.connect("font-set", lambda _: self._schedule_live_sync())
        self.w_adaptive_col_cb.connect("toggled", lambda _: self._schedule_live_sync())
        self.w_adaptive_mode_combo.connect("changed", lambda _: self._schedule_live_sync())
        t_box.pack_start(tg, False, False, 0)
        self.text_fx_panel = FxPanel("text", self._schedule_live_sync)
        t_box.pack_start(self.text_fx_panel.root, True, True, 0)
        nb.append_page(t_box, Gtk.Label(label="Text & Text FX"))

        # Sub-tab 4: Bars & Rings FX
        b_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=8)
        bg = Gtk.Grid(column_spacing=10, row_spacing=8); bg.set_border_width(10)
        self.w_display_combo = Gtk.ComboBoxText()
        for did, dname in [
            ("box", "Text Only"), ("bar", "Smooth Bars"),
            ("led_bar", "LED Segments (Green→Yellow→Red)"), ("ring", "Circular Rings"),
        ]:
            self.w_display_combo.append(did, dname)
        self.w_accent_col_btn = Gtk.ColorButton()
        self.w_bar_segs_spin = Gtk.SpinButton.new_with_range(3, 30, 1)
        self.w_bar_thick_spin = Gtk.SpinButton.new_with_range(3, 24, 1)
        self.w_ring_thick_spin = Gtk.SpinButton.new_with_range(2, 20, 1)
        bg.attach(Gtk.Label(label="Display Style:", xalign=0), 0, 0, 1, 1); bg.attach(self.w_display_combo, 1, 0, 2, 1)
        bg.attach(Gtk.Label(label="Accent Color:", xalign=0), 3, 0, 1, 1); bg.attach(self.w_accent_col_btn, 4, 0, 1, 1)
        bg.attach(Gtk.Label(label="LED Segs:", xalign=0), 0, 1, 1, 1); bg.attach(self.w_bar_segs_spin, 1, 1, 1, 1)
        bg.attach(Gtk.Label(label="Bar Height:", xalign=0), 2, 1, 1, 1); bg.attach(self.w_bar_thick_spin, 3, 1, 1, 1)
        bg.attach(Gtk.Label(label="Ring Thick:", xalign=0), 4, 1, 1, 1); bg.attach(self.w_ring_thick_spin, 5, 1, 1, 1)
        self.w_display_combo.connect("changed", lambda _: self._schedule_live_sync())
        for w in (self.w_bar_segs_spin, self.w_bar_thick_spin, self.w_ring_thick_spin):
            w.connect("value-changed", lambda _: self._schedule_live_sync())
        b_box.pack_start(bg, False, False, 0)
        self.bar_fx_panel = FxPanel("bar", self._schedule_live_sync)
        b_box.pack_start(self.bar_fx_panel.root, True, True, 0)
        nb.append_page(b_box, Gtk.Label(label="Bars & Rings FX"))

        # Sub-tab 5: Widget Options
        sp = Gtk.Grid(column_spacing=10, row_spacing=8); sp.set_border_width(12)
        self.w_clock_24h_cb = Gtk.CheckButton(label="Time: 24-Hour Format")
        self.w_date_fmt_entry = Gtk.Entry()
        self.w_weekday_adapt_cb = Gtk.CheckButton(label="Weekday: Adaptive Contrast Color")
        self.w_quote_click_cb = Gtk.CheckButton(label="Quotes: Allow Click to Skip")
        self.w_quote_interval = Gtk.SpinButton.new_with_range(5, 86400, 10)
        self.w_quote_cat = Gtk.ComboBoxText()
        for cid, cname in [
            ("all", "All"), ("productivity", "Productivity"), ("coding", "Coding"),
            ("stoicism", "Stoicism"), ("design", "Design"), ("online", "Online Fetched"),
        ]:
            self.w_quote_cat.append(cid, cname)
        fetch_q_btn = Gtk.Button(label="Fetch Online Quotes")
        fetch_q_btn.connect("clicked", self._on_fetch_quotes_clicked)
        self.w_custom_quotes = Gtk.TextView()
        sc_q = Gtk.ScrolledWindow(); sc_q.set_size_request(-1, 65); sc_q.add(self.w_custom_quotes)
        self.w_tasks_view = Gtk.TextView()
        sc_t = Gtk.ScrolledWindow(); sc_t.set_size_request(-1, 75); sc_t.add(self.w_tasks_view)
        self.w_net_style_combo = Gtk.ComboBoxText()
        self.w_net_style_combo.append("layers", "Layers + Status Lights & Adapters")
        self.w_net_style_combo.append("ping_list", "Ping List (ms)")
        self.w_net_style_combo.append("compact", "Compact")
        self.w_net_style_combo.connect("changed", lambda _: self._schedule_live_sync())
        self.w_net_light_cb = Gtk.CheckButton(label="Show Status Light (Red/Yellow/Green)")
        self.w_net_ping_cb = Gtk.CheckButton(label="Show Ping (ms)")
        self.w_net_adapters_cb = Gtk.CheckButton(label="Show Adapter/VPN Columns")
        for cb in (self.w_net_light_cb, self.w_net_ping_cb, self.w_net_adapters_cb):
            cb.connect("toggled", lambda _: self._schedule_live_sync())
        self.w_iface_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        self.w_iface_cbs: dict[str, Gtk.CheckButton] = {}
        self._populate_iface_checkboxes([])

        sp.attach(self.w_clock_24h_cb, 0, 0, 1, 1)
        sp.attach(Gtk.Label(label="Date Format:", xalign=0), 1, 0, 1, 1); sp.attach(self.w_date_fmt_entry, 2, 0, 1, 1)
        sp.attach(self.w_weekday_adapt_cb, 0, 1, 3, 1)
        sp.attach(self.w_quote_click_cb, 0, 2, 1, 1); sp.attach(Gtk.Label(label="Rotate (s):"), 1, 2, 1, 1); sp.attach(self.w_quote_interval, 2, 2, 1, 1)
        sp.attach(Gtk.Label(label="Quote Category:", xalign=0), 0, 3, 1, 1); sp.attach(self.w_quote_cat, 1, 3, 1, 1); sp.attach(fetch_q_btn, 2, 3, 1, 1)
        sp.attach(Gtk.Label(label="Custom Quotes:", xalign=0, yalign=0), 0, 4, 1, 1); fr_q = Gtk.Frame(); fr_q.add(sc_q); sp.attach(fr_q, 1, 4, 2, 1)
        sp.attach(Gtk.Label(label="Tasks (1/line):", xalign=0, yalign=0), 0, 5, 1, 1); fr_t = Gtk.Frame(); fr_t.add(sc_t); sp.attach(fr_t, 1, 5, 2, 1)
        sp.attach(Gtk.Label(label="Net-Guard Style:", xalign=0), 0, 6, 1, 1); sp.attach(self.w_net_style_combo, 1, 6, 2, 1)
        net_opts_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        net_opts_row.pack_start(self.w_net_light_cb, False, False, 0)
        net_opts_row.pack_start(self.w_net_ping_cb, False, False, 0)
        net_opts_row.pack_start(self.w_net_adapters_cb, False, False, 0)
        sp.attach(net_opts_row, 0, 7, 3, 1)
        sp.attach(Gtk.Label(label="Adapters / VPNs (empty=all):", xalign=0), 0, 8, 1, 1)
        sp.attach(self.w_iface_box, 1, 8, 2, 1)
        nb.append_page(sp, Gtk.Label(label="Widget Options"))

        # Sub-tab 6: Hardware Metrics (CPU / RAM / GPU per-metric toggles)
        hw_scroll = Gtk.ScrolledWindow()
        hw_scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        hw_box = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12); hw_box.set_border_width(12)
        hw_scroll.add(hw_box)

        def make_metric_frame(title: str, items: list[tuple[str, str]]) -> tuple[Gtk.Frame, dict[str, Gtk.CheckButton]]:
            fr = Gtk.Frame(label=title)
            vb = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=4); vb.set_border_width(8)
            fr.add(vb)
            cbs: dict[str, Gtk.CheckButton] = {}
            for k, lbl in items:
                cb = Gtk.CheckButton(label=lbl)
                cb.connect("toggled", lambda _: self._schedule_live_sync())
                vb.pack_start(cb, False, False, 0)
                cbs[k] = cb
            return fr, cbs

        cpu_fr, self.cpu_opt_cbs = make_metric_frame("CPU Metrics", [
            ("show_model", "CPU Model Name"),
            ("show_total_usage", "Total Usage %"),
            ("show_core_count", "Thread / Core Count"),
            ("show_per_core", "Per-Core Usage Bars"),
            ("show_freq", "Frequency (GHz)"),
            ("show_temp", "Package Temp (°C)"),
            ("show_load_avg", "Load Average (1m/5m/15m)"),
        ])
        ram_fr, self.ram_opt_cbs = make_metric_frame("RAM Metrics", [
            ("show_usage_pct", "Usage %"),
            ("show_used_total", "Used / Total GB"),
            ("show_available", "Available GB"),
            ("show_cached_buffers", "Cached + Buffers GB"),
            ("show_swap", "Swap Usage & Bar"),
        ])
        gpu_fr, self.gpu_opt_cbs = make_metric_frame("GPU Metrics", [
            ("show_name", "GPU Model Name"),
            ("show_core_usage", "Core Usage %"),
            ("show_vram_pct", "VRAM Usage %"),
            ("show_vram_exact", "VRAM Used / Total (GB/MB)"),
            ("show_temp", "GPU Temp (°C)"),
            ("show_fan", "Fan Speed %"),
            ("show_power", "Power Draw (W)"),
            ("show_clocks", "Core / Mem Clocks (MHz)"),
        ])
        hw_box.pack_start(cpu_fr, True, True, 0)
        hw_box.pack_start(ram_fr, True, True, 0)
        hw_box.pack_start(gpu_fr, True, True, 0)
        nb.append_page(hw_scroll, Gtk.Label(label="Hardware Metrics"))

        # Sub-tab 7: Global Hotkeys
        hk_scroll = Gtk.ScrolledWindow()
        hk_scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        hk_grid = Gtk.Grid(column_spacing=10, row_spacing=8); hk_grid.set_border_width(12)
        hk_scroll.add(hk_grid)
        self.hk_entries: dict[str, Gtk.Entry] = {}
        self._default_hotkeys = {
            "toggle_game_input": "Ctrl+Alt+G",
            "next_wallpaper": "Ctrl+Alt+N",
            "toggle_pause": "Ctrl+Alt+P",
            "next_quote": "Ctrl+Alt+Q",
            "toggle_hotkey_sheet": "Ctrl+Alt+H",
            "toggle_net_peek": "Ctrl+Alt+S",
            "task_next": "Ctrl+Alt+J",
            "task_toggle": "Ctrl+Alt+K",
        }
        hk_labels = [
            ("toggle_game_input", "Toggle Game Input (2048):"),
            ("next_wallpaper", "Next Wallpaper:"),
            ("toggle_pause", "Pause / Resume Wallpaper:"),
            ("next_quote", "Next Quote:"),
            ("toggle_hotkey_sheet", "Hold for Hotkey Cheat Sheet:"),
            ("toggle_net_peek", "Peek Net-Guard & Speed:"),
            ("task_next", "Select Next Task:"),
            ("task_toggle", "Toggle Selected Task:"),
        ]
        for r_idx, (hk_key, hk_lbl) in enumerate(hk_labels):
            hk_grid.attach(Gtk.Label(label=hk_lbl, xalign=0), 0, r_idx, 1, 1)
            ent = Gtk.Entry(); ent.set_width_chars(18)
            ent.connect("changed", lambda _: self._schedule_live_sync())
            rec_btn = Gtk.Button(label="Record...")
            rec_btn.connect("clicked", lambda _b, k=hk_key, e=ent: self._record_hotkey(k, e))
            hk_grid.attach(ent, 1, r_idx, 1, 1)
            hk_grid.attach(rec_btn, 2, r_idx, 1, 1)
            self.hk_entries[hk_key] = ent
        reset_hk_btn = Gtk.Button(label="Reset Default Hotkeys")
        reset_hk_btn.connect("clicked", self._on_reset_hotkeys_clicked)
        hk_grid.attach(reset_hk_btn, 1, len(hk_labels), 2, 1)
        nb.append_page(hk_scroll, Gtk.Label(label="Hotkeys"))

        return outer

    # ---------------- Page 4: Wallpaper Downloader ----------------
    def _build_downloader_page(self) -> Gtk.Widget:
        box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=10)
        box.set_border_width(12)

        kw_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        kw_row.pack_start(Gtk.Label(label="Keywords (comma-separated):"), False, False, 0)
        self.dl_keywords_entry = Gtk.Entry()
        kw_row.pack_start(self.dl_keywords_entry, True, True, 0)
        guide_btn = Gtk.Button(label="? Guide & Examples")
        guide_btn.connect("clicked", self._show_downloader_guide)
        kw_row.pack_start(guide_btn, False, False, 0)
        box.pack_start(kw_row, False, False, 0)

        dest_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        dest_row.pack_start(Gtk.Label(label="Save to Folder:"), False, False, 0)
        self.dl_folder_entry = Gtk.Entry()
        dest_row.pack_start(self.dl_folder_entry, True, True, 0)
        b_dl = Gtk.Button(label="Browse..."); b_dl.connect("clicked", lambda _: self._choose_folder(self.dl_folder_entry))
        dest_row.pack_start(b_dl, False, False, 0)
        box.pack_start(dest_row, False, False, 0)

        ratio_frame = Gtk.Frame(label="Aspect Ratio & Orientation Filter")
        r_box = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=6); r_box.set_border_width(8)
        ratio_frame.add(r_box)
        checks_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=12)
        checks_row.pack_start(Gtk.Label(label="Allowed Scales (±12%):"), False, False, 0)
        self.dl_ratio_checks: dict[str, tuple[Gtk.CheckButton, float]] = {}
        for label, target in [("16:9", 16 / 9), ("16:10", 16 / 10), ("21:9", 21 / 9), ("4:3", 4 / 3), ("3:2", 3 / 2)]:
            cb = Gtk.CheckButton(label=label)
            checks_row.pack_start(cb, False, False, 0)
            self.dl_ratio_checks[label] = (cb, target)
        r_box.pack_start(checks_row, False, False, 0)
        orient_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        orient_row.pack_start(Gtk.Label(label="When all scales unchecked:"), False, False, 0)
        self.dl_orient_combo = Gtk.ComboBoxText()
        for oid, oname in [("horizontal", "Horizontal only"), ("vertical", "Vertical only"), ("any", "Any")]:
            self.dl_orient_combo.append(oid, oname)
        orient_row.pack_start(self.dl_orient_combo, False, False, 0)
        r_box.pack_start(orient_row, False, False, 0)
        box.pack_start(ratio_frame, False, False, 0)

        sched_row = Gtk.Box(orientation=Gtk.Orientation.HORIZONTAL, spacing=8)
        sched_row.pack_start(Gtk.Label(label="Per keyword:"), False, False, 0)
        self.dl_count_spin = Gtk.SpinButton.new_with_range(1, 15, 1)
        sched_row.pack_start(self.dl_count_spin, False, False, 0)
        self.dl_auto_switch = Gtk.Switch()
        self.dl_auto_switch.connect("state-set", self._on_auto_dl_toggled)
        self.dl_auto_spin = Gtk.SpinButton.new_with_range(1, 1000, 1)
        self.dl_auto_unit_combo = Gtk.ComboBoxText()
        for uid, uname in [("min", "Minutes"), ("hours", "Hours"), ("days", "Days"), ("weeks", "Weeks"), ("months", "Months")]:
            self.dl_auto_unit_combo.append(uid, uname)
        sched_row.pack_start(Gtk.Label(label="Auto every:"), False, False, 0)
        sched_row.pack_start(self.dl_auto_switch, False, False, 0)
        sched_row.pack_start(self.dl_auto_spin, False, False, 0)
        sched_row.pack_start(self.dl_auto_unit_combo, False, False, 0)

        reset_dl_btn = Gtk.Button(label="Reset Downloader")
        reset_dl_btn.connect("clicked", self.on_reset_downloader_clicked)
        sched_row.pack_end(reset_dl_btn, False, False, 0)
        self.dl_btn = Gtk.Button(label="Download Now")
        self.dl_btn.get_style_context().add_class("suggested-action")
        self.dl_btn.connect("clicked", self.on_download_clicked)
        sched_row.pack_end(self.dl_btn, False, False, 0)
        box.pack_start(sched_row, False, False, 0)

        self.dl_log = Gtk.TextView(); self.dl_log.set_editable(False)
        sc = Gtk.ScrolledWindow(); sc.add(self.dl_log)
        box.pack_start(sc, True, True, 0)
        self._auto_dl_source_id: int | None = None
        self._dl_running = False
        return box

    # ---------------- Page 5: Input & Hotkeys ----------------
    def _build_hotkeys_page(self) -> Gtk.Widget:
        grid = Gtk.Grid(column_spacing=12, row_spacing=10)
        grid.set_border_width(14)

        self.global_input_switch = self._add_switch_row(grid, 0, "Enable Global evdev Input:")
        self.global_start_switch = self._add_switch_row(grid, 1, "Start Global Input Active:")

        grid.attach(Gtk.Label(label="Live Contrast FPS (Desktop Focused):", xalign=0), 0, 2, 1, 1)
        self.w_fps_combo = Gtk.ComboBoxText()
        for fid, flbl in [
            ("0", "Off / Slow"), ("30", "30 FPS"), ("60", "60 FPS"),
            ("90", "90 FPS"), ("120", "120 FPS"), ("144", "144 FPS"),
        ]:
            self.w_fps_combo.append(fid, flbl)
        self.w_fps_combo.connect("changed", lambda _: self._schedule_live_sync())
        grid.attach(self.w_fps_combo, 1, 2, 1, 1)

        grid.attach(Gtk.Label(label="Net-Peek Corner (Ctrl+Alt+S):", xalign=0), 0, 3, 1, 1)
        self.w_net_peek_pos = Gtk.ComboBoxText()
        for pid, pname in [("top_right", "Top Right"), ("top_left", "Top Left"), ("bottom_right", "Bottom Right"), ("bottom_left", "Bottom Left")]:
            self.w_net_peek_pos.append(pid, pname)
        grid.attach(self.w_net_peek_pos, 1, 3, 1, 1)

        grid.attach(Gtk.Label(label="Net-Peek Duration (sec):", xalign=0), 0, 4, 1, 1)
        self.w_net_peek_sec = Gtk.SpinButton.new_with_range(1, 60, 1)
        grid.attach(self.w_net_peek_sec, 1, 4, 1, 1)

        info = Gtk.Label(
            label="Global Hotkeys (GNOME Xorg):\n"
                  "  • Ctrl+Alt+G  — Toggle Game Input (2048)\n"
                  "  • Ctrl+Alt+N  — Next Wallpaper\n"
                  "  • Ctrl+Alt+P  — Pause / Resume Wallpaper\n"
                  "  • Ctrl+Alt+Q  — Next Quote\n"
                  "  • Ctrl+Alt+S  — Peek Net-Guard & Speed (on top of all windows)\n"
                  "  • Ctrl+Alt+H  — Hold to show Hotkey Cheat Sheet (on top of all windows)\n"
                  "  • Ctrl+Alt+J / K — Select Next Task / Toggle Selected Task",
            xalign=0,
        )
        grid.attach(info, 0, 5, 2, 1)
        return grid

    # ---------------- Shared UI Helpers ----------------
    def _add_switch_row(self, grid: Gtk.Grid, row: int, label_text: str) -> Gtk.Switch:
        grid.attach(Gtk.Label(label=label_text, xalign=0), 0, row, 1, 1)
        sw = Gtk.Switch(); sw.set_halign(Gtk.Align.START)
        sw.connect("state-set", lambda *_: self._schedule_live_sync())
        grid.attach(sw, 1, row, 1, 1)
        return sw

    def _on_dark_mode_toggled(self, _sw: Gtk.Switch, state: bool) -> bool:
        settings = Gtk.Settings.get_default()
        if settings is not None:
            settings.set_property("gtk-application-prefer-dark-theme", state)
        return False

    def _set_listbox_items(self, lb: Gtk.ListBox, items: list[str]) -> None:
        for ch in lb.get_children():
            lb.remove(ch)
        for it in items:
            row = Gtk.ListBoxRow()
            lbl = Gtk.Label(label=it, xalign=0); lbl.set_margin_start(6); lbl.set_margin_end(6)
            row.add(lbl); lb.add(row)
        lb.show_all()

    def _get_listbox_items(self, lb: Gtk.ListBox) -> list[str]:
        return [r.get_child().get_text() for r in lb.get_children() if isinstance(r.get_child(), Gtk.Label)]

    def _add_folder_to_listbox(self, lb: Gtk.ListBox) -> None:
        d = Gtk.FileChooserDialog(title="Add Media Folder", parent=self, action=Gtk.FileChooserAction.SELECT_FOLDER)
        d.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if d.run() == Gtk.ResponseType.OK and d.get_filename():
            items = self._get_listbox_items(lb)
            if d.get_filename() not in items:
                items.append(d.get_filename()); self._set_listbox_items(lb, items)
                self._schedule_live_sync()
        d.destroy()

    def _add_files_to_listbox(self, lb: Gtk.ListBox) -> None:
        d = Gtk.FileChooserDialog(title="Select Pictures / Videos", parent=self, action=Gtk.FileChooserAction.OPEN)
        d.set_select_multiple(True)
        d.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if d.run() == Gtk.ResponseType.OK:
            items = self._get_listbox_items(lb)
            for f in d.get_filenames():
                if f not in items:
                    items.append(f)
            self._set_listbox_items(lb, items)
            self._schedule_live_sync()
        d.destroy()

    def _choose_single_file(self, entry: Gtk.Entry) -> None:
        d = Gtk.FileChooserDialog(title="Select Picture or Video", parent=self, action=Gtk.FileChooserAction.OPEN)
        d.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if d.run() == Gtk.ResponseType.OK and d.get_filename():
            entry.set_text(d.get_filename())
            self._schedule_live_sync()
        d.destroy()

    def _choose_folder(self, entry: Gtk.Entry) -> None:
        d = Gtk.FileChooserDialog(title="Select Folder", parent=self, action=Gtk.FileChooserAction.SELECT_FOLDER)
        d.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if d.run() == Gtk.ResponseType.OK and d.get_filename():
            entry.set_text(d.get_filename())
        d.destroy()

    def _remove_selected_from_listbox(self, lb: Gtk.ListBox) -> None:
        r = lb.get_selected_row()
        if r is not None:
            lb.remove(r)
            self._schedule_live_sync()

    def _move_listbox_row(self, lb: Gtk.ListBox, delta: int) -> None:
        r = lb.get_selected_row()
        if r is None: return
        idx = r.get_index()
        items = self._get_listbox_items(lb)
        ni = idx + delta
        if 0 <= ni < len(items):
            items[idx], items[ni] = items[ni], items[idx]
            self._set_listbox_items(lb, items)
            lb.select_row(lb.get_row_at_index(ni))
            self._schedule_live_sync()

    def _refresh_ws_visibility(self) -> None:
        st = self.ws_type_combo.get_active_id() or "media"
        mm = self.ws_media_mode_combo.get_active_id() or "folder"
        cmd = self.ws_cmd_entry.get_text().lower()
        self.ws_media_frame.set_visible(st in ("media", "terminal"))
        self.ws_folders_box.set_visible(mm == "folder")
        self.ws_single_box.set_visible(mm == "single")
        self.ws_multi_box.set_visible(mm == "multi")
        self.ws_color_frame.set_visible(st == "color")
        self.ws_term_frame.set_visible(st in ("terminal", "terminal_only"))
        self.ws_alpha_label.set_visible(st == "terminal")
        self.ws_alpha_scale.set_visible(st == "terminal")
        is_2048 = "2048" in cmd
        self.ws_mouse_label.set_visible(st in ("terminal", "terminal_only") and is_2048)
        self.ws_mouse_arrows_switch.set_visible(st in ("terminal", "terminal_only") and is_2048)

    def _apply_preset(self, cmd: str) -> None:
        if (self.ws_type_combo.get_active_id() or "") not in ("terminal", "terminal_only"):
            self.ws_type_combo.set_active_id("terminal")
        self.ws_cmd_entry.set_text(cmd)
        if "2048" in cmd:
            self.ws_mouse_arrows_switch.set_active(True)
        self._refresh_ws_visibility()

    # ---------------- Load / Save Logic ----------------
    def _load_all_into_ui(self) -> None:
        self._loading = True
        c = self.config_data
        self.dark_mode_switch.set_active(bool(c.get("dark_mode", True)))
        self.ws_mode_combo.set_active_id(c.get("workspace_mode", "per_workspace"))
        folders = c.get("media_folders") or [c.get("media_folder", "~/Pictures")]
        self._set_listbox_items(self.gen_folders_list, folders)
        self.shuffle_switch.set_active(bool(c.get("shuffle", True)))
        self.interval_spin.set_value(int(c.get("shuffle_interval_seconds", 300)))
        self.recursive_switch.set_active(bool(c.get("recursive", True)))
        self.pause_covered_switch.set_active(bool(c.get("pause_when_covered", True)))
        self.mute_switch.set_active(bool(c.get("mute_video", True)))
        self.keep_alive_switch.set_active(bool(c.get("keep_alive_on_close", True)))
        autostart_file = Path.home() / ".config" / "autostart" / "live-wallpaper-widgets.desktop"
        self.autostart_switch.set_active(autostart_file.exists())
        self.disable_gnome_bg_switch.set_active(bool(c.get("disable_gnome_bg", True)))
        self.scale_mode_combo.set_active_id(c.get("scale_mode", "fill"))
        self.p_small_spin.set_value(float(c.get("parallax_small_strength", 0.06)))
        self.p_eq_zoom_spin.set_value(float(c.get("parallax_equal_zoom", 0.15)))
        self.p_eq_str_spin.set_value(float(c.get("parallax_equal_strength", 0.08)))
        self.p_big_spin.set_value(float(c.get("parallax_big_strength", 0.35)))
        self.p_smooth_spin.set_value(float(c.get("parallax_smoothness", 0.06)))
        self.p_easing_combo.set_active_id(c.get("parallax_easing", "ease_out"))
        self.p_allow_blank_cb.set_active(bool(c.get("parallax_allow_blank", False)))
        self.p_blank_val_spin.set_value(float(c.get("parallax_blank_value", 5.0)))
        self.p_blank_unit_combo.set_active_id(c.get("parallax_blank_unit", "percent"))
        self.e_fade_cb.set_active(bool(c.get("edge_fade_enabled", False)))
        self.e_fade_px_spin.set_value(int(c.get("edge_fade_size_px", 120)))
        self.e_mirror_cb.set_active(bool(c.get("edge_mirror_enabled", False)))
        self.e_mirror_px_spin.set_value(int(c.get("edge_mirror_fade_px", 160)))
        self.e_mirror_opacity_spin.set_value(float(c.get("edge_mirror_opacity", 0.85)))
        self.trans_cb.set_active(bool(c.get("transition_enabled", True)))
        self.trans_ms_spin.set_value(int(c.get("transition_duration_ms", 500)))
        self.global_input_switch.set_active(bool(c.get("global_input", True)))
        self.global_start_switch.set_active(bool(c.get("global_input_start_active", False)))

        dl = c.get("downloader", {})
        self.dl_keywords_entry.set_text(dl.get("keywords", "cyberpunk, minimal space, dark forest"))
        self.dl_folder_entry.set_text(dl.get("folder", str(Path.home() / "Pictures" / "lww-downloads")))
        self.dl_count_spin.set_value(int(dl.get("per_keyword", 3)))
        self.dl_auto_spin.set_value(int(dl.get("auto_interval", 60)))
        self.dl_auto_unit_combo.set_active_id(dl.get("auto_unit", "min"))
        self.dl_auto_switch.set_active(bool(dl.get("auto_enabled", False)))
        allowed = dl.get("allowed_scales", ["16:9"])
        for lbl, (cb, _) in self.dl_ratio_checks.items():
            cb.set_active(lbl in allowed)
        self.dl_orient_combo.set_active_id(dl.get("orientation", "horizontal"))

        w = c.setdefault("widgets", {})
        fps = str(w.get("live_contrast_fps", 30))
        self.w_fps_combo.set_active_id(fps if fps in ("0", "30", "60", "90", "120", "144") else "30")
        self.w_net_style_combo.set_active_id(w.get("net_guard_style", "layers"))
        self.w_net_light_cb.set_active(bool(w.get("net_guard_show_light", True)))
        self.w_net_ping_cb.set_active(bool(w.get("net_guard_show_ping", True)))
        self.w_net_adapters_cb.set_active(bool(w.get("net_guard_show_adapters", True)))
        self._populate_iface_checkboxes(w.get("selected_interfaces", []))
        self.w_net_peek_pos.set_active_id(w.get("net_peek_position", "top_right"))
        self.w_net_peek_sec.set_value(max(1, int(w.get("net_peek_duration_ms", 5000)) // 1000))
        self.w_clock_24h_cb.set_active(bool(w.get("time", {}).get("clock_24h", True)))
        self.w_date_fmt_entry.set_text(w.get("date", {}).get("date_format", "dddd, MMM d"))
        self.w_weekday_adapt_cb.set_active(bool(w.get("weekday", {}).get("adaptive_color", True)))
        q = w.get("quote", {})
        self.w_quote_click_cb.set_active(bool(q.get("click_to_skip", True)))
        self.w_quote_interval.set_value(int(q.get("interval_seconds", 60)))
        self.w_quote_cat.set_active_id(q.get("category", "all"))
        self.w_custom_quotes.get_buffer().set_text("\n".join(q.get("custom_quotes", [])))
        self.w_tasks_view.get_buffer().set_text("\n".join(t.get("text", "") for t in w.get("tasks", []) if isinstance(t, dict)))

        cpu_o = w.get("cpu_options", {})
        for k, cb in self.cpu_opt_cbs.items():
            cb.set_active(bool(cpu_o.get(k, k != "show_load_avg")))
        ram_o = w.get("ram_options", {})
        for k, cb in self.ram_opt_cbs.items():
            cb.set_active(bool(ram_o.get(k, k != "show_cached_buffers")))
        gpu_o = w.get("gpu_options", {})
        for k, cb in self.gpu_opt_cbs.items():
            cb.set_active(bool(gpu_o.get(k, k != "show_clocks")))

        hks = c.get("hotkeys", {})
        for k, ent in self.hk_entries.items():
            ent.set_text(hks.get(k, self._default_hotkeys[k]))

        self._load_selected_widget(self.current_widget_key)
        self._load_workspace_into_ui(self.current_ws_key)
        self._loading = False

    def _load_selected_widget(self, key: str) -> None:
        w = self.config_data.setdefault("widgets", {})
        d = self._default_widget_style(key)
        s = w.get(key, d)
        self.w_enabled_switch.set_active(bool(s.get("enabled", d["enabled"])))
        self.w_x_spin.set_value(float(s.get("x", d["x"])))
        self.w_y_spin.set_value(float(s.get("y", d["y"])))
        self.w_unit_combo.set_active_id(s.get("pos_unit", d["pos_unit"]))
        self.w_width_spin.set_value(int(s.get("width", d["width"])))
        self.w_height_spin.set_value(int(s.get("height", d["height"])))
        self.w_radius_spin.set_value(int(s.get("corner_radius", d["corner_radius"])))
        self.w_bg_col_btn.set_rgba(_hex_to_rgba(s.get("bg_color", d["bg_color"])))
        self.w_bg_alpha_spin.set_value(int(s.get("bg_alpha", d["bg_alpha"])))
        self.w_border_col_btn.set_rgba(_hex_to_rgba(s.get("border_color", d["border_color"])))
        self.w_border_alpha_spin.set_value(int(s.get("border_alpha", d["border_alpha"])))
        self.w_border_thick_spin.set_value(int(s.get("border_thickness", d["border_thickness"])))
        fam = s.get("font_family", d["font_family"])
        st = s.get("font_style", "")
        sz = int(s.get("font_size", d["font_size"]))
        self.w_font_btn.set_font(f"{fam} {st} {sz}".strip() if st else f"{fam} {sz}")
        self.w_font_size_spin.set_value(sz)
        sub_fam = s.get("sub_font_family") or fam
        sub_st = s.get("sub_font_style", "")
        sub_sz = int(s.get("sub_font_size", 0))
        eff_sub_sz = sub_sz if sub_sz > 0 else sz
        self.w_sub_font_btn.set_font(f"{sub_fam} {sub_st} {eff_sub_sz}".strip() if sub_st else f"{sub_fam} {eff_sub_sz}")
        self.w_sub_font_size_spin.set_value(sub_sz)
        self.w_letter_spacing_spin.set_value(float(s.get("letter_spacing", 0.0)))
        self.w_word_spacing_spin.set_value(float(s.get("word_spacing", 0.0)))
        self.w_text_col_btn.set_rgba(_hex_to_rgba(s.get("text_color", d["text_color"])))
        self.w_adaptive_col_cb.set_active(bool(s.get("adaptive_color", key == "weekday")))
        self.w_adaptive_mode_combo.set_active_id(s.get("adaptive_mode", "difference"))
        self.w_display_combo.set_active_id(s.get("display_style", d.get("display_style", "box")))
        self.w_accent_col_btn.set_rgba(_hex_to_rgba(s.get("accent_color", "#38bdf8")))
        self.w_bar_segs_spin.set_value(int(s.get("bar_segments", 10)))
        self.w_bar_thick_spin.set_value(int(s.get("bar_thickness", 8)))
        self.w_ring_thick_spin.set_value(int(s.get("ring_thickness", 6)))
        self.box_fx_panel.load(s.get("box_fx", {}))
        self.text_fx_panel.load(s.get("text_fx", {}))
        self.bar_fx_panel.load(s.get("bar_fx", {}))

    def _save_selected_widget(self, key: str) -> None:
        w = self.config_data.setdefault("widgets", {})
        entry = w.get(key, {})
        fam, st = self._extract_font_family_style(self.w_font_btn)
        sub_fam, sub_st = self._extract_font_family_style(self.w_sub_font_btn)
        entry.update({
            "enabled": self.w_enabled_switch.get_active(),
            "x": round(self.w_x_spin.get_value(), 1),
            "y": round(self.w_y_spin.get_value(), 1),
            "pos_unit": self.w_unit_combo.get_active_id() or "percent",
            "width": int(self.w_width_spin.get_value()),
            "height": int(self.w_height_spin.get_value()),
            "corner_radius": int(self.w_radius_spin.get_value()),
            "bg_color": _rgba_to_hex(self.w_bg_col_btn.get_rgba()),
            "bg_alpha": int(self.w_bg_alpha_spin.get_value()),
            "border_color": _rgba_to_hex(self.w_border_col_btn.get_rgba()),
            "border_alpha": int(self.w_border_alpha_spin.get_value()),
            "border_thickness": int(self.w_border_thick_spin.get_value()),
            "font_family": fam,
            "font_style": st,
            "font_size": int(self.w_font_size_spin.get_value()),
            "sub_font_family": sub_fam,
            "sub_font_style": sub_st,
            "sub_font_size": int(self.w_sub_font_size_spin.get_value()),
            "letter_spacing": round(self.w_letter_spacing_spin.get_value(), 1),
            "word_spacing": round(self.w_word_spacing_spin.get_value(), 1),
            "text_color": _rgba_to_hex(self.w_text_col_btn.get_rgba()),
            "adaptive_color": self.w_adaptive_col_cb.get_active(),
            "adaptive_mode": self.w_adaptive_mode_combo.get_active_id() or "difference",
            "display_style": self.w_display_combo.get_active_id() or "box",
            "accent_color": _rgba_to_hex(self.w_accent_col_btn.get_rgba()),
            "bar_segments": int(self.w_bar_segs_spin.get_value()),
            "bar_thickness": int(self.w_bar_thick_spin.get_value()),
            "ring_thickness": int(self.w_ring_thick_spin.get_value()),
            "box_fx": self.box_fx_panel.save(),
            "text_fx": self.text_fx_panel.save(),
            "bar_fx": self.bar_fx_panel.save(),
        })
        w[key] = entry

    def _extract_font_family_style(self, btn: Gtk.FontButton) -> tuple[str, str]:
        desc = btn.get_font_desc()
        if not desc:
            return "Sans", ""
        fam = (desc.get_family() or "Sans").strip()
        full = (desc.to_string() or "").strip()
        # Strip leading family and trailing numeric size to get exact style tokens (e.g. "Bold Italic", "Light")
        rest = full[len(fam):].strip() if full.lower().startswith(fam.lower()) else full
        parts = rest.split()
        if parts and parts[-1].replace(".", "", 1).isdigit():
            parts = parts[:-1]
        return fam, " ".join(parts).strip()

    def _record_hotkey(self, _key: str, entry: Gtk.Entry) -> None:
        dlg = Gtk.MessageDialog(
            transient_for=self, modal=True,
            message_type=Gtk.MessageType.INFO, buttons=Gtk.ButtonsType.CANCEL,
            text="Press the new key combination now (e.g. Ctrl+Alt+X)..."
        )
        def on_key(_w: Gtk.Widget, ev: Gdk.EventKey) -> bool:
            kn = Gdk.keyval_name(ev.keyval) or ""
            if kn in ("Control_L", "Control_R", "Alt_L", "Alt_R", "Shift_L", "Shift_R", "Super_L", "Super_R", "Meta_L", "Meta_R"):
                return True
            mods: list[str] = []
            if ev.state & Gdk.ModifierType.CONTROL_MASK: mods.append("Ctrl")
            if ev.state & Gdk.ModifierType.MOD1_MASK: mods.append("Alt")
            if ev.state & Gdk.ModifierType.SUPER_MASK: mods.append("Super")
            if ev.state & Gdk.ModifierType.SHIFT_MASK: mods.append("Shift")
            if kn:
                mods.append(kn.upper() if len(kn) == 1 else kn)
                entry.set_text("+".join(mods))
                dlg.response(Gtk.ResponseType.OK)
            return True
        dlg.connect("key-press-event", on_key)
        dlg.run()
        dlg.destroy()

    def _on_reset_hotkeys_clicked(self, _btn: Gtk.Button) -> None:
        for k, ent in self.hk_entries.items():
            ent.set_text(self._default_hotkeys[k])
        self._schedule_live_sync()

    def _populate_iface_checkboxes(self, selected: list[str]) -> None:
        for ch in self.w_iface_box.get_children():
            self.w_iface_box.remove(ch)
        self.w_iface_cbs.clear()
        net_dir = Path("/sys/class/net")
        ifaces = sorted(p.name for p in net_dir.iterdir() if p.name != "lo") if net_dir.exists() else []
        for ifn in selected:
            if ifn not in ifaces:
                ifaces.append(ifn)
        for ifn in ifaces:
            cb = Gtk.CheckButton(label=ifn)
            cb.set_active(ifn in selected)
            cb.connect("toggled", lambda _: self._schedule_live_sync())
            self.w_iface_box.pack_start(cb, False, False, 0)
            self.w_iface_cbs[ifn] = cb
        self.w_iface_box.show_all()

    def _on_font_btn_set(self, btn: Gtk.FontButton) -> None:
        desc = btn.get_font_desc()
        if desc and desc.get_size() > 0:
            sz = max(6, int(round(desc.get_size() / 1024.0)))
            if not self._loading:
                self._loading = True
                self.w_font_size_spin.set_value(sz)
                self._loading = False
        self._schedule_live_sync()

    def _on_sync_hw_styles_clicked(self, _btn: Gtk.Button) -> None:
        self._save_selected_widget(self.current_widget_key)
        w = self.config_data.setdefault("widgets", {})
        src = w.get(self.current_widget_key, self._default_widget_style(self.current_widget_key))
        style_keys = [
            "corner_radius", "bg_color", "bg_alpha", "border_color", "border_alpha", "border_thickness",
            "font_family", "font_size", "letter_spacing", "word_spacing", "text_color",
            "adaptive_color", "adaptive_mode", "display_style", "accent_color",
            "bar_segments", "bar_thickness", "ring_thickness", "box_fx", "text_fx", "bar_fx",
        ]
        for target in ("cpu", "ram", "gpu"):
            dst = w.get(target, self._default_widget_style(target))
            for k in style_keys:
                if k in src:
                    dst[k] = json.loads(json.dumps(src[k])) if isinstance(src[k], dict) else src[k]
            w[target] = dst
        self._write_config()
        self.status_label.set_text("Applied style to CPU, RAM & GPU!")

    def _on_widget_selected(self, combo: Gtk.ComboBoxText) -> None:
        if self._loading: return
        self._loading = True
        self._save_selected_widget(self.current_widget_key)
        self.current_widget_key = combo.get_active_id() or "time"
        self._load_selected_widget(self.current_widget_key)
        self._loading = False

    def _load_workspace_into_ui(self, ws_key: str) -> None:
        wss = self.config_data.setdefault("workspaces", {})
        df = self.config_data.get("media_folders") or ["~/Pictures"]
        s = wss.get(ws_key, {"type": "media", "folders": df})
        self.ws_adopt_switch.set_active(bool(s.get("adopt_workspace_mode", True)))
        self.ws_use_general_cb.set_active(bool(s.get("use_general_folders", True)))
        self.ws_use_ws_cb.set_active(bool(s.get("use_workspace_folders", True)))
        st = s.get("type", "media")
        self.ws_type_combo.set_active_id("media" if st == "media_folder" else st)
        self.ws_media_mode_combo.set_active_id(s.get("media_selection_mode", "folder"))
        self._set_listbox_items(self.ws_folders_list, s.get("folders") or df)
        self.ws_single_entry.set_text(s.get("single_media_path", ""))
        self._set_listbox_items(self.ws_files_list, s.get("media_files", []))
        self.ws_shuffle_switch.set_active(bool(s.get("shuffle", True)))
        self.ws_interval_spin.set_value(int(s.get("shuffle_interval_seconds", 300)))
        self.ws_scale_combo.set_active_id(s.get("scale_mode", self.config_data.get("scale_mode", "fill")))
        self.ws_gradient_switch.set_active(bool(s.get("use_gradient", True)))
        self.ws_color1_btn.set_rgba(_hex_to_rgba(s.get("color1", "#0f141e")))
        self.ws_color2_btn.set_rgba(_hex_to_rgba(s.get("color2", "#1e293b")))
        self.ws_cmd_entry.set_text(s.get("command", ""))
        self.ws_alpha_scale.set_value(int(s.get("terminal_alpha", 95)))
        self.ws_mouse_arrows_switch.set_active(bool(s.get("mouse_to_arrows", False)))
        self._refresh_ws_visibility()

    def _save_workspace_from_ui(self, ws_key: str) -> None:
        wss = self.config_data.setdefault("workspaces", {})
        folders = self._get_listbox_items(self.ws_folders_list) or ["~/Pictures"]
        st = self.ws_type_combo.get_active_id() or "media"
        cmd = self.ws_cmd_entry.get_text().strip()
        scene: dict[str, Any] = {
            "type": st,
            "adopt_workspace_mode": self.ws_adopt_switch.get_active(),
            "use_general_folders": self.ws_use_general_cb.get_active(),
            "use_workspace_folders": self.ws_use_ws_cb.get_active(),
            "media_selection_mode": self.ws_media_mode_combo.get_active_id() or "folder",
            "folders": folders, "folder": folders[0],
            "single_media_path": self.ws_single_entry.get_text().strip(),
            "media_files": self._get_listbox_items(self.ws_files_list),
            "shuffle": self.ws_shuffle_switch.get_active(),
            "shuffle_interval_seconds": int(self.ws_interval_spin.get_value()),
            "scale_mode": self.ws_scale_combo.get_active_id() or "fill",
        }
        if st == "color":
            scene["use_gradient"] = self.ws_gradient_switch.get_active()
            scene["color1"] = _rgba_to_hex(self.ws_color1_btn.get_rgba())
            scene["color2"] = _rgba_to_hex(self.ws_color2_btn.get_rgba())
        if st in ("terminal", "terminal_only"):
            scene["command"] = cmd
            scene["terminal_alpha"] = int(self.ws_alpha_scale.get_value())
            scene["mouse_to_arrows"] = self.ws_mouse_arrows_switch.get_active() if "2048" in cmd.lower() else False
        wss[ws_key] = scene

    def on_ws_selected(self, combo: Gtk.ComboBoxText) -> None:
        if self._loading: return
        self._loading = True
        self._save_workspace_from_ui(self.current_ws_key)
        self.current_ws_key = combo.get_active_id() or "0"
        self._load_workspace_into_ui(self.current_ws_key)
        self._loading = False

    def _write_config(self) -> None:
        folders = self._get_listbox_items(self.gen_folders_list) or ["~/Pictures"]
        c = self.config_data
        c["dark_mode"] = self.dark_mode_switch.get_active()
        c["workspace_mode"] = self.ws_mode_combo.get_active_id() or "per_workspace"
        c["max_workspaces"] = 10
        c["media_folders"] = folders; c["media_folder"] = folders[0]
        c["shuffle"] = self.shuffle_switch.get_active()
        c["shuffle_interval_seconds"] = int(self.interval_spin.get_value())
        c["recursive"] = self.recursive_switch.get_active()
        c["pause_when_covered"] = self.pause_covered_switch.get_active()
        c["mute_video"] = self.mute_switch.get_active()
        c["keep_alive_on_close"] = self.keep_alive_switch.get_active()
        c["disable_gnome_bg"] = self.disable_gnome_bg_switch.get_active()
        self._sync_autostart_desktop(self.autostart_switch.get_active())
        c["scale_mode"] = self.scale_mode_combo.get_active_id() or "fill"
        c["parallax_small_strength"] = round(self.p_small_spin.get_value(), 3)
        c["parallax_equal_zoom"] = round(self.p_eq_zoom_spin.get_value(), 3)
        c["parallax_equal_strength"] = round(self.p_eq_str_spin.get_value(), 3)
        c["parallax_big_strength"] = round(self.p_big_spin.get_value(), 3)
        c["parallax_smoothness"] = round(self.p_smooth_spin.get_value(), 3)
        c["parallax_easing"] = self.p_easing_combo.get_active_id() or "ease_out"
        c["parallax_allow_blank"] = self.p_allow_blank_cb.get_active()
        c["parallax_blank_value"] = round(self.p_blank_val_spin.get_value(), 1)
        c["parallax_blank_unit"] = self.p_blank_unit_combo.get_active_id() or "percent"
        c["edge_fade_enabled"] = self.e_fade_cb.get_active()
        c["edge_fade_size_px"] = int(self.e_fade_px_spin.get_value())
        c["edge_mirror_enabled"] = self.e_mirror_cb.get_active()
        c["edge_mirror_fade_px"] = int(self.e_mirror_px_spin.get_value())
        c["edge_mirror_opacity"] = round(self.e_mirror_opacity_spin.get_value(), 2)
        c["transition_enabled"] = self.trans_cb.get_active()
        c["transition_duration_ms"] = int(self.trans_ms_spin.get_value())
        c["global_input"] = self.global_input_switch.get_active()
        c["global_input_start_active"] = self.global_start_switch.get_active()
        c["downloader"] = {
            "keywords": self.dl_keywords_entry.get_text().strip(),
            "folder": self.dl_folder_entry.get_text().strip(),
            "per_keyword": int(self.dl_count_spin.get_value()),
            "auto_enabled": self.dl_auto_switch.get_active(),
            "auto_interval": int(self.dl_auto_spin.get_value()),
            "auto_unit": self.dl_auto_unit_combo.get_active_id() or "min",
            "allowed_scales": [lbl for lbl, (cb, _) in self.dl_ratio_checks.items() if cb.get_active()],
            "orientation": self.dl_orient_combo.get_active_id() or "horizontal",
        }

        self._save_selected_widget(self.current_widget_key)
        w = c.setdefault("widgets", {})
        w["live_contrast_fps"] = int(self.w_fps_combo.get_active_id() or "30")
        w["net_guard_style"] = self.w_net_style_combo.get_active_id() or "layers"
        w["net_guard_show_light"] = self.w_net_light_cb.get_active()
        w["net_guard_show_ping"] = self.w_net_ping_cb.get_active()
        w["net_guard_show_adapters"] = self.w_net_adapters_cb.get_active()
        w["selected_interfaces"] = [ifn for ifn, cb in self.w_iface_cbs.items() if cb.get_active()]
        w["net_peek_position"] = self.w_net_peek_pos.get_active_id() or "top_right"
        w["net_peek_duration_ms"] = int(self.w_net_peek_sec.get_value()) * 1000
        w.setdefault("time", {})["clock_24h"] = self.w_clock_24h_cb.get_active()
        w.setdefault("date", {})["date_format"] = self.w_date_fmt_entry.get_text().strip() or "dddd, MMM d"
        w.setdefault("weekday", {})["adaptive_color"] = self.w_weekday_adapt_cb.get_active()
        w["cpu_options"] = {k: cb.get_active() for k, cb in self.cpu_opt_cbs.items()}
        w["ram_options"] = {k: cb.get_active() for k, cb in self.ram_opt_cbs.items()}
        w["gpu_options"] = {k: cb.get_active() for k, cb in self.gpu_opt_cbs.items()}
        c["hotkeys"] = {k: (ent.get_text().strip() or self._default_hotkeys[k]) for k, ent in self.hk_entries.items()}
        qb = self.w_custom_quotes.get_buffer()
        qt = qb.get_text(qb.get_start_iter(), qb.get_end_iter(), False)
        qe = w.setdefault("quote", {})
        qe["click_to_skip"] = self.w_quote_click_cb.get_active()
        qe["interval_seconds"] = int(self.w_quote_interval.get_value())
        qe["category"] = self.w_quote_cat.get_active_id() or "all"
        qe["custom_quotes"] = [ln.strip() for ln in qt.splitlines() if ln.strip()]
        tb = self.w_tasks_view.get_buffer()
        tt = tb.get_text(tb.get_start_iter(), tb.get_end_iter(), False)
        w["tasks"] = [{"text": ln.strip(), "done": False} for ln in tt.splitlines() if ln.strip()]

        self._save_workspace_from_ui(self.current_ws_key)
        self.config_path.parent.mkdir(parents=True, exist_ok=True)
        self.config_path.write_text(json.dumps(self.config_data, indent=2) + "\n", encoding="utf-8")
        try:
            LAST_PROFILE_STATE.parent.mkdir(parents=True, exist_ok=True)
            LAST_PROFILE_STATE.write_text(json.dumps({"last_profile": str(self.config_path)}), encoding="utf-8")
        except Exception:  # noqa: BLE001
            pass

    # ---------------- Downloader & Quote Workers ----------------
    def _show_downloader_guide(self, _btn: Gtk.Button) -> None:
        d = Gtk.MessageDialog(transient_for=self, flags=0, message_type=Gtk.MessageType.INFO,
                              buttons=Gtk.ButtonsType.OK, text="Wallpaper Downloader Guide")
        d.format_secondary_text(
            "Enter comma-separated keywords (e.g. 'cyberpunk, minimal space, dark forest').\n"
            "Duplicates are automatically skipped via .downloaded_ids.json."
        )
        d.run(); d.destroy()

    def _on_auto_dl_toggled(self, _sw: Gtk.Switch, state: bool) -> bool:
        if self._auto_dl_source_id is not None:
            GLib.source_remove(self._auto_dl_source_id); self._auto_dl_source_id = None
        if state:
            units = {"min": 60, "hours": 3600, "days": 86400, "weeks": 604800, "months": 2592000}
            secs = max(60, int(self.dl_auto_spin.get_value()) * units.get(self.dl_auto_unit_combo.get_active_id() or "min", 60))
            self._auto_dl_source_id = GLib.timeout_add_seconds(secs, lambda: (self.on_download_clicked(self.dl_btn), True)[1])
        return False

    def on_download_clicked(self, _btn: Gtk.Button) -> None:
        if self._dl_running: return
        kws = [k.strip() for k in self.dl_keywords_entry.get_text().split(",") if k.strip()]
        if not kws: return
        dest = Path(self.dl_folder_entry.get_text().strip()).expanduser()
        ratios = [t for cb, t in self.dl_ratio_checks.values() if cb.get_active()]
        orient = self.dl_orient_combo.get_active_id() or "horizontal"
        per_kw = int(self.dl_count_spin.get_value())
        self._dl_running = True; self.dl_btn.set_sensitive(False)
        threading.Thread(target=self._download_worker, args=(kws, dest, per_kw, ratios, orient), daemon=True).start()

    def _download_worker(self, kws: list[str], dest: Path, per_kw: int, ratios: list[float], orient: str) -> None:
        dest.mkdir(parents=True, exist_ok=True)
        hf = dest / ".downloaded_ids.json"
        seen = set(json.loads(hf.read_text(encoding="utf-8"))) if hf.exists() else set()
        total = 0
        for kw in kws:
            GLib.idle_add(self._append_dl_log, f"Searching '{kw}'...")
            try:
                url = f"https://wallhaven.cc/api/v1/search?q={urllib.parse.quote(kw)}&sorting=relevance&purity=100&atleast=1920x1080"
                req = urllib.request.Request(url, headers={"User-Agent": "LiveWallpaperWidgets/2.0"})
                with urllib.request.urlopen(req, timeout=15) as r:
                    data = json.loads(r.read().decode("utf-8")).get("data", [])
                got = 0
                for item in data:
                    if got >= per_kw: break
                    iid = str(item.get("id", "")); iurl = item.get("path")
                    w, h = int(item.get("dimension_x") or 0), int(item.get("dimension_y") or 0)
                    if not iurl or not iid or iid in seen or w <= 0 or h <= 0: continue
                    ratio = w / h
                    if ratios and not any(abs(ratio - t) / t <= 0.12 for t in ratios): continue
                    if not ratios and ((orient == "horizontal" and w <= h) or (orient == "vertical" and h <= w)): continue
                    ext = Path(urllib.parse.urlparse(iurl).path).suffix or ".jpg"
                    out = dest / f"{''.join(c if c.isalnum() else '_' for c in kw.lower())}_{iid}{ext}"
                    with urllib.request.urlopen(urllib.request.Request(iurl, headers={"User-Agent": "LiveWallpaperWidgets/2.0"}), timeout=25) as ir:
                        out.write_bytes(ir.read())
                    seen.add(iid); got += 1; total += 1
                    GLib.idle_add(self._append_dl_log, f"  Saved ({w}x{h}): {out.name}")
            except Exception as exc:  # noqa: BLE001
                GLib.idle_add(self._append_dl_log, f"  Error: {exc}")
        hf.write_text(json.dumps(sorted(seen), indent=2), encoding="utf-8")
        GLib.idle_add(self._append_dl_log, f"Done! Downloaded {total} new wallpaper(s).")
        GLib.idle_add(lambda: (setattr(self, "_dl_running", False), self.dl_btn.set_sensitive(True))[1] and False)

    def _append_dl_log(self, msg: str) -> None:
        buf = self.dl_log.get_buffer()
        buf.insert(buf.get_end_iter(), msg + "\n")

    def _on_fetch_quotes_clicked(self, btn: Gtk.Button) -> None:
        btn.set_sensitive(False)
        def worker() -> None:
            qf = LINUX_DIR / "config" / "quotes.json"
            existing = json.loads(qf.read_text(encoding="utf-8")) if qf.exists() else []
            seen = {q.get("text", "") for q in existing if isinstance(q, dict)}
            added = 0
            try:
                req = urllib.request.Request("https://dummyjson.com/quotes?limit=30", headers={"User-Agent": "LiveWallpaperWidgets/2.0"})
                with urllib.request.urlopen(req, timeout=12) as r:
                    for it in json.loads(r.read().decode("utf-8")).get("quotes", []):
                        txt = str(it.get("quote", "")).strip()
                        if txt and txt not in seen:
                            seen.add(txt); existing.append({"text": txt, "author": str(it.get("author", "Unknown")), "category": "online"}); added += 1
                qf.write_text(json.dumps(existing, indent=2) + "\n", encoding="utf-8")
                GLib.idle_add(self.status_label.set_text, f"Fetched {added} new quotes!")
            except Exception as exc:  # noqa: BLE001
                GLib.idle_add(self.status_label.set_text, f"Quote fetch error: {exc}")
            GLib.idle_add(btn.set_sensitive, True)
        threading.Thread(target=worker, daemon=True).start()

    # ---------------- Profile & Process Actions ----------------
    def on_load_profile_clicked(self, _btn: Gtk.Button) -> None:
        d = Gtk.FileChooserDialog(title="Load Profile JSON", parent=self, action=Gtk.FileChooserAction.OPEN)
        if PROFILES_DIR.exists(): d.set_current_folder(str(PROFILES_DIR))
        d.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_OPEN, Gtk.ResponseType.OK)
        if d.run() == Gtk.ResponseType.OK and d.get_filename():
            self.config_path = Path(d.get_filename())
            self.config_data = self._load_config(self.config_path)
            self._load_all_into_ui()
            self.status_label.set_text(f"Profile: {self.config_path.name}  |  Loaded")
        d.destroy()

    def on_save_as_clicked(self, _btn: Gtk.Button) -> None:
        d = Gtk.FileChooserDialog(title="Save Profile As", parent=self, action=Gtk.FileChooserAction.SAVE)
        PROFILES_DIR.mkdir(parents=True, exist_ok=True); d.set_current_folder(str(PROFILES_DIR))
        d.set_do_overwrite_confirmation(True); d.set_current_name("my_profile.json")
        d.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_SAVE, Gtk.ResponseType.OK)
        if d.run() == Gtk.ResponseType.OK and d.get_filename():
            self.config_path = Path(d.get_filename())
            self._write_config()
            self.status_label.set_text(f"Profile: {self.config_path.name}  |  Saved")
        d.destroy()

    def on_save_clicked(self, _btn: Gtk.Button) -> None:
        if self.config_path.resolve() == DEFAULT_CONFIG_PATH.resolve():
            d = Gtk.Dialog(title="Name New Profile", transient_for=self, flags=0)
            d.add_buttons(Gtk.STOCK_CANCEL, Gtk.ResponseType.CANCEL, Gtk.STOCK_SAVE, Gtk.ResponseType.OK)
            b = d.get_content_area(); b.set_border_width(12); b.set_spacing(8)
            b.add(Gtk.Label(label="Enter a name for your new profile:"))
            ent = Gtk.Entry(); ent.set_text("my_profile"); b.add(ent); d.show_all()
            resp = d.run(); name = ent.get_text().strip(); d.destroy()
            if resp != Gtk.ResponseType.OK or not name: return
            PROFILES_DIR.mkdir(parents=True, exist_ok=True)
            self.config_path = PROFILES_DIR / f"{''.join(c if (c.isalnum() or c in '-_') else '_' for c in name)}.json"
        self._write_config()
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  Saved")

    def on_reset_all_clicked(self, _btn: Gtk.Button) -> None:
        self.config_data = self._load_config(Path("/nonexistent"))
        self._load_all_into_ui()
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  All reset")

    def on_reset_general_clicked(self, _btn: Gtk.Button) -> None:
        d = self._load_config(Path("/nonexistent"))
        for k in ("dark_mode", "media_folders", "media_folder", "shuffle", "shuffle_interval_seconds", "recursive", "pause_when_covered", "mute_video", "scale_mode"):
            self.config_data[k] = d[k]
        self._load_all_into_ui()

    def on_reset_workspace_clicked(self, _btn: Gtk.Button) -> None:
        self.config_data.setdefault("workspaces", {}).pop(self.current_ws_key, None)
        self._load_all_into_ui()

    def on_reset_downloader_clicked(self, _btn: Gtk.Button) -> None:
        self.config_data.pop("downloader", None)
        self._load_all_into_ui()

    def _pid_file(self) -> Path:
        return Path(f"/tmp/live-wallpaper-widgets-{os.getuid()}.pid")

    def _running_daemon_pid(self) -> int | None:
        if self.process and self.process.poll() is None:
            return self.process.pid
        pf = self._pid_file()
        if pf.exists():
            try:
                pid = int(pf.read_text().strip())
                os.kill(pid, 0)
                return pid
            except Exception:
                try:
                    pf.unlink(missing_ok=True)
                except Exception:
                    pass
        return None

    def _restore_gnome_bg_if_needed(self) -> None:
        cache_dir = Path.home() / ".cache" / "live-wallpaper-widgets"
        backup_json = cache_dir / "gnome_bg_backup.json"
        if backup_json.exists() and self._running_daemon_pid() is None:
            try:
                obj = json.loads(backup_json.read_text())
                for k in ("picture-options", "picture-uri", "picture-uri-dark"):
                    v = str(obj.get(k, "")).strip().strip("'")
                    if v:
                        subprocess.run(["gsettings", "set", "org.gnome.desktop.background", k, v], check=False)
            except Exception:
                pass
            backup_json.unlink(missing_ok=True)
            return
        backup = cache_dir / "gnome_bg_backup.txt"
        if backup.exists() and self._running_daemon_pid() is None:
            prev = "zoom"
            try:
                val = backup.read_text().strip().strip("'")
                if val and val != "none":
                    prev = val
            except Exception:
                pass
            subprocess.run(["gsettings", "set", "org.gnome.desktop.background", "picture-options", prev], check=False)
            backup.unlink(missing_ok=True)

    def _sync_autostart_desktop(self, enabled: bool) -> None:
        autostart_dir = Path.home() / ".config" / "autostart"
        desktop_file = autostart_dir / "live-wallpaper-widgets.desktop"
        if enabled:
            autostart_dir.mkdir(parents=True, exist_ok=True)
            desktop_file.write_text(
                "[Desktop Entry]\n"
                "Type=Application\n"
                "Name=Perfect Desktop\n"
                "Comment=Live Wallpaper, Terminal Backgrounds & Desktop Widgets\n"
                f'Exec="{self.binary_path}" --config "{self.config_path}"\n'
                "X-GNOME-Autostart-enabled=true\n"
                "Hidden=false\n"
            )
        else:
            desktop_file.unlink(missing_ok=True)

    def on_start_clicked(self, _btn: Gtk.Button) -> None:
        self._write_config()
        self._stop_process()
        if not self.binary_path.exists():
            self.status_label.set_text("Binary not found — run ./linux/install.sh")
            return
        self.process = subprocess.Popen(
            [str(self.binary_path), "--config", str(self.config_path)],
            start_new_session=True,
        )
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  Running (PID {self.process.pid})")

    def on_stop_clicked(self, _btn: Gtk.Button) -> None:
        self._stop_process()
        self._restore_gnome_bg_if_needed()
        self.status_label.set_text(f"Profile: {self.config_path.name}  |  Stopped")

    def _stop_process(self) -> None:
        if self.process and self.process.poll() is None:
            self.process.send_signal(signal.SIGTERM)
            try:
                self.process.wait(timeout=2)
            except subprocess.TimeoutExpired:
                self.process.kill()
        else:
            pid = self._running_daemon_pid()
            if pid is not None:
                try:
                    os.kill(pid, signal.SIGTERM)
                except ProcessLookupError:
                    pass
        self.process = None
        self._pid_file().unlink(missing_ok=True)

    def _poll_process_status(self) -> bool:
        if self.process is not None and self.process.poll() is not None:
            code = self.process.returncode; self.process = None
            self._restore_gnome_bg_if_needed()
            self.status_label.set_text(f"Profile: {self.config_path.name}  |  Exited ({code})")
        else:
            pid = self._running_daemon_pid()
            if pid is not None and self.process is None:
                self.status_label.set_text(f"Profile: {self.config_path.name}  |  Running in Background (PID {pid})")
        return True

    def on_destroy(self, _win: Gtk.Window) -> None:
        if not self.keep_alive_switch.get_active():
            self._stop_process()
            self._restore_gnome_bg_if_needed()
        Gtk.main_quit()


def main() -> int:
    parser = argparse.ArgumentParser(description="Live Wallpaper Widgets v2.0.0 Studio")
    parser.add_argument("-c", "--config", type=Path, default=None)
    parser.add_argument("-b", "--binary", type=Path, default=DEFAULT_BINARY_PATH)
    args = parser.parse_args()

    cfg = args.config
    if cfg is None and LAST_PROFILE_STATE.exists():
        try:
            p = Path(json.loads(LAST_PROFILE_STATE.read_text(encoding="utf-8")).get("last_profile", ""))
            if p.exists(): cfg = p
        except Exception:  # noqa: BLE001
            pass
    win = CompanionWindow(cfg or DEFAULT_CONFIG_PATH, args.binary)
    win.show_all()
    win._refresh_ws_visibility()
    Gtk.main()
    return 0


if __name__ == "__main__":
    sys.exit(main())
