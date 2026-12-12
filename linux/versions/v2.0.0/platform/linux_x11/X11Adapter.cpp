#include "X11Adapter.hpp"

#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/keysym.h>
#include <cstring>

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

    KeyCode keyG = 0;
    KeyCode keyN = 0;
    KeyCode keyP = 0;
    KeyCode keyQ = 0;
    KeyCode keyH = 0;
    KeyCode keyS = 0;
    KeyCode keyJ = 0;
    KeyCode keyK = 0;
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

void X11Adapter::registerHotkeys() {
    if (!impl_->display || impl_->hotkeysRegistered) {
        return;
    }

    impl_->keyG = XKeysymToKeycode(impl_->display, XK_g);
    impl_->keyN = XKeysymToKeycode(impl_->display, XK_n);
    impl_->keyP = XKeysymToKeycode(impl_->display, XK_p);
    impl_->keyQ = XKeysymToKeycode(impl_->display, XK_q);
    impl_->keyH = XKeysymToKeycode(impl_->display, XK_h);
    impl_->keyS = XKeysymToKeycode(impl_->display, XK_s);
    impl_->keyJ = XKeysymToKeycode(impl_->display, XK_j);
    impl_->keyK = XKeysymToKeycode(impl_->display, XK_k);

    const unsigned int baseMod = ControlMask | Mod1Mask; // Ctrl + Alt
    const unsigned int lockMasks[4] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
    const KeyCode keys[8] = {
        impl_->keyG, impl_->keyN, impl_->keyP, impl_->keyQ,
        impl_->keyH, impl_->keyS, impl_->keyJ, impl_->keyK
    };

    for (KeyCode kc : keys) {
        if (kc == 0) continue;
        for (unsigned int lm : lockMasks) {
            XGrabKey(impl_->display, kc, baseMod | lm, impl_->root, False, GrabModeAsync, GrabModeAsync);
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
            if ((cleanMods & (ControlMask | Mod1Mask)) == (ControlMask | Mod1Mask)) {
                if (ev.xkey.keycode == impl_->keyG) return HotkeyAction::ToggleGameInput;
                if (ev.xkey.keycode == impl_->keyN) return HotkeyAction::NextWallpaper;
                if (ev.xkey.keycode == impl_->keyP) return HotkeyAction::TogglePause;
                if (ev.xkey.keycode == impl_->keyQ) return HotkeyAction::NextQuote;
                if (ev.xkey.keycode == impl_->keyH) return HotkeyAction::ToggleHotkeySheet;
                if (ev.xkey.keycode == impl_->keyS) return HotkeyAction::ToggleNetPeek;
                if (ev.xkey.keycode == impl_->keyJ) return HotkeyAction::TaskNext;
                if (ev.xkey.keycode == impl_->keyK) return HotkeyAction::TaskToggle;
            }
        }
    }
    return HotkeyAction::NoAction;
}

bool X11Adapter::isHotkeyHeld(HotkeyAction action) const {
    if (!impl_->display) {
        return false;
    }
    KeyCode target = 0;
    if (action == HotkeyAction::ToggleHotkeySheet) {
        target = impl_->keyH;
    } else if (action == HotkeyAction::ToggleNetPeek) {
        target = impl_->keyS;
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
    return ctrl && alt && isDown(target);
}

} // namespace lww
