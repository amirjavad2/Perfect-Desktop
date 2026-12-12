# Perfect-Desktop (Linux)

A high-performance C++ (Qt6 + `libmpv` + X11/PTY/`evdev`) & Python (GTK3 Studio) live wallpaper, interactive background terminal, and customizable desktop widget suite for Linux.

## Key Features
- **Video, Image, Solid/Gradient & Interactive Terminal Wallpapers:** Play hardware-accelerated videos (`libmpv`), image folders, solid/gradient backdrops, or live PTY terminals (`btop`, `cmatrix`, `2048.py` with mouse-to-arrows & auto-restart) per workspace (0–9).
- **Scaling & Transitions:** Fill, Fit, Stretch, Center, Smart Center, Collage Fill, Mouse Parallax (smooth easing + edge clamping), Edge Color Fade, Mirror Edges + Round Corner Fade, and Fade-to-Black switching transitions.
- **Stackable Studio FX Engine & Live Desktop Sync:** Real frosted glass backdrop blur, multi-step fading neon glow (optionally following gradients), animated water waves, lightning arcs (text/bars/rings), drop shadow, vector outline, multi-stop gradients (with full-bar static reveal), chromatic RGB split, and Photoshop-style adaptive contrast blending — all updating live on your desktop as you tweak settings.
- **Detailed Desktop Widgets & Popups:** Independent Time, Date, Adaptive Weekday, detailed **CPU / RAM / GPU** monitors (per-metric toggles + shared or individual styling), **Net-Guard Matrix** (Ethernet / Wi-Fi / VPN layers with Red/Yellow/Green lights & ping), **Network Speed** (per-adapter/VPN), **Quotes** (online fetch + custom quotes), **Task Checklist**, and customizable **Hotkey Cheat Sheet** & **Net-Guard Peek** popups.
- **Background Daemon & GNOME Integration:** Stays alive in the background when you close the Studio UI, supports Login Autostart, and automatically disables GNOME's built-in background while active (restoring it cleanly on exit).

---

## One-Command Install

```bash
git clone https://github.com/YOUR_USERNAME/Perfect-Desktop.git && cd Perfect-Desktop && ./linux/install.sh
```

The interactive installer automatically detects your Linux distribution (`apt`, `dnf`, `pacman`, `zypper`) and desktop session (`X11` / `Wayland`), and **asks your permission before every system change**:
- Updating package manager sources
- Installing required packages (`Qt6`, `libmpv`, `libX11`, `GTK3`, `NumPy`, `ping`)
- Adding your user to the `input` group (optional, for background `evdev` game input)
- Building the C++ engine
- Installing the bundled fonts (`Anurati`, `Lato`, `Orbitron`)
- Adding **Perfect Desktop Studio** to your application menu
- Installing terminal commands (`perfect-desktop` / `lww` and `live-wallpaper-widgets`) in `~/.local/bin`

### Dry-Run / Environment Check
```bash
./linux/install.sh --check
```

### Uninstall & Undo Permissions
```bash
./linux/install.sh --uninstall
```
Stops any running background daemon, restores your GNOME desktop background, removes `~/.local/bin` commands, menu/autostart `.desktop` files, build/cache directories, and asks permission to remove your user from the `input` group.

---

## Usage Guide

### 1. Launch the Studio UI
If you installed the terminal commands or menu launcher:
```bash
perfect-desktop
# or: lww
```
Or launch directly from the repo:
```bash
python3 ./linux/python/companion_gui.py
```

1. **Profiles:** Click **Save As...** to create a named profile (your active profile auto-loads on next launch).
2. **Live Desktop Sync:** Toggle **Live Desktop Sync** in the bottom bar so slider/color/font changes appear on your desktop immediately.
3. **Background Stay-Alive & Autostart:** Enable **Keep Wallpaper Running When Settings Closed** and **Start Wallpaper Automatically on Login** in the **Wallpapers & Scaling** tab.
4. **Workspaces (0–9):** Choose `per_workspace`, `shuffle_on_switch`, or `same` mode, and configure each workspace independently (`media`, `terminal`, `terminal_only`, or `color`).
5. **Widgets & Studio FX:** Pick any widget (or popup) from the dropdown, toggle **Enabled**, customize position/size/box/typography/bars/metrics, and bind **Hotkeys** using the **Record...** buttons.

### 2. CLI Mode (Headless / Direct Engine)
```bash
# Run with a config file
live-wallpaper-widgets --config ./linux/config/default_config.json

# Run a folder slideshow
live-wallpaper-widgets --folder ~/Pictures

# Run interactive 2048 terminal wallpaper
live-wallpaper-widgets --terminal --cmd "python3 ./2048.py" --auto-restart --mouse-arrows
```

### 3. Default Global Hotkeys *(customizable in Studio → Widgets → Hotkeys)*
| Hotkey | Action |
| :--- | :--- |
| `Ctrl + Alt + G` | Toggle Game Input (`2048.py`) |
| `Ctrl + Alt + N` | Next Wallpaper (resets auto-switch timer) |
| `Ctrl + Alt + P` | Pause / Resume Wallpaper |
| `Ctrl + Alt + Q` | Next Quote |
| `Ctrl + Alt + S` | Peek Net-Guard & Network Speed |
| `Ctrl + Alt + H` | Hold to view Hotkey Cheat Sheet |
| `Ctrl + Alt + J` / `K` | Select Next Task / Toggle Selected Task |

---

## Linux Desktop Environment Notes
- **GNOME on Xorg (Primary Target):** Fully supported out of the box (`_NET_WM_WINDOW_TYPE_DESKTOP`). Automatically disables `org.gnome.desktop.background` (`picture-options`) while active and restores it on exit.
- **GNOME on Wayland:** Mutter does not implement `wlr-layer-shell`; select **GNOME on Xorg** at the login screen.
- **KDE Plasma / XFCE / Cinnamon / MATE / i3 / bspwm:** Supported on X11; see `./linux/install.sh --check` output for DE-specific desktop-icon or tiling-rule notes.
