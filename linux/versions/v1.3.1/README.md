# v1.3.1 — Changes & Bug Fixes

## Changes
- Added **Live Contrast FPS** selector (`Off / Slow`, `30`, `60`, `90`, `120`, `144` FPS) running high-FPS framebuffer readback only when the desktop is focused (`X11Adapter::isDesktopFocused()`).
- Added **Effect Target** (`all`, `box`, `text`, `bar_ring`), **Text Effect** (`none`, `shadow`, `outline`, `neon_glow`), and **LED Segmented Bar** (`led_bar` green → yellow → red) with customizable `bar_segments`, `bar_thickness`, and `ring_thickness`.
- Added **Water** (animated multi-wave surface), **Lightning** (animated electric arcs), **Glass**, and **Neon** visual effects.
- Added **Net-Guard `ping_list`** style showing live latencies (`Local`, `Filtered / DNS`, `Full Open`, `VPN`).
- Added **`ScreenPeekWindow`** (always-on-top floating window above all apps) for **`Ctrl+Alt+S`** (timed corner Net-Guard & Speed peek, customizable duration/corner) and **`Ctrl+Alt+H`** (hold-to-show Hotkey Cheat Sheet via `XQueryKeymap`).

## Bug Fixes
- Fixed **RAM stats** reading `0 / 0 GB` by switching `/proc/meminfo` from `atEnd()` loop to `readAll()`.
- Fixed **GPU stats** showing `N/A` on NVIDIA systems by adding async `nvidia-smi` polling (`QProcess`) alongside `/sys/class/drm`.
- Fixed **Widget font selection** by using explicit `QFont::setFamily()`, `setPointSize()`, and `setWeight()`.
- Fixed **hotkey overlays** (`Ctrl+Alt+S`, `Ctrl+Alt+H`) being hidden behind open windows by moving them out of the desktop-layer `WallpaperWindow` into a top-level `ScreenPeekWindow`.
