#include "X11Adapter.hpp"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <sstream>
#include <vector>

namespace lww {

struct X11Adapter::Impl {
    Display* display = nullptr;
    Window root = 0;

    Atom wmWindowType = None;
    Atom wmWindowTypeDesktop = None;
    Atom wmState = None;
    Atom wmStateBelow = None;
    Atom wmStateSticky = None;
    Atom wmStateSkipTaskbar = None;
    Atom wmStateSkipPager = None;
    Atom wmStateFullscreen = None;
    Atom currentDesktop = None;
    Atom activeWindow = None;

    struct BoundKey {
        HotkeyAction action = HotkeyAction::NoAction;
        unsigned int mods = 0;
        KeyCode keycode = 0;
    };
    std::vector<BoundKey> boundKeys;
    std::map<HotkeyAction, std::string> customBindings;
    bool hotkeysRegistered = false;
};

X11Adapter::X11Adapter() : impl_(new Impl()) {
    impl_->display = XOpenDisplay(nullptr);
    if (impl_->display) {
        impl_->root = DefaultRootWindow(impl_->display);
        impl_->wmWindowType = XInternAtom(impl_->display, "_NET_WM_WINDOW_TYPE", False);
        impl_->wmWindowTypeDesktop = XInternAtom(impl_->display, "_NET_WM_WINDOW_TYPE_DESKTOP", False);
        impl_->wmState = XInternAtom(impl_->display, "_NET_WM_STATE", False);
        impl_->wmStateBelow = XInternAtom(impl_->display, "_NET_WM_STATE_BELOW", False);
        impl_->wmStateSticky = XInternAtom(impl_->display, "_NET_WM_STATE_STICKY", False);
        impl_->wmStateSkipTaskbar = XInternAtom(impl_->display, "_NET_WM_STATE_SKIP_TASKBAR", False);
        impl_->wmStateSkipPager = XInternAtom(impl_->display, "_NET_WM_STATE_SKIP_PAGER", False);
        impl_->wmStateFullscreen = XInternAtom(impl_->display, "_NET_WM_STATE_FULLSCREEN", False);
        impl_->currentDesktop = XInternAtom(impl_->display, "_NET_CURRENT_DESKTOP", False);
        impl_->activeWindow = XInternAtom(impl_->display, "_NET_ACTIVE_WINDOW", False);
    }
}

X11Adapter::~X11Adapter() {
    if (impl_->display) {
        XCloseDisplay(impl_->display);
    }
    delete impl_;
}

bool X11Adapter::attachToDesktop(std::uintptr_t nativeWindowId) {
    if (!impl_->display || nativeWindowId == 0) {
        return false;
    }

    const Window win = static_cast<Window>(nativeWindowId);

    // Mark window as desktop type so GNOME/Mutter places it below normal windows.
    XChangeProperty(
        impl_->display,
        win,
        impl_->wmWindowType,
        XA_ATOM,
        32,
        PropModeReplace,
        reinterpret_cast<const unsigned char*>(&impl_->wmWindowTypeDesktop),
        1
    );

    // Keep below all windows, sticky across workspaces, hidden from taskbar/pager.
    Atom states[4] = {
        impl_->wmStateBelow,
        impl_->wmStateSticky,
        impl_->wmStateSkipTaskbar,
        impl_->wmStateSkipPager
    };
    XChangeProperty(
        impl_->display,
        win,
        impl_->wmState,
        XA_ATOM,
        32,
        PropModeReplace,
        reinterpret_cast<const unsigned char*>(states),
        4
    );

    XLowerWindow(impl_->display, win);
    XFlush(impl_->display);
    return true;
}

void X11Adapter::lowerToBottom(std::uintptr_t nativeWindowId) {
    if (!impl_->display || nativeWindowId == 0) {
        return;
    }
    XLowerWindow(impl_->display, static_cast<Window>(nativeWindowId));
    XFlush(impl_->display);
}

int X11Adapter::currentWorkspace() const {
    if (!impl_->display || impl_->currentDesktop == None) {
        return -1;
    }

    Atom actualType = None;
    int actualFormat = 0;
    unsigned long nItems = 0;
    unsigned long bytesAfter = 0;
    unsigned char* prop = nullptr;

    const int status = XGetWindowProperty(
        impl_->display,
        impl_->root,
        impl_->currentDesktop,
        0,
        1,
        False,
        XA_CARDINAL,
        &actualType,
        &actualFormat,
        &nItems,
        &bytesAfter,
        &prop
    );

    int workspace = -1;
    if (status == Success && prop && nItems >= 1) {
        workspace = static_cast<int>(*reinterpret_cast<unsigned long*>(prop));
    }
    if (prop) {
        XFree(prop);
    }
    return workspace;
}

bool X11Adapter::isDesktopCoveredByFullscreen() const {
    if (!impl_->display || impl_->activeWindow == None || impl_->wmStateFullscreen == None) {
        return false;
    }

    Atom actualType = None;
    int actualFormat = 0;
    unsigned long nItems = 0;
    unsigned long bytesAfter = 0;
    unsigned char* prop = nullptr;

    if (XGetWindowProperty(
            impl_->display,
            impl_->root,
            impl_->activeWindow,
            0,
            1,
            False,
            XA_WINDOW,
            &actualType,
            &actualFormat,
            &nItems,
            &bytesAfter,
            &prop) != Success || !prop || nItems == 0) {
        if (prop) XFree(prop);
        return false;
    }

    const Window activeWin = *reinterpret_cast<Window*>(prop);
    XFree(prop);
    prop = nullptr;

    if (activeWin == 0 || activeWin == impl_->root) {
        return false;
    }

    if (XGetWindowProperty(
            impl_->display,
            activeWin,
            impl_->wmState,
            0,
            32,
            False,
            XA_ATOM,
            &actualType,
            &actualFormat,
            &nItems,
            &bytesAfter,
            &prop) != Success || !prop) {
        if (prop) XFree(prop);
        return false;
    }

    bool fullscreen = false;
    const auto* atoms = reinterpret_cast<Atom*>(prop);
    for (unsigned long i = 0; i < nItems; ++i) {
        if (atoms[i] == impl_->wmStateFullscreen) {
            fullscreen = true;
            break;
        }
    }
    XFree(prop);
    return fullscreen;
}

bool X11Adapter::isDesktopFocused(std::uintptr_t ownWindowId) const {
    if (!impl_->display || impl_->activeWindow == None) {
        return true;
    }
    Atom actualType = None;
    int actualFormat = 0;
    unsigned long nItems = 0;
    unsigned long bytesAfter = 0;
    unsigned char* prop = nullptr;

    if (XGetWindowProperty(
            impl_->display, impl_->root, impl_->activeWindow,
            0, 1, False, XA_WINDOW, &actualType, &actualFormat,
            &nItems, &bytesAfter, &prop) != Success || !prop || nItems == 0) {
        if (prop) XFree(prop);
        return true;
    }
    const Window activeWin = *reinterpret_cast<Window*>(prop);
    XFree(prop);
    return (activeWin == 0 || activeWin == impl_->root ||
            activeWin == static_cast<Window>(ownWindowId));
}

void X11Adapter::setHotkeyBindings(const std::map<HotkeyAction, std::string>& bindings) {
    impl_->customBindings = bindings;
    if (impl_->display && impl_->hotkeysRegistered) {
        const unsigned int lockMasks[4] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
        for (const auto& bk : impl_->boundKeys) {
            if (bk.keycode == 0) continue;
            for (unsigned int lm : lockMasks) {
                XUngrabKey(impl_->display, bk.keycode, bk.mods | lm, impl_->root);
            }
        }
        impl_->boundKeys.clear();
        impl_->hotkeysRegistered = false;
        registerHotkeys();
    }
}

void X11Adapter::registerHotkeys() {
    if (!impl_->display || impl_->hotkeysRegistered) {
        return;
    }

    std::map<HotkeyAction, std::string> effective = {
        {HotkeyAction::ToggleGameInput, "Ctrl+Alt+G"},
        {HotkeyAction::NextWallpaper, "Ctrl+Alt+N"},
        {HotkeyAction::TogglePause, "Ctrl+Alt+P"},
        {HotkeyAction::NextQuote, "Ctrl+Alt+Q"},
        {HotkeyAction::ToggleHotkeySheet, "Ctrl+Alt+H"},
        {HotkeyAction::ToggleNetPeek, "Ctrl+Alt+S"},
        {HotkeyAction::TaskNext, "Ctrl+Alt+J"},
        {HotkeyAction::TaskToggle, "Ctrl+Alt+K"},
    };
    for (const auto& kv : impl_->customBindings) {
        if (!kv.second.empty()) effective[kv.first] = kv.second;
    }

    auto parseCombo = [&](const std::string& combo, unsigned int& outMods, KeyCode& outKc) -> bool {
        outMods = 0;
        outKc = 0;
        std::stringstream ss(combo);
        std::string tok;
        std::string keyTok;
        while (std::getline(ss, tok, '+')) {
            std::string low = tok;
            std::transform(low.begin(), low.end(), low.begin(), [](unsigned char c) { return std::tolower(c); });
            if (low == "ctrl" || low == "control") outMods |= ControlMask;
            else if (low == "alt") outMods |= Mod1Mask;
            else if (low == "super" || low == "win" || low == "meta") outMods |= Mod4Mask;
            else if (low == "shift") outMods |= ShiftMask;
            else if (!tok.empty()) keyTok = tok;
        }
        if (keyTok.empty()) return false;
        KeySym ks = XStringToKeysym(keyTok.c_str());
        if (ks == NoSymbol && keyTok.size() == 1) {
            std::string low(1, static_cast<char>(std::tolower(static_cast<unsigned char>(keyTok[0]))));
            ks = XStringToKeysym(low.c_str());
        }
        if (ks == NoSymbol) return false;
        outKc = XKeysymToKeycode(impl_->display, ks);
        return outKc != 0;
    };

    const unsigned int lockMasks[4] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
    for (const auto& kv : effective) {
        unsigned int mods = 0;
        KeyCode kc = 0;
        if (parseCombo(kv.second, mods, kc)) {
            impl_->boundKeys.push_back({kv.first, mods, kc});
            for (unsigned int lm : lockMasks) {
                XGrabKey(impl_->display, kc, mods | lm, impl_->root, False, GrabModeAsync, GrabModeAsync);
            }
        }
    }
    XSelectInput(impl_->display, impl_->root, KeyPressMask);
    XFlush(impl_->display);
    impl_->hotkeysRegistered = true;
}

HotkeyAction X11Adapter::pollHotkeyAction() {
    if (!impl_->display || !impl_->hotkeysRegistered) {
        return HotkeyAction::NoAction;
    }

    while (XPending(impl_->display) > 0) {
        XEvent ev {};
        XNextEvent(impl_->display, &ev);
        if (ev.type == KeyPress) {
            const unsigned int cleanMods = ev.xkey.state & ~(LockMask | Mod2Mask);
            for (const auto& bk : impl_->boundKeys) {
                if (ev.xkey.keycode == bk.keycode &&
                    (cleanMods & (ControlMask | Mod1Mask | Mod4Mask | ShiftMask)) == bk.mods) {
                    return bk.action;
                }
            }
        }
    }
    return HotkeyAction::NoAction;
}

bool X11Adapter::isHotkeyHeld(HotkeyAction action) const {
    if (!impl_->display) {
        return false;
    }
    unsigned int reqMods = 0;
    KeyCode target = 0;
    for (const auto& bk : impl_->boundKeys) {
        if (bk.action == action) {
            reqMods = bk.mods;
            target = bk.keycode;
            break;
        }
    }
    if (target == 0) {
        return false;
    }
    char keys[32]{};
    XQueryKeymap(impl_->display, keys);
    auto isDown = [&](KeyCode kc) -> bool {
        return kc != 0 && (keys[kc / 8] & (1 << (kc % 8))) != 0;
    };
    const bool ctrl = isDown(XKeysymToKeycode(impl_->display, XK_Control_L)) ||
                      isDown(XKeysymToKeycode(impl_->display, XK_Control_R));
    const bool alt = isDown(XKeysymToKeycode(impl_->display, XK_Alt_L)) ||
                     isDown(XKeysymToKeycode(impl_->display, XK_Alt_R));
    const bool super = isDown(XKeysymToKeycode(impl_->display, XK_Super_L)) ||
                       isDown(XKeysymToKeycode(impl_->display, XK_Super_R));
    const bool shift = isDown(XKeysymToKeycode(impl_->display, XK_Shift_L)) ||
                       isDown(XKeysymToKeycode(impl_->display, XK_Shift_R));
    if ((reqMods & ControlMask) && !ctrl) return false;
    if ((reqMods & Mod1Mask) && !alt) return false;
    if ((reqMods & Mod4Mask) && !super) return false;
    if ((reqMods & ShiftMask) && !shift) return false;
    return isDown(target);
}

} // namespace lww
