#pragma once

#include <QByteArray>
#include <QObject>
#include <QSocketNotifier>
#include <QStringList>
#include <sys/types.h>

namespace lww {

/**
 * @brief Cross-Unix pseudo-terminal (PTY) process host.
 *        Runs interactive CLI programs (btop++, cmatrix, python3 2048.py)
 *        and emits raw output bytes reactively via QSocketNotifier.
 */
class PtyProcess : public QObject {
    Q_OBJECT

public:
    explicit PtyProcess(QObject* parent = nullptr);
    ~PtyProcess() override;

    bool start(const QString& command, int cols = 80, int rows = 24);
    void stop();
    bool isRunning() const;

    void writeInput(const QByteArray& data);
    void resize(int cols, int rows);

signals:
    void outputReceived(const QByteArray& data);
    void processExited(int exitCode);

private slots:
    void onReadyRead();

private:
    int masterFd_ = -1;
    pid_t childPid_ = -1;
    QSocketNotifier* readNotifier_ = nullptr;
};

} // namespace lww
