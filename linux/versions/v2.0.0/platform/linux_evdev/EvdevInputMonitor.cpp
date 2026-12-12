#include "EvdevInputMonitor.hpp"

#include <QDebug>
#include <QDir>
#include <fcntl.h>
#include <linux/input.h>
#include <unistd.h>

namespace lww {

namespace {

bool testBit(const unsigned long* array, int bit) {
    constexpr int bitsPerLong = static_cast<int>(sizeof(unsigned long) * 8);
    return (array[bit / bitsPerLong] & (1UL << (bit % bitsPerLong))) != 0;
}

} // namespace

EvdevInputMonitor::EvdevInputMonitor(bool startActive, QObject* parent)
    : QObject(parent), active_(startActive) {}

EvdevInputMonitor::~EvdevInputMonitor() {
    stop();
}

bool EvdevInputMonitor::start() {
    stop();

    const QDir inputDir("/dev/input");
    const QStringList entries = inputDir.entryList({"event*"}, QDir::System | QDir::Readable);

    unsigned long evBits[(EV_MAX + 63) / 64]{};
    unsigned long keyBits[(KEY_MAX + 63) / 64]{};

    for (const QString& name : entries) {
        const QByteArray devPath = ("/dev/input/" + name).toUtf8();
        const int fd = ::open(devPath.constData(), O_RDONLY | O_NONBLOCK);
        if (fd < 0) {
            continue;
        }

        std::fill(std::begin(evBits), std::end(evBits), 0);
        std::fill(std::begin(keyBits), std::end(keyBits), 0);

        if (::ioctl(fd, EVIOCGBIT(0, sizeof(evBits)), evBits) < 0) {
            ::close(fd);
            continue;
        }

        const bool hasKeys = testBit(evBits, EV_KEY);
        const bool hasRel = testBit(evBits, EV_REL);
        bool useful = hasRel;

        if (hasKeys && ::ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keyBits)), keyBits) >= 0) {
            if (testBit(keyBits, KEY_UP) || testBit(keyBits, KEY_W) ||
                testBit(keyBits, KEY_G) || testBit(keyBits, BTN_LEFT)) {
                useful = true;
            }
        }

        if (!useful) {
            ::close(fd);
            continue;
        }

        fds_.append(fd);
        auto* notifier = new QSocketNotifier(fd, QSocketNotifier::Read, this);
        connect(notifier, &QSocketNotifier::activated, this, &EvdevInputMonitor::onFdActivated);
        notifiers_.append(notifier);
    }

    if (fds_.isEmpty()) {
        qWarning() << "EvdevInputMonitor: could not open any /dev/input/event* devices."
                   << "Run './linux/install.sh --with-evdev' and re-login to join the 'input' group.";
        return false;
    }

    qInfo() << "EvdevInputMonitor: watching" << fds_.size()
            << "input devices (toggle with Super+Shift+G). Active:" << active_;
    return true;
}

void EvdevInputMonitor::stop() {
    for (QSocketNotifier* n : notifiers_) {
        n->setEnabled(false);
        n->deleteLater();
    }
    notifiers_.clear();

    for (int fd : fds_) {
        ::close(fd);
    }
    fds_.clear();
}

void EvdevInputMonitor::setActive(bool active) {
    if (active_ != active) {
        active_ = active;
        relAccumX_ = 0;
        relAccumY_ = 0;
        emit activeChanged(active_);
    }
}

void EvdevInputMonitor::onFdActivated(int fd) {
    struct input_event ev {};
    while (::read(fd, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
        if (ev.type == EV_KEY) {
            handleKeyEvent(ev.code, ev.value);
        } else if (ev.type == EV_REL && active_) {
            handleRelEvent(ev.code, ev.value);
        }
    }
}

void EvdevInputMonitor::handleKeyEvent(unsigned short code, int value) {
    // Track Super (Meta) and Shift for the global safety toggle: Super+Shift+G
    if (code == KEY_LEFTMETA || code == KEY_RIGHTMETA) {
        metaDown_ = (value != 0);
        return;
    }
    if (code == KEY_LEFTSHIFT || code == KEY_RIGHTSHIFT) {
        shiftDown_ = (value != 0);
        return;
    }
    if (code == KEY_G && value == 1 && metaDown_ && shiftDown_) {
        setActive(!active_);
        qInfo() << "Global game input toggled:" << (active_ ? "ON" : "OFF");
        return;
    }

    if (!active_ || value != 1) {
        return; // Only trigger on key press (value == 1) when active
    }

    switch (code) {
        case KEY_UP:
        case KEY_W:
            emit inputAction("\x1b[A");
            break;
        case KEY_DOWN:
        case KEY_S:
            emit inputAction("\x1b[B");
            break;
        case KEY_RIGHT:
        case KEY_D:
        case BTN_LEFT:
            emit inputAction("\x1b[C");
            break;
        case KEY_LEFT:
        case KEY_A:
        case BTN_RIGHT:
            emit inputAction("\x1b[D");
            break;
        default:
            break;
    }
}

void EvdevInputMonitor::handleRelEvent(unsigned short code, int value) {
    if (code == REL_X) {
        relAccumX_ += value;
    } else if (code == REL_Y) {
        relAccumY_ += value;
    } else {
        return;
    }

    if (qAbs(relAccumX_) >= kMouseThreshold || qAbs(relAccumY_) >= kMouseThreshold) {
        if (qAbs(relAccumX_) > qAbs(relAccumY_)) {
            emit inputAction(relAccumX_ > 0 ? "\x1b[C" : "\x1b[D");
        } else {
            emit inputAction(relAccumY_ > 0 ? "\x1b[B" : "\x1b[A");
        }
        relAccumX_ = 0;
        relAccumY_ = 0;
    }
}

} // namespace lww
