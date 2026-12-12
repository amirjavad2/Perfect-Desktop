#pragma once

#include <cstdint>
#include <map>
#include <string>

namespace lww {

enum class HotkeyAction {
    NoAction = -1,
    ToggleGameInput = 0,
    NextWallpaper = 1,
    TogglePause = 2,
    NextQuote = 3,
    ToggleHotkeySheet = 4,
    ToggleNetPeek = 5,
    TaskNext = 6,
    TaskToggle = 7
};

/**
 * @brief Thin OS/DE abstraction for attaching a window to the desktop background
 *        and querying workspace/visibility state.
 */
class PlatformAdapter {
public:
    virtual ~PlatformAdapter() = default;

    /// Attach a native window handle (e.g., X11 Window ID) to the desktop background layer.
    virtual bool attachToDesktop(std::uintptr_t nativeWindowId) = 0;

    /// Lower the native window to the very bottom of its layer (e.g., below Conky/desktop icons).
    virtual void lowerToBottom(std::uintptr_t nativeWindowId) = 0;

    /// Return the active workspace/desktop index (0-based), or -1 if unavailable.
    virtual int currentWorkspace() const = 0;

    /// Return true if another non-desktop window is currently fullscreen on the active monitor.
    virtual bool isDesktopCoveredByFullscreen() const = 0;

    /// Return true if the desktop / wallpaper itself is focused (no other normal app window active).
    virtual bool isDesktopFocused(std::uintptr_t ownWindowId) const { (void)ownWindowId; return true; }

    /// Register global hotkeys (e.g., Ctrl+Alt+G, Ctrl+Alt+N, Ctrl+Alt+P).
    virtual void registerHotkeys() {}

    /// Update custom hotkey bindings (e.g. "Ctrl+Alt+N", "Super+Shift+W") and re-register.
    virtual void setHotkeyBindings(const std::map<HotkeyAction, std::string>& bindings) { (void)bindings; }

    /// Poll for a triggered global hotkey action (returns HotkeyAction::NoAction if none).
    virtual HotkeyAction pollHotkeyAction() { return HotkeyAction::NoAction; }

    /// Return true while the key combo for `action` is physically held down.
    virtual bool isHotkeyHeld(HotkeyAction action) const { (void)action; return false; }
};

} // namespace lww
