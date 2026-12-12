#pragma once

#include "PtyProcess.hpp"

#include <QColor>
#include <QFont>
#include <QPoint>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QWidget>

namespace lww {

struct TerminalCell {
    QChar ch = QLatin1Char(' ');
    QColor fg = QColor(225, 228, 232);
    QColor bg = QColor(0, 0, 0, 0); // transparent -> use widget background
    bool bold = false;
    bool reverse = false;
};

/**
 * @brief Lightweight ANSI/VT100/TrueColor terminal widget backed by PtyProcess.
 *        Supports btop++, cmatrix, and interactive CLI games like 2048.py,
 *        with an auto-restart watchdog on exit or trigger text (e.g., "GAME OVER").
 */
class TerminalWidget : public QWidget {
    Q_OBJECT

public:
    explicit TerminalWidget(QWidget* parent = nullptr);
    ~TerminalWidget() override;

    bool startCommand(const QString& command);
    void stopCommand();

    void setAutoRestart(bool enabled, int delayMs = 3000, const QString& triggerText = QString());
    void setBackgroundAlpha(int alpha);
    void setMouseToArrows(bool enabled);
    void sendRawInput(const QByteArray& data);

protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;

private slots:
    void onPtyOutput(const QByteArray& data);
    void onPtyExited(int exitCode);
    void triggerRestart();

private:
    enum class ParseState {
        Normal,
        Escape,
        EscapeConsumeOne,
        Csi,
        Osc,
        OscEscape
    };

    struct ScreenState {
        QVector<QVector<TerminalCell>> grid;
        int cursorRow = 0;
        int cursorCol = 0;
        int scrollTop = 0;
        int scrollBottom = 23;
    };

    void updateGridDimensions();
    void resizeBuffer(ScreenState& buf, int rows, int cols);
    void feedCodePoint(uint cp);
    void handleCsi(const QString& params, QChar finalChar);
    void handleSgr(const QStringList& args);
    void putChar(QChar ch);
    void newline();
    void scrollUp(int top, int bottom, int count = 1);
    void scrollDown(int top, int bottom, int count = 1);
    void clearScreen(int mode);
    void clearLine(int mode);
    void resetAttributes();
    void scheduleRestart();

    ScreenState& activeScreen();
    static QColor ansi16Color(int index, bool bright);
    static QColor xterm256Color(int index);

    PtyProcess pty_;
    QString currentCommand_;

    bool autoRestart_ = false;
    int restartDelayMs_ = 3000;
    QString restartTriggerText_;
    QString recentTextTail_;
    QTimer restartTimer_;
    bool restartScheduled_ = false;

    QFont font_;
    int cellWidth_ = 9;
    int cellHeight_ = 18;
    int baselineOffset_ = 14;
    int rows_ = 24;
    int cols_ = 80;
    int bgAlpha_ = 95;
    int paddingPx_ = 0;
    int cornerRadius_ = 0;
    QChar lastPrintedChar_ = QLatin1Char(' ');

    ScreenState primary_;
    ScreenState alternate_;
    bool useAlternate_ = false;
    bool cursorVisible_ = true;

    QColor curFg_ = QColor(225, 228, 232);
    QColor curBg_ = QColor(0, 0, 0, 0);
    bool curBold_ = false;
    bool curReverse_ = false;

    ParseState parseState_ = ParseState::Normal;
    QString csiBuffer_;
    QByteArray utf8Buffer_;

    bool mouseToArrows_ = false;
    QPoint lastMousePos_;
};

} // namespace lww
