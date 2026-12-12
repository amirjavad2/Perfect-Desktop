# Version Control Log - Live Wallpaper Widgets (Linux)

## Project: Live Wallpaper Widgets (Linux Edition)
**Created:** 2026-12-11
**Primary Dev Target:** GNOME on Xorg (X11)
**Target Scope:** All Linux Desktops (X11 & Wayland via installer adapters)
**Language / Stack:** C++ (Qt6, libmpv, QTermWidget/VTE, X11/Wayland/evdev) + Python (CLI/UI, playlist/shuffle logic, 2048 & custom scripts)
**Architecture:** Portable Core + Thin Platform/DE Adapters

---

## v0.1.0 - Architecture & Phased Build Plan (2026-12-11)
- Initialized `linux/` workspace for the Linux-native implementation.
- Defined portable C++/Python split and thin OS/DE adapter architecture.
- Prioritized **GNOME on Xorg** (`_NET_WM_WINDOW_TYPE_DESKTOP` + EWMH `_NET_CURRENT_DESKTOP`) as the first working target before expanding adapters to Wayland/other DEs.

### Phased Build Plan

#### Phase 0: Installer & Desktop Environment Detection (`install.sh`)
- Detect `XDG_SESSION_TYPE` (`x11` vs `wayland`) and `XDG_CURRENT_DESKTOP`.
- Install/verify dependencies (`qt6`, `mpv`/`libmpv`, `python3`, terminal widget library, `evdev` permissions).
- Configure DE-specific adapters (X11 desktop window type first for GNOME on Xorg; `wlr-layer-shell` for Hyprland/Sway/KDE; GNOME Shell extension for GNOME Wayland).

#### Phase 1: Core Background Window & Media Engine (GNOME on Xorg first)
- C++ Qt6 background surface attached below desktop icons/windows (`_NET_WM_WINDOW_TYPE_DESKTOP`).
- Recursive folder scanner for images (`.png`, `.jpg`, `.webp`, `.gif`) and videos (`.mp4`, `.mkv`, `.webm`).
- Hardware-accelerated video playback via `libmpv`.
- Shuffle engine (shuffle media files and mix with terminal/widget scenes) + visibility/battery gate when covered by fullscreen apps.

#### Phase 2: Embedded Interactive Terminal (PTY)
- PTY-backed terminal widget embedded in the background canvas.
- Launch `cmatrix`, `btop++`, or `python3 2048.py` per scene.
- Auto-restart watchdog for `2048` on Game Over / process exit.

#### Phase 3: Per-Workspace Background Manager
- EWMH `_NET_CURRENT_DESKTOP` watcher for X11 (GNOME on Xorg), plus IPC/D-Bus adapters for Hyprland, Sway, KDE, and GNOME Wayland.
- Workspace rule engine (e.g., WS 1 → `btop++`, WS 2 → `2048`, WS 3+ → random folder media).

#### Phase 4: Global Input & 2048 Control
- Targeted input when desktop is focused + optional `evdev` global input daemon (`/dev/input/event*`) for mouse/keyboard control of `2048`.
- Global safety toggle hotkey to enable/disable global game input.

#### Phase 5: Companion App & Cross-Platform Portability
- Python/Qt companion UI for managing workspace rules, media folders, shuffle intervals, and scene previews.
- Keep X11/Wayland/`evdev` behind clean C++ interfaces for future Windows (`WorkerW`) and macOS (`NSWindow`) adapters.

---

## v0.2.0 - Phase 0 & Phase 1: Installer, GNOME on Xorg Desktop Window & Media Engine (2026-12-11)
- Created `install.sh` with session/DE/package-manager detection (`apt`, `dnf`, `pacman`, `zypper`), GNOME on Xorg guidance, `--check`, `--with-evdev`, and `--no-build` flags.
- Created `CMakeLists.txt` (C++20, Qt6 Core/Gui/Widgets/OpenGLWidgets, `libmpv`, `libX11`).
- Implemented portable core: `Config` (`default_config.json` loader), `MediaScanner` (recursive image/video folder scan + shuffle), and `PlatformAdapter` interface.
- Implemented `X11Adapter` (`_NET_WM_WINDOW_TYPE_DESKTOP`, `_NET_WM_STATE_BELOW`/`STICKY`/`SKIP_TASKBAR`/`SKIP_PAGER`, EWMH `_NET_CURRENT_DESKTOP`, and fullscreen visibility check).
- Implemented `WallpaperWindow` (`QOpenGLWidget` + `libmpv` hardware-accelerated rendering, shuffle timer, fullscreen pause gate) and `main.cpp`.
- Implemented `python/media_manager.py` CLI for folder scanning and shuffling.
- Verified `./install.sh --check` and `python3 python/media_manager.py --help`. Full C++ build requires running `./install.sh` to install `cmake`, `pkg-config`, Qt6, `libmpv-dev`, and `libx11-dev`.
- **Update (v0.2.1):** Confirmed `live_wallpaper_widgets` binary built cleanly and `2048.py` is present in the project root. Updated `install.sh` to prompt before running `apt-get update` and ask whether to continue if `apt-get update` fails.

---

## v0.3.0 - Phase 2: Embedded PTY Terminal & Auto-Restart Watchdog (2026-12-11)
- Implemented `PtyProcess` (`core/include/PtyProcess.hpp`, `core/src/PtyProcess.cpp`) using `forkpty()` + `QSocketNotifier` for non-blocking interactive CLI execution (`TERM=xterm-256color`, `COLORTERM=truecolor`).
- Implemented `TerminalWidget` (`src/TerminalWidget.hpp`, `src/TerminalWidget.cpp`) with UTF-8 + ANSI/VT100/256-color/TrueColor rendering, alternate screen buffer (`?1049h/l`), keyboard dispatch, optional `--mouse-arrows` translation, and configurable `--auto-restart` watchdog (restarts on process exit or trigger text like `GAME OVER`).
- Integrated `--mode terminal`, `--cmd`, `--auto-restart`, `--restart-on`, and `--mouse-arrows` into `AppConfig`, `WallpaperWindow`, and `main.cpp`.
- Built and verified (`[100%] Built target live_wallpaper_widgets`, `QT_QPA_PLATFORM=offscreen --help`).
- **Update (`v0.5.1`):** Added X11 `XGrabKey` global hotkeys in `X11Adapter` (works immediately on GNOME on Xorg without `input` group permissions): `Ctrl+Alt+G` (toggle game input), `Ctrl+Alt+N` (next wallpaper), `Ctrl+Alt+P` (pause/resume), plus an on-screen OSD badge in `WallpaperWindow`.

---

## v0.4.0 - Phase 3: Per-Workspace Background Manager (2026-12-11)
- Added `WorkspaceScene` and `workspaces` rule parsing (`"0"`, `"1"`, ..., `"default"`) to `Config.hpp`/`Config.cpp`.
- Updated `config/default_config.json` with per-workspace example rules (Workspace 0 → `btop`, Workspace 1 → `2048.py` with auto-restart & mouse-to-arrows, Workspace 2+/default → shuffled `~/Pictures`).
- Added `workspaceTimer_` and `applyScene()` in `WallpaperWindow` to watch `X11Adapter::currentWorkspace()` (`_NET_CURRENT_DESKTOP`) and switch seamlessly between `media` and `terminal` scenes.
- Built and verified (`[100%] Built target live_wallpaper_widgets`, `QT_QPA_PLATFORM=offscreen --help`).
- **Update (`v0.5.1`):** Added X11 `XGrabKey` global hotkeys in `X11Adapter` (works immediately on GNOME on Xorg without `input` group permissions): `Ctrl+Alt+G` (toggle game input), `Ctrl+Alt+N` (next wallpaper), `Ctrl+Alt+P` (pause/resume), plus an on-screen OSD badge in `WallpaperWindow`.
- **Update (`v0.4.1`):** Extended workspace support to **10 workspaces (`0`–`9`)**, added `workspace_mode` (`same`, `shuffle_on_switch`, `per_workspace`) + `--workspace-mode` CLI flag, and structured all settings as GUI-ready toggles/controls.

---

## v0.5.0 - Phase 4: Global evdev Input & Safety Toggle (2026-12-11)
- Implemented `EvdevInputMonitor` (`platform/linux_evdev/EvdevInputMonitor.hpp`, `EvdevInputMonitor.cpp`) reading `/dev/input/event*` asynchronously via `QSocketNotifier`.
- Built-in safety toggle hotkey **`Super + Shift + G`** turns global game input ON/OFF so normal typing isn't hijacked.
- Translates arrow keys, WASD, mouse movement (`REL_X`/`REL_Y`), and left/right clicks into terminal arrow sequences (`\x1b[A/B/C/D`) when active.
- Integrated `global_input`, `global_input_start_active`, and `--global-input` into `AppConfig`, `WallpaperWindow`, `main.cpp`, and `default_config.json`.
- Built and verified (`[100%] Built target live_wallpaper_widgets`, `QT_QPA_PLATFORM=offscreen --help`).
- **Update (`v0.5.1`):** Added X11 `XGrabKey` global hotkeys in `X11Adapter` (works immediately on GNOME on Xorg without `input` group permissions): `Ctrl+Alt+G` (toggle game input), `Ctrl+Alt+N` (next wallpaper), `Ctrl+Alt+P` (pause/resume), plus an on-screen OSD badge in `WallpaperWindow`.

---

## v1.0.0 - Phase 5: Companion GUI & Release-Ready Linux MVP (2026-12-11)
- Implemented `python/companion_gui.py` (GTK 3 Control Center) with:
  - **General & Features Tab:** Workspace mode (`per_workspace`, `shuffle_on_switch`, `same`), default media folder picker, shuffle toggle & interval, recursive scan, fullscreen pause gate, video mute, terminal opacity slider, global `evdev` input toggles, and hotkey reference.
  - **Workspaces (0–9) Tab:** Per-workspace scene editor (`media` vs `terminal`), folder picker, quick presets (`btop`, `2048.py`, `cmatrix`), auto-restart trigger settings, and mouse-to-arrows toggle.
  - **Process Management:** Save Config, Start/Restart, and Stop buttons managing `live_wallpaper_widgets`.
- Verified `python3 -m py_compile` and `--help`. All 5 Linux MVP phases are complete.
- **Update (`v1.0.1`):** Added Dark Mode (default ON + toggle), `Load Profile...` / `Save As...` profile management, removed `Auto-Restart`/`Trigger Text` from GUI, scoped `Mouse-to-Arrows` strictly to `2048`, added `adopt_workspace_mode` per workspace, multi-folder media lists, per-workspace `single`/`multi` (ordered or shuffled) media selection, `terminal_only` & `color`/gradient scene types, and a **Keyword Wallpaper Downloader** tab with `? Guide & Examples` popup.
- **Update (`v1.0.2`):** Renamed tab to **Wallpaper Downloader**; added periodic auto-download schedule, `.downloaded_ids.json` deduplication (never downloads duplicates), aspect-ratio checkboxes (`16:9`, `16:10`, `21:9`, `4:3`, `3:2` with ±12% close-match tolerance) + fallback orientation filter (`Horizontal`/`Vertical`/`Any`); added `scale_mode` (`fill`/`fit`/`stretch`/`center`) to C++ backend & GUI; added `Reset All` + per-section Reset buttons (`Reset General`, `Reset This Workspace`, `Reset Downloader`).
- **Update (`v1.0.3`):** Added Downloader period unit selector (`Minutes`, `Hours`, `Days`, `Weeks`, `Months`); added `use_general_folders` + `use_workspace_folders` checkboxes per workspace so each workspace can pull from General, itself, or both; added 3 new scaling modes (`smart_center`, `parallax`, `collage`) in `WallpaperWindow` & GUI.
- **Update (`v1.0.4`):** Upgraded `parallax` with smooth lerp interpolation (`16ms`), separate small/equal/big movement & zoom parameters, and blank-edge clamping (`parallax_allow_blank`, `%` or `px` limit); fixed `collage` tile seams with exact `downscale-big` rect math and 1px overlap so surrounding photos touch seamlessly.
- **Update (`v1.0.5`):** Fixed `collage` RGB/BGR channel swap via `Format_RGBA8888`; fixed `parallax` zoom math (`pow(2.0, zoom)`) & aspect-ratio handling so near-screen images never show blank sides; added `parallax_easing` (`ease_out`, `ease_in`, `linear`); added **Edge Color Fade to Black** (`edge_fade_enabled`, `edge_fade_size_px`) and **Mirror Edges + Fade to Black** (`edge_mirror_enabled`, `edge_mirror_fade_px`, `edge_mirror_opacity`) starting where the picture ends.
- **Update (`v1.0.6`):** Moved collage/edge-fade/mirror rendering out of `paintGL()` into a dedicated `EdgeOverlayWidget` so `libmpv` video OpenGL state is never corrupted; added 4-corner point mirroring (`mirrored(true, true)`) + `QRadialGradient` round corner fades; persisted Wallpaper Downloader settings in profile JSON; protected `default_config.json` (prompts for a new profile name on Save); added `.last_profile.json` so the active profile automatically reloads on next launch.

## v1.1.0 - Phase 6: Quotes & Desktop Widgets + Parallax Moving Edges (2026-12-11)
- Updated `EdgeOverlayWidget` + `updateParallax()` so edge fade and mirrored edges move in lockstep with small pictures during `parallax` panning.
- Created offline curated quotes database (`config/quotes.json`) + custom user quotes support.
- Implemented `WidgetOverlay` (`src/WidgetOverlay.hpp`, `src/WidgetOverlay.cpp`) rendering translucent glass cards for **Clock & Date** (12h/24h), **System Stats** (live CPU % & RAM from `/proc/stat` & `/proc/meminfo`), **Quotes** (auto-rotating, category filter, click-to-skip), and **Task Checklist** (click to toggle done).
- Added **Widgets & Quotes** tab to `python/companion_gui.py` with full toggles, positions, opacity, font size, and custom quotes/tasks editors.

---

## v1.2.0 - Phase 7: Universal Widget Customization, Visual Redesign & Adaptive Weekday (2026-12-11)
- Added `WidgetStyleConfig` (`enabled`, `x`, `y`, `pos_unit`, `width`, `height`, `font_family`, `font_size`, `text_color`, `bg_color`, `bg_alpha`, `border_color`, `border_alpha`, `border_thickness`, `corner_radius`) in `Config.hpp`/`Config.cpp`.
- Split **Time** and **Date** into independent widgets; added **Conky-style Weekday Widget** with automatic background-luminance contrast adaptation (`setBackgroundLuminance`).
- Updated **Quotes**: removed quotation marks, added `click_to_skip` toggle, added global **`Ctrl + Alt + Q`** skip-quote hotkey in `X11Adapter`/`WallpaperWindow`, and added **Fetch Online Quotes** (`dummyjson.com/quotes`) in `companion_gui.py`.
- Enforced uniform, thin `14x14` checkboxes across the entire Companion GUI via GTK `CssProvider`.
- **Update (`v1.2.1`):** Replaced font text entry with `Gtk.FontButton` (installed system font browser), added `word_spacing` per widget, added `adaptive_color` (background-dependent text color) checkbox to **every** widget, and displayed quote category next to the author (`— Author · category`).

---

## v1.3.0 - Phase 8: Universal Effects, GPU Stats, Net-Guard, 30fps Focused Contrast & Hotkey Overlays (2026-12-12)
- Added **`30fps Live Contrast (Desktop Focused)`** (`live_contrast_high_fps` + `X11Adapter::isDesktopFocused()`) so 30fps GPU readback only runs when the desktop is focused.
- Added universal **`visual_effect`** (`none`, `glass`, `neon`, `water`), **`display_style`** (`box`, `bar`, `ring`), and **`accent_color`** across all widgets.
- Added **GPU** monitoring (`/sys/class/drm/card*/device/gpu_busy_percent`) alongside CPU & RAM with Text Box, Progress Bars, and Circular Rings.
- Added **Net-Guard** widget (VPN/tunnel interface check `tun*`/`wg*`/`ppp*`/`proton*`/`nord*` + TCP reachability classification) and **Network Speed** widget (`/proc/net/dev` DL/UL).
- Added global hotkeys in `X11Adapter` / `WidgetOverlay`: **`Ctrl+Alt+S`** (peek Net-Guard & Speed), **`Ctrl+Alt+H`** (Hotkey Cheat Sheet overlay), **`Ctrl+Alt+J`** (select next task), **`Ctrl+Alt+K`** (toggle selected task).
- **Update (`v1.3.1`):** Added `live_contrast_fps` (`0`, `30`, `60`, `90`, `120`, `144` FPS when desktop focused); fixed `/proc/meminfo` (`readAll()`) + added async `nvidia-smi` GPU %; upgraded animated effects (`neon`, `water` waves/caustics, `lightning`, `glass`, `led_bar` green→yellow→red segments) with `effect_target`, `text_effect`, and customizable bar/ring thickness/segments; added `ping_list` Net-Guard style; moved `Ctrl+Alt+S` (timed 5s corner popup) & `Ctrl+Alt+H` (hold-to-show via `XQueryKeymap`) to top-level `ScreenPeekWindow` above all apps.
- **Snapshot & Research (2026-12-12):** Archived `v1.3.1` into `linux/versions/v1.3.1/` with `README.md` (changes & bug fixes only); compiled 20 widget apps + 20 visual effect libraries/sites and `v2.0.0` UI/UX architecture in `linux/RESEARCH_UI_EFFECTS.md`. No existing code modified.

## v2.0.0 - Studio UI, Stackable Multi-FX Engine & Live Desktop Sync (2026-12-12)
- Extracted all rendering effects into modular `EffectRenderer` (`src/EffectRenderer.hpp`, `src/EffectRenderer.cpp`) with independent `EffectStack` configs for `box_fx`, `text_fx`, and `bar_fx`.
- Added **real frosted glass blur** (backdrop blur from live `bgSample_` + specular top highlight), **true vector glyph Neon Glow** (`QPainterPath::addText()`), **Animated Water Waves**, **Lightning Arcs**, **Drop Shadow**, **Vector Outline**, **Angled Gradient**, and **Chromatic RGB Split**.
- Added **Live Desktop Sync** (`QFileSystemWatcher` + 60ms debounce in `WallpaperWindow`) so every slider, color, font, and checkbox change updates the desktop immediately without restarting.
- Rebuilt `python/companion_gui.py` into a **Sidebar Studio** (`Gtk.StackSidebar`) with 5 clean sections and 5 widget sub-tabs (`Position & Box`, `Box FX`, `Text & Text FX`, `Bars & Rings FX`, `Widget Options`) using stackable checkboxes.
- Archived into `linux/versions/v2.0.0/` with dedicated `README.md`.

---

## Upcoming Planned Phases

### `v1.4.0` - Phase 9: Weekly Planner & Today's Routine
- **Weekly Planner & Today's Routine:** Recurring classes/meetings + one-time events with **day-before reminders**.
- *(Deferred to Post-Android)*: Gmail / Google Calendar cross-device sync (PC, laptop, phone).
- `v0.4.0`: Phase 3 — Per-workspace background switching (EWMH + adapters)
- `v0.5.0`: Phase 4 — Global `evdev` input + safety toggle
- `v1.0.0`: Phase 5 — Companion UI, multi-DE installer polish, release-ready Linux MVP


---

## v2.1.0 - Transitions, Video & Render Optimization, Separate CPU/RAM/GPU Widgets (2026-12-12)
- **Wallpaper Switch Transition:** Added smooth fade-to-black -> swap media -> fade-from-black transition (`transition_enabled`, `transition_duration_ms`).
- **Timer Reset & Stability Fixes:** Reset `shuffleTimer_` when skipping wallpapers via hotkey; added `mpv_wait_event` event pumping (`MPV_EVENT_FILE_LOADED` / `MPV_EVENT_VIDEO_RECONFIG`) and swapped media only behind the black transition curtain so wallpapers never stick, snap/unzoom, or mismatch `EdgeOverlayWidget`.
- **Video & Live Contrast Performance:** Restricted continuous `grabFramebuffer()` GPU readback to `parallax` mode only; non-parallax images/videos sample once on wallpaper change with smooth cross-fade in `WidgetOverlay` so videos render smoothly under effects.
- **Lightning FX Scope:** Moved Lightning FX exclusively to `text_fx` and `bar_fx` (removed from `box_fx`).
- **Separate CPU / RAM / GPU Widgets:** Split hardware monitoring into independent `cpu`, `ram`, and `gpu` widgets with per-metric enable/disable toggles (`cpu_options`, `ram_options`, `gpu_options`: model, per-core bars, frequency, temp, load avg, swap, VRAM %/GB, fan, power, clocks) and a one-click **Apply Style to All HW (CPU/RAM/GPU)** sync option.
- **Quotes & Tasks Font Fix:** Standardized Quotes and Tasks to universally apply the configured widget font family and size (with `QFontDatabase` matching and GTK font-button sync).
