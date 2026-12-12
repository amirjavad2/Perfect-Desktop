#pragma once

#include "PlatformAdapter.hpp"

namespace lww {

/**
 * @brief X11 / EWMH desktop adapter (tested for GNOME on Xorg, XFCE, i3, etc.).
 *        Keeps Xlib headers isolated from Qt headers.
 */
class X11Adapter final : public PlatformAdapter {
public:
    X11Adapter();
    ~X11Adapter() override;

    bool attachToDesktop(std::uintptr_t nativeWindowId) override;
    void lowerToBottom(std::uintptr_t nativeWindowId) override;
    int currentWorkspace() const override;
    bool isDesktopCoveredByFullscreen() const override;
    bool isDesktopFocused(std::uintptr_t ownWindowId) const override;
    void registerHotkeys() override;
    void setHotkeyBindings(const std::map<HotkeyAction, std::string>& bindings) override;
    HotkeyAction pollHotkeyAction() override;
    bool isHotkeyHeld(HotkeyAction action) const override;

private:
    struct Impl;
    Impl* impl_ = nullptr;
};

} // namespace lww
