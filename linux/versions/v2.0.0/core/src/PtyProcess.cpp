#include "PtyProcess.hpp"

#include <fcntl.h>
#include <pty.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cerrno>
#include <cstdlib>

namespace lww {

PtyProcess::PtyProcess(QObject* parent) : QObject(parent) {}

PtyProcess::~PtyProcess() {
    stop();
}

bool PtyProcess::start(const QString& command, int cols, int rows) {
    stop();

    struct winsize ws {};
    ws.ws_col = static_cast<unsigned short>(qMax(10, cols));
    ws.ws_row = static_cast<unsigned short>(qMax(4, rows));

    int master = -1;
    const pid_t pid = forkpty(&master, nullptr, nullptr, &ws);
    if (pid < 0) {
        return false;
    }

    if (pid == 0) {
        // Child process: set terminal environment and run via /bin/sh -c
        setenv("TERM", "xterm-256color", 1);
        setenv("COLORTERM", "truecolor", 1);
        const QByteArray cmdUtf8 = command.toUtf8();
        execl("/bin/sh", "sh", "-c", cmdUtf8.constData(), static_cast<char*>(nullptr));
        _exit(127);
    }

    masterFd_ = master;
    childPid_ = pid;

    // Set non-blocking mode on master FD for Qt event loop integration.
    const int flags = fcntl(masterFd_, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(masterFd_, F_SETFL, flags | O_NONBLOCK);
    }

    readNotifier_ = new QSocketNotifier(masterFd_, QSocketNotifier::Read, this);
    connect(readNotifier_, &QSocketNotifier::activated, this, &PtyProcess::onReadyRead);
    return true;
}

void PtyProcess::stop() {
    if (readNotifier_) {
        readNotifier_->setEnabled(false);
        readNotifier_->deleteLater();
        readNotifier_ = nullptr;
    }

    if (masterFd_ >= 0) {
        ::close(masterFd_);
        masterFd_ = -1;
    }

    if (childPid_ > 0) {
        ::kill(childPid_, SIGTERM);
        int status = 0;
        if (::waitpid(childPid_, &status, WNOHANG) == 0) {
            usleep(50000);
            if (::waitpid(childPid_, &status, WNOHANG) == 0) {
                ::kill(childPid_, SIGKILL);
                ::waitpid(childPid_, &status, 0);
            }
        }
        childPid_ = -1;
    }
}

bool PtyProcess::isRunning() const {
    return childPid_ > 0 && masterFd_ >= 0;
}

void PtyProcess::writeInput(const QByteArray& data) {
    if (masterFd_ >= 0 && !data.isEmpty()) {
        ssize_t written = ::write(masterFd_, data.constData(), static_cast<size_t>(data.size()));
        Q_UNUSED(written);
    }
}

void PtyProcess::resize(int cols, int rows) {
    if (masterFd_ >= 0) {
        struct winsize ws {};
        ws.ws_col = static_cast<unsigned short>(qMax(10, cols));
        ws.ws_row = static_cast<unsigned short>(qMax(4, rows));
        ::ioctl(masterFd_, TIOCSWINSZ, &ws);
    }
}

void PtyProcess::onReadyRead() {
    if (masterFd_ < 0) {
        return;
    }

    char buf[8192];
    while (true) {
        const ssize_t n = ::read(masterFd_, buf, sizeof(buf));
        if (n > 0) {
            emit outputReceived(QByteArray(buf, static_cast<qsizetype>(n)));
        } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
            int exitCode = 0;
            if (childPid_ > 0) {
                int status = 0;
                if (::waitpid(childPid_, &status, 0) > 0 && WIFEXITED(status)) {
                    exitCode = WEXITSTATUS(status);
                }
                childPid_ = -1;
            }
            if (readNotifier_) {
                readNotifier_->setEnabled(false);
                readNotifier_->deleteLater();
                readNotifier_ = nullptr;
            }
            if (masterFd_ >= 0) {
                ::close(masterFd_);
                masterFd_ = -1;
            }
            emit processExited(exitCode);
            break;
        } else {
            break;
        }
    }
}

} // namespace lww
