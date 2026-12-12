# Version Control Log - Live Wallpaper Widgets (Implementation)
## Project: Live Wallpaper Widgets (Android Native)
**Created:** 2026-09-09
**Platform:** Android 8.0+ (API 26+)
**Language:** Kotlin (100%)
**Architecture:** MVVM + Clean Architecture + Repository Pattern

---

## v0.2.0 - Phase 1 Foundation (2026-09-09)
- Project structure initialized (5 modules: wallpaper-service, companion-app, core-data, widget-engine, media-player)
- MVP scope confirmed: 6 foundation items, deferred extensions
- Risk mitigations documented (lifecycle cleanup, frame timing, style caching, touch filtering, privacy options, battery awareness)
- Tech stack: AGP 8.4.0, Kotlin 1.9.22, Room 2.6.1, ExoPlayer 2.19.1, Compose BOM 2024.02.00, Material 3 1.2.1
- Min SDK 26, Target 34, Compile 34, JVM 17

### Clarified Requirements (v0.2.0):
1. **Platform:** Android native live wallpaper (WallpaperService) — confirmed
2. **Tech Stack:** Kotlin + Android SDK (API 26+) — confirmed
3. **MVP Priority:** Tasks/reminders always visible on wallpaper — scoped to home screen
4. **Architecture:** Standalone app (WallpaperService + config Activity) — confirmed
5. **Profiles:** Separate lock screen + home screen profiles — lock screen = static image only
6. **Media:** GIF/video wallpaper support — deferred to Phase 2+
7. **Widgets:** Tasks, system stats (battery, network), quotes — Phase 1: task widget home screen only
8. **Effects:** Full custom CSS-like styling on widgets — Phase 1: preset styles (solid, gradient, glass)
9. **Data:** Room database (offline-first) — confirmed
10. **Quotes:** Offline curated + optional API sources — confirmed, API sync via WorkManager (Phase 2+)

---

## v0.3.0 - Module Initialization (2026-09-09)
- core-data module: AppDatabase + all entities + DAOs + Repository
- widget-engine module: BaseWidget + StyleParser + StyleCompiler (preset styles only)
- wallpaper-service module: WidgetWallpaperService skeleton + WidgetEngine
- companion-app module: MainActivity + Compose shell + basic screens (stub)
- Dependency setup: settings.gradle.kts, libs.versions.toml, root build.gradle.kts

### Module Structure (v0.3.0):
```
live-wallpaper-widgets/
├── settings.gradle.kts
├── build.gradle.kts (root)
├── gradle/libs.versions.toml
├── wallpaper-service/
│   ├── build.gradle.kts
│   └── src/main/...
├── companion-app/
│   ├── build.gradle.kts
│   └── src/main/...
├── core-data/
│   ├── build.gradle.kts
│   └── src/main/...  ← AppDatabase.kt, entities, DAOs, Repository
├── widget-engine/
│   ├── build.gradle.kts
│   └── src/main/...  ← BaseWidget, WidgetStyle, StyleParser, StyleCompiler
└── media-player/
    ├── build.gradle.kts
    └── src/main/...  ← WallpaperMediaPlayer interface (stub)
```

---

## Upcoming Versions:
- v0.3.0: Phase 4 — Final Synthesis & Go/No-Go Decision Matrix (Android specs)
- v0.3.1: Module build files + DI configuration
- v0.4.0: First module implementations (core-data entities + Database)
- v0.5.0: WallpaperService skeleton + Engine
- v0.6.0: Companion app Compose shell + basic screens
- v1.0.0: Release-ready MVP

---

## Linux Edition (`linux/`) — Active Branch (2026-12-11)
- Created `linux/` directory with dedicated [linux/prompt.md](linux/prompt.md) and [linux/vercontroll.md](linux/vercontroll.md).
- **Linux v0.1.0 (Planning):** Defined C++/Python architecture (portable core + thin X11/Wayland/evdev adapters), prioritizing **GNOME on Xorg** first.
- **Linux v0.2.0 (Phase 0 & Phase 1 Complete):** Implemented `install.sh`, `CMakeLists.txt`, portable `Config`/`MediaScanner`/`PlatformAdapter`, `X11Adapter` (`_NET_WM_WINDOW_TYPE_DESKTOP` + EWMH), `WallpaperWindow` (`QOpenGLWidget` + `libmpv` + shuffle + fullscreen pause gate), and `python/media_manager.py`. Verified `--check` and Python CLI; C++ build awaits running `./linux/install.sh` to install system dev packages.
- **Linux v0.3.0 (Phase 2 Complete):** Implemented `PtyProcess` (`forkpty()` + `QSocketNotifier`), `TerminalWidget` (ANSI/VT100/TrueColor renderer, keyboard & `--mouse-arrows` input, `--auto-restart` watchdog for `2048.py` on `GAME OVER`/exit), and integrated `--mode terminal --cmd ...` into `WallpaperWindow`/`main.cpp`. Compiled and verified `--help`.
- **Linux v0.4.0 (Phase 3 Complete):** Implemented `WorkspaceScene` rules in `Config` & `default_config.json` (WS 0 = `btop`, WS 1 = `2048.py`, WS 2+/default = shuffled `~/Pictures`) and live workspace switching in `WallpaperWindow` via `X11Adapter::currentWorkspace()` (`_NET_CURRENT_DESKTOP`).
- **Linux v0.5.0 (Phase 4 Complete):** Implemented `EvdevInputMonitor` (`/dev/input/event*` via `QSocketNotifier`) with `Super+Shift+G` safety toggle, translating arrows/WASD/mouse movement & clicks into terminal input. Integrated `--global-input` and config toggles.
- **Linux v1.0.0 (Phase 5 Complete — Linux MVP Ready):** Implemented `linux/python/companion_gui.py` (GTK 3 Control Center) with full feature toggles, 10-workspace (`0`–`9`) editor, presets (`btop`, `2048.py`, `cmatrix`), and Start/Restart/Stop process management, alongside X11 `XGrabKey` global hotkeys (`Ctrl+Alt+G/N/P`).
- **Linux v1.1.0 (Phase 6 Complete — Quotes & Desktop Widgets):** Implemented `WidgetOverlay` (Clock & Date, live `/proc` CPU/RAM System Stats, rotating offline + custom Quotes, interactive Task Checklist), `quotes.json`, moving parallax edges, and the `Widgets & Quotes` tab in `companion_gui.py`.
- **Linux v1.2.0 (Phase 7 Complete — Universal Widget Customization & Adaptive Weekday):** Added `WidgetStyleConfig` (exact X/Y, size, font, colors, opacity, border thickness), split Time & Date, Conky-style background-adaptive Weekday widget, quote upgrades (no quotes, `click_to_skip` toggle, `Ctrl+Alt+Q` hotkey, online quote fetcher), and uniform thin GUI checkboxes.
- **Linux v1.3.0 (Phase 8 Complete — Effects, GPU, Net-Guard, 30fps Focused Contrast & Hotkey Overlays):** Added `30fps Live Contrast (Desktop Focused)` checkbox (`isDesktopFocused`), universal `glass`/`neon`/`water` effects, `box`/`bar`/`ring` styles, GPU stats, `Net-Guard` (VPN + connectivity level), `Network Speed`, Task hotkeys (`Ctrl+Alt+J/K`), `Ctrl+Alt+S` Net-Peek, and `Ctrl+Alt+H` Hotkey Cheat Sheet.
- **Linux v2.0.0 (Studio UI, Stackable Multi-FX & Live Sync Complete):** Extracted `EffectRenderer` (`box_fx`, `text_fx`, `bar_fx` with real frosted glass blur, vector `QPainterPath` neon/outline/gradient/chromatic, animated water, lightning), added `QFileSystemWatcher` Live Desktop Sync, rebuilt `companion_gui.py` with `Gtk.StackSidebar`, and archived `v1.3.1` & `v2.0.0` into `linux/versions/`.
- *Note:* This root `vercontroll.md` will be updated after each Linux development phase is completed.


---

## v2.1.0 - Linux Transitions, Video Performance & Detailed CPU/RAM/GPU Widgets (2026-12-12)
- Added fade-to-black wallpaper transition, hotkey skip timer reset, `mpv` event draining, and non-parallax single-shot contrast sampling with cross-fade.
- Moved Lightning FX to text & bars only (removed from box).
- Split system stats into independent customizable CPU, RAM, and GPU widgets with per-metric toggles and one-click shared style sync.
- Fixed Quote & Task widget font application.
- Archived snapshot in `linux/versions/v2.1.0/`.
