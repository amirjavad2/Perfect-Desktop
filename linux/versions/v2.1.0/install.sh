#!/usr/bin/env bash
set -euo pipefail

# Live Wallpaper Widgets (Linux) - Multi-DE Environment Detector, Installer & Uninstaller
# Supports: Debian/Ubuntu (apt), Fedora (dnf), Arch (pacman), openSUSE (zypper)
# Usage: ./install.sh [--check] [--with-evdev] [--no-build] [--uninstall|--remove]

CHECK_ONLY=false
WITH_EVDEV=false
NO_BUILD=false
UNINSTALL=false

for arg in "$@"; do
  case "$arg" in
    --check) CHECK_ONLY=true ;;
    --with-evdev) WITH_EVDEV=true ;;
    --no-build) NO_BUILD=true ;;
    --uninstall|--remove) UNINSTALL=true ;;
    -h|--help)
      echo "Usage: $0 [--check] [--with-evdev] [--no-build] [--uninstall|--remove]"
      exit 0
      ;;
    *)
      echo "Unknown option: $arg" >&2
      exit 1
      ;;
  esac
done

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SESSION_TYPE="${XDG_SESSION_TYPE:-unknown}"
DESKTOP_ENV="${XDG_CURRENT_DESKTOP:-unknown}"
DESKTOP_LOWER="$(echo "$DESKTOP_ENV" | tr '[:upper:]' '[:lower:]')"

ask_yes_no() {
  local prompt="$1"
  local default_ans="${2:-n}"
  local reply=""
  if [[ "$default_ans" == "y" ]]; then
    read -r -p "$prompt [Y/n]: " reply
    [[ -z "$reply" || "${reply,,}" == "y" || "${reply,,}" == "yes" ]]
  else
    read -r -p "$prompt [y/N]: " reply
    [[ "${reply,,}" == "y" || "${reply,,}" == "yes" ]]
  fi
}

uninstall_app() {
  echo "=== Live Wallpaper Widgets (Linux) Uninstaller ==="
  local pid_file="/tmp/live-wallpaper-widgets-${UID}.pid"
  if [[ -f "$pid_file" ]]; then
    local pid
    pid="$(cat "$pid_file" 2>/dev/null || true)"
    if [[ -n "$pid" ]] && kill -0 "$pid" 2>/dev/null; then
      echo "Stopping running background wallpaper process (PID $pid)..."
      kill -TERM "$pid" 2>/dev/null || true
      sleep 1
    fi
    rm -f "$pid_file"
  fi

  local bg_backup_json="$HOME/.cache/live-wallpaper-widgets/gnome_bg_backup.json"
  if [[ -f "$bg_backup_json" ]] && command -v gsettings >/dev/null 2>&1; then
    echo "Restoring GNOME desktop background from backup..."
    python3 -c '
import json, subprocess, sys
from pathlib import Path
obj = json.loads(Path(sys.argv[1]).read_text())
for k in ("picture-options", "picture-uri", "picture-uri-dark"):
    v = str(obj.get(k, "")).strip().strip("\x27")
    if v:
        subprocess.run(["gsettings", "set", "org.gnome.desktop.background", k, v], check=False)
' "$bg_backup_json" || true
    rm -f "$bg_backup_json"
  fi
  local bg_backup="$HOME/.cache/live-wallpaper-widgets/gnome_bg_backup.txt"
  if [[ -f "$bg_backup" ]] && command -v gsettings >/dev/null 2>&1; then
    local prev
    prev="$(tr -d "'" < "$bg_backup" | xargs || true)"
    [[ -z "$prev" || "$prev" == "none" ]] && prev="zoom"
    echo "Restoring GNOME desktop background ('picture-options' -> '$prev')..."
    gsettings set org.gnome.desktop.background picture-options "$prev" || true
    rm -f "$bg_backup"
  fi

  local bin_dir="$HOME/.local/bin"
  rm -f "$bin_dir/lww" "$bin_dir/live-wallpaper-widgets" "$bin_dir/perfect-desktop"

  local menu_file="${XDG_DATA_HOME:-$HOME/.local/share}/applications/perfect-desktop.desktop"
  rm -f "$menu_file" "${XDG_DATA_HOME:-$HOME/.local/share}/applications/live-wallpaper-widgets.desktop"

  local autostart_file="${XDG_CONFIG_HOME:-$HOME/.config}/autostart/live-wallpaper-widgets.desktop"
  rm -f "$autostart_file"

  local fonts_dir="${XDG_DATA_HOME:-$HOME/.local/share}/fonts/live-wallpaper-widgets"
  if [[ -d "$fonts_dir" ]]; then
    rm -rf "$fonts_dir"
    command -v fc-cache >/dev/null 2>&1 && fc-cache -f "$HOME/.local/share/fonts" >/dev/null 2>&1 || true
  fi

  rm -rf "$SCRIPT_DIR/build" "$HOME/.cache/live-wallpaper-widgets"
  echo "Removed app binaries, launchers, autostart, bundled fonts, build, and cache."

  if id -nG "$USER" | grep -qw "input"; then
    if ask_yes_no "Undo 'input' group permission ('sudo gpasswd -d $USER input')?" "n"; then
      sudo gpasswd -d "$USER" input
      echo "Removed '$USER' from 'input' group (re-login required to take effect)."
    else
      echo "Kept '$USER' in 'input' group."
    fi
  fi

  echo "Uninstall complete."
  exit 0
}

if [[ "$UNINSTALL" == true ]]; then
  uninstall_app
fi

echo "=== Live Wallpaper Widgets (Linux) Multi-DE Installer ==="
echo "Detected Session Type : $SESSION_TYPE"
echo "Detected Desktop Env  : $DESKTOP_ENV"

detect_pkg_manager() {
  if command -v apt-get >/dev/null 2>&1; then
    echo "apt"
  elif command -v dnf >/dev/null 2>&1; then
    echo "dnf"
  elif command -v pacman >/dev/null 2>&1; then
    echo "pacman"
  elif command -v zypper >/dev/null 2>&1; then
    echo "zypper"
  else
    echo "unknown"
  fi
}

PKG_MGR="$(detect_pkg_manager)"
echo "Detected Package Mgr  : $PKG_MGR"

# Check required tools & libraries
MISSING_TOOLS=()
for cmd in g++ cmake pkg-config python3 ping; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    MISSING_TOOLS+=("$cmd")
  fi
done

if pkg-config --exists Qt6Core Qt6Gui Qt6Widgets Qt6OpenGLWidgets Qt6Network mpv x11 2>/dev/null; then
  LIBS_OK=true
else
  LIBS_OK=false
fi

PY_GTK_OK=true
if ! python3 -c "import gi; gi.require_version('Gtk','3.0'); from gi.repository import Gtk" 2>/dev/null; then
  PY_GTK_OK=false
fi

PY_NUMPY_OK=true
if ! python3 -c "import numpy" 2>/dev/null; then
  PY_NUMPY_OK=false
fi

echo "Missing build/CLI tools : ${MISSING_TOOLS[*]:-none}"
echo "C++ Dev libraries OK    : $LIBS_OK"
echo "Python GTK3 (Studio) OK : $PY_GTK_OK"
echo "Python NumPy (2048) OK  : $PY_NUMPY_OK"

# Desktop-specific adapter guidance & optional checks
configure_desktop_adapter() {
  echo ""
  echo "--- Desktop Environment Analysis & Adapter Notes ---"

  if [[ "$SESSION_TYPE" == "x11" ]]; then
    echo "[Session: X11] Using EWMH _NET_WM_WINDOW_TYPE_DESKTOP + _NET_WM_STATE_BELOW/STICKY."

    if [[ "$DESKTOP_LOWER" == *"gnome"* ]]; then
      echo "[DE: GNOME on Xorg] Primary supported target."
      echo "  - Mutter places _NET_WM_WINDOW_TYPE_DESKTOP below normal windows & Conky."
      if command -v gnome-extensions >/dev/null 2>&1; then
        if gnome-extensions list --enabled 2>/dev/null | grep -qiE "ding|desktop-icons"; then
          echo "  - Note: Desktop Icons (DING) extension is enabled. If icons cover widgets,"
          echo "    you can adjust icon/extension settings in GNOME Extensions."
        fi
      fi
    elif [[ "$DESKTOP_LOWER" == *"kde"* || "$DESKTOP_LOWER" == *"plasma"* ]]; then
      echo "[DE: KDE Plasma on X11]"
      echo "  - KWin supports _NET_WM_WINDOW_TYPE_DESKTOP, but plasmashell also uses DESKTOP type."
      echo "  - If plasmashell covers the live wallpaper, add a KWin Window Rule to keep"
      echo "    'live_wallpaper_widgets' below or disable Plasma's desktop containment."
    elif [[ "$DESKTOP_LOWER" == *"xfce"* ]]; then
      echo "[DE: XFCE on X11]"
      echo "  - xfdesktop renders its own desktop window over _NET_WM_WINDOW_TYPE_DESKTOP."
      echo "  - To show live wallpaper on XFCE, disable xfdesktop's background or use transparent icons."
    elif [[ "$DESKTOP_LOWER" == *"cinnamon"* || "$DESKTOP_LOWER" == *"mate"* ]]; then
      echo "[DE: Cinnamon / MATE on X11]"
      echo "  - nemo-desktop / caja may draw an opaque desktop window over the wallpaper."
      echo "  - Disable 'show-desktop-icons' in dconf/gsettings if the wallpaper is hidden."
    elif [[ "$DESKTOP_LOWER" == *"lxqt"* || "$DESKTOP_LOWER" == *"lxde"* ]]; then
      echo "[DE: LXQt / LXDE on X11]"
      echo "  - pcmanfm-qt / pcmanfm manages desktop icons; ensure it does not cover DESKTOP windows."
    elif [[ "$DESKTOP_LOWER" == *"i3"* || "$DESKTOP_LOWER" == *"bspwm"* || "$DESKTOP_LOWER" == *"awesome"* || "$DESKTOP_LOWER" == *"sway"* ]]; then
      echo "[WM: Tiling X11 ($DESKTOP_ENV)]"
      echo "  - Ensure your WM config does not tile 'desktop' windows (e.g. i3: for_window [window_type=\"desktop\"] floating enable)."
    else
      echo "[DE: Generic X11 ($DESKTOP_ENV)] Using standard EWMH X11 desktop window adapter."
    fi

  elif [[ "$SESSION_TYPE" == "wayland" ]]; then
    if [[ "$DESKTOP_LOWER" == *"gnome"* ]]; then
      echo "[DE: GNOME on Wayland]"
      echo "  - Mutter on Wayland does NOT support wlr-layer-shell."
      echo "  - Recommended: Log into 'GNOME on Xorg' at the login screen for full X11 support,"
      echo "    or wait for the upcoming GNOME Shell Wayland companion extension."
    elif [[ "$DESKTOP_LOWER" == *"hyprland"* || "$DESKTOP_LOWER" == *"sway"* || "$DESKTOP_LOWER" == *"river"* || "$DESKTOP_LOWER" == *"wayfire"* ]]; then
      echo "[DE: wlroots Wayland ($DESKTOP_ENV)]"
      echo "  - Requires wlr-layer-shell (background layer) + qt6-wayland."
      echo "  - Currently runs via XWayland fallback until native wlr-layer-shell adapter is enabled."
    elif [[ "$DESKTOP_LOWER" == *"kde"* || "$DESKTOP_LOWER" == *"plasma"* ]]; then
      echo "[DE: KDE Plasma on Wayland]"
      echo "  - Supports layer-shell-qt / KWin script; requires qt6-wayland."
    else
      echo "[DE: Generic Wayland ($DESKTOP_ENV)] Wayland compositor detected; qt6-wayland recommended."
    fi
  else
    echo "[Session: $SESSION_TYPE] Unknown session type; X11 adapter will be used if DISPLAY is set."
  fi
}

install_dependencies() {
  echo ""
  echo "--- Package Manager Setup ($PKG_MGR) ---"
  local pkgs=()
  case "$PKG_MGR" in
    apt)
      pkgs=(
        build-essential cmake pkg-config
        qt6-base-dev libqt6opengl6-dev
        libmpv-dev libx11-dev
        python3 python3-numpy python3-gi gir1.2-gtk-3.0
        iputils-ping
      )
      if [[ "$SESSION_TYPE" == "wayland" ]]; then
        pkgs+=(qt6-wayland libwayland-dev wayland-protocols)
      fi
      if ask_yes_no "Update apt package sources ('sudo apt-get update')?" "n"; then
        if ! sudo apt-get update; then
          if ! ask_yes_no "apt-get update failed. Continue with package installation anyway?" "n"; then
            echo "Aborting installation." >&2
            exit 1
          fi
        fi
      fi
      ;;
    dnf)
      pkgs=(
        gcc-c++ cmake pkgconf-pkg-config
        qt6-qtbase-devel mpv-devel libX11-devel
        python3 python3-numpy python3-gobject gtk3
        iputils
      )
      if [[ "$SESSION_TYPE" == "wayland" ]]; then
        pkgs+=(qt6-qtwayland-devel wayland-devel wayland-protocols-devel)
      fi
      if ask_yes_no "Refresh dnf metadata ('sudo dnf makecache')?" "n"; then
        if ! sudo dnf makecache; then
          if ! ask_yes_no "dnf makecache failed. Continue anyway?" "n"; then
            exit 1
          fi
        fi
      fi
      ;;
    pacman)
      pkgs=(
        base-devel cmake pkgconf
        qt6-base mpv libx11
        python python-numpy python-gobject gtk3
        iputils
      )
      if [[ "$SESSION_TYPE" == "wayland" ]]; then
        pkgs+=(qt6-wayland wayland wayland-protocols layer-shell-qt)
      fi
      if ask_yes_no "Sync pacman package databases ('sudo pacman -Sy')?" "n"; then
        if ! sudo pacman -Sy; then
          if ! ask_yes_no "pacman -Sy failed. Continue anyway?" "n"; then
            exit 1
          fi
        fi
      fi
      ;;
    zypper)
      pkgs=(
        gcc-c++ cmake pkg-config
        qt6-base-devel mpv-devel libX11-devel
        python3 python3-numpy python3-gobject gtk3
        iputils
      )
      if [[ "$SESSION_TYPE" == "wayland" ]]; then
        pkgs+=(qt6-wayland-devel wayland-devel wayland-protocols-devel)
      fi
      if ask_yes_no "Refresh zypper repositories ('sudo zypper refresh')?" "n"; then
        if ! sudo zypper refresh; then
          if ! ask_yes_no "zypper refresh failed. Continue anyway?" "n"; then
            exit 1
          fi
        fi
      fi
      ;;
    *)
      echo "Unsupported package manager." >&2
      echo "Please install manually: g++, cmake, pkg-config, Qt6 (Core, Gui, Widgets, OpenGLWidgets, Network), libmpv-dev, libX11-dev, python3, python3-numpy, python3-gi (GTK3), ping." >&2
      return 1
      ;;
  esac

  echo "Packages to install: ${pkgs[*]}"
  if ask_yes_no "Install these packages now using $PKG_MGR?" "y"; then
    case "$PKG_MGR" in
      apt) sudo apt-get install -y "${pkgs[@]}" ;;
      dnf) sudo dnf install -y "${pkgs[@]}" ;;
      pacman) sudo pacman -S --needed --noconfirm "${pkgs[@]}" ;;
      zypper) sudo zypper install -y "${pkgs[@]}" ;;
    esac
  else
    echo "Skipped package installation."
  fi
}

configure_evdev() {
  echo ""
  echo "--- Global Input (evdev) Permissions ---"
  if id -nG "$USER" | grep -qw "input"; then
    echo "User '$USER' is already in the 'input' group."
  else
    echo "Global evdev input (optional, for background 2048 control) reads /dev/input/event*."
    if ask_yes_no "Add user '$USER' to the 'input' group ('sudo usermod -aG input $USER')? (Re-login required)" "n"; then
      sudo usermod -aG input "$USER"
      echo "Added '$USER' to 'input' group. Please log out and back in for group changes to apply."
    else
      echo "Skipped adding '$USER' to 'input' group (X11 global hotkeys still work without it)."
    fi
  fi
}

install_bundled_fonts() {
  echo ""
  local repo_root
  repo_root="$(cd "$SCRIPT_DIR/.." && pwd)"
  shopt -s nullglob
  local font_files=("$repo_root"/*.ttf "$repo_root"/*.otf)
  shopt -u nullglob
  if [[ ${#font_files[@]} -eq 0 ]]; then
    return 0
  fi
  local fonts_dir="${XDG_DATA_HOME:-$HOME/.local/share}/fonts/live-wallpaper-widgets"
  if ask_yes_no "Install ${#font_files[@]} bundled fonts (Anurati, Lato, Orbitron) to '$fonts_dir'?" "y"; then
    mkdir -p "$fonts_dir"
    cp -f "${font_files[@]}" "$fonts_dir/"
    if command -v fc-cache >/dev/null 2>&1; then
      fc-cache -f "$fonts_dir" >/dev/null 2>&1 || true
    fi
    echo "Installed bundled fonts to: $fonts_dir"
  else
    echo "Skipped installing bundled fonts."
  fi
}

install_desktop_entry() {
  echo ""
  local apps_dir="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
  local desktop_file="$apps_dir/perfect-desktop.desktop"
  if ask_yes_no "Add Perfect Desktop Studio to your application menu ('$desktop_file')?" "y"; then
    mkdir -p "$apps_dir"
    cat > "$desktop_file" <<EOF
[Desktop Entry]
Type=Application
Name=Perfect Desktop Studio
Comment=Configure Live Wallpaper, Terminal Backgrounds & Desktop Widgets
Exec=python3 "$SCRIPT_DIR/python/companion_gui.py"
Terminal=false
Categories=Utility;Settings;DesktopSettings;
EOF
    echo "Created menu launcher: $desktop_file"
  else
    echo "Skipped adding to application menu."
  fi
}

install_terminal_commands() {
  echo ""
  local bin_dir="$HOME/.local/bin"
  if ask_yes_no "Install terminal commands 'perfect-desktop', 'lww' (Studio GUI) and 'live-wallpaper-widgets' (engine) in '$bin_dir'?" "y"; then
    mkdir -p "$bin_dir"
    cat > "$bin_dir/perfect-desktop" <<EOF
#!/usr/bin/env bash
exec python3 "$SCRIPT_DIR/python/companion_gui.py" "\$@"
EOF
    cat > "$bin_dir/lww" <<EOF
#!/usr/bin/env bash
exec python3 "$SCRIPT_DIR/python/companion_gui.py" "\$@"
EOF
    cat > "$bin_dir/live-wallpaper-widgets" <<EOF
#!/usr/bin/env bash
exec "$SCRIPT_DIR/build/live_wallpaper_widgets" "\$@"
EOF
    chmod +x "$bin_dir/perfect-desktop" "$bin_dir/lww" "$bin_dir/live-wallpaper-widgets"
    echo "Installed terminal commands: $bin_dir/perfect-desktop , $bin_dir/lww , $bin_dir/live-wallpaper-widgets"
    if [[ ":$PATH:" != *":$bin_dir:"* ]]; then
      echo "Note: '$bin_dir' is not currently in your PATH. Add 'export PATH=\"\$HOME/.local/bin:\$PATH\"' to ~/.bashrc or ~/.zshrc."
    fi
  else
    echo "Skipped installing terminal commands."
  fi
}

configure_desktop_adapter

if [[ "$CHECK_ONLY" == true ]]; then
  echo ""
  echo "[--check] Dry run complete. No system changes or builds performed."
  exit 0
fi

if [[ ${#MISSING_TOOLS[@]} -gt 0 || "$LIBS_OK" == false || "$PY_GTK_OK" == false || "$PY_NUMPY_OK" == false ]]; then
  install_dependencies
elif ask_yes_no "All core dependencies appear present. Still run package check/install?" "n"; then
  install_dependencies
fi

if [[ "$WITH_EVDEV" == true ]] || ! id -nG "$USER" | grep -qw "input"; then
  configure_evdev
fi

if [[ "$NO_BUILD" == false ]]; then
  echo ""
  if ask_yes_no "Configure and build C++ binary in '$SCRIPT_DIR/build'?" "y"; then
    if [[ -f "$SCRIPT_DIR/build/CMakeCache.txt" ]]; then
      cached_src="$(grep -E '^CMAKE_HOME_DIRECTORY:INTERNAL=' "$SCRIPT_DIR/build/CMakeCache.txt" 2>/dev/null | cut -d= -f2- || true)"
      if [[ -n "$cached_src" && "$cached_src" != "$SCRIPT_DIR" ]]; then
        echo "Detected moved/renamed project directory ('$cached_src' -> '$SCRIPT_DIR'). Cleaning stale build cache..."
        rm -rf "$SCRIPT_DIR/build"
      fi
    fi
    cmake -S "$SCRIPT_DIR" -B "$SCRIPT_DIR/build" -DCMAKE_BUILD_TYPE=Release
    cmake --build "$SCRIPT_DIR/build" -j"$(nproc)"
    echo "Build complete! Binary: $SCRIPT_DIR/build/live_wallpaper_widgets"
  else
    echo "Skipped C++ build."
  fi
fi

install_bundled_fonts
install_desktop_entry
install_terminal_commands
