#include "TerminalWidget.hpp"

#include <QFontDatabase>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QtMath>

namespace lww {

TerminalWidget::TerminalWidget(QWidget* parent) : QWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_TranslucentBackground);
    setMouseTracking(true);

    font_ = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    font_.setPointSize(11);
    font_.setStyleHint(QFont::Monospace);

    const QFontMetrics fm(font_);
    cellWidth_ = qMax(6, fm.horizontalAdvance(QLatin1Char('M')));
    cellHeight_ = qMax(12, fm.height());
    baselineOffset_ = fm.ascent();

    updateGridDimensions();

    connect(&pty_, &PtyProcess::outputReceived, this, &TerminalWidget::onPtyOutput);
    connect(&pty_, &PtyProcess::processExited, this, &TerminalWidget::onPtyExited);

    restartTimer_.setSingleShot(true);
    connect(&restartTimer_, &QTimer::timeout, this, &TerminalWidget::triggerRestart);
}

TerminalWidget::~TerminalWidget() {
    restartTimer_.stop();
    pty_.stop();
}

bool TerminalWidget::startCommand(const QString& command) {
    currentCommand_ = command;
    restartScheduled_ = false;
    restartTimer_.stop();
    recentTextTail_.clear();
    resetAttributes();
    useAlternate_ = false;
    parseState_ = ParseState::Normal;
    csiBuffer_.clear();
    utf8Buffer_.clear();

    updateGridDimensions();
    clearScreen(2);
    activeScreen().cursorRow = 0;
    activeScreen().cursorCol = 0;
    update();

    return pty_.start(command, cols_, rows_);
}

void TerminalWidget::stopCommand() {
    restartTimer_.stop();
    restartScheduled_ = false;
    pty_.stop();
}

void TerminalWidget::setAutoRestart(bool enabled, int delayMs, const QString& triggerText) {
    autoRestart_ = enabled;
    restartDelayMs_ = qMax(200, delayMs);
    restartTriggerText_ = triggerText;
}

void TerminalWidget::setBackgroundAlpha(int alpha) {
    bgAlpha_ = qBound(0, alpha, 255);
    update();
}

void TerminalWidget::setMouseToArrows(bool enabled) {
    mouseToArrows_ = enabled;
}

void TerminalWidget::sendRawInput(const QByteArray& data) {
    pty_.writeInput(data);
}

TerminalWidget::ScreenState& TerminalWidget::activeScreen() {
    return useAlternate_ ? alternate_ : primary_;
}

void TerminalWidget::updateGridDimensions() {
    const int usableW = qMax(cellWidth_ * 10, width() - 2 * paddingPx_);
    const int usableH = qMax(cellHeight_ * 4, height() - 2 * paddingPx_);
    const int newCols = qMax(10, usableW / cellWidth_);
    const int newRows = qMax(4, usableH / cellHeight_);
    cols_ = newCols;
    rows_ = newRows;
    resizeBuffer(primary_, rows_, cols_);
    resizeBuffer(alternate_, rows_, cols_);
    pty_.resize(cols_, rows_);
}

void TerminalWidget::resizeBuffer(ScreenState& buf, int rows, int cols) {
    buf.grid.resize(rows);
    for (int r = 0; r < rows; ++r) {
        buf.grid[r].resize(cols);
    }
    buf.cursorRow = qBound(0, buf.cursorRow, rows - 1);
    buf.cursorCol = qBound(0, buf.cursorCol, cols - 1);
    buf.scrollTop = 0;
    buf.scrollBottom = rows - 1;
}

void TerminalWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    updateGridDimensions();
    update();
}

void TerminalWidget::paintEvent(QPaintEvent* /*event*/) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setFont(font_);

    // Full-screen translucent overlay over the wallpaper
    if (bgAlpha_ > 0) {
        if (cornerRadius_ > 0) {
            const QRectF cardRect(0.5, 0.5, width() - 1.0, height() - 1.0);
            painter.setBrush(QColor(10, 12, 18, bgAlpha_));
            painter.setPen(QPen(QColor(255, 255, 255, 38), 1.0));
            painter.drawRoundedRect(cardRect, cornerRadius_, cornerRadius_);
        } else {
            painter.fillRect(rect(), QColor(10, 12, 18, bgAlpha_));
        }
    }

    painter.translate(paddingPx_, paddingPx_);
    const ScreenState& scr = activeScreen();
    const int maxR = qMin(rows_, scr.grid.size());

    for (int r = 0; r < maxR; ++r) {
        const auto& row = scr.grid[r];
        const int y = r * cellHeight_;
        const int maxC = qMin(cols_, row.size());

        for (int c = 0; c < maxC; ++c) {
            const TerminalCell& cell = row[c];
            const int x = c * cellWidth_;

            QColor fg = cell.fg;
            QColor bg = cell.bg;
            if (cell.reverse) {
                fg = (cell.bg.alpha() > 0) ? cell.bg : QColor(14, 16, 20);
                bg = cell.fg;
            }

            if (bg.alpha() > 0) {
                painter.fillRect(x, y, cellWidth_, cellHeight_, bg);
            }

            if (cell.ch != QLatin1Char(' ')) {
                if (cell.bold) {
                    QFont boldFont = font_;
                    boldFont.setBold(true);
                    painter.setFont(boldFont);
                    painter.setPen(fg);
                    painter.drawText(x, y + baselineOffset_, QString(cell.ch));
                    painter.setFont(font_);
                } else {
                    painter.setPen(fg);
                    painter.drawText(x, y + baselineOffset_, QString(cell.ch));
                }
            }
        }
    }

    if (cursorVisible_ && scr.cursorRow >= 0 && scr.cursorRow < rows_ &&
        scr.cursorCol >= 0 && scr.cursorCol < cols_) {
        painter.fillRect(
            scr.cursorCol * cellWidth_,
            scr.cursorRow * cellHeight_,
            cellWidth_,
            cellHeight_,
            QColor(225, 228, 232, 110)
        );
    }
}

void TerminalWidget::keyPressEvent(QKeyEvent* event) {
    if (!pty_.isRunning()) {
        QWidget::keyPressEvent(event);
        return;
    }

    QByteArray out;
    const int key = event->key();
    const Qt::KeyboardModifiers mods = event->modifiers();

    switch (key) {
        case Qt::Key_Up: out = "\x1b[A"; break;
        case Qt::Key_Down: out = "\x1b[B"; break;
        case Qt::Key_Right: out = "\x1b[C"; break;
        case Qt::Key_Left: out = "\x1b[D"; break;
        case Qt::Key_Home: out = "\x1b[H"; break;
        case Qt::Key_End: out = "\x1b[F"; break;
        case Qt::Key_PageUp: out = "\x1b[5~"; break;
        case Qt::Key_PageDown: out = "\x1b[6~"; break;
        case Qt::Key_Delete: out = "\x1b[3~"; break;
        case Qt::Key_Backspace: out = "\x7f"; break;
        case Qt::Key_Return:
        case Qt::Key_Enter: out = "\r"; break;
        case Qt::Key_Tab: out = "\t"; break;
        case Qt::Key_Escape: out = "\x1b"; break;
        default: {
            if ((mods & Qt::ControlModifier) && key >= Qt::Key_A && key <= Qt::Key_Z) {
                const char ctrl = static_cast<char>(key - Qt::Key_A + 1);
                out.append(ctrl);
            } else if (!event->text().isEmpty()) {
                out = event->text().toUtf8();
            }
            break;
        }
    }

    if (!out.isEmpty()) {
        pty_.writeInput(out);
        event->accept();
    } else {
        QWidget::keyPressEvent(event);
    }
}

void TerminalWidget::mousePressEvent(QMouseEvent* event) {
    setFocus();
    if (mouseToArrows_ && pty_.isRunning()) {
        if (event->button() == Qt::LeftButton) {
            pty_.writeInput("\x1b[C"); // right
        } else if (event->button() == Qt::RightButton) {
            pty_.writeInput("\x1b[D"); // left
        }
    }
    lastMousePos_ = event->pos();
    QWidget::mousePressEvent(event);
}

void TerminalWidget::mouseMoveEvent(QMouseEvent* event) {
    if (mouseToArrows_ && pty_.isRunning()) {
        if (!lastMousePos_.isNull()) {
            const QPoint delta = event->pos() - lastMousePos_;
            const int threshold = 48;
            if (qAbs(delta.x()) >= threshold || qAbs(delta.y()) >= threshold) {
                if (qAbs(delta.x()) > qAbs(delta.y())) {
                    pty_.writeInput(delta.x() > 0 ? "\x1b[C" : "\x1b[D");
                } else {
                    pty_.writeInput(delta.y() > 0 ? "\x1b[B" : "\x1b[A");
                }
                lastMousePos_ = event->pos();
            }
        } else {
            lastMousePos_ = event->pos();
        }
    }
    QWidget::mouseMoveEvent(event);
}

void TerminalWidget::onPtyOutput(const QByteArray& data) {
    utf8Buffer_.append(data);

    // Decode valid UTF-8 sequences while preserving incomplete trailing bytes.
    int i = 0;
    const int len = utf8Buffer_.size();
    while (i < len) {
        const unsigned char b = static_cast<unsigned char>(utf8Buffer_[i]);
        uint cp = 0;
        int seqLen = 1;

        if (b < 0x80) {
            cp = b;
        } else if ((b & 0xE0) == 0xC0) {
            seqLen = 2;
            cp = b & 0x1F;
        } else if ((b & 0xF0) == 0xE0) {
            seqLen = 3;
            cp = b & 0x0F;
        } else if ((b & 0xF8) == 0xF0) {
            seqLen = 4;
            cp = b & 0x07;
        } else {
            cp = 0xFFFD;
        }

        if (i + seqLen > len) {
            break; // wait for remaining UTF-8 bytes
        }

        bool valid = true;
        for (int k = 1; k < seqLen; ++k) {
            const unsigned char cb = static_cast<unsigned char>(utf8Buffer_[i + k]);
            if ((cb & 0xC0) != 0x80) {
                valid = false;
                break;
            }
            cp = (cp << 6) | (cb & 0x3F);
        }

        if (!valid) {
            feedCodePoint(0xFFFD);
            ++i;
        } else {
            feedCodePoint(cp);
            i += seqLen;
        }
    }

    if (i > 0) {
        utf8Buffer_.remove(0, i);
    }

    if (autoRestart_ && !restartTriggerText_.isEmpty() && !restartScheduled_) {
        if (recentTextTail_.contains(restartTriggerText_, Qt::CaseInsensitive)) {
            scheduleRestart();
        }
    }

    update();
}

void TerminalWidget::onPtyExited(int /*exitCode*/) {
    if (autoRestart_ && !currentCommand_.isEmpty() && !restartScheduled_) {
        scheduleRestart();
    }
}

void TerminalWidget::scheduleRestart() {
    restartScheduled_ = true;
    restartTimer_.start(restartDelayMs_);
}

void TerminalWidget::triggerRestart() {
    if (!currentCommand_.isEmpty()) {
        startCommand(currentCommand_);
    }
}

void TerminalWidget::feedCodePoint(uint cp) {
    if (parseState_ == ParseState::Osc) {
        if (cp == 0x07) {
            parseState_ = ParseState::Normal;
        } else if (cp == 0x1B) {
            parseState_ = ParseState::OscEscape;
        }
        return;
    }
    if (parseState_ == ParseState::OscEscape) {
        if (cp == '\\') {
            parseState_ = ParseState::Normal;
        } else {
            parseState_ = ParseState::Osc;
        }
        return;
    }
    if (parseState_ == ParseState::EscapeConsumeOne) {
        parseState_ = ParseState::Normal;
        return;
    }
    if (parseState_ == ParseState::Escape) {
        if (cp == '[') {
            parseState_ = ParseState::Csi;
            csiBuffer_.clear();
        } else if (cp == ']') {
            parseState_ = ParseState::Osc;
        } else if (cp == '(' || cp == ')' || cp == '*' || cp == '+' || cp == '#') {
            // ISO-2022 charset / DEC line sequences (e.g. \x1b(B from ncurses/cmatrix)
            parseState_ = ParseState::EscapeConsumeOne;
        } else {
            if (cp == 'M') {
                scrollDown(activeScreen().scrollTop, activeScreen().scrollBottom, 1);
            }
            parseState_ = ParseState::Normal;
        }
        return;
    }
    if (parseState_ == ParseState::Csi) {
        if (cp >= 0x40 && cp <= 0x7E) {
            handleCsi(csiBuffer_, QChar(static_cast<char16_t>(cp)));
            parseState_ = ParseState::Normal;
        } else {
            csiBuffer_.append(QChar(static_cast<char16_t>(cp)));
        }
        return;
    }

    // Normal state
    ScreenState& scr = activeScreen();
    switch (cp) {
        case 0x1B:
            parseState_ = ParseState::Escape;
            break;
        case '\r':
            scr.cursorCol = 0;
            break;
        case '\n':
            newline();
            break;
        case '\b':
            if (scr.cursorCol > 0) {
                --scr.cursorCol;
            }
            break;
        case '\t': {
            const int nextTab = ((scr.cursorCol / 8) + 1) * 8;
            scr.cursorCol = qMin(cols_ - 1, nextTab);
            break;
        }
        case 0x07:
            break;
        default:
            if (cp >= 32) {
                const QChar qch = (cp <= 0xFFFF)
                    ? QChar(static_cast<char16_t>(cp))
                    : QChar(0xFFFD);
                putChar(qch);

                if (autoRestart_ && !restartTriggerText_.isEmpty()) {
                    recentTextTail_.append(qch);
                    if (recentTextTail_.size() > 256) {
                        recentTextTail_ = recentTextTail_.right(128);
                    }
                }
            }
            break;
    }
}

void TerminalWidget::putChar(QChar ch) {
    ScreenState& scr = activeScreen();
    if (scr.cursorCol >= cols_) {
        scr.cursorCol = 0;
        newline();
    }
    if (scr.cursorRow >= 0 && scr.cursorRow < rows_ &&
        scr.cursorCol >= 0 && scr.cursorCol < cols_) {
        TerminalCell& cell = scr.grid[scr.cursorRow][scr.cursorCol];
        cell.ch = ch;
        cell.fg = curFg_;
        cell.bg = curBg_;
        cell.bold = curBold_;
        cell.reverse = curReverse_;
        lastPrintedChar_ = ch;
    }
    ++scr.cursorCol;
}

void TerminalWidget::newline() {
    ScreenState& scr = activeScreen();
    if (scr.cursorRow >= scr.scrollBottom) {
        scrollUp(scr.scrollTop, scr.scrollBottom, 1);
    } else {
        ++scr.cursorRow;
    }
}

void TerminalWidget::scrollUp(int top, int bottom, int count) {
    ScreenState& scr = activeScreen();
    top = qBound(0, top, rows_ - 1);
    bottom = qBound(top, bottom, rows_ - 1);
    for (int n = 0; n < count; ++n) {
        for (int r = top; r < bottom; ++r) {
            scr.grid[r] = scr.grid[r + 1];
        }
        scr.grid[bottom].fill(TerminalCell{});
    }
}

void TerminalWidget::scrollDown(int top, int bottom, int count) {
    ScreenState& scr = activeScreen();
    top = qBound(0, top, rows_ - 1);
    bottom = qBound(top, bottom, rows_ - 1);
    for (int n = 0; n < count; ++n) {
        for (int r = bottom; r > top; --r) {
            scr.grid[r] = scr.grid[r - 1];
        }
        scr.grid[top].fill(TerminalCell{});
    }
}

void TerminalWidget::clearScreen(int mode) {
    ScreenState& scr = activeScreen();
    if (mode == 2 || mode == 3) {
        for (int r = 0; r < rows_; ++r) {
            scr.grid[r].fill(TerminalCell{});
        }
    } else if (mode == 0) {
        clearLine(0);
        for (int r = scr.cursorRow + 1; r < rows_; ++r) {
            scr.grid[r].fill(TerminalCell{});
        }
    } else if (mode == 1) {
        for (int r = 0; r < scr.cursorRow; ++r) {
            scr.grid[r].fill(TerminalCell{});
        }
        clearLine(1);
    }
}

void TerminalWidget::clearLine(int mode) {
    ScreenState& scr = activeScreen();
    if (scr.cursorRow < 0 || scr.cursorRow >= rows_) {
        return;
    }
    auto& row = scr.grid[scr.cursorRow];
    if (mode == 2) {
        row.fill(TerminalCell{});
    } else if (mode == 0) {
        for (int c = scr.cursorCol; c < cols_; ++c) {
            row[c] = TerminalCell{};
        }
    } else if (mode == 1) {
        for (int c = 0; c <= qMin(scr.cursorCol, cols_ - 1); ++c) {
            row[c] = TerminalCell{};
        }
    }
}

void TerminalWidget::handleCsi(const QString& params, QChar finalChar) {
    if (params.startsWith('?')) {
        const QStringList args = params.mid(1).split(';');
        for (const QString& arg : args) {
            const int code = arg.toInt();
            if (code == 1049 || code == 47 || code == 1047) {
                if (finalChar == 'h') {
                    useAlternate_ = true;
                    clearScreen(2);
                    activeScreen().cursorRow = 0;
                    activeScreen().cursorCol = 0;
                } else if (finalChar == 'l') {
                    useAlternate_ = false;
                }
            } else if (code == 25) {
                cursorVisible_ = (finalChar == 'h');
            }
        }
        return;
    }

    const QStringList args = params.isEmpty() ? QStringList{} : params.split(';');
    auto argAt = [&](int idx, int defVal) -> int {
        if (idx >= args.size() || args[idx].isEmpty()) {
            return defVal;
        }
        bool ok = false;
        const int v = args[idx].toInt(&ok);
        return ok ? v : defVal;
    };

    ScreenState& scr = activeScreen();
    switch (finalChar.unicode()) {
        case 'm':
            handleSgr(args);
            break;
        case 'H':
        case 'f':
            scr.cursorRow = qBound(0, argAt(0, 1) - 1, rows_ - 1);
            scr.cursorCol = qBound(0, argAt(1, 1) - 1, cols_ - 1);
            break;
        case 'A':
            scr.cursorRow = qMax(0, scr.cursorRow - qMax(1, argAt(0, 1)));
            break;
        case 'B':
            scr.cursorRow = qMin(rows_ - 1, scr.cursorRow + qMax(1, argAt(0, 1)));
            break;
        case 'C':
            scr.cursorCol = qMin(cols_ - 1, scr.cursorCol + qMax(1, argAt(0, 1)));
            break;
        case 'D':
            scr.cursorCol = qMax(0, scr.cursorCol - qMax(1, argAt(0, 1)));
            break;
        case 'G':
            scr.cursorCol = qBound(0, argAt(0, 1) - 1, cols_ - 1);
            break;
        case 'd':
            scr.cursorRow = qBound(0, argAt(0, 1) - 1, rows_ - 1);
            break;
        case 'J':
            clearScreen(argAt(0, 0));
            break;
        case 'K':
            clearLine(argAt(0, 0));
            break;
        case 'X': {
            const int n = qMax(1, argAt(0, 1));
            for (int c = scr.cursorCol; c < qMin(cols_, scr.cursorCol + n); ++c) {
                scr.grid[scr.cursorRow][c] = TerminalCell{};
            }
            break;
        }
        case 'r': {
            scr.scrollTop = qBound(0, argAt(0, 1) - 1, rows_ - 1);
            scr.scrollBottom = qBound(scr.scrollTop, argAt(1, rows_) - 1, rows_ - 1);
            scr.cursorRow = 0;
            scr.cursorCol = 0;
            break;
        }
        case 'S':
            scrollUp(scr.scrollTop, scr.scrollBottom, qMax(1, argAt(0, 1)));
            break;
        case 'T':
            scrollDown(scr.scrollTop, scr.scrollBottom, qMax(1, argAt(0, 1)));
            break;
        case 'b': {
            const int n = qBound(1, argAt(0, 1), cols_);
            for (int k = 0; k < n; ++k) {
                putChar(lastPrintedChar_);
            }
            break;
        }
        default:
            break;
    }
}

void TerminalWidget::handleSgr(const QStringList& args) {
    if (args.isEmpty()) {
        resetAttributes();
        return;
    }

    for (int i = 0; i < args.size(); ++i) {
        const int code = args[i].isEmpty() ? 0 : args[i].toInt();
        if (code == 0) {
            resetAttributes();
        } else if (code == 1) {
            curBold_ = true;
        } else if (code == 7) {
            curReverse_ = true;
        } else if (code == 22) {
            curBold_ = false;
        } else if (code == 27) {
            curReverse_ = false;
        } else if (code >= 30 && code <= 37) {
            curFg_ = ansi16Color(code - 30, false);
        } else if (code == 39) {
            curFg_ = QColor(225, 228, 232);
        } else if (code >= 40 && code <= 47) {
            curBg_ = ansi16Color(code - 40, false);
        } else if (code == 49) {
            curBg_ = QColor(0, 0, 0, 0);
        } else if (code >= 90 && code <= 97) {
            curFg_ = ansi16Color(code - 90, true);
        } else if (code >= 100 && code <= 107) {
            curBg_ = ansi16Color(code - 100, true);
        } else if ((code == 38 || code == 48) && i + 1 < args.size()) {
            const int mode = args[i + 1].toInt();
            if (mode == 5 && i + 2 < args.size()) {
                const QColor c = xterm256Color(args[i + 2].toInt());
                if (code == 38) curFg_ = c; else curBg_ = c;
                i += 2;
            } else if (mode == 2 && i + 4 < args.size()) {
                const QColor c(
                    qBound(0, args[i + 2].toInt(), 255),
                    qBound(0, args[i + 3].toInt(), 255),
                    qBound(0, args[i + 4].toInt(), 255)
                );
                if (code == 38) curFg_ = c; else curBg_ = c;
                i += 4;
            }
        }
    }
}

void TerminalWidget::resetAttributes() {
    curFg_ = QColor(225, 228, 232);
    curBg_ = QColor(0, 0, 0, 0);
    curBold_ = false;
    curReverse_ = false;
}

QColor TerminalWidget::ansi16Color(int index, bool bright) {
    static const QColor normal[8] = {
        {30, 34, 42}, {224, 108, 117}, {152, 195, 121}, {229, 192, 123},
        {97, 175, 239}, {198, 120, 221}, {86, 182, 194}, {200, 204, 212}
    };
    static const QColor hi[8] = {
        {92, 99, 112}, {255, 128, 138}, {175, 224, 140}, {245, 210, 145},
        {125, 196, 255}, {220, 145, 245}, {110, 210, 222}, {255, 255, 255}
    };
    const int idx = qBound(0, index, 7);
    return bright ? hi[idx] : normal[idx];
}

QColor TerminalWidget::xterm256Color(int index) {
    if (index < 16) {
        return ansi16Color(index % 8, index >= 8);
    }
    if (index >= 16 && index <= 231) {
        const int v = index - 16;
        const int r = (v / 36) % 6;
        const int g = (v / 6) % 6;
        const int b = v % 6;
        auto scale = [](int n) { return n == 0 ? 0 : 55 + n * 40; };
        return QColor(scale(r), scale(g), scale(b));
    }
    const int gray = 8 + qBound(0, index - 232, 23) * 10;
    return QColor(gray, gray, gray);
}

} // namespace lww
