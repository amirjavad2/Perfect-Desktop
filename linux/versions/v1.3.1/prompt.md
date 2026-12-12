# Prompt & Requirements Log - Live Wallpaper Widgets (Linux)

## Session: 2026-12-11
**Target Platform:** Linux (All major DEs/compositors; primary dev environment: **GNOME on Xorg**)
**Tech Stack:** C++ / Python (portable core + thin OS/DE adapters)
**Status:** Planning complete — awaiting confirmation to begin Phase 0/1 implementation.

---

### User Requirements Captured from Chat

1. **Linux-First Desktop Application (with Future Portability):**
   - Build the live wallpaper & interactive widget application for **Linux**.
   - Architect it so the core (scenes, widgets, PTY terminal host, media playlist/shuffle, config) is **portable** to other OSes (Windows/macOS) later, with only thin OS-specific adapters for desktop window attachment and global input.

2. **Interactive Terminal on the Desktop Background:**
   - Embed a real PTY-backed terminal on the wallpaper background.
   - Run interactive/animated CLI tools such as `cmatrix`, `btop++`, and custom scripts like a **Python CLI 2048 game**.
   - **2048 & Interactive Control:**
     - Support controlling the game via mouse movement/clicks or keyboard input.
     - Include a safe toggle/scoping mechanism for global input (`evdev`) so normal typing in other apps isn't unintentionally hijacked.
     - **Auto-Restart:** Automatically start a new game after a short delay when Game Over is reached.

3. **Folder-Based Media Backgrounds & Shuffling:**
   - Select any folder containing pictures and/or videos.
   - Any image or video in that folder can be used as the wallpaper background.
   - Support **shuffling** media files, as well as shuffling between media backgrounds and interactive terminal/widget scenes.

4. **Per-Workspace Backgrounds:**
   - Support assigning different backgrounds to different workspaces on Linux desktops.
   - Example configuration:
     - **Workspace 1:** `btop++` terminal
     - **Workspace 2:** Python `2048` game
     - **Workspace 3+:** Random picture or video shuffled from a chosen folder

5. **Support All Linux Desktops via Installation Scripts:**
   - Provide installation scripts (`install.sh`) that detect the session type (`x11` vs `wayland`) and desktop environment/compositor (GNOME, KDE Plasma, Hyprland, Sway, XFCE, i3, etc.) and automatically configure/bypass each environment's limitations (e.g., EWMH desktop window on X11, `wlr-layer-shell` on wlroots/KDE, GNOME Shell extension on GNOME Wayland, `input` group / `udev` rules for `evdev`).
   - **Primary Development Target:** **GNOME on Xorg** (X11).

6. **Installer & Game Asset Updates (2026-12-11):**
   - `2048.py` placed in the project root (`/home/j/Documents/live-wallpaper-widgets/2048.py`) for integration in Phase 2.
   - `install.sh` must prompt the user before running `apt-get update`, and if `apt-get update` fails, ask whether to continue anyway.

7. **GUI-Controllable Feature Architecture & Workspace Modes (2026-12-11):**
   - Support up to **10 workspaces** (`0`–`9`) with independent per-workspace configs.
   - Support **3 workspace modes** (all toggleable in config/future GUI):
     - `same`: Same wallpaper/scene across all workspaces.
     - `shuffle_on_switch`: Automatically shuffle/advance to a new media wallpaper every time the user switches workspaces.
     - `per_workspace`: Assign a dedicated scene (`media`, `btop`, `2048.py`, `cmatrix`, custom command, etc.) to each workspace `0`–`9`.
   - Every feature (`shuffle`, `shuffle_interval_seconds`, `recursive`, `pause_when_covered`, `mute_video`, `terminal_alpha`, `auto_restart`, `restart_delay_ms`, `restart_trigger_text`, `mouse_to_arrows`, `workspace_mode`, per-workspace rules) must be cleanly exposed as an on/off toggle or control for the Phase 5 GUI.

8. **Next-Phase Planning: Universal Widget Customization, Effects, Planner & UI Polish (2026-12-11):**
   - **Universal Per-Widget & Feature Customization:** Applies to **every** widget, feature, and option—exact X/Y position parameters (`px` or `%`), font family, font size, box width/height, background color & opacity, border thickness/color, bars/rings/colors, and visual effects (Glass/frosted blur, Water/ripple, Neon glow, etc.). Complete visual redesign of all widgets.
   - **Separate Date & Time:** Allow Date and Time to be split into independent widgets.
   - **Conky-Style Adaptive Weekday:** Large centered Day-of-Week display with custom font whose color automatically adapts to the wallpaper's background brightness/color for contrast.
   - **Quotes Upgrades:** Remove quotation marks; add option to disable click-to-skip; assign a hotkey to skip quotes; add online quote API sources with many subjects/categories.
   - **Tasks, Weekly Planner & Today's Routine:** Hotkeys to navigate/select and check off tasks; Weekly Planner + Today's Routine for recurring classes/meetings and one-time events with day-before reminders. *(Gmail/Google Calendar cross-device sync is deferred until after the Android version is built.)*
   - **System Stats (CPU, RAM, GPU):** Add GPU stats alongside CPU & RAM, sharing the universal bars, rings, colors, and effects system.
   - **Hold-to-Show Widgets & Hotkey Cheat Sheet:** Hold a hotkey to temporarily display a widget (e.g., Download/Upload network speed), plus a hold/toggle Hotkey List overlay as a quick reminder.
   - **GUI Checkbox Consistency:** Ensure all checkboxes across the Companion GUI use a uniform, thin/compact size.
   - **Transitions:** Smooth transitions when switching wallpapers, switching quotes, and switching the centered day-of-the-week.
   - **Net-Guard Widget:** Pings multiple DNS servers & websites to classify connectivity (`Local Network Only`, `Country/National Intranet`, `Filtered/Sanctioned Internet`, `Full Open Internet`), and checks active VPN/tunnel interfaces (`tun0`, `wg0`, etc.) to verify if VPN is connected and working.
   - **Region-Aware Active Text Contrast & Text Effects:** Add an active per-region contrast mode (alongside the current whole-background mode) so if the top half of the screen is white and bottom is black, text over each region adapts independently (usable on all widgets), plus rich text visual effects (neon glow, outline/stroke, gradient/shimmer, shadow, etc.).
