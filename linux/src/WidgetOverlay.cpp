#include "WidgetOverlay.hpp"
#include "EffectRenderer.hpp"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFont>
#include <QFontDatabase>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QNetworkInterface>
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

QFont buildExactFont(
    const QString& rawFamily,
    const QString& rawStyle,
    int pointSize,
    double letterSpacing = 0.0,
    double wordSpacing = 0.0
) {
    QString fam = rawFamily.trimmed();
    if (fam.contains(',')) fam = fam.section(',', 0, 0).trimmed();
    QString st = rawStyle.trimmed();
    const int pt = qMax(6, pointSize);

    // Match exact family case-insensitively in QFontDatabase
    const QStringList families = QFontDatabase::families();
    for (const QString& cand : families) {
        if (cand.compare(fam, Qt::CaseInsensitive) == 0) {
            fam = cand;
            break;
        }
    }

    // Match exact style face in QFontDatabase::styles(fam)
    if (!st.isEmpty()) {
        const QStringList styles = QFontDatabase::styles(fam);
        if (!styles.contains(st, Qt::CaseInsensitive)) {
            for (const QString& candSt : styles) {
                if (candSt.contains(st, Qt::CaseInsensitive) || st.contains(candSt, Qt::CaseInsensitive)) {
                    st = candSt;
                    break;
                }
            }
        } else {
            for (const QString& candSt : styles) {
                if (candSt.compare(st, Qt::CaseInsensitive) == 0) {
                    st = candSt;
                    break;
                }
            }
        }
    }

    QFont f = st.isEmpty() ? QFontDatabase::font(fam, QString(), pt)
                           : QFontDatabase::font(fam, st, pt);
    f.setPointSize(pt);
    if (!st.isEmpty()) {
        f.setStyleName(st);
    }
    if (letterSpacing != 0.0) {
        f.setLetterSpacing(QFont::AbsoluteSpacing, letterSpacing);
    }
    if (wordSpacing != 0.0) {
        f.setWordSpacing(wordSpacing);
    }
    return f;
}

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
    WidgetStyleConfig style;
    QImage bgSample;
    QSize screenSize;
    double animPhase = 0.0;
    QMap<QString, QString> hotkeys;
    QString netLevel;
    QString vpnStatus;
    int pingLocal = -1;
    int pingDns = -1;
    int pingGlobal = -1;
    int pingVpn = -1;
    double dlKbps = 0.0;
    double ulKbps = 0.0;
    QString netGuardStyle = "layers";

protected:
    void paintEvent(QPaintEvent* /*event*/) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        const QRect r = rect().adjusted(2, 2, -2, -2);
        EffectRenderer::drawBox(p, r, style, bgSample, screenSize, animPhase);
        QColor fg(style.textColor);
        if (!fg.isValid()) fg = QColor(235, 242, 250);
        QColor accent(style.accentColor);
        if (!accent.isValid()) accent = QColor(56, 189, 248);

        const QFont titleFont = buildExactFont(
            style.subFontFamily.isEmpty() ? style.fontFamily : style.subFontFamily,
            style.subFontStyle.isEmpty() ? style.fontStyle : style.subFontStyle,
            style.subFontSize > 0 ? style.subFontSize : (style.fontSize + 2),
            style.letterSpacing, style.wordSpacing
        );
        const QFont bodyFont = buildExactFont(
            style.fontFamily, style.fontStyle, style.fontSize,
            style.letterSpacing, style.wordSpacing
        );

        if (showHotkeys) {
            p.setFont(titleFont);
            p.setPen(fg);
            const QString hkSheet = hotkeys.value("toggle_hotkey_sheet", "Ctrl+Alt+H");
            EffectRenderer::drawText(p, r.adjusted(18, 12, -18, -r.height() + 44), Qt::AlignLeft | Qt::AlignVCenter,
                                     QString("Global Hotkeys (Hold %1)").arg(hkSheet), style, fg, bgSample, screenSize, animPhase);
            p.setFont(bodyFont);
            const QStringList lines = {
                QString("%1   Toggle Game Input (2048)").arg(hotkeys.value("toggle_game_input", "Ctrl+Alt+G"), -14),
                QString("%1   Next Wallpaper").arg(hotkeys.value("next_wallpaper", "Ctrl+Alt+N"), -14),
                QString("%1   Pause / Resume Wallpaper").arg(hotkeys.value("toggle_pause", "Ctrl+Alt+P"), -14),
                QString("%1   Next Quote").arg(hotkeys.value("next_quote", "Ctrl+Alt+Q"), -14),
                QString("%1   Peek Net-Guard & Speed").arg(hotkeys.value("toggle_net_peek", "Ctrl+Alt+S"), -14),
                QString("%1   Select Next Task").arg(hotkeys.value("task_next", "Ctrl+Alt+J"), -14),
                QString("%1   Toggle Selected Task").arg(hotkeys.value("task_toggle", "Ctrl+Alt+K"), -14),
                QString("%1   Hold for Hotkey List").arg(hkSheet, -14),
            };
            const int rowH = qMax(20, style.fontSize + 10);
            for (int i = 0; i < lines.size(); ++i) {
                const int y = r.y() + 46 + i * rowH;
                if (y + rowH > r.bottom() - 6) break;
                EffectRenderer::drawText(p, QRect(r.x() + 18, y, r.width() - 36, rowH),
                                         Qt::AlignLeft | Qt::AlignVCenter, lines[i], style, fg, bgSample, screenSize, animPhase);
            }
        } else if (showNet) {
            auto fmtMs = [](int ms) { return ms >= 0 ? QString("%1 ms").arg(ms) : QString("timeout"); };
            auto fmtSpd = [](double kbps) {
                return kbps >= 1024.0 ? QString("%1 MB/s").arg(kbps / 1024.0, 0, 'f', 2)
                                      : QString("%1 KB/s").arg(kbps, 0, 'f', 1);
            };
            p.setFont(titleFont);
            p.setPen(accent);
            EffectRenderer::drawText(p, r.adjusted(16, 10, -16, -r.height() + 38), Qt::AlignLeft | Qt::AlignVCenter,
                                     "Net-Guard & Speed", style, accent, bgSample, screenSize, animPhase);

            p.setFont(bodyFont);
            p.setPen(fg);
            const QStringList rows = {
                QString("Local Network   : %1").arg(fmtMs(pingLocal)),
                QString("Filtered / DNS  : %1").arg(fmtMs(pingDns)),
                QString("Full Open Net   : %1 (%2)").arg(fmtMs(pingGlobal), netLevel),
                QString("%1%2").arg(vpnStatus, pingVpn >= 0 ? QString(" (%1 ms)").arg(pingVpn) : ""),
                QString("Down: %1   |   Up: %2").arg(fmtSpd(dlKbps), fmtSpd(ulKbps))
            };
            const int rowH = qMax(20, style.fontSize + 10);
            for (int i = 0; i < rows.size(); ++i) {
                const int y = r.y() + 42 + i * rowH;
                if (y + rowH > r.bottom() - 6) break;
                EffectRenderer::drawText(p, QRect(r.x() + 16, y, r.width() - 32, rowH),
                                         Qt::AlignLeft | Qt::AlignVCenter, rows[i], style, fg, bgSample, screenSize, animPhase);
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

    connect(&bgFadeTimer_, &QTimer::timeout, this, [this]() {
        bgBlend_ = qMin(1.0, bgBlend_ + 0.12);
        if (bgBlend_ >= 1.0) {
            bgFadeTimer_.stop();
            prevBgSample_ = QImage();
        }
        if (isVisible()) update();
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
        (settings_.timeWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.timeWidget)) ||
        (settings_.dateWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.dateWidget)) ||
        (settings_.weekdayWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.weekdayWidget)) ||
        (settings_.statsWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.statsWidget)) ||
        (settings_.cpuWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.cpuWidget)) ||
        (settings_.ramWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.ramWidget)) ||
        (settings_.gpuWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.gpuWidget)) ||
        (settings_.netGuardWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.netGuardWidget)) ||
        (settings_.netSpeedWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.netSpeedWidget)) ||
        (settings_.quoteWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.quoteWidget)) ||
        (settings_.tasksWidget.enabled && EffectRenderer::hasAnimatedEffects(settings_.tasksWidget));
    if (anyAnimated) {
        animTimer_.start(33);
    } else {
        animTimer_.stop();
    }

    const bool anyVisible = settings_.timeWidget.enabled || settings_.dateWidget.enabled ||
                            settings_.weekdayWidget.enabled || settings_.statsWidget.enabled ||
                            settings_.cpuWidget.enabled || settings_.ramWidget.enabled ||
                            settings_.gpuWidget.enabled ||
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
    win->style = win->showHotkeys ? settings_.hotkeySheetPopup : settings_.netPeekPopup;
    win->bgSample = bgSample_;
    win->screenSize = size();
    win->animPhase = animPhase_;
    win->hotkeys = settings_.hotkeys;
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

    const auto& ps = win->style;
    const int w = qBound(160, ps.width, qMax(160, scr.width()));
    const int h = qBound(80, ps.height, qMax(80, scr.height()));
    int x = 0;
    int y = 0;
    if (ps.posUnit == "pixels") {
        x = scr.x() + qBound(0, qRound(ps.x), qMax(0, scr.width() - w));
        y = scr.y() + qBound(0, qRound(ps.y), qMax(0, scr.height() - h));
    } else {
        x = scr.x() + qRound((scr.width() - w) * (qBound(0.0, ps.x, 100.0) / 100.0));
        y = scr.y() + qRound((scr.height() - h) * (qBound(0.0, ps.y, 100.0) / 100.0));
    }
    win->setGeometry(x, y, w, h);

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

void WidgetOverlay::setBackgroundSample(const QImage& sample, bool animate) {
    if (animate && !bgSample_.isNull() && !sample.isNull() && bgSample_.size() == sample.size()) {
        prevBgSample_ = bgSample_;
        bgSample_ = sample;
        bgBlend_ = 0.0;
        bgFadeTimer_.start(30);
    } else {
        bgFadeTimer_.stop();
        prevBgSample_ = QImage();
        bgSample_ = sample;
        bgBlend_ = 1.0;
    }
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
    if (settings_.statsWidget.enabled || settings_.cpuWidget.enabled ||
        settings_.ramWidget.enabled || settings_.gpuWidget.enabled) {
        sampleSystemStats();
    }
    if (settings_.netSpeedWidget.enabled || settings_.netGuardWidget.enabled || showNetPeek_) {
        sampleNetworkSpeed();
        sampleAdapters();
    }
    if (isVisible()) {
        update();
    }
}

void WidgetOverlay::sampleAdapters() {
    QList<AdapterInfo> list;
    const QStringList ifaces = QDir("/sys/class/net").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    QMap<QString, QString> ipMap;
    for (const QNetworkInterface& ni : QNetworkInterface::allInterfaces()) {
        for (const QNetworkAddressEntry& ae : ni.addressEntries()) {
            if (ae.ip().protocol() == QAbstractSocket::IPv4Protocol) {
                ipMap.insert(ni.name(), ae.ip().toString());
                break;
            }
        }
    }
    for (const QString& name : ifaces) {
        if (name == "lo") continue;
        if (!settings_.selectedInterfaces.isEmpty() && !settings_.selectedInterfaces.contains(name)) {
            continue;
        }
        AdapterInfo info;
        info.name = name;
        info.isVpn = name.startsWith("tun") || name.startsWith("tap") || name.startsWith("wg") ||
                     name.startsWith("ppp") || name.startsWith("tailscale") || name.startsWith("proton") ||
                     name.startsWith("nord") || name.startsWith("mullvad");
        QFile op(QString("/sys/class/net/%1/operstate").arg(name));
        if (op.open(QIODevice::ReadOnly)) {
            const QString st = QString::fromUtf8(op.readAll()).trimmed().toLower();
            info.isUp = (st == "up" || st == "unknown"); // tun/wg often report "unknown" when active
        }
        info.ip = ipMap.value(name);
        if (!info.ip.isEmpty()) info.isUp = true;
        list.append(info);
    }
    adapters_ = list;
}

void WidgetOverlay::sampleNetworkSpeed() {
    // /proc/net/dev reports size()==0, so readAll().split('\n') instead of atEnd()
    QFile netFile("/proc/net/dev");
    if (!netFile.open(QIODevice::ReadOnly)) return;
    unsigned long long rxTotal = 0;
    unsigned long long txTotal = 0;
    const QList<QByteArray> lines = netFile.readAll().split('\n');
    for (const QByteArray& raw : lines) {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (!line.contains(':')) continue;
        const QString iface = line.section(':', 0, 0).trimmed();
        if (iface == "lo") continue;
        const QStringList cols = line.section(':', 1).simplified().split(' ');
        if (cols.size() >= 9) {
            const unsigned long long rx = cols[0].toULongLong();
            const unsigned long long tx = cols[8].toULongLong();
            if (prevIfaceBytes_.contains(iface)) {
                const auto prev = prevIfaceBytes_.value(iface);
                const double d = (rx >= prev.first) ? (rx - prev.first) / 1024.0 : 0.0;
                const double u = (tx >= prev.second) ? (tx - prev.second) / 1024.0 : 0.0;
                ifaceSpeeds_[iface] = {d, u};
            }
            prevIfaceBytes_[iface] = {rx, tx};
            if (settings_.selectedInterfaces.isEmpty() || settings_.selectedInterfaces.contains(iface)) {
                rxTotal += rx;
                txTotal += tx;
            }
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

    QString ethIf, wifiIf, vpnIf;
    QStringList vpns;
    const QStringList ifaces = QDir("/sys/class/net").entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    auto isIfaceUp = [](const QString& n) -> bool {
        QFile f(QString("/sys/class/net/%1/operstate").arg(n));
        if (f.open(QIODevice::ReadOnly)) {
            const QString st = QString::fromUtf8(f.readAll()).trimmed().toLower();
            return st == "up" || st == "unknown";
        }
        return false;
    };
    for (const QString& name : ifaces) {
        if (name == "lo") continue;
        if (!settings_.selectedInterfaces.isEmpty() && !settings_.selectedInterfaces.contains(name)) {
            continue;
        }
        if (name.startsWith("tun") || name.startsWith("tap") || name.startsWith("wg") ||
            name.startsWith("ppp") || name.startsWith("tailscale") || name.startsWith("proton") ||
            name.startsWith("nord") || name.startsWith("mullvad")) {
            vpns.append(name);
            if (vpnIf.isEmpty() && isIfaceUp(name)) vpnIf = name;
        } else if (name.startsWith("wl") && wifiIf.isEmpty() && isIfaceUp(name)) {
            wifiIf = name;
        } else if ((name.startsWith("en") || name.startsWith("eth")) && ethIf.isEmpty() && isIfaceUp(name)) {
            ethIf = name;
        }
    }
    const bool hasVpn = !vpns.isEmpty();
    const bool hasAnyIface = !ifaces.isEmpty();
    const QString vpnStr = hasVpn ? QString("VPN: Active (%1)").arg(vpns.join(", ")) : QString("VPN: Inactive");

    std::thread([this, hasVpn, hasAnyIface, vpnStr, ethIf, wifiIf, vpnIf]() {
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

        auto pingViaIface = [](const QString& iface, const QString& target) -> int {
            if (iface.isEmpty()) return -1;
            QProcess proc;
            proc.start("ping", {"-I", iface, "-c", "1", "-W", "1", target});
            if (!proc.waitForFinished(1300) || proc.exitCode() != 0) return -1;
            const QString out = QString::fromUtf8(proc.readAllStandardOutput());
            const int idx = out.indexOf("time=");
            if (idx >= 0) {
                const QString sub = out.mid(idx + 5).section(' ', 0, 0).trimmed();
                bool ok = false;
                const double ms = sub.toDouble(&ok);
                if (ok) return qMax(1, qRound(ms));
            }
            return 1;
        };

        const int localMs = pingHost("127.0.0.1", 22, 150) >= 0 ? 1 : (hasAnyIface ? 2 : -1);
        const int dnsMs = pingHost("1.1.1.1", 53, 800);
        const int globalMs = (dnsMs >= 0) ? pingHost("github.com", 443, 1200) : -1;
        const int vpnMs = hasVpn ? pingHost("8.8.8.8", 53, 1200) : -1;

        std::array<std::array<int, 3>, 3> mat{};
        const QString colIfs[3] = {ethIf, wifiIf, vpnIf};
        for (int c = 0; c < 3; ++c) {
            if (colIfs[c].isEmpty()) {
                mat[c] = {-1, -1, -1};
            } else {
                mat[c][0] = pingViaIface(colIfs[c], "192.168.1.1");
                if (mat[c][0] < 0) mat[c][0] = 1; // Interface is UP locally even if gateway differs
                mat[c][1] = pingViaIface(colIfs[c], "1.1.1.1");
                mat[c][2] = (mat[c][1] >= 0) ? pingViaIface(colIfs[c], "8.8.8.8") : -1;
            }
        }

        QString level = "Offline";
        if (globalMs >= 0) {
            level = "Full Open Internet";
        } else if (dnsMs >= 0) {
            level = "Filtered / Restricted";
        } else if (hasAnyIface) {
            level = "Local / National Only";
        }

        const bool c0 = !ethIf.isEmpty(), c1 = !wifiIf.isEmpty(), c2 = !vpnIf.isEmpty();
        QMetaObject::invokeMethod(this, [this, localMs, dnsMs, globalMs, vpnMs, level, vpnStr, mat, c0, c1, c2]() {
            pingLocalMs_ = localMs;
            pingDnsMs_ = dnsMs;
            pingGlobalMs_ = globalMs;
            pingVpnMs_ = vpnMs;
            netLevel_ = level;
            vpnStatus_ = vpnStr;
            netColUp_[0] = c0; netColUp_[1] = c1; netColUp_[2] = c2;
            for (int c = 0; c < 3; ++c)
                for (int r = 0; r < 3; ++r)
                    netMatrix_[c][r] = mat[c][r];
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
            const QString line = QString::fromUtf8(proc->readAllStandardOutput()).section('\n', 0, 0).trimmed();
            const QStringList cols = line.split(',');
            if (cols.size() >= 9) {
                gpuName_ = cols[0].trimmed();
                bool ok = false;
                double v = cols[1].trimmed().toDouble(&ok); if (ok) gpuPercent_ = v;
                v = cols[2].trimmed().toDouble(&ok); if (ok) gpuVramUsedMb_ = v;
                v = cols[3].trimmed().toDouble(&ok); if (ok) gpuVramTotalMb_ = v;
                v = cols[4].trimmed().toDouble(&ok); if (ok) gpuTempC_ = v;
                v = cols[5].trimmed().toDouble(&ok); if (ok) gpuFanPct_ = v;
                v = cols[6].trimmed().toDouble(&ok); if (ok) gpuPowerW_ = v;
                int iv = cols[7].trimmed().toInt(&ok); if (ok) gpuClockMHz_ = iv;
                iv = cols[8].trimmed().toInt(&ok); if (ok) gpuMemClockMHz_ = iv;
            }
        }
        gpuQueryRunning_ = false;
        proc->deleteLater();
    });
    proc->start("nvidia-smi", {
        "--query-gpu=name,utilization.gpu,memory.used,memory.total,temperature.gpu,fan.speed,power.draw,clocks.current.graphics,clocks.current.memory",
        "--format=csv,noheader,nounits"
    });
}

void WidgetOverlay::sampleSystemStats() {
    // 1. CPU total + per-core usage from /proc/stat
    QFile statFile("/proc/stat");
    if (statFile.open(QIODevice::ReadOnly)) {
        const QList<QByteArray> statLines = statFile.readAll().split('\n');
        QList<double> newCorePcts;
        int coreIdx = 0;
        for (const QByteArray& raw : statLines) {
            const QList<QByteArray> parts = raw.simplified().split(' ');
            if (parts.size() < 5) continue;
            if (parts[0] == "cpu") {
                const long long user = parts[1].toLongLong();
                const long long nice = parts[2].toLongLong();
                const long long sys = parts[3].toLongLong();
                const long long idle = parts[4].toLongLong();
                const long long iowait = parts.size() > 5 ? parts[5].toLongLong() : 0;
                const long long total = user + nice + sys + idle + iowait;
                const long long dTotal = total - prevTotal_;
                const long long dIdle = (idle + iowait) - prevIdle_;
                if (prevTotal_ > 0 && dTotal > 0) {
                    cpuPercent_ = 100.0 * static_cast<double>(dTotal - dIdle) / static_cast<double>(dTotal);
                }
                prevTotal_ = total;
                prevIdle_ = idle + iowait;
            } else if (parts[0].startsWith("cpu") && parts[0].size() > 3) {
                const long long user = parts[1].toLongLong();
                const long long nice = parts[2].toLongLong();
                const long long sys = parts[3].toLongLong();
                const long long idle = parts[4].toLongLong();
                const long long iowait = parts.size() > 5 ? parts[5].toLongLong() : 0;
                const long long total = user + nice + sys + idle + iowait;
                while (prevCoreTotal_.size() <= coreIdx) {
                    prevCoreTotal_.append(0);
                    prevCoreIdle_.append(0);
                }
                const long long dTotal = total - prevCoreTotal_[coreIdx];
                const long long dIdle = (idle + iowait) - prevCoreIdle_[coreIdx];
                double pct = 0.0;
                if (prevCoreTotal_[coreIdx] > 0 && dTotal > 0) {
                    pct = 100.0 * static_cast<double>(dTotal - dIdle) / static_cast<double>(dTotal);
                }
                prevCoreTotal_[coreIdx] = total;
                prevCoreIdle_[coreIdx] = idle + iowait;
                newCorePcts.append(qBound(0.0, pct, 100.0));
                ++coreIdx;
            }
        }
        if (!newCorePcts.isEmpty()) {
            cpuCorePcts_ = newCorePcts;
            cpuCoreCount_ = newCorePcts.size();
        }
    }

    // 2. CPU model + live frequency from /proc/cpuinfo
    QFile cpuInfoFile("/proc/cpuinfo");
    if (cpuInfoFile.open(QIODevice::ReadOnly)) {
        double mhzSum = 0.0;
        int mhzCnt = 0;
        for (const QByteArray& line : cpuInfoFile.readAll().split('\n')) {
            if (cpuModel_.isEmpty() && line.startsWith("model name")) {
                cpuModel_ = QString::fromUtf8(line).section(':', 1).trimmed();
                cpuModel_ = cpuModel_.replace("(R)", "").replace("(TM)", "").replace("CPU ", "").simplified();
            } else if (line.startsWith("cpu MHz")) {
                bool ok = false;
                const double mhz = QString::fromUtf8(line).section(':', 1).trimmed().toDouble(&ok);
                if (ok && mhz > 0.0) {
                    mhzSum += mhz;
                    ++mhzCnt;
                }
            }
        }
        if (mhzCnt > 0) {
            cpuFreqGhz_ = (mhzSum / mhzCnt) / 1000.0;
        }
    }

    // 3. CPU temp from hwmon / thermal_zone
    cpuTempC_ = -1.0;
    const QStringList hwmons = QDir("/sys/class/hwmon").entryList({"hwmon*"}, QDir::Dirs);
    for (const QString& hw : hwmons) {
        QFile nf(QString("/sys/class/hwmon/%1/name").arg(hw));
        if (nf.open(QIODevice::ReadOnly)) {
            const QString nm = QString::fromUtf8(nf.readAll()).trimmed();
            if (nm == "k10temp" || nm == "coretemp" || nm == "zenpower" || nm == "acpitz") {
                QFile tf(QString("/sys/class/hwmon/%1/temp1_input").arg(hw));
                if (tf.open(QIODevice::ReadOnly)) {
                    bool ok = false;
                    const double milli = QString::fromUtf8(tf.readAll()).trimmed().toDouble(&ok);
                    if (ok && milli > 0.0) {
                        cpuTempC_ = milli / 1000.0;
                        break;
                    }
                }
            }
        }
    }
    if (cpuTempC_ < 0.0) {
        QFile tf("/sys/class/thermal/thermal_zone0/temp");
        if (tf.open(QIODevice::ReadOnly)) {
            bool ok = false;
            const double milli = QString::fromUtf8(tf.readAll()).trimmed().toDouble(&ok);
            if (ok && milli > 0.0) cpuTempC_ = milli / 1000.0;
        }
    }

    // 4. CPU Load average from /proc/loadavg
    QFile loadFile("/proc/loadavg");
    if (loadFile.open(QIODevice::ReadOnly)) {
        const QStringList lp = QString::fromUtf8(loadFile.readAll()).simplified().split(' ');
        if (lp.size() >= 3) {
            cpuLoadAvg_ = QString("%1 %2 %3").arg(lp[0], lp[1], lp[2]);
        }
    }

    // 5. RAM & Swap (/proc/meminfo reports size()==0, so readAll())
    QFile memFile("/proc/meminfo");
    if (memFile.open(QIODevice::ReadOnly)) {
        long long memTotalKb = 0, memAvailKb = 0, buffersKb = 0, cachedKb = 0;
        long long swapTotalKb = 0, swapFreeKb = 0;
        const QList<QByteArray> lines = memFile.readAll().split('\n');
        for (const QByteArray& line : lines) {
            if (line.startsWith("MemTotal:")) memTotalKb = line.simplified().split(' ').value(1).toLongLong();
            else if (line.startsWith("MemAvailable:")) memAvailKb = line.simplified().split(' ').value(1).toLongLong();
            else if (line.startsWith("Buffers:")) buffersKb = line.simplified().split(' ').value(1).toLongLong();
            else if (line.startsWith("Cached:")) cachedKb = line.simplified().split(' ').value(1).toLongLong();
            else if (line.startsWith("SwapTotal:")) swapTotalKb = line.simplified().split(' ').value(1).toLongLong();
            else if (line.startsWith("SwapFree:")) swapFreeKb = line.simplified().split(' ').value(1).toLongLong();
        }
        if (memTotalKb > 0) {
            ramTotalGb_ = memTotalKb / (1024.0 * 1024.0);
            ramAvailGb_ = memAvailKb / (1024.0 * 1024.0);
            ramUsedGb_ = (memTotalKb - memAvailKb) / (1024.0 * 1024.0);
            ramCachedGb_ = (buffersKb + cachedKb) / (1024.0 * 1024.0);
        }
        swapTotalGb_ = swapTotalKb / (1024.0 * 1024.0);
        swapUsedGb_ = qMax(0LL, swapTotalKb - swapFreeKb) / (1024.0 * 1024.0);
    }

    // 6. GPU (AMD/Intel sysfs first, else nvidia-smi async)
    bool foundSysfsGpu = false;
    const QStringList cards = QDir("/sys/class/drm").entryList({"card*"}, QDir::Dirs);
    for (const QString& c : cards) {
        const QString devDir = QString("/sys/class/drm/%1/device").arg(c);
        QFile gf(devDir + "/gpu_busy_percent");
        if (gf.open(QIODevice::ReadOnly)) {
            bool ok = false;
            const double val = QString::fromUtf8(gf.readAll()).trimmed().toDouble(&ok);
            if (ok) {
                gpuPercent_ = val;
                foundSysfsGpu = true;
                if (gpuName_.isEmpty()) gpuName_ = "Integrated / AMD GPU";
                QFile vu(devDir + "/mem_info_vram_used");
                QFile vt(devDir + "/mem_info_vram_total");
                if (vu.open(QIODevice::ReadOnly) && vt.open(QIODevice::ReadOnly)) {
                    bool okU = false, okT = false;
                    const double ub = QString::fromUtf8(vu.readAll()).trimmed().toDouble(&okU);
                    const double tb = QString::fromUtf8(vt.readAll()).trimmed().toDouble(&okT);
                    if (okU && okT && tb > 0) {
                        gpuVramUsedMb_ = ub / (1024.0 * 1024.0);
                        gpuVramTotalMb_ = tb / (1024.0 * 1024.0);
                    }
                }
                const QStringList ghw = QDir(devDir + "/hwmon").entryList({"hwmon*"}, QDir::Dirs);
                if (!ghw.isEmpty()) {
                    QFile gt(devDir + "/hwmon/" + ghw.first() + "/temp1_input");
                    if (gt.open(QIODevice::ReadOnly)) {
                        bool okT = false;
                        const double mv = QString::fromUtf8(gt.readAll()).trimmed().toDouble(&okT);
                        if (okT) gpuTempC_ = mv / 1000.0;
                    }
                }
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
    EffectRenderer::drawBox(p, r, s, bgSample_, size(), animPhase_);
}

void WidgetOverlay::drawProgressBar(QPainter& p, const QRect& r, double pct, const WidgetStyleConfig& s) const {
    EffectRenderer::drawBar(p, r, pct, s, animPhase_);
}

void WidgetOverlay::drawProgressRing(QPainter& p, const QRect& r, double pct, const QString& label, const WidgetStyleConfig& s, const QColor& textCol) const {
    EffectRenderer::drawRing(p, r, pct, label, s, textCol, animPhase_);
}

void WidgetOverlay::paintEvent(QPaintEvent* /*event*/) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QDateTime now = QDateTime::currentDateTime();

    auto makeFont = [](const WidgetStyleConfig& s, int sizeDelta = 0, int weight = QFont::Normal) {
        QFont f = buildExactFont(s.fontFamily, s.fontStyle, qMax(6, s.fontSize + sizeDelta),
                                 s.letterSpacing, s.wordSpacing);
        if (s.fontStyle.trimmed().isEmpty() && weight != QFont::Normal) {
            f.setWeight(static_cast<QFont::Weight>(weight));
        }
        return f;
    };

    auto makeSubFont = [&](const WidgetStyleConfig& s, int weight = QFont::Normal) {
        const QString fam = s.subFontFamily.trimmed().isEmpty() ? s.fontFamily : s.subFontFamily;
        const QString st = s.subFontStyle.trimmed().isEmpty() ? s.fontStyle : s.subFontStyle;
        const int sz = (s.subFontSize > 0) ? s.subFontSize : s.fontSize;
        QFont f = buildExactFont(fam, st, sz, s.letterSpacing, s.wordSpacing);
        if (st.isEmpty() && weight != QFont::Normal) {
            f.setWeight(static_cast<QFont::Weight>(weight));
        }
        return f;
    };

    QImage activeBg = bgSample_;
    if (bgBlend_ < 1.0 && !prevBgSample_.isNull() && !bgSample_.isNull() && prevBgSample_.size() == bgSample_.size()) {
        activeBg = prevBgSample_.copy();
        QPainter bp(&activeBg);
        bp.setOpacity(bgBlend_);
        bp.drawImage(0, 0, bgSample_);
    }

    auto drawSpacedText = [&](QPainter& painter, const QRect& rect, int flags, const QString& text, const WidgetStyleConfig& s) {
        const QColor fg = painter.pen().color();
        EffectRenderer::drawText(painter, rect, flags, text, s, fg, activeBg, size(), animPhase_);
    };

    auto regionLuminance = [&](const QRect& r) -> double {
        if (activeBg.isNull() || width() <= 0 || height() <= 0) {
            return bgLuminance_;
        }
        const int sx0 = qBound(0, (r.left() * activeBg.width()) / width(), activeBg.width() - 1);
        const int sy0 = qBound(0, (r.top() * activeBg.height()) / height(), activeBg.height() - 1);
        const int sx1 = qBound(sx0, (r.right() * activeBg.width()) / width(), activeBg.width() - 1);
        const int sy1 = qBound(sy0, (r.bottom() * activeBg.height()) / height(), activeBg.height() - 1);
        double sum = 0.0;
        int cnt = 0;
        for (int y = sy0; y <= sy1; ++y) {
            for (int x = sx0; x <= sx1; ++x) {
                const QColor c = activeBg.pixelColor(x, y);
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
            const int rowH = (r.height() - 18) / 3;
            const int bt = qBound(3, s.barThickness, 20);
            const int textH = (s.displayStyle == "bar" || s.displayStyle == "led_bar") ? qMax(14, rowH - bt - 6) : rowH;
            drawSpacedText(p, QRect(r.x() + 14, r.y() + 6, r.width() - 28, textH), Qt::AlignLeft | Qt::AlignVCenter,
                           QString("CPU: %1%").arg(cpuPercent_, 0, 'f', 1), s);
            drawSpacedText(p, QRect(r.x() + 14, r.y() + 6 + rowH, r.width() - 28, textH), Qt::AlignLeft | Qt::AlignVCenter,
                           QString("RAM: %1 / %2 GB").arg(ramUsedGb_, 0, 'f', 1).arg(ramTotalGb_, 0, 'f', 1), s);
            drawSpacedText(p, QRect(r.x() + 14, r.y() + 6 + rowH * 2, r.width() - 28, textH), Qt::AlignLeft | Qt::AlignVCenter,
                           gpuText, s);
            if (s.displayStyle == "bar" || s.displayStyle == "led_bar") {
                drawProgressBar(p, QRect(r.x() + 14, r.y() + 6 + textH + 4, r.width() - 28, bt), cpuPercent_, s);
                drawProgressBar(p, QRect(r.x() + 14, r.y() + 6 + rowH + textH + 4, r.width() - 28, bt), ramPct, s);
                drawProgressBar(p, QRect(r.x() + 14, r.y() + 6 + rowH * 2 + textH + 4, r.width() - 28, bt), gpuVal, s);
            }
        }
    }

    // 4a. Dedicated CPU Widget
    if (settings_.cpuWidget.enabled) {
        const auto& s = settings_.cpuWidget;
        const auto& co = settings_.cpuOpts;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);
        const QColor fg = textColorFor(s, r);
        p.setFont(makeFont(s, 0, QFont::Medium));
        p.setPen(fg);

        struct MetricRow { QString text; double pct; bool hasBar; };
        QList<MetricRow> rows;
        if (co.showModel && !cpuModel_.isEmpty()) rows.append({cpuModel_, 0.0, false});
        if (co.showTotalUsage) rows.append({QString("CPU Total: %1%").arg(cpuPercent_, 0, 'f', 1), cpuPercent_, true});
        QString meta;
        if (co.showCoreCount && cpuCoreCount_ > 0) meta += QString("%1 Threads").arg(cpuCoreCount_);
        if (co.showFreq && cpuFreqGhz_ > 0.0) meta += (meta.isEmpty() ? "" : " | ") + QString("%1 GHz").arg(cpuFreqGhz_, 0, 'f', 2);
        if (co.showTemp && cpuTempC_ >= 0.0) meta += (meta.isEmpty() ? "" : " | ") + QString("%1°C").arg(qRound(cpuTempC_));
        if (!meta.isEmpty()) rows.append({meta, 0.0, false});
        if (co.showLoadAvg && !cpuLoadAvg_.isEmpty()) rows.append({"Load: " + cpuLoadAvg_, 0.0, false});

        const bool useBars = (s.displayStyle == "bar" || s.displayStyle == "led_bar");
        if (s.displayStyle == "ring") {
            const int ringSize = qMin(r.width() - 24, r.height() - (rows.size() * 18) - 16);
            if (ringSize >= 36) {
                drawProgressRing(p, QRect(r.x() + (r.width() - ringSize) / 2, r.y() + 8, ringSize, ringSize),
                                 cpuPercent_, QString("CPU\n%1%").arg(qRound(cpuPercent_)), s, fg);
                int y = r.y() + ringSize + 12;
                for (const auto& mr : rows) {
                    if (y + 18 > r.bottom() - 4) break;
                    drawSpacedText(p, QRect(r.x() + 14, y, r.width() - 28, 18), Qt::AlignCenter, mr.text, s);
                    y += 18;
                }
            } else {
                drawProgressRing(p, r.adjusted(6, 6, -6, -6), cpuPercent_, QString("CPU\n%1%").arg(qRound(cpuPercent_)), s, fg);
            }
        } else {
            int y = r.y() + 8;
            const int lineH = qMax(20, s.fontSize + 9);
            const int bt = qBound(3, s.barThickness, 18);
            for (const auto& mr : rows) {
                const int rowH = (mr.hasBar && useBars) ? (lineH + bt + 4) : lineH;
                if (y + rowH > r.bottom() - 6) break;
                p.setPen(fg);
                drawSpacedText(p, QRect(r.x() + 14, y, r.width() - 28, lineH), Qt::AlignLeft | Qt::AlignVCenter, mr.text, s);
                if (mr.hasBar && useBars) {
                    drawProgressBar(p, QRect(r.x() + 14, y + lineH + 1, r.width() - 28, bt), mr.pct, s);
                }
                y += rowH;
            }
            if (co.showPerCore && !cpuCorePcts_.isEmpty() && y + 18 <= r.bottom() - 6) {
                const int cols = (cpuCorePcts_.size() >= 8) ? 2 : 1;
                const int colW = (r.width() - 28 - (cols - 1) * 10) / cols;
                const int cRowH = qMax(14, s.fontSize + 4);
                for (int i = 0; i < cpuCorePcts_.size(); ++i) {
                    const int col = i % cols;
                    const int row = i / cols;
                    const int cy = y + row * (cRowH + (useBars ? 6 : 0));
                    if (cy + cRowH > r.bottom() - 4) break;
                    const int cx = r.x() + 14 + col * (colW + 10);
                    p.setPen(fg);
                    drawSpacedText(p, QRect(cx, cy, colW, cRowH), Qt::AlignLeft | Qt::AlignVCenter,
                                   QString("C%1: %2%").arg(i).arg(qRound(cpuCorePcts_[i])), s);
                    if (useBars) {
                        drawProgressBar(p, QRect(cx + 64, cy + (cRowH - 5) / 2, qMax(20, colW - 64), 5), cpuCorePcts_[i], s);
                    }
                }
            }
        }
    }

    // 4b. Dedicated RAM Widget
    if (settings_.ramWidget.enabled) {
        const auto& s = settings_.ramWidget;
        const auto& ro = settings_.ramOpts;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);
        const QColor fg = textColorFor(s, r);
        p.setFont(makeFont(s, 0, QFont::Medium));
        p.setPen(fg);

        const double ramPct = (ramTotalGb_ > 0.0) ? (100.0 * ramUsedGb_ / ramTotalGb_) : 0.0;
        const double swapPct = (swapTotalGb_ > 0.0) ? (100.0 * swapUsedGb_ / swapTotalGb_) : 0.0;
        struct MetricRow { QString text; double pct; bool hasBar; };
        QList<MetricRow> rows;
        QString mainLine = "RAM:";
        if (ro.showUsagePct) mainLine += QString(" %1%").arg(ramPct, 0, 'f', 1);
        if (ro.showUsedTotal) mainLine += QString(" (%1 / %2 GB)").arg(ramUsedGb_, 0, 'f', 1).arg(ramTotalGb_, 0, 'f', 1);
        if (ro.showUsagePct || ro.showUsedTotal) rows.append({mainLine, ramPct, true});
        if (ro.showAvailable) rows.append({QString("Available: %1 GB").arg(ramAvailGb_, 0, 'f', 2), 0.0, false});
        if (ro.showCachedBuffers) rows.append({QString("Cached+Buf: %1 GB").arg(ramCachedGb_, 0, 'f', 2), 0.0, false});
        if (ro.showSwap && swapTotalGb_ > 0.0) {
            rows.append({QString("Swap: %1% (%2 / %3 GB)").arg(swapPct, 0, 'f', 0).arg(swapUsedGb_, 0, 'f', 1).arg(swapTotalGb_, 0, 'f', 1), swapPct, true});
        }

        const bool useBars = (s.displayStyle == "bar" || s.displayStyle == "led_bar");
        if (s.displayStyle == "ring") {
            const int ringSize = qMin(r.width() - 24, r.height() - (rows.size() * 18) - 16);
            if (ringSize >= 36) {
                drawProgressRing(p, QRect(r.x() + (r.width() - ringSize) / 2, r.y() + 8, ringSize, ringSize),
                                 ramPct, QString("RAM\n%1%").arg(qRound(ramPct)), s, fg);
                int y = r.y() + ringSize + 12;
                for (const auto& mr : rows) {
                    if (y + 18 > r.bottom() - 4) break;
                    drawSpacedText(p, QRect(r.x() + 14, y, r.width() - 28, 18), Qt::AlignCenter, mr.text, s);
                    y += 18;
                }
            } else {
                drawProgressRing(p, r.adjusted(6, 6, -6, -6), ramPct, QString("RAM\n%1%").arg(qRound(ramPct)), s, fg);
            }
        } else {
            int y = r.y() + 8;
            const int lineH = qMax(20, s.fontSize + 9);
            const int bt = qBound(3, s.barThickness, 18);
            for (const auto& mr : rows) {
                const int rowH = (mr.hasBar && useBars) ? (lineH + bt + 4) : lineH;
                if (y + rowH > r.bottom() - 6) break;
                p.setPen(fg);
                drawSpacedText(p, QRect(r.x() + 14, y, r.width() - 28, lineH), Qt::AlignLeft | Qt::AlignVCenter, mr.text, s);
                if (mr.hasBar && useBars) {
                    drawProgressBar(p, QRect(r.x() + 14, y + lineH + 1, r.width() - 28, bt), mr.pct, s);
                }
                y += rowH;
            }
        }
    }

    // 4c. Dedicated GPU Widget
    if (settings_.gpuWidget.enabled) {
        const auto& s = settings_.gpuWidget;
        const auto& go = settings_.gpuOpts;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);
        const QColor fg = textColorFor(s, r);
        p.setFont(makeFont(s, 0, QFont::Medium));
        p.setPen(fg);

        const double gpuVal = (gpuPercent_ >= 0.0) ? gpuPercent_ : 0.0;
        const double vramPct = (gpuVramTotalMb_ > 0.0 && gpuVramUsedMb_ >= 0.0) ? (100.0 * gpuVramUsedMb_ / gpuVramTotalMb_) : 0.0;
        struct MetricRow { QString text; double pct; bool hasBar; };
        QList<MetricRow> rows;
        if (go.showName && !gpuName_.isEmpty()) rows.append({gpuName_, 0.0, false});
        if (go.showCoreUsage) {
            rows.append({gpuPercent_ >= 0.0 ? QString("GPU Core: %1%").arg(gpuVal, 0, 'f', 0) : QString("GPU Core: N/A"), gpuVal, true});
        }
        if (go.showVramPct || go.showVramExact) {
            QString vt = "VRAM:";
            if (gpuVramTotalMb_ > 0.0) {
                if (go.showVramPct) vt += QString(" %1%").arg(vramPct, 0, 'f', 0);
                if (go.showVramExact) {
                    if (gpuVramTotalMb_ >= 1024.0) {
                        vt += QString(" (%1 / %2 GB)").arg(gpuVramUsedMb_ / 1024.0, 0, 'f', 1).arg(gpuVramTotalMb_ / 1024.0, 0, 'f', 1);
                    } else {
                        vt += QString(" (%1 / %2 MB)").arg(qRound(gpuVramUsedMb_)).arg(qRound(gpuVramTotalMb_));
                    }
                }
            } else {
                vt += " N/A";
            }
            rows.append({vt, vramPct, true});
        }
        QString therms;
        if (go.showTemp && gpuTempC_ >= 0.0) therms += QString("Temp: %1°C").arg(qRound(gpuTempC_));
        if (go.showFan && gpuFanPct_ >= 0.0) therms += (therms.isEmpty() ? "" : " | ") + QString("Fan: %1%").arg(qRound(gpuFanPct_));
        if (go.showPower && gpuPowerW_ >= 0.0) therms += (therms.isEmpty() ? "" : " | ") + QString("%1W").arg(gpuPowerW_, 0, 'f', 0);
        if (!therms.isEmpty()) rows.append({therms, 0.0, false});
        if (go.showClocks && gpuClockMHz_ >= 0) {
            rows.append({QString("Clocks: %1 / %2 MHz").arg(gpuClockMHz_).arg(qMax(0, gpuMemClockMHz_)), 0.0, false});
        }

        const bool useBars = (s.displayStyle == "bar" || s.displayStyle == "led_bar");
        if (s.displayStyle == "ring") {
            const int colW = r.width() / 2;
            const int ringH = qMax(40, r.height() - 44);
            drawProgressRing(p, QRect(r.x() + 4, r.y() + 6, colW - 8, ringH), gpuVal,
                             gpuPercent_ >= 0.0 ? QString("CORE\n%1%").arg(qRound(gpuVal)) : "CORE\nN/A", s, fg);
            drawProgressRing(p, QRect(r.x() + colW + 4, r.y() + 6, colW - 8, ringH), vramPct,
                             gpuVramTotalMb_ > 0.0 ? QString("VRAM\n%1%").arg(qRound(vramPct)) : "VRAM\nN/A", s, fg);
            if (!therms.isEmpty()) {
                drawSpacedText(p, QRect(r.x() + 10, r.bottom() - 26, r.width() - 20, 20), Qt::AlignCenter, therms, s);
            }
        } else {
            int y = r.y() + 8;
            const int lineH = qMax(20, s.fontSize + 9);
            const int bt = qBound(3, s.barThickness, 18);
            for (const auto& mr : rows) {
                const int rowH = (mr.hasBar && useBars) ? (lineH + bt + 4) : lineH;
                if (y + rowH > r.bottom() - 6) break;
                p.setPen(fg);
                drawSpacedText(p, QRect(r.x() + 14, y, r.width() - 28, lineH), Qt::AlignLeft | Qt::AlignVCenter, mr.text, s);
                if (mr.hasBar && useBars) {
                    drawProgressBar(p, QRect(r.x() + 14, y + lineH + 1, r.width() - 28, bt), mr.pct, s);
                }
                y += rowH;
            }
        }
    }

    // 4d. Net-Guard Widget (Layers + Status Lights + Adapters/VPNs)
    if (settings_.netGuardWidget.enabled) {
        const auto& s = settings_.netGuardWidget;
        const QRect r = resolveRect(s);
        drawStyledBox(p, r, s);
        p.setFont(makeFont(s, 0, QFont::Medium));
        const QColor fg = textColorFor(s, r);
        p.setPen(fg);
        auto fmtMs = [](int ms) { return ms >= 0 ? QString("%1ms").arg(ms) : QString("offline"); };
        auto drawStatusLight = [&](int cx, int cy, int status) {
            // status: 0=red (disconnected), 1=yellow (slow >120ms), 2=green (fine)
            QColor col = (status == 2) ? QColor(34, 197, 94)
                       : (status == 1) ? QColor(234, 179, 8)
                                       : QColor(239, 68, 68);
            p.save();
            p.setPen(Qt::NoPen);
            QColor glow = col; glow.setAlpha(90);
            p.setBrush(glow);
            p.drawEllipse(QPoint(cx, cy), 7, 7);
            p.setBrush(col);
            p.drawEllipse(QPoint(cx, cy), 4, 4);
            p.restore();
        };

        if (settings_.netGuardStyle == "layers") {
            // Excel-style Net-Guard Matrix: Layer | Ethernet | Wi-Fi | VPN
            // Each cell has fixed bounds, subtle grid borders, and [ping ms] between text/left and [Light] in front.
            const QRect table = r.adjusted(10, 8, -10, -8);
            const int cols = 4; // 0: Layer label, 1: Ethernet, 2: Wi-Fi, 3: VPN
            const int rows = 4; // 0: Header, 1: Local, 2: National, 3: Fully Open
            const int labelW = qRound(table.width() * 0.34);
            const int cellW = qMax(48, (table.width() - labelW) / 3);
            const int cellH = qMax(18, table.height() / rows);

            auto cellRect = [&](int row, int col) -> QRect {
                const int x = (col == 0) ? table.x() : (table.x() + labelW + (col - 1) * cellW);
                const int w = (col == 0) ? labelW : cellW;
                return QRect(x, table.y() + row * cellH, w, cellH);
            };

            // Subtle Excel-like cell borders
            p.save();
            p.setPen(QPen(QColor(255, 255, 255, 28), 1));
            for (int rIdx = 0; rIdx <= rows; ++rIdx) {
                const int yLine = table.y() + rIdx * cellH;
                p.drawLine(table.x(), yLine, table.x() + labelW + 3 * cellW, yLine);
            }
            for (int cIdx = 0; cIdx <= cols; ++cIdx) {
                const int xLine = (cIdx == 0) ? table.x() : (table.x() + labelW + (cIdx - 1) * cellW);
                p.drawLine(xLine, table.y(), xLine, table.y() + rows * cellH);
            }
            p.restore();

            const QStringList colHeaders = {"Network", "Ethernet", "Wi-Fi", "VPN"};
            for (int c = 0; c < cols; ++c) {
                p.setPen(fg);
                drawSpacedText(p, cellRect(0, c).adjusted(4, 0, -4, 0),
                               (c == 0 ? Qt::AlignLeft : Qt::AlignCenter) | Qt::AlignVCenter, colHeaders[c], s);
            }

            const QStringList rowLabels = {"Local Net", "National", "Fully Open"};
            auto statusForMs = [](int ms) { return ms < 0 ? 0 : (ms > 120 ? 1 : 2); };

            for (int rIdx = 0; rIdx < 3; ++rIdx) {
                const QRect lr = cellRect(rIdx + 1, 0).adjusted(6, 0, -4, 0);
                p.setPen(fg);
                drawSpacedText(p, lr, Qt::AlignLeft | Qt::AlignVCenter, rowLabels[rIdx], s);

                for (int c = 0; c < 3; ++c) {
                    const QRect cr = cellRect(rIdx + 1, c + 1).adjusted(4, 0, -4, 0);
                    const int ms = netColUp_[c] ? netMatrix_[c][rIdx] : -1;
                    const int st = netColUp_[c] ? statusForMs(ms) : 0;
                    const int lightSpace = settings_.netGuardShowLight ? 16 : 0;

                    if (settings_.netGuardShowPing) {
                        const QString pTxt = (ms >= 0) ? QString("%1ms").arg(ms) : QString("---");
                        p.setPen(fg);
                        drawSpacedText(p, cr.adjusted(0, 0, -lightSpace, 0), Qt::AlignRight | Qt::AlignVCenter, pTxt, s);
                    }
                    if (settings_.netGuardShowLight) {
                        const int lx = settings_.netGuardShowPing ? (cr.right() - 7) : cr.center().x();
                        drawStatusLight(lx, cr.center().y(), st);
                    }
                }
            }
        } else if (settings_.netGuardStyle == "ping_list") {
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

    // 4e. Network Speed Widget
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
        const QString scopeLbl = settings_.selectedInterfaces.isEmpty()
            ? QString("All")
            : settings_.selectedInterfaces.join(",");
        if (settings_.selectedInterfaces.size() > 1 && r.height() >= 100) {
            const int rowH = qMax(18, s.fontSize + 8);
            int y = r.y() + 8;
            drawSpacedText(p, QRect(r.x() + 14, y, r.width() - 28, rowH), Qt::AlignLeft | Qt::AlignVCenter,
                           QString("Total  ↓%1  ↑%2").arg(fmtSpeed(dlKbps_), fmtSpeed(ulKbps_)), s);
            y += rowH;
            for (const QString& ifn : settings_.selectedInterfaces) {
                if (y + rowH > r.bottom() - 6) break;
                const auto sp = ifaceSpeeds_.value(ifn, {0.0, 0.0});
                drawSpacedText(p, QRect(r.x() + 14, y, r.width() - 28, rowH), Qt::AlignLeft | Qt::AlignVCenter,
                               QString("%1  ↓%2  ↑%3").arg(ifn, fmtSpeed(sp.first), fmtSpeed(sp.second)), s);
                y += rowH;
            }
        } else {
            drawSpacedText(p, r.adjusted(14, 10, -14, -r.height() / 2), Qt::AlignLeft | Qt::AlignVCenter,
                           QString("Down (%1): %2").arg(scopeLbl, fmtSpeed(dlKbps_)), s);
            drawSpacedText(p, r.adjusted(14, r.height() / 2, -14, -10), Qt::AlignLeft | Qt::AlignVCenter,
                           QString("Up   (%1): %2").arg(scopeLbl, fmtSpeed(ulKbps_)), s);
        }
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

        p.setFont(makeSubFont(s));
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
        p.setFont(makeSubFont(s, QFont::Bold));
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
