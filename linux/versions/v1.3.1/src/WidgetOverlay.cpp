#include "WidgetOverlay.hpp"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QRandomGenerator>
#include <QScreen>
#include <QTcpSocket>
#include <cmath>
#include <thread>

namespace lww {

namespace {

class ScreenPeekWindow : public QWidget {
public:
    explicit ScreenPeekWindow() : QWidget(nullptr) {
        setWindowFlags(
            Qt::FramelessWindowHint |
            Qt::WindowStaysOnTopHint |
            Qt::Tool |
            Qt::WindowDoesNotAcceptFocus
        );
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    bool showHotkeys = false;
    bool showNet = false;
    QString netLevel;
    QString vpnStatus;
    int pingLocal = -1;
    int pingDns = -1;
    int pingGlobal = -1;
    int pingVpn = -1;
    double dlKbps = 0.0;
    double ulKbps = 0.0;
    QString netGuardStyle = "ping_list";

protected:
    void paintEvent(QPaintEvent* /*event*/) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRect r = rect().adjusted(2, 2, -2, -2);
        p.setBrush(QColor(12, 16, 24, 235));
        p.setPen(QPen(QColor(56, 189, 248, 200), 2));
        p.drawRoundedRect(r, 14, 14);

        if (showHotkeys) {
            p.setFont(QFont("Sans", 13, QFont::Bold));
            p.setPen(QColor(235, 242, 250));
            p.drawText(r.adjusted(20, 14, -20, -r.height() + 44), Qt::AlignLeft | Qt::AlignVCenter,
                       "Global Hotkeys (Hold Ctrl+Alt+H)");
            p.setFont(QFont("Monospace", 10));
            const QStringList lines = {
                "Ctrl+Alt+G   Toggle Game Input (2048)",
                "Ctrl+Alt+N   Next Wallpaper",
                "Ctrl+Alt+P   Pause / Resume Wallpaper",
                "Ctrl+Alt+Q   Next Quote",
                "Ctrl+Alt+S   Peek Net-Guard & Speed",
                "Ctrl+Alt+J   Select Next Task",
                "Ctrl+Alt+K   Toggle Selected Task",
                "Ctrl+Alt+H   Hold for Hotkey List"
            };
            for (int i = 0; i < lines.size(); ++i) {
                p.drawText(r.adjusted(20, 48 + i * 24, -20, -10), Qt::AlignLeft | Qt::AlignTop, lines[i]);
            }
        } else if (showNet) {
            auto fmtMs = [](int ms) { return ms >= 0 ? QString("%1 ms").arg(ms) : QString("timeout"); };
            auto fmtSpd = [](double kbps) {
                return kbps >= 1024.0 ? QString("%1 MB/s").arg(kbps / 1024.0, 0, 'f', 2)
                                      : QString("%1 KB/s").arg(kbps, 0, 'f', 1);
            };
            p.setFont(QFont("Sans", 12, QFont::Bold));
            p.setPen(QColor(56, 189, 248));
            p.drawText(r.adjusted(16, 10, -16, -r.height() + 36), Qt::AlignLeft | Qt::AlignVCenter,
                       "Net-Guard & Speed");

            p.setFont(QFont("Monospace", 10));
            p.setPen(QColor(230, 236, 244));
            const QStringList rows = {
                QString("Local Network   : %1").arg(fmtMs(pingLocal)),
                QString("Filtered / DNS  : %1").arg(fmtMs(pingDns)),
                QString("Full Open Net   : %1 (%2)").arg(fmtMs(pingGlobal), netLevel),
                QString("%1%2").arg(vpnStatus, pingVpn >= 0 ? QString(" (%1 ms)").arg(pingVpn) : ""),
                QString("Down: %1   |   Up: %2").arg(fmtSpd(dlKbps), fmtSpd(ulKbps))
            };
            for (int i = 0; i < rows.size(); ++i) {
                p.drawText(r.adjusted(16, 42 + i * 22, -16, -8), Qt::AlignLeft | Qt::AlignTop, rows[i]);
            }
        }
    }
};

} // namespace

WidgetOverlay::WidgetOverlay(QWidget* parent) : QWidget(parent) {
    setAttribute(Qt::WA_TranslucentBackground);

    connect(&tickTimer_, &QTimer::timeout, this, &WidgetOverlay::onTick);
    tickTimer_.start(1000);

    connect(&animTimer_, &QTimer::timeout, this, &WidgetOverlay::onAnimTick);
    connect(&quoteTimer_, &QTimer::timeout, this, &WidgetOverlay::onQuoteRotate);

    connect(&netGuardTimer_, &QTimer::timeout, this, &WidgetOverlay::checkNetGuard);
    netGuardTimer_.start(12000);

    netPeekHideTimer_.setSingleShot(true);
    connect(&netPeekHideTimer_, &QTimer::timeout, this, [this]() {
        showNetPeek_ = false;
        updateScreenPeek();
    });

    screenPeekWindow_ = new ScreenPeekWindow();
}

void WidgetOverlay::applyConfig(const WidgetSettings& settings, const QString& quotesFilePath) {
    settings_ = settings;
    loadQuotes(quotesFilePath);

    if (settings_.quoteWidget.enabled) {
        quoteTimer_.start(qMax(5, settings_.quoteIntervalSeconds) * 1000);
    } else {
        quoteTimer_.stop();
    }

    const bool anyAnimated =
        (settings_.timeWidget.enabled && settings_.timeWidget.visualEffect != "none") ||
        (settings_.dateWidget.enabled && settings_.dateWidget.visualEffect != "none") ||
        (settings_.weekdayWidget.enabled && settings_.weekdayWidget.visualEffect != "none") ||
        (settings_.statsWidget.enabled && settings_.statsWidget.visualEffect != "none") ||
        (settings_.netGuardWidget.enabled && settings_.netGuardWidget.visualEffect != "none") ||
        (settings_.netSpeedWidget.enabled && settings_.netSpeedWidget.visualEffect != "none") ||
        (settings_.quoteWidget.enabled && settings_.quoteWidget.visualEffect != "none") ||
        (settings_.tasksWidget.enabled && settings_.tasksWidget.visualEffect != "none");
    if (anyAnimated) {
        animTimer_.start(33);
    } else {
        animTimer_.stop();
    }

    const bool anyVisible = settings_.timeWidget.enabled || settings_.dateWidget.enabled ||
                            settings_.weekdayWidget.enabled || settings_.statsWidget.enabled ||
                            settings_.netGuardWidget.enabled || settings_.netSpeedWidget.enabled ||
                            settings_.quoteWidget.enabled || settings_.tasksWidget.enabled;
    setVisible(anyVisible);
    if (anyVisible) {
        sampleSystemStats();
        sampleNetworkSpeed();
        if (settings_.netGuardWidget.enabled) {
            checkNetGuard();
        }
        update();
    }
}

void WidgetOverlay::selectNextTask() {
    if (settings_.tasks.isEmpty()) return;
    selectedTaskIndex_ = (selectedTaskIndex_ + 1) % settings_.tasks.size();
    update();
}

void WidgetOverlay::toggleSelectedTask() {
    if (settings_.tasks.isEmpty()) return;
    const int idx = qBound(0, selectedTaskIndex_, settings_.tasks.size() - 1);
    settings_.tasks[idx].done = !settings_.tasks[idx].done;
    update();
}

void WidgetOverlay::setHotkeySheetVisible(bool visible) {
    if (showHotkeySheet_ == visible) return;
    showHotkeySheet_ = visible;
    updateScreenPeek();
}

void WidgetOverlay::triggerNetPeek() {
    showNetPeek_ = true;
    sampleNetworkSpeed();
    checkNetGuard();
    netPeekHideTimer_.start(qBound(1000, settings_.netPeekDurationMs, 60000));
    updateScreenPeek();
}

void WidgetOverlay::updateScreenPeek() {
    auto* win = static_cast<ScreenPeekWindow*>(screenPeekWindow_);
    if (!win) return;
    if (!showHotkeySheet_ && !showNetPeek_) {
        win->hide();
        return;
    }

    win->showHotkeys = showHotkeySheet_;
    win->showNet = showNetPeek_ && !showHotkeySheet_;
    win->netLevel = netLevel_;
    win->vpnStatus = vpnStatus_;
    win->pingLocal = pingLocalMs_;
    win->pingDns = pingDnsMs_;
    win->pingGlobal = pingGlobalMs_;
    win->pingVpn = pingVpnMs_;
    win->dlKbps = dlKbps_;
    win->ulKbps = ulKbps_;
    win->netGuardStyle = settings_.netGuardStyle;

    const QRect scr = QApplication::primaryScreen()
        ? QApplication::primaryScreen()->geometry()
        : QRect(0, 0, 1920, 1080);

    if (showHotkeySheet_) {
        const int w = 460;
        const int h = 256;
        win->setGeometry(scr.x() + (scr.width() - w) / 2, scr.y() + (scr.height() - h) / 2, w, h);
    } else {
        const int w = 400;
        const int h = 166;
        const int m = 28;
        int x = scr.x() + scr.width() - w - m;
        int y = scr.y() + m;
        if (settings_.netPeekPosition == "top_left") {
            x = scr.x() + m;
            y = scr.y() + m;
        } else if (settings_.netPeekPosition == "bottom_left") {
            x = scr.x() + m;
            y = scr.y() + scr.height() - h - m;
        } else if (settings_.netPeekPosition == "bottom_right") {
            x = scr.x() + scr.width() - w - m;
            y = scr.y() + scr.height() - h - m;
        }
        win->setGeometry(x, y, w, h);
    }

    win->show();
    win->raise();
    win->update();
}

void WidgetOverlay::onAnimTick() {
    animPhase_ += 0.08;
    if (isVisible()) {
        update();
    }
}

void WidgetOverlay::setBackgroundLuminance(double luma) {
    bgLuminance_ = qBound(0.0, luma, 1.0);
    if (isVisible()) {
        update();
    }
}

void WidgetOverlay::setBackgroundSample(const QImage& sample) {
    bgSample_ = sample;
    if (isVisible()) {
        update();
    }
}

void WidgetOverlay::loadQuotes(const QString& quotesFilePath) {
    quotes_.clear();

    QFile f(quotesFilePath);
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isArray()) {
            for (const QJsonValue& v : doc.array()) {
                if (!v.isObject()) continue;
                const QJsonObject o = v.toObject();
                const QString cat = o.value("category").toString();
                if (!settings_.quoteCategory.isEmpty() && settings_.quoteCategory != "all" &&
                    cat.compare(settings_.quoteCategory, Qt::CaseInsensitive) != 0) {
                    continue;
                }
                quotes_.append({
                    o.value("text").toString(),
                    o.value("author").toString("Unknown"),
                    cat
                });
            }
        }
    }

    for (const QString& custom : settings_.customQuotes) {
        if (!custom.trimmed().isEmpty()) {
            quotes_.append({custom.trimmed(), "Custom", "custom"});
        }
    }

    if (quotes_.isEmpty()) {
        quotes_.append({"Simplicity is the ultimate sophistication.", "Leonardo da Vinci", "design"});
    }
    quoteIndex_ = QRandomGenerator::global()->bounded(quotes_.size());
}

void WidgetOverlay::nextQuote() {
    if (quotes_.isEmpty()) return;
    quoteIndex_ = (quoteIndex_ + 1) % quotes_.size();
    update();
}

void WidgetOverlay::onQuoteRotate() {
    nextQuote();
}

void WidgetOverlay::onTick() {
    animPhase_ += 0.35;
    if (settings_.statsWidget.enabled) {
        sampleSystemStats();
    }
    if (settings_.netSpeedWidget.enabled || showNetPeek_) {
        sampleNetworkSpeed();
    }
    if (isVisible()) {
        update();
    }
}

void WidgetOverlay::sampleNetworkSpeed() {
    QFile netFile("/proc/net/dev");
    if (!netFile.open(QIODevice::ReadOnly)) return;
    unsigned long long rxTotal = 0;
    unsigned long long txTotal = 0;
    while (!netFile.atEnd()) {
        const QString line = QString::fromUtf8(netFile.readLine()).trimmed();
        if (!line.contains(':')) continue;
        const QString iface = line.section(':', 0, 0).trimmed();
        if (iface == "lo") continue;
        const QStringList cols = line.section(':', 1).simplified().split(' ');
        if (cols.size() >= 9) {
            rxTotal += cols[0].toULongLong();
            txTotal += cols[8].toULongLong();
        }
    }
    if (prevRxBytes_ > 0 && rxTotal >= prevRxBytes_) {
        dlKbps_ = (rxTotal - prevRxBytes_) / 1024.0;
        ulKbps_ = (txTotal - prevTxBytes_) / 1024.0;
    }
    prevRxBytes_ = rxTotal;
    prevTxBytes_ = txTotal;
}

void WidgetOverlay::checkNetGuard() {
    if (netCheckRunning_) return;
    netCheckRunning_ = true;

    QStringList vpns;
    const QStringList ifaces = QDir("/sys/class/net").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& name : ifaces) {
        if (name.startsWith("tun") || name.startsWith("wg") || name.startsWith("ppp") ||
            name.startsWith("proton") || name.startsWith("nord")) {
            vpns.append(name);
        }
    }
    const bool hasVpn = !vpns.isEmpty();
    const bool hasAnyIface = !ifaces.isEmpty();
    const QString vpnStr = hasVpn ? QString("VPN: Active (%1)").arg(vpns.join(", ")) : QString("VPN: Inactive");

    std::thread([this, hasVpn, hasAnyIface, vpnStr]() {
        auto pingHost = [](const QString& host, quint16 port, int timeoutMs) -> int {
            QTcpSocket sock;
            QElapsedTimer timer;
            timer.start();
            sock.connectToHost(host, port);
            const bool ok = sock.waitForConnected(timeoutMs);
            const int ms = ok ? static_cast<int>(timer.elapsed()) : -1;
            sock.abort();
            return ms;
        };

        const int localMs = pingHost("127.0.0.1", 22, 150) >= 0 ? 1 : (hasAnyIface ? 2 : -1);
        const int dnsMs = pingHost("1.1.1.1", 53, 800);
        const int globalMs = (dnsMs >= 0) ? pingHost("github.com", 443, 1200) : -1;
        const int vpnMs = hasVpn ? pingHost("8.8.8.8", 53, 1200) : -1;

        QString level = "Offline";
        if (globalMs >= 0) {
            level = "Full Open Internet";
        } else if (dnsMs >= 0) {
            level = "Filtered / Restricted";
        } else if (hasAnyIface) {
            level = "Local / National Only";
        }

        QMetaObject::invokeMethod(this, [this, localMs, dnsMs, globalMs, vpnMs, level, vpnStr]() {
            pingLocalMs_ = localMs;
            pingDnsMs_ = dnsMs;
            pingGlobalMs_ = globalMs;
            pingVpnMs_ = vpnMs;
            netLevel_ = level;
            vpnStatus_ = vpnStr;
            netCheckRunning_ = false;
            if (showNetPeek_) {
                updateScreenPeek();
            }
            if (isVisible()) {
                update();
            }
        }, Qt::QueuedConnection);
    }).detach();
}

void WidgetOverlay::sampleGpuAsync() {
    if (gpuQueryRunning_) return;
    gpuQueryRunning_ = true;

    auto* proc = new QProcess(this);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc](int exitCode, QProcess::ExitStatus) {
        if (exitCode == 0) {
            const QString out = QString::fromUtf8(proc->readAllStandardOutput()).trimmed();
            bool ok = false;
            const double val = out.section('\n', 0, 0).trimmed().toDouble(&ok);
            if (ok) {
                gpuPercent_ = val;
            }
        }
        gpuQueryRunning_ = false;
        proc->deleteLater();
    });
    proc->start("nvidia-smi", {"--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"});
}

void WidgetOverlay::sampleSystemStats() {
    QFile statFile("/proc/stat");
    if (statFile.open(QIODevice::ReadOnly)) {
        const QByteArray line = statFile.readLine();
        const QList<QByteArray> parts = line.simplified().split(' ');
        if (parts.size() >= 5 && parts[0] == "cpu") {
            long long user = parts[1].toLongLong();
            long long nice = parts[2].toLongLong();
            long long sys = parts[3].toLongLong();
            long long idle = parts[4].toLongLong();
            long long iowait = parts.size() > 5 ? parts[5].toLongLong() : 0;
            long long total = user + nice + sys + idle + iowait;
            long long dTotal = total - prevTotal_;
            long long dIdle = (idle + iowait) - prevIdle_;
            if (prevTotal_ > 0 && dTotal > 0) {
                cpuPercent_ = 100.0 * static_cast<double>(dTotal - dIdle) / static_cast<double>(dTotal);
            }
            prevTotal_ = total;
            prevIdle_ = idle + iowait;
        }
    }

    // /proc/meminfo reports size()==0, so readAll() instead of atEnd() loop
    QFile memFile("/proc/meminfo");
    if (memFile.open(QIODevice::ReadOnly)) {
        long long memTotalKb = 0;
        long long memAvailKb = 0;
        const QList<QByteArray> lines = memFile.readAll().split('\n');
        for (const QByteArray& line : lines) {
            if (line.startsWith("MemTotal:")) {
                memTotalKb = line.simplified().split(' ').value(1).toLongLong();
            } else if (line.startsWith("MemAvailable:")) {
                memAvailKb = line.simplified().split(' ').value(1).toLongLong();
            }
        }
        if (memTotalKb > 0) {
            ramTotalGb_ = memTotalKb / (1024.0 * 1024.0);
            ramUsedGb_ = (memTotalKb - memAvailKb) / (1024.0 * 1024.0);
        }
    }

    bool foundSysfsGpu = false;
    const QStringList cards = QDir("/sys/class/drm").entryList({"card*"}, QDir::Dirs);
    for (const QString& c : cards) {
        QFile gf(QString("/sys/class/drm/%1/device/gpu_busy_percent").arg(c));
        if (gf.open(QIODevice::ReadOnly)) {
            bool ok = false;
            const double val = QString::fromUtf8(gf.readAll()).trimmed().toDouble(&ok);
            if (ok) {
                gpuPercent_ = val;
                foundSysfsGpu = true;
                break;
            }
        }
    }
    if (!foundSysfsGpu) {
        sampleGpuAsync();
    }
}

QRect WidgetOverlay::resolveRect(const WidgetStyleConfig& s) const {
    const int w = qBound(60, s.width, qMax(60, width()));
    const int h = qBound(36, s.height, qMax(36, height()));
    int x = 0;
    int y = 0;
    if (s.posUnit == "pixels") {
        x = qBound(0, qRound(s.x), qMax(0, width() - w));
        y = qBound(0, qRound(s.y), qMax(0, height() - h));
    } else {
        // 0% = left/top edge, 50% = exact center, 100% = right/bottom edge
        x = qRound((width() - w) * (qBound(0.0, s.x, 100.0) / 100.0));
        y = qRound((height() - h) * (qBound(0.0, s.y, 100.0) / 100.0));
    }
    return QRect(x, y, w, h);
}

void WidgetOverlay::drawStyledBox(QPainter& p, const QRect& r, const WidgetStyleConfig& s) const {
    const bool applyToBox = (s.effectTarget == "all" || s.effectTarget == "box");
    const QString eff = applyToBox ? s.visualEffect : QString("none");
    if (s.bgAlpha <= 0 && s.borderThickness <= 0 && eff == "none") {
        return;
    }
    QColor bg(s.bgColor);
    if (!bg.isValid()) bg = QColor(14, 18, 26);
    bg.setAlpha(qBound(0, s.bgAlpha, 255));

    QColor accent(s.accentColor);
    if (!accent.isValid()) accent = QColor(56, 189, 248);

    if (eff == "neon") {
        for (int g = 5; g >= 1; --g) {
            QColor glow = accent;
            glow.setAlpha(70 / g);
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(glow, s.borderThickness + g * 3));
            p.drawRoundedRect(r.adjusted(-g, -g, g, g), s.cornerRadius + g, s.cornerRadius + g);
        }
    }

    p.save();
    QPainterPath clipPath;
    clipPath.addRoundedRect(r, s.cornerRadius, s.cornerRadius);
    p.setClipPath(clipPath);

    if (eff == "glass") {
        QLinearGradient lg(r.topLeft(), r.bottomLeft());
        QColor topCol = bg.lighter(145);
        topCol.setAlpha(qMin(255, bg.alpha() + 35));
        lg.setColorAt(0.0, topCol);
        lg.setColorAt(0.45, bg);
        lg.setColorAt(1.0, bg.darker(115));
        p.fillRect(r, lg);
        p.setPen(QPen(QColor(255, 255, 255, 70), 1));
        p.drawLine(r.left() + s.cornerRadius, r.top() + 1, r.right() - s.cornerRadius, r.top() + 1);
    } else if (eff == "water") {
        QLinearGradient wg(r.topLeft(), r.bottomLeft());
        wg.setColorAt(0.0, QColor(8, 35, 60, qMax(110, bg.alpha())));
        wg.setColorAt(1.0, QColor(12, 85, 125, qMax(130, bg.alpha())));
        p.fillRect(r, wg);
        // Animated multi-wave caustic surface
        QPainterPath wavePath;
        const double baseY = r.top() + r.height() * 0.45;
        wavePath.moveTo(r.left(), r.bottom());
        for (int x = r.left(); x <= r.right(); x += 6) {
            const double dx = (x - r.left()) * 0.035;
            const double y = baseY + 6.0 * std::sin(dx + animPhase_) + 3.0 * std::cos(dx * 1.7 - animPhase_ * 1.3);
            wavePath.lineTo(x, y);
        }
        wavePath.lineTo(r.right(), r.bottom());
        wavePath.closeSubpath();
        p.fillPath(wavePath, QColor(56, 189, 248, 55));
    } else {
        p.fillRect(r, bg);
    }
    p.restore();

    if (eff == "lightning") {
        p.save();
        QColor boltCol = accent;
        boltCol.setAlpha(210);
        p.setPen(QPen(boltCol, 2.0));
        auto* rng = QRandomGenerator::global();
        QPainterPath bolt;
        bolt.moveTo(r.left() + 8, r.top());
        for (int x = r.left() + 24; x < r.right() - 8; x += 22) {
            bolt.lineTo(x, r.top() + rng->bounded(-5, 6));
        }
        bolt.lineTo(r.right() - 8, r.top());
        p.drawPath(bolt);
        p.setPen(QPen(QColor(255, 255, 255, 190), 1.0));
        p.drawPath(bolt);
        p.restore();
    }

    if (s.borderThickness > 0 && s.borderAlpha > 0) {
        QColor bc = (eff == "neon") ? accent.lighter(135) : QColor(s.borderColor);
        if (!bc.isValid()) bc = Qt::white;
        bc.setAlpha(eff == "neon" ? 240 : qBound(0, s.borderAlpha, 255));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(bc, s.borderThickness));
        p.drawRoundedRect(r, s.cornerRadius, s.cornerRadius);
    }
}

void WidgetOverlay::drawProgressBar(QPainter& p, const QRect& r, double pct, const WidgetStyleConfig& s) const {
    const double frac = qBound(0.0, pct / 100.0, 1.0);
    QColor accent(s.accentColor);
    if (!accent.isValid()) accent = QColor(56, 189, 248);
    const bool applyToBar = (s.effectTarget == "all" || s.effectTarget == "bar_ring");
    const QString eff = applyToBar ? s.visualEffect : QString("none");

    if (s.displayStyle == "led_bar") {
        const int segs = qBound(3, s.barSegments, 30);
        const int gap = 3;
        const double segW = (r.width() - (segs - 1) * gap) / static_cast<double>(segs);
        const int lit = qRound(frac * segs);
        p.setPen(Qt::NoPen);
        for (int i = 0; i < segs; ++i) {
            const QRectF sr(r.x() + i * (segW + gap), r.y(), segW, r.height());
            const double posRatio = static_cast<double>(i) / segs;
            QColor segCol = (posRatio < 0.60) ? QColor(34, 197, 94)
                          : (posRatio < 0.85) ? QColor(234, 179, 8)
                                              : QColor(239, 68, 68);
            if (i >= lit) {
                segCol.setAlpha(40);
            } else if (eff == "neon") {
                QColor glow = segCol;
                glow.setAlpha(90);
                p.setBrush(glow);
                p.drawRoundedRect(sr.adjusted(-2, -2, 2, 2), 3, 3);
            }
            p.setBrush(segCol);
            p.drawRoundedRect(sr, 2, 2);
        }
        return;
    }

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 35));
    p.drawRoundedRect(r, r.height() / 2.0, r.height() / 2.0);
    if (frac > 0.0) {
        const QRect fill(r.x(), r.y(), qMax(4, qRound(r.width() * frac)), r.height());
        if (eff == "neon") {
            QColor glow = accent;
            glow.setAlpha(85);
            p.setBrush(glow);
            p.drawRoundedRect(fill.adjusted(-2, -2, 2, 2), r.height() / 2.0, r.height() / 2.0);
            p.setBrush(accent.lighter(135));
        } else if (eff == "water") {
            QLinearGradient wg(fill.topLeft(), fill.topRight());
            const double shift = 0.5 + 0.4 * std::sin(animPhase_);
            wg.setColorAt(0.0, accent.darker(120));
            wg.setColorAt(qBound(0.1, shift, 0.9), accent.lighter(140));
            wg.setColorAt(1.0, accent);
            p.setBrush(wg);
        } else {
            p.setBrush(accent);
        }
        p.drawRoundedRect(fill, r.height() / 2.0, r.height() / 2.0);
    }
}

void WidgetOverlay::drawProgressRing(QPainter& p, const QRect& r, double pct, const QString& label, const WidgetStyleConfig& s, const QColor& textCol) const {
    const double frac = qBound(0.0, pct / 100.0, 1.0);
    QColor accent(s.accentColor);
    if (!accent.isValid()) accent = QColor(56, 189, 248);
    const bool applyToRing = (s.effectTarget == "all" || s.effectTarget == "bar_ring");
    const QString eff = applyToRing ? s.visualEffect : QString("none");
    const int thick = qBound(2, s.ringThickness, 20);

    const int side = qMin(r.width(), r.height()) - 10;
    const QRect arcRect(r.x() + (r.width() - side) / 2, r.y() + 5, side, side);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 35), thick));
    p.drawArc(arcRect, 0, 360 * 16);

    if (eff == "neon") {
        QColor glow = accent;
        glow.setAlpha(75);
        p.setPen(QPen(glow, thick + 6, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(arcRect, 90 * 16, -qRound(360.0 * 16.0 * frac));
    }
    p.setPen(QPen(eff == "neon" ? accent.lighter(135) : accent, thick, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(arcRect, 90 * 16, -qRound(360.0 * 16.0 * frac));
    p.setPen(textCol);
    p.drawText(arcRect, Qt::AlignCenter, label);
}

void WidgetOverlay::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QDateTime now = QDateTime::currentDateTime();

    auto makeFont = [](const WidgetStyleConfig& s, int sizeDelta = 0, int weight = QFont::Normal) {
        QFont f;
        f.setFamily(s.fontFamily);
        f.setPointSize(qMax(6, s.fontSize + sizeDelta));
        f.setWeight(static_cast<QFont::Weight>(weight));
        if (s.letterSpacing != 0.0) {
            f.setLetterSpacing(QFont::AbsoluteSpacing, s.letterSpacing);
        }
        if (s.wordSpacing != 0.0) {
            f.setWordSpacing(s.wordSpacing);
        }
        return f;
    };

    auto drawSpacedText = [&](QPainter& painter, const QRect& rect, int flags, const QString& text, const WidgetStyleConfig& s) {
        auto renderToPainter = [&](QPainter& tp, const QRect& tr) {
            if (s.wordSpacing == 0.0 || !text.contains(' ') || (flags & Qt::TextWordWrap)) {
                tp.drawText(tr, flags, text);
                return;
            }
            const QFontMetrics fm(tp.font());
            const QStringList words = text.split(' ');
            const double spaceW = fm.horizontalAdvance(QLatin1Char(' ')) + s.wordSpacing;
            double totalW = 0.0;
            for (int i = 0; i < words.size(); ++i) {
                totalW += fm.horizontalAdvance(words[i]);
                if (i + 1 < words.size()) totalW += spaceW;
            }
            double x = tr.x();
            if (flags & Qt::AlignHCenter) {
                x = tr.x() + (tr.width() - totalW) / 2.0;
            } else if (flags & Qt::AlignRight) {
                x = tr.right() - totalW;
            }
            const int y = tr.y() + (tr.height() + fm.ascent() - fm.descent()) / 2;
            for (int i = 0; i < words.size(); ++i) {
                tp.drawText(QPointF(x, y), words[i]);
                x += fm.horizontalAdvance(words[i]) + spaceW;
            }
        };

        auto blendModeFor = [](const QString& m) -> QPainter::CompositionMode {
            if (m == "difference") return QPainter::CompositionMode_Difference;
            if (m == "exclusion") return QPainter::CompositionMode_Exclusion;
            if (m == "overlay") return QPainter::CompositionMode_Overlay;
            if (m == "soft_light") return QPainter::CompositionMode_SoftLight;
            if (m == "hard_light") return QPainter::CompositionMode_HardLight;
            if (m == "screen") return QPainter::CompositionMode_Screen;
            if (m == "multiply") return QPainter::CompositionMode_Multiply;
            if (m == "color_dodge") return QPainter::CompositionMode_ColorDodge;
            if (m == "color_burn") return QPainter::CompositionMode_ColorBurn;
            return QPainter::CompositionMode_SourceOver;
        };

        auto applyTextEffect = [&](QPainter& tp) {
            const bool applyToText = (s.effectTarget == "all" || s.effectTarget == "text");
            const QString tEff = (s.textEffect != "none")
                ? s.textEffect
                : (applyToText && s.visualEffect == "neon" ? QString("neon_glow") : QString("none"));
            if (tEff == "none") return;

            QColor accent(s.accentColor);
            if (!accent.isValid()) accent = QColor(56, 189, 248);
            const QPen origPen = tp.pen();

            if (tEff == "shadow") {
                tp.setPen(QColor(0, 0, 0, 175));
                renderToPainter(tp, rect.translated(2, 2));
                tp.setPen(origPen);
            } else if (tEff == "outline") {
                tp.setPen(QColor(0, 0, 0, 220));
                for (const QPoint& off : {QPoint(-1, 0), QPoint(1, 0), QPoint(0, -1), QPoint(0, 1)}) {
                    renderToPainter(tp, rect.translated(off));
                }
                tp.setPen(origPen);
            } else if (tEff == "neon_glow") {
                for (int g = 4; g >= 1; --g) {
                    QColor gc = accent;
                    gc.setAlpha(75 / g);
                    tp.setPen(gc);
                    renderToPainter(tp, rect.translated(-g, 0));
                    renderToPainter(tp, rect.translated(g, 0));
                    renderToPainter(tp, rect.translated(0, -g));
                    renderToPainter(tp, rect.translated(0, g));
                }
                tp.setPen(origPen);
            }
        };

        if (s.adaptiveColor && !bgSample_.isNull() &&
            rect.width() > 0 && rect.height() > 0 && width() > 0 && height() > 0) {
            const QPainter::CompositionMode compMode = blendModeFor(s.adaptiveMode);
            if (compMode != QPainter::CompositionMode_SourceOver) {
                // Photoshop-style blend against exact 1:1 background crop, masked to text glyph alpha
                QImage mask(rect.size(), QImage::Format_ARGB32_Premultiplied);
                mask.fill(Qt::transparent);
                {
                    QPainter mp(&mask);
                    mp.setFont(painter.font());
                    mp.setPen(Qt::white);
                    renderToPainter(mp, QRect(QPoint(0, 0), rect.size()));
                }

                const QRect clamped = rect.intersected(bgSample_.rect());
                if (!clamped.isEmpty()) {
                    QImage blended(rect.size(), QImage::Format_ARGB32_Premultiplied);
                    blended.fill(Qt::transparent);
                    {
                        QPainter bp(&blended);
                        bp.drawImage(clamped.topLeft() - rect.topLeft(), bgSample_, clamped);
                        bp.setCompositionMode(compMode);
                        QImage fgLayer(rect.size(), QImage::Format_ARGB32_Premultiplied);
                        fgLayer.fill(Qt::transparent);
                        {
                            QPainter fp(&fgLayer);
                            fp.setFont(painter.font());
                            QColor tc(s.textColor);
                            if (!tc.isValid()) tc = Qt::white;
                            fp.setPen(tc);
                            renderToPainter(fp, QRect(QPoint(0, 0), rect.size()));
                        }
                        bp.drawImage(0, 0, fgLayer);
                        // Keep only the text glyph silhouette
                        bp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                        bp.drawImage(0, 0, mask);
                    }
                    painter.drawImage(rect.topLeft(), blended);
                    return;
                }
            } else if (s.adaptiveMode == "per_pixel") {
                QImage mask(rect.size(), QImage::Format_ARGB32);
                mask.fill(Qt::transparent);
                {
                    QPainter mp(&mask);
                    mp.setFont(painter.font());
                    mp.setPen(Qt::white);
                    renderToPainter(mp, QRect(QPoint(0, 0), rect.size()));
                }
                const int sw = bgSample_.width();
                const int sh = bgSample_.height();
                for (int y = 0; y < mask.height(); ++y) {
                    QRgb* rowPtr = reinterpret_cast<QRgb*>(mask.scanLine(y));
                    const int sy = qBound(0, ((rect.y() + y) * sh) / height(), sh - 1);
                    const QRgb* bgRow = reinterpret_cast<const QRgb*>(bgSample_.constScanLine(sy));
                    for (int x = 0; x < mask.width(); ++x) {
                        const int alpha = qAlpha(rowPtr[x]);
                        if (alpha == 0) continue;
                        const int sx = qBound(0, ((rect.x() + x) * sw) / width(), sw - 1);
                        const QRgb bgPx = bgRow[sx];
                        const double luma = (0.299 * qRed(bgPx) + 0.587 * qGreen(bgPx) + 0.114 * qBlue(bgPx)) / 255.0;
                        if (luma > 0.55) {
                            rowPtr[x] = qRgba(18, 22, 32, alpha);
                        } else {
                            rowPtr[x] = qRgba(242, 246, 252, alpha);
                        }
                    }
                }
                painter.drawImage(rect.topLeft(), mask);
                return;
            }
        }

        applyTextEffect(painter);
        renderToPainter(painter, rect);
    };

    auto regionLuminance = [&](const QRect& r) -> double {
        if (bgSample_.isNull() || width() <= 0 || height() <= 0) {
            return bgLuminance_;
        }
        const int sx0 = qBound(0, (r.left() * bgSample_.width()) / width(), bgSample_.width() - 1);
        const int sy0 = qBound(0, (r.top() * bgSample_.height()) / height(), bgSample_.height() - 1);
        const int sx1 = qBound(sx0, (r.right() * bgSample_.width()) / width(), bgSample_.width() - 1);
        const int sy1 = qBound(sy0, (r.bottom() * bgSample_.height()) / height(), bgSample_.height() - 1);
        double sum = 0.0;
        int cnt = 0;
        for (int y = sy0; y <= sy1; ++y) {
            for (int x = sx0; x <= sx1; ++x) {
                const QColor c = bgSample_.pixelColor(x, y);
                sum += (0.299 * c.red() + 0.587 * c.green() + 0.114 * c.blue()) / 255.0;
                ++cnt;
            }
        }
        return cnt > 0 ? (sum / cnt) : bgLuminance_;
    };

    auto textColorFor = [&](const WidgetStyleConfig& s, const QRect& r) -> QColor {
        if (s.adaptiveColor) {
            return (regionLuminance(r) > 0.55) ? QColor(18, 22, 32, 235) : QColor(242, 246, 252, 235);
        }
        return QColor(s.textColor);
    };

    // 1. Conky-style Adaptive Weekday Widget
    if (settings_.weekdayWidget.enabled) {
        const auto& s = settings_.weekdayWidget;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);

        const QString dayStr = now.toString("dddd").toUpper();
        QFont wf = makeFont(s, 0, QFont::Bold);
        if (s.letterSpacing == 0.0) {
            wf.setLetterSpacing(QFont::PercentageSpacing, 112);
        }
        p.setFont(wf);

        const double luma = regionLuminance(r);
        QColor fg = textColorFor(s, r);
        if (!(s.adaptiveColor && s.adaptiveMode == "per_pixel")) {
            QColor shadow = (s.adaptiveColor && luma > 0.55)
                ? QColor(255, 255, 255, 110)
                : QColor(0, 0, 0, 150);
            p.setPen(shadow);
            p.drawText(r.translated(2, 2), Qt::AlignCenter, dayStr);
        }
        p.setPen(fg);
        drawSpacedText(p, r, Qt::AlignCenter, dayStr, s);
    }

    // 2. Time Widget
    if (settings_.timeWidget.enabled) {
        const auto& s = settings_.timeWidget;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);
        p.setFont(makeFont(s, 0, QFont::Bold));
        p.setPen(textColorFor(s, r));
        const QString timeStr = now.toString(settings_.clock24h ? "HH:mm" : "hh:mm AP");
        drawSpacedText(p, r.adjusted(14, 8, -14, -8), Qt::AlignCenter, timeStr, s);
    }

    // 3. Date Widget (independent from Time)
    if (settings_.dateWidget.enabled) {
        const auto& s = settings_.dateWidget;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);
        p.setFont(makeFont(s));
        p.setPen(textColorFor(s, r));
        drawSpacedText(p, r.adjusted(14, 8, -14, -8), Qt::AlignCenter, now.toString(settings_.dateFormat), s);
    }

    // 4. System Stats Widget (CPU, RAM, GPU with box / bar / ring styles)
    if (settings_.statsWidget.enabled) {
        const auto& s = settings_.statsWidget;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);
        const QColor fg = textColorFor(s, r);
        QColor accent(s.accentColor);
        if (!accent.isValid()) accent = QColor(56, 189, 248);

        const double ramPct = (ramTotalGb_ > 0.0) ? (100.0 * ramUsedGb_ / ramTotalGb_) : 0.0;
        const double gpuVal = (gpuPercent_ >= 0.0) ? gpuPercent_ : 0.0;
        const QString gpuText = (gpuPercent_ >= 0.0)
            ? QString("GPU: %1%").arg(gpuPercent_, 0, 'f', 0)
            : QString("GPU: N/A");

        p.setFont(makeFont(s, 0, QFont::Medium));
        if (s.displayStyle == "ring") {
            const int colW = r.width() / 3;
            drawProgressRing(p, QRect(r.x(), r.y() + 6, colW, r.height() - 12), cpuPercent_, QString("CPU\n%1%").arg(qRound(cpuPercent_)), s, fg);
            drawProgressRing(p, QRect(r.x() + colW, r.y() + 6, colW, r.height() - 12), ramPct, QString("RAM\n%1%").arg(qRound(ramPct)), s, fg);
            drawProgressRing(p, QRect(r.x() + colW * 2, r.y() + 6, colW, r.height() - 12), gpuVal, gpuPercent_ >= 0 ? QString("GPU\n%1%").arg(qRound(gpuVal)) : "GPU\nN/A", s, fg);
        } else {
            p.setPen(fg);
            const int rowH = (r.height() - 16) / 3;
            drawSpacedText(p, QRect(r.x() + 14, r.y() + 6, r.width() - 28, rowH), Qt::AlignLeft | Qt::AlignVCenter,
                           QString("CPU: %1%").arg(cpuPercent_, 0, 'f', 1), s);
            drawSpacedText(p, QRect(r.x() + 14, r.y() + 6 + rowH, r.width() - 28, rowH), Qt::AlignLeft | Qt::AlignVCenter,
                           QString("RAM: %1 / %2 GB").arg(ramUsedGb_, 0, 'f', 1).arg(ramTotalGb_, 0, 'f', 1), s);
            drawSpacedText(p, QRect(r.x() + 14, r.y() + 6 + rowH * 2, r.width() - 28, rowH), Qt::AlignLeft | Qt::AlignVCenter,
                           gpuText, s);
            if (s.displayStyle == "bar" || s.displayStyle == "led_bar") {
                const int bt = qBound(3, s.barThickness, 20);
                drawProgressBar(p, QRect(r.x() + 14, r.y() + 6 + rowH - bt - 1, r.width() - 28, bt), cpuPercent_, s);
                drawProgressBar(p, QRect(r.x() + 14, r.y() + 6 + rowH * 2 - bt - 1, r.width() - 28, bt), ramPct, s);
                drawProgressBar(p, QRect(r.x() + 14, r.y() + 6 + rowH * 3 - bt - 1, r.width() - 28, bt), gpuVal, s);
            }
        }
    }

    // 4b. Net-Guard Widget
    if (settings_.netGuardWidget.enabled) {
        const auto& s = settings_.netGuardWidget;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);
        p.setFont(makeFont(s, 0, QFont::Medium));
        p.setPen(textColorFor(s, r));
        if (settings_.netGuardStyle == "ping_list") {
            auto fmtMs = [](int ms) { return ms >= 0 ? QString("%1ms").arg(ms) : QString("timeout"); };
            const QString line1 = QString("Local: %1  |  DNS/Filtered: %2").arg(fmtMs(pingLocalMs_), fmtMs(pingDnsMs_));
            const QString line2 = QString("Open: %1 (%2)  |  %3%4")
                .arg(fmtMs(pingGlobalMs_), netLevel_, vpnStatus_,
                     pingVpnMs_ >= 0 ? QString(" %1ms").arg(pingVpnMs_) : QString());
            drawSpacedText(p, r.adjusted(14, 10, -14, -r.height() / 2), Qt::AlignLeft | Qt::AlignVCenter, line1, s);
            drawSpacedText(p, r.adjusted(14, r.height() / 2, -14, -10), Qt::AlignLeft | Qt::AlignVCenter, line2, s);
        } else {
            drawSpacedText(p, r.adjusted(14, 10, -14, -r.height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
                           "Net-Guard: " + netLevel_, s);
            drawSpacedText(p, r.adjusted(14, r.height() / 2, -14, -10), Qt::AlignLeft | Qt::AlignVCenter,
                           vpnStatus_, s);
        }
    }

    // 4c. Network Speed Widget
    if (settings_.netSpeedWidget.enabled) {
        const auto& s = settings_.netSpeedWidget;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);
        p.setFont(makeFont(s, 0, QFont::Medium));
        p.setPen(textColorFor(s, r));
        auto fmtSpeed = [](double kbps) -> QString {
            return kbps >= 1024.0 ? QString("%1 MB/s").arg(kbps / 1024.0, 0, 'f', 2)
                                  : QString("%1 KB/s").arg(kbps, 0, 'f', 1);
        };
        drawSpacedText(p, r.adjusted(14, 10, -14, -r.height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
                       "Down: " + fmtSpeed(dlKbps_), s);
        drawSpacedText(p, r.adjusted(14, r.height() / 2, -14, -10), Qt::AlignLeft | Qt::AlignVCenter,
                       "Up:   " + fmtSpeed(ulKbps_), s);
    }

    // 5. Quote Widget (NO quotation marks, NO italic author/category)
    quoteRect_ = QRect();
    if (settings_.quoteWidget.enabled && !quotes_.isEmpty()) {
        const auto& s = settings_.quoteWidget;
        const QRect r = resolveRect(s);
        quoteRect_ = r;
        drawStyledBox(p, r, s);

        const QuoteItem& q = quotes_[quoteIndex_ % quotes_.size()];
        p.setFont(makeFont(s));
        const QColor baseFg = textColorFor(s, r);
        p.setPen(baseFg);
        drawSpacedText(p, r.adjusted(16, 12, -16, -30), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, q.text, s);

        QFont af = makeFont(s, -2, QFont::Normal);
        p.setFont(af);
        QColor authorCol = baseFg;
        authorCol.setAlpha(185);
        p.setPen(authorCol);
        const QString meta = q.category.isEmpty()
            ? QString("— %1").arg(q.author)
            : QString("— %1 · %2").arg(q.author, q.category);
        drawSpacedText(p, r.adjusted(16, r.height() - 28, -16, -8), Qt::AlignRight | Qt::AlignVCenter, meta, s);
    }

    // 6. Task List Widget
    taskHitboxes_.clear();
    if (settings_.tasksWidget.enabled) {
        const auto& s = settings_.tasksWidget;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);

        const QColor baseFg = textColorFor(s, r);
        p.setFont(makeFont(s, 1, QFont::Bold));
        p.setPen(baseFg);
        drawSpacedText(p, r.adjusted(14, 10, -14, -r.height() + 34), Qt::AlignLeft | Qt::AlignVCenter, "Tasks", s);

        QFont tf = makeFont(s);
        const int lineH = qMax(22, s.fontSize + 12);
        for (int i = 0; i < settings_.tasks.size(); ++i) {
            const int yPos = r.y() + 38 + i * lineH;
            if (yPos + lineH > r.bottom() - 6) break;
            const QRect rowRect(r.x() + 14, yPos, r.width() - 28, lineH);
            taskHitboxes_.append({rowRect, i});

            const TaskEntry& t = settings_.tasks[i];
            tf.setStrikeOut(t.done);
            p.setFont(tf);
            QColor tc = baseFg;
            if (t.done) tc.setAlpha(130);
            p.setPen(tc);
            const QString sel = (i == selectedTaskIndex_) ? "> " : "  ";
            drawSpacedText(p, rowRect, Qt::AlignLeft | Qt::AlignVCenter, sel + (t.done ? "[x] " : "[ ] ") + t.text, s);
        }
    }
}

void WidgetOverlay::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        if (settings_.quoteClickToSkip && quoteRect_.isValid() && quoteRect_.contains(event->pos())) {
            nextQuote();
            event->accept();
            return;
        }
        for (const auto& pair : taskHitboxes_) {
            if (pair.first.contains(event->pos())) {
                const int idx = pair.second;
                if (idx >= 0 && idx < settings_.tasks.size()) {
                    settings_.tasks[idx].done = !settings_.tasks[idx].done;
                    update();
                    event->accept();
                    return;
                }
            }
        }
    }
    QWidget::mousePressEvent(event);
}

} // namespace lww
