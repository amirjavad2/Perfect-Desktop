#pragma once

#include <QByteArray>
#include <QObject>
#include <QSocketNotifier>
#include <QVector>

namespace lww {

/**
 * @brief Reads global keyboard & mouse events from Linux /dev/input/event* (evdev).
 *        Works on both X11 and Wayland (requires user to be in the 'input' group).
 *        Includes a built-in safety hotkey (Super+Shift+G) to toggle global capture.
 */
class EvdevInputMonitor : public QObject {
    Q_OBJECT

public:
    explicit EvdevInputMonitor(bool startActive = false, QObject* parent = nullptr);
    ~EvdevInputMonitor() override;

    bool start();
    void stop();

    bool isActive() const { return active_; }
    void setActive(bool active);
    int openedDeviceCount() const { return fds_.size(); }

signals:
    void inputAction(const QByteArray& bytes);
    void activeChanged(bool active);

private slots:
    void onFdActivated(int fd);

private:
    void handleKeyEvent(unsigned short code, int value);
    void handleRelEvent(unsigned short code, int value);

    QVector<int> fds_;
    QVector<QSocketNotifier*> notifiers_;

    bool active_ = false;
    bool metaDown_ = false;
    bool shiftDown_ = false;
    int relAccumX_ = 0;
    int relAccumY_ = 0;
    static constexpr int kMouseThreshold = 64;
};

} // namespace lww
