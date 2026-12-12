#!/usr/bin/env bash
set -euo pipefail

# Live Wallpaper Widgets (Linux) - Environment Detection & Installer
# Supports: Debian/Ubuntu (apt), Fedora (dnf), Arch (pacman), openSUSE (zypper)
# Usage: ./install.sh [--check] [--with-evdev] [--no-build]

CHECK_ONLY=false
WITH_EVDEV=false
NO_BUILD=false

for arg in "$@"; do
  case "$arg" in
    --check) CHECK_ONLY=true ;;
    --with-evdev) WITH_EVDEV=true ;;
    --no-build) NO_BUILD=true ;;
    -h|--help)
      echo "Usage: $0 [--check] [--with-evdev] [--no-build]"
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

echo "=== Live Wallpaper Widgets (Linux) Installer ==="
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

# Check required tools
MISSING_TOOLS=()
for cmd in g++ cmake pkg-config python3; do
  if ! command -v "$cmd" >/dev/null 2>&1; then
    MISSING_TOOLS+=("$cmd")
  fi
done

if pkg-config --exists Qt6Core Qt6Widgets Qt6OpenGLWidgets mpv x11 2>/dev/null; then
  LIBS_OK=true
else
  LIBS_OK=false
fi

echo "Missing build tools   : ${MISSING_TOOLS[*]:-none}"
echo "Dev libraries present : $LIBS_OK"

# Desktop-specific adapter guidance / setup
configure_desktop_adapter() {
  local desktop_lower
  desktop_lower="$(echo "$DESKTOP_ENV" | tr '[:upper:]' '[:lower:]')"

  echo ""
  echo "--- Desktop Environment Adapter Setup ---"
  if [[ "$SESSION_TYPE" == "x11" ]]; then
    echo "[X11] Using EWMH _NET_WM_WINDOW_TYPE_DESKTOP adapter."
    if [[ "$desktop_lower" == *"gnome"* ]]; then
      echo "[GNOME on Xorg] Primary supported target."
      echo "  Note: If desktop icons (ding) cover the wallpaper, ensure desktop-icons"
      echo "  extension is configured or disabled if you want full-screen widget clicks."
    fi
  elif [[ "$SESSION_TYPE" == "wayland" ]]; then
    if [[ "$desktop_lower" == *"gnome"* ]]; then
      echo "[GNOME on Wayland] GNOME does not support wlr-layer-shell."
      echo "  A companion GNOME Shell extension will be required in Phase 3+,"
      echo "  or run under GNOME on Xorg / XWayland."
    elif [[ "$desktop_lower" == *"hyprland"* || "$desktop_lower" == *"sway"* || "$desktop_lower" == *"kde"* ]]; then
      echo "[Wayland ($DESKTOP_ENV)] Will use wlr-layer-shell (background layer)."
    else
      echo "[Wayland ($DESKTOP_ENV)] Generic Wayland detected; wlr-layer-shell adapter recommended."
    fi
  else
    echo "[Warning] Unknown session type '$SESSION_TYPE'. Defaulting to X11 if DISPLAY is set."
  fi
}

install_dependencies() {
  echo ""
  echo "--- Installing Dependencies ($PKG_MGR) ---"
  case "$PKG_MGR" in
    apt)
      read -r -p "Run 'sudo apt-get update' before installing packages? [y/N]: " run_update
      if [[ "${run_update,,}" == "y" || "${run_update,,}" == "yes" ]]; then
        if ! sudo apt-get update; then
          read -r -p "apt-get update failed. Continue with package installation anyway? [y/N]: " cont_after_fail
          if [[ "${cont_after_fail,,}" != "y" && "${cont_after_fail,,}" != "yes" ]]; then
            echo "Aborting installation." >&2
            exit 1
          fi
        fi
      fi
      sudo apt-get install -y \
        build-essential cmake pkg-config \
        qt6-base-dev libqt6opengl6-dev \
        libmpv-dev libx11-dev \
        python3 python3-numpy
      ;;
    dnf)
      sudo dnf install -y \
        gcc-c++ cmake pkgconf-pkg-config \
        qt6-qtbase-devel mpv-devel libX11-devel \
        python3
      ;;
    pacman)
      sudo pacman -S --needed --noconfirm \
        base-devel cmake pkgconf \
        qt6-base mpv libx11 \
        python
      ;;
    zypper)
      sudo zypper install -y \
        gcc-c++ cmake pkg-config \
        qt6-base-devel mpv-devel libX11-devel \
        python3
      ;;
    *)
      echo "Unsupported package manager. Please install: g++, cmake, pkg-config, Qt6 (Core, Widgets, OpenGLWidgets), libmpv-dev, libX11-dev, python3." >&2
      exit 1
      ;;
  esac
}

configure_evdev() {
  echo ""
  echo "--- Configuring evdev Global Input Permissions ---"
  if id -nG "$USER" | grep -qw "input"; then
    echo "User '$USER' is already in the 'input' group."
  else
    echo "Adding '$USER' to 'input' group (re-login required to take effect)..."
    sudo usermod -aG input "$USER"
  fi
}

configure_desktop_adapter

if [[ "$CHECK_ONLY" == true ]]; then
  echo ""
  echo "[--check] Dry run complete. No packages installed or built."
  exit 0
fi

if [[ ${#MISSING_TOOLS[@]} -gt 0 || "$LIBS_OK" == false ]]; then
  install_dependencies
fi

if [[ "$WITH_EVDEV" == true ]]; then
  configure_evdev
fi

if [[ "$NO_BUILD" == false ]]; then
  echo ""
  echo "--- Building Live Wallpaper Widgets (Linux) ---"
  cmake -S "$SCRIPT_DIR" -B "$SCRIPT_DIR/build" -DCMAKE_BUILD_TYPE=Release
  cmake --build "$SCRIPT_DIR/build" -j"$(nproc)"
  echo ""
  echo "Build complete! Binary: $SCRIPT_DIR/build/live_wallpaper_widgets"
fi
