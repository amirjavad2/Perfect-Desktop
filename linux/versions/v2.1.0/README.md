# v2.1.0 — Changes & Bug Fixes

## Changes
- **Wallpaper Switch Transition:** Added fade-to-black -> swap -> fade-from-black transition (`transition_enabled`, `transition_duration_ms`).
- **Separate Detailed Hardware Widgets (`cpu`, `ram`, `gpu`):**
  - **CPU:** Model name, total usage %, thread count, per-core usage bars, frequency (GHz), package temp (°C), and load average.
  - **RAM:** Usage %, used/total GB, available GB, cached+buffers GB, and swap usage/bar.
  - **GPU:** Model name, core usage %, VRAM %, VRAM used/total (GB/MB), temp (°C), fan speed %, power draw (W), and core/memory clocks (MHz) via `nvidia-smi` and AMD/Intel `sysfs`.
  - Added **Hardware Metrics** tab to toggle every metric individually, plus **Apply Style to All HW (CPU/RAM/GPU)** to style all three identically or customize each separately.
- **Lightning FX Target:** Restricted Lightning Arcs to `text_fx` and `bar_fx` (removed from `box_fx`).

## Bug Fixes
- **Reset Auto-Switch Timer on Skip:** Skipping a wallpaper with `Ctrl+Alt+N` now resets the wallpaper change countdown timer.
- **Stuck Wallpapers & Unwanted Unzoom/Move:** Drained `mpv_wait_event` (`MPV_EVENT_FILE_LOADED`, `MPV_EVENT_VIDEO_RECONFIG`) and moved media swap + scaling inside the black transition midpoint so wallpapers no longer get stuck or visibly snap/unzoom before switching.
- **Video Rendering Under Effects & Live Contrast:** Restricted high-FPS `grabFramebuffer()` readback strictly to `parallax` mode; normal/static wallpapers and videos now sample once on wallpaper change with a smooth cross-fade transition, eliminating video stutter under effects.
- **Quote & Task Fonts:** Made Quote and Task widgets universally use the configured widget font family and size (with `QFontDatabase` resolution and GTK font-button sync).
- **Download/Upload Speed Fix & Adapter Selection:** Fixed `/proc/net/dev` reading (`readAll().split('\n')` instead of `atEnd()`), added per-interface speed tracking, and added `/sys/class/net/` adapter & VPN tunnel selection (`selected_interfaces`).
- **Net-Guard Layers Mode:** Added `"layers"` mode with Red/Yellow/Green status lights, ping (ms), and selectable Network Adapter / VPN detail columns.
- **Font, Chromatic RGB Split & Adaptive Contrast Fixes:** Fixed `QPainter::save()/restore()` state leaks in `EffectRenderer` (preventing text from turning black), added `sub_font_family`/`sub_font_size` for Quote Author & Tasks Title, applied Chromatic RGB Split to wrapped text (Quote body), disabled Chromatic RGB Split when adaptive contrast switches text off primary white, and ensured `setFamilies({fam, "Sans"})` resolves fonts reliably.
- **Switching Transition Sync:** Held the black transition curtain (`transitionStage_ == 2`) until `mpv` both emits `MPV_EVENT_FILE_LOADED`/`MPV_EVENT_VIDEO_RECONFIG` AND renders its first frame in `paintGL()`.
- **Fading Neon Halo on Bars & Rings:** Replaced single-step neon border on bars, LED segments, and circular rings with a 4–5 step smooth fading glow halo.
- **Lightning FX on Bars & Rings:** Added animated jagged electric lightning arcs (`drawBar`, `drawRing`) when `bar_fx.lightning_enabled` is active.
- **Multi-Stop & Full-Bar Static Gradient Reveal:** Added `gradient_colors` (multi-stop support + `+ Color` picker) and `gradient_full_span` so filled bar/ring percentages reveal that exact slice of the full gradient instead of stretching it.
- **Excel-Style Net-Guard Matrix:** Upgraded `"layers"` mode to a grid table (`Network | Ethernet | Wi-Fi | VPN` x `Local Net | National | Fully Open`) with per-interface `ping -I` checks, subtle cell borders, ping between text and status light, and Red/Yellow/Green lights in front.
- **Exact Font Selection & Legacy Bar Spacing:** Removed `"Sans"` fallback from `makeFont()` so exact user-selected fonts apply cleanly to Quote/Tasks, and added vertical spacing between text and bars in the legacy System Stats widget.
- **Exact Font Face Selection (`font_style`, `sub_font_style`):** Preserved exact Pango font style/weight/slant (`Bold`, `Light`, `Condensed Italic`, etc.) from `Gtk.FontButton` and resolved exact font faces in Qt via `QFontDatabase::font(family, style, pointSize)` + `setStyleName()`.
- **Neon Follows Gradient (`neon_follow_gradient`):** Added `"Follow Gradient"` toggle to Bar/Ring Neon FX so the fading neon halo follows the multi-stop gradient colors.
- **Customizable Popups:** Added `hotkey_sheet_popup` and `net_peek_popup` (`WidgetStyleConfig`) to `WidgetSettings`, rendered via `EffectRenderer` and editable in the Widgets Studio selector.
- **Customizable Global Hotkeys:** Added `hotkeys` config map, dynamic X11 `XGrabKey`/`XUngrabKey` binding parser (`Ctrl+Alt+...`, `Super+Shift+...`, etc.) with live reload, and a **Hotkeys** tab in the Studio with `"Record..."` key capture.
- **Background Daemon & Stay-Alive Mode:** Added PID file (`/tmp/live-wallpaper-widgets-<uid>.pid`), detached `start_new_session=True` launch, and `"Keep Wallpaper Running When Settings Closed"` toggle so closing Studio keeps the wallpaper running and reopening Studio reconnects with Live Desktop Sync.
- **Start on Login (Autostart):** Added `"Start Wallpaper Automatically on Login"` toggle managing `~/.config/autostart/live-wallpaper-widgets.desktop`.
- **GNOME Background Disable & Auto-Restore:** Added `"Disable GNOME Background While Active"` (`disable_gnome_bg`) which backs up `org.gnome.desktop.background picture-options` to `~/.cache/live-wallpaper-widgets/gnome_bg_backup.txt`, sets it to `none` while active, and restores the original setting on clean exit (`~WallpaperWindow()`, `SIGTERM`/`SIGINT`/`SIGHUP`), Stop button, or crash recovery.
- **Multi-DE Installer:** Updated `install.sh` with per-DE detection & guidance (GNOME Xorg/Wayland, KDE X11/Wayland, XFCE, Cinnamon, MATE, LXQt/LXDE, i3/bspwm/awesome, Hyprland/Sway/River) and explicit `[y/N]` permission prompts before updating sources, installing packages, adding user to `input` group, building, or creating a menu launcher.
