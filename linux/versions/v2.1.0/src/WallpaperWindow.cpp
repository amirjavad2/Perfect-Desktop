#include "WallpaperWindow.hpp"

#include <QApplication>
#include <QCursor>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QOpenGLContext>
#include <QPainter>
#include <QProcess>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QScreen>
#include <QShowEvent>
#include <QDebug>
#include <cmath>
#include <thread>

#include <mpv/client.h>
#include <mpv/render_gl.h>

namespace lww {

namespace {

class EdgeOverlayWidget : public QWidget {
public:
    explicit EdgeOverlayWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

    WorkspaceScene scene;
    QSize mediaSize;
    QImage centerImage;
    QColor edgeLeft = Qt::black;
    QColor edgeRight = Qt::black;
    QColor edgeTop = Qt::black;
    QColor edgeBottom = Qt::black;
    QList<QImage> collageTiles;
    double panX = 0.0;
    double panY = 0.0;

protected:
    void paintEvent(QPaintEvent* /*event*/) override {
        if (!mediaSize.isValid() || scene.type == "color" || scene.type == "terminal_only") {
            return;
        }

        double cw = mediaSize.width();
        double ch = mediaSize.height();
        if (scene.scaleMode == "fit") {
            const double scale = qMin(width() / cw, height() / ch);
            cw *= scale;
            ch *= scale;
        } else if (scene.scaleMode == "smart_center" || scene.scaleMode == "collage") {
            if (cw > width() || ch > height()) {
                const double scale = qMin(width() / cw, height() / ch);
                cw *= scale;
                ch *= scale;
            }
        } else if (scene.scaleMode == "fill" || scene.scaleMode == "stretch") {
            return;
        } else if (scene.scaleMode == "parallax") {
            const bool isSmall = cw < width() * 0.9 && ch < height() * 0.9;
            if (!isSmall) return;
        }

        const int centerW = qRound(cw);
        const int centerH = qRound(ch);
        const int offsetX = (scene.scaleMode == "parallax") ? qRound(panX * centerW) : 0;
        const int offsetY = (scene.scaleMode == "parallax") ? qRound(panY * centerH) : 0;
        const int leftW = qMax(0, (width() - centerW) / 2 + offsetX);
        const int rightX = leftW + centerW;
        const int rightW = qMax(0, width() - rightX);
        const int topH = qMax(0, (height() - centerH) / 2 + offsetY);
        const int botY = topH + centerH;
        const int botH = qMax(0, height() - botY);

        if (leftW <= 2 && rightW <= 2 && topH <= 2 && botH <= 2) {
            return;
        }

        QPainter p(this);
        QRegion outerRegion(rect());
        outerRegion -= QRect(leftW, topH, centerW, centerH);
        p.setClipRegion(outerRegion);

        if (scene.scaleMode == "collage" && !collageTiles.isEmpty()) {
            int idx = 0;
            auto drawTile = [&](const QRect& r) {
                if (r.width() <= 0 || r.height() <= 0) return;
                const QImage& img = collageTiles[idx % collageTiles.size()];
                ++idx;
                const QImage scaled = img.scaled(r.size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
                const int sx = qMax(0, (scaled.width() - r.width()) / 2);
                const int sy = qMax(0, (scaled.height() - r.height()) / 2);
                p.drawImage(r, scaled, QRect(sx, sy, r.width(), r.height()));
            };
            const int halfH = height() / 2;
            if (leftW > 2) {
                drawTile(QRect(0, 0, leftW + 1, halfH + 1));
                drawTile(QRect(0, halfH, leftW + 1, height() - halfH));
            }
            if (rightW > 2) {
                drawTile(QRect(rightX - 1, 0, rightW + 1, halfH + 1));
                drawTile(QRect(rightX - 1, halfH, rightW + 1, height() - halfH));
            }
            if (topH > 2) {
                drawTile(QRect(leftW, 0, centerW + 1, topH + 1));
            }
            if (botH > 2) {
                drawTile(QRect(leftW, botY - 1, centerW + 1, botH + 1));
            }
            return;
        }

        if (scene.edgeMirrorEnabled && !centerImage.isNull()) {
            p.setOpacity(scene.edgeMirrorOpacity);
            const QImage scaledCenter = centerImage.scaled(centerW, centerH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            const QImage mirrorH = scaledCenter.mirrored(true, false);
            const QImage mirrorV = scaledCenter.mirrored(false, true);
            const QImage mirrorHV = scaledCenter.mirrored(true, true);

            // 4 sides (mirrored across edge lines)
            if (leftW > 0) {
                const int w = qMin(leftW, mirrorH.width());
                p.drawImage(QRect(leftW - w, topH, w, centerH), mirrorH, QRect(mirrorH.width() - w, 0, w, centerH));
            }
            if (rightW > 0) {
                const int w = qMin(rightW, mirrorH.width());
                p.drawImage(QRect(rightX, topH, w, centerH), mirrorH, QRect(0, 0, w, centerH));
            }
            if (topH > 0) {
                const int h = qMin(topH, mirrorV.height());
                p.drawImage(QRect(leftW, topH - h, centerW, h), mirrorV, QRect(0, mirrorV.height() - h, centerW, h));
            }
            if (botH > 0) {
                const int h = qMin(botH, mirrorV.height());
                p.drawImage(QRect(leftW, botY, centerW, h), mirrorV, QRect(0, 0, centerW, h));
            }

            // 4 corners (mirrored across corner points)
            if (leftW > 0 && topH > 0) {
                const int w = qMin(leftW, mirrorHV.width());
                const int h = qMin(topH, mirrorHV.height());
                p.drawImage(QRect(leftW - w, topH - h, w, h), mirrorHV, QRect(mirrorHV.width() - w, mirrorHV.height() - h, w, h));
            }
            if (rightW > 0 && topH > 0) {
                const int w = qMin(rightW, mirrorHV.width());
                const int h = qMin(topH, mirrorHV.height());
                p.drawImage(QRect(rightX, topH - h, w, h), mirrorHV, QRect(0, mirrorHV.height() - h, w, h));
            }
            if (leftW > 0 && botH > 0) {
                const int w = qMin(leftW, mirrorHV.width());
                const int h = qMin(botH, mirrorHV.height());
                p.drawImage(QRect(leftW - w, botY, w, h), mirrorHV, QRect(mirrorHV.width() - w, 0, w, h));
            }
            if (rightW > 0 && botH > 0) {
                const int w = qMin(rightW, mirrorHV.width());
                const int h = qMin(botH, mirrorHV.height());
                p.drawImage(QRect(rightX, botY, w, h), mirrorHV, QRect(0, 0, w, h));
            }

            p.setOpacity(1.0);
            const int mf = scene.edgeMirrorFadePx;
            if (leftW > 0) {
                QLinearGradient g(leftW, 0, qMax(0, leftW - mf), 0);
                g.setColorAt(0, QColor(0, 0, 0, 0));
                g.setColorAt(1, QColor(0, 0, 0, 255));
                p.fillRect(0, topH, leftW, centerH, g);
            }
            if (rightW > 0) {
                QLinearGradient g(rightX, 0, qMin(width(), rightX + mf), 0);
                g.setColorAt(0, QColor(0, 0, 0, 0));
                g.setColorAt(1, QColor(0, 0, 0, 255));
                p.fillRect(rightX, topH, rightW, centerH, g);
            }
            if (topH > 0) {
                QLinearGradient g(0, topH, 0, qMax(0, topH - mf));
                g.setColorAt(0, QColor(0, 0, 0, 0));
                g.setColorAt(1, QColor(0, 0, 0, 255));
                p.fillRect(leftW, 0, centerW, topH, g);
            }
            if (botH > 0) {
                QLinearGradient g(0, botY, 0, qMin(height(), botY + mf));
                g.setColorAt(0, QColor(0, 0, 0, 0));
                g.setColorAt(1, QColor(0, 0, 0, 255));
                p.fillRect(leftW, botY, centerW, botH, g);
            }

            auto drawCornerFade = [&](const QPointF& cornerPt, const QRect& cornerRect) {
                if (cornerRect.width() <= 0 || cornerRect.height() <= 0) return;
                QRadialGradient rg(cornerPt, mf);
                rg.setColorAt(0, QColor(0, 0, 0, 0));
                rg.setColorAt(1, QColor(0, 0, 0, 255));
                p.fillRect(cornerRect, rg);
            };
            drawCornerFade(QPointF(leftW, topH), QRect(0, 0, leftW, topH));
            drawCornerFade(QPointF(rightX, topH), QRect(rightX, 0, rightW, topH));
            drawCornerFade(QPointF(leftW, botY), QRect(0, botY, leftW, botH));
            drawCornerFade(QPointF(rightX, botY), QRect(rightX, botY, rightW, botH));
        } else if (scene.edgeFadeEnabled) {
            const int ef = scene.edgeFadeSizePx;
            if (leftW > 0) {
                QLinearGradient g(leftW, 0, qMax(0, leftW - ef), 0);
                g.setColorAt(0, edgeLeft);
                g.setColorAt(1, Qt::black);
                p.fillRect(0, 0, leftW, height(), g);
            }
            if (rightW > 0) {
                QLinearGradient g(rightX, 0, qMin(width(), rightX + ef), 0);
                g.setColorAt(0, edgeRight);
                g.setColorAt(1, Qt::black);
                p.fillRect(rightX, 0, rightW, height(), g);
            }
            if (topH > 0) {
                QLinearGradient g(0, topH, 0, qMax(0, topH - ef));
                g.setColorAt(0, edgeTop);
                g.setColorAt(1, Qt::black);
                p.fillRect(leftW, 0, centerW, topH, g);
            }
            if (botH > 0) {
                QLinearGradient g(0, botY, 0, qMin(height(), botY + ef));
                g.setColorAt(0, edgeBottom);
                g.setColorAt(1, Qt::black);
                p.fillRect(leftW, botY, centerW, botH, g);
            }
        }
    }
};

class TransitionOverlayWidget : public QWidget {
public:
    explicit TransitionOverlayWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setAttribute(Qt::WA_TranslucentBackground);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    double blackAlpha = 0.0;

protected:
    void paintEvent(QPaintEvent* /*event*/) override {
        if (blackAlpha <= 0.005) return;
        QPainter p(this);
        p.fillRect(rect(), QColor(0, 0, 0, qBound(0, qRound(blackAlpha * 255.0), 255)));
    }
};

void* getProcAddress(void* /*ctx*/, const char* name) {
    QOpenGLContext* glctx = QOpenGLContext::currentContext();
    if (!glctx) {
        return nullptr;
    }
    return reinterpret_cast<void*>(glctx->getProcAddress(QByteArray(name)));
}

} // namespace

WallpaperWindow::WallpaperWindow(
    AppConfig config,
    std::unique_ptr<PlatformAdapter> adapter,
    const QString& configFilePath,
    QWidget* parent
)
    : QOpenGLWidget(parent),
      config_(std::move(config)),
      configFilePath_(configFilePath),
      adapter_(std::move(adapter)) {

    setWindowFlags(
        Qt::FramelessWindowHint |
        Qt::WindowStaysOnBottomHint
    );
    setAttribute(Qt::WA_ShowWithoutActivating);
    setAttribute(Qt::WA_X11NetWmWindowTypeDesktop);

    if (const QScreen* screen = QApplication::primaryScreen()) {
        setGeometry(screen->geometry());
    }

    // Set X11 desktop window type & below/sticky states BEFORE show() maps the window,
    // because Mutter/GNOME reads _NET_WM_WINDOW_TYPE at map time.
    if (adapter_) {
        attachedToDesktop_ = adapter_->attachToDesktop(static_cast<std::uintptr_t>(winId()));
    }

    mpv_ = mpv_create();
    if (mpv_) {
        mpv_set_option_string(mpv_, "vo", "libmpv");
        mpv_set_option_string(mpv_, "hwdec", "auto-safe");
        mpv_set_option_string(mpv_, "loop-file", "inf");
        mpv_set_option_string(mpv_, "image-display-duration", "inf");
        mpv_set_option_string(mpv_, "keep-open", "yes");
        mpv_set_option_string(mpv_, "mute", config_.muteVideo ? "yes" : "no");
        mpv_initialize(mpv_);
    }

    connect(&shuffleTimer_, &QTimer::timeout, this, &WallpaperWindow::nextMedia);
    shuffleTimer_.start(config_.shuffleIntervalSeconds * 1000);

    connect(&visibilityTimer_, &QTimer::timeout, this, &WallpaperWindow::checkVisibilityGate);
    if (config_.pauseWhenCovered) {
        visibilityTimer_.start(500);
    }

    connect(&workspaceTimer_, &QTimer::timeout, this, &WallpaperWindow::checkWorkspaceChange);
    if (!config_.cliOverride && adapter_ &&
        (config_.workspaceMode == "per_workspace" || config_.workspaceMode == "shuffle_on_switch")) {
        currentWorkspace_ = adapter_->currentWorkspace();
        if (config_.workspaceMode == "per_workspace" && config_.hasWorkspaceRules) {
            applyScene(config_.sceneForWorkspace(currentWorkspace_));
        } else {
            applyScene(config_.toScene());
        }
        workspaceTimer_.start(150);
    } else {
        applyScene(config_.toScene());
    }

    if (config_.globalInput) {
        evdevMonitor_ = new EvdevInputMonitor(config_.globalInputStartActive, this);
        connect(evdevMonitor_, &EvdevInputMonitor::inputAction, this, [this](const QByteArray& bytes) {
            if (terminal_ && terminal_->isVisible()) {
                terminal_->sendRawInput(bytes);
            }
        });
        evdevMonitor_->start();
    }

    gameInputActive_ = config_.globalInputStartActive;

    osdLabel_ = new QLabel(this);
    osdLabel_->setStyleSheet(
        "background-color: rgba(15, 18, 26, 210);"
        "color: #E6EDF3;"
        "border: 1px solid rgba(255, 255, 255, 50);"
        "border-radius: 10px;"
        "padding: 8px 14px;"
        "font-weight: bold;"
        "font-size: 13px;"
    );
    osdLabel_->hide();
    osdTimer_.setSingleShot(true);
    connect(&osdTimer_, &QTimer::timeout, osdLabel_, &QLabel::hide);

    if (adapter_) {
        std::map<HotkeyAction, std::string> hkMap;
        const auto& h = config_.widgets.hotkeys;
        if (h.contains("toggle_game_input")) hkMap[HotkeyAction::ToggleGameInput] = h.value("toggle_game_input").toStdString();
        if (h.contains("next_wallpaper")) hkMap[HotkeyAction::NextWallpaper] = h.value("next_wallpaper").toStdString();
        if (h.contains("toggle_pause")) hkMap[HotkeyAction::TogglePause] = h.value("toggle_pause").toStdString();
        if (h.contains("next_quote")) hkMap[HotkeyAction::NextQuote] = h.value("next_quote").toStdString();
        if (h.contains("toggle_hotkey_sheet")) hkMap[HotkeyAction::ToggleHotkeySheet] = h.value("toggle_hotkey_sheet").toStdString();
        if (h.contains("toggle_net_peek")) hkMap[HotkeyAction::ToggleNetPeek] = h.value("toggle_net_peek").toStdString();
        if (h.contains("task_next")) hkMap[HotkeyAction::TaskNext] = h.value("task_next").toStdString();
        if (h.contains("task_toggle")) hkMap[HotkeyAction::TaskToggle] = h.value("task_toggle").toStdString();
        adapter_->setHotkeyBindings(hkMap);
        adapter_->registerHotkeys();
        connect(&hotkeyTimer_, &QTimer::timeout, this, &WallpaperWindow::checkHotkeys);
        hotkeyTimer_.start(50);
    }

    edgeOverlay_ = new EdgeOverlayWidget(this);
    edgeOverlay_->setGeometry(rect());
    edgeOverlay_->hide();

    transitionOverlay_ = new TransitionOverlayWidget(this);
    transitionOverlay_->setGeometry(rect());
    transitionOverlay_->hide();

    widgetOverlay_ = new WidgetOverlay(this);
    widgetOverlay_->setGeometry(rect());
    const QString quotesPath = QCoreApplication::applicationDirPath() + "/../config/quotes.json";
    widgetOverlay_->applyConfig(config_.widgets, quotesPath);

    connect(&mpvEventTimer_, &QTimer::timeout, this, &WallpaperWindow::pumpMpvEvents);
    mpvEventTimer_.start(30);

    connect(&transitionTimer_, &QTimer::timeout, this, &WallpaperWindow::onTransitionTick);

    connect(&parallaxTimer_, &QTimer::timeout, this, &WallpaperWindow::updateParallax);

    connect(&contrastTimer_, &QTimer::timeout, this, [this]() {
        if (!widgetOverlay_ || !widgetOverlay_->isVisible() || isPausedByGate_ || !isVisible()) {
            return;
        }
        // High-FPS GPU readback is only useful for parallax mode; static/normal modes sample once on picture change.
        if (activeScene_.scaleMode != "parallax") {
            return;
        }
        const bool anyAdaptive =
            (config_.widgets.timeWidget.enabled && config_.widgets.timeWidget.adaptiveColor) ||
            (config_.widgets.dateWidget.enabled && config_.widgets.dateWidget.adaptiveColor) ||
            (config_.widgets.weekdayWidget.enabled && config_.widgets.weekdayWidget.adaptiveColor) ||
            (config_.widgets.statsWidget.enabled && config_.widgets.statsWidget.adaptiveColor) ||
            (config_.widgets.cpuWidget.enabled && config_.widgets.cpuWidget.adaptiveColor) ||
            (config_.widgets.ramWidget.enabled && config_.widgets.ramWidget.adaptiveColor) ||
            (config_.widgets.gpuWidget.enabled && config_.widgets.gpuWidget.adaptiveColor) ||
            (config_.widgets.netGuardWidget.enabled && config_.widgets.netGuardWidget.adaptiveColor) ||
            (config_.widgets.netSpeedWidget.enabled && config_.widgets.netSpeedWidget.adaptiveColor) ||
            (config_.widgets.quoteWidget.enabled && config_.widgets.quoteWidget.adaptiveColor) ||
            (config_.widgets.tasksWidget.enabled && config_.widgets.tasksWidget.adaptiveColor);
        if (!anyAdaptive || config_.widgets.liveContrastFps <= 0) {
            return;
        }
        if (adapter_ && !adapter_->isDesktopFocused(static_cast<std::uintptr_t>(winId()))) {
            return;
        }
        const QImage fb = grabFramebuffer();
        if (!fb.isNull()) {
            widgetOverlay_->setBackgroundSample(
                (fb.size() == size()) ? fb : fb.scaled(size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation),
                false
            );
        }
    });
    const int fps = config_.widgets.liveContrastFps;
    contrastTimer_.start(fps >= 30 ? qMax(6, 1000 / fps) : 500);

    // Live Desktop Sync: watch active config file & hot-reload with 60ms debounce
    configDebounceTimer_.setSingleShot(true);
    connect(&configDebounceTimer_, &QTimer::timeout, this, &WallpaperWindow::reloadConfigLive);
    if (!configFilePath_.isEmpty() && QFile::exists(configFilePath_)) {
        configWatcher_.addPath(configFilePath_);
        connect(&configWatcher_, &QFileSystemWatcher::fileChanged, this, [this](const QString& path) {
            if (!configWatcher_.files().contains(path) && QFile::exists(path)) {
                configWatcher_.addPath(path);
            }
            configDebounceTimer_.start(60);
        });
    }

    connect(&gnomeOverviewTimer_, &QTimer::timeout, this, &WallpaperWindow::syncGnomeOverview);

    if (config_.disableGnomeBg) {
        setGnomeBackgroundDisabled(true);
        gnomeOverviewTimer_.start(4000);
    }
}

void WallpaperWindow::setGnomeBackgroundDisabled(bool disable) {
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
    if (!desktop.contains("gnome")) {
        return;
    }
    const QString cacheDir = QDir::homePath() + "/.cache/live-wallpaper-widgets";
    QDir().mkpath(cacheDir);
    const QString backupPath = cacheDir + "/gnome_bg_backup.json";

    auto readGsetting = [](const QString& key) -> QString {
        QProcess p;
        p.start("gsettings", {"get", "org.gnome.desktop.background", key});
        if (p.waitForFinished(1500) && p.exitCode() == 0) {
            return QString::fromUtf8(p.readAllStandardOutput()).trimmed();
        }
        return {};
    };

    if (disable) {
        if (!QFile::exists(backupPath)) {
            QJsonObject obj;
            obj["picture-options"] = readGsetting("picture-options");
            obj["picture-uri"] = readGsetting("picture-uri");
            obj["picture-uri-dark"] = readGsetting("picture-uri-dark");
            QFile bf(backupPath);
            if (bf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                bf.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
            }
        }
        syncGnomeOverview();
    } else {
        gnomeOverviewTimer_.stop();
        QFile bf(backupPath);
        if (bf.open(QIODevice::ReadOnly)) {
            const QJsonDocument doc = QJsonDocument::fromJson(bf.readAll());
            bf.close();
            if (doc.isObject()) {
                const QJsonObject obj = doc.object();
                for (const QString& k : QStringList{"picture-options", "picture-uri", "picture-uri-dark"}) {
                    QString v = obj.value(k).toString().trimmed();
                    if (!v.isEmpty()) {
                        v.remove('\'');
                        QProcess::execute("gsettings", {"set", "org.gnome.desktop.background", k, v});
                    }
                }
            }
        } else {
            QProcess::execute("gsettings", {"set", "org.gnome.desktop.background", "picture-options", "zoom"});
        }
        QFile::remove(backupPath);
    }
}

void WallpaperWindow::syncGnomeOverview() {
    if (!config_.disableGnomeBg || !isVisible() || width() <= 0 || height() <= 0) {
        return;
    }
    const QString desktop = qEnvironmentVariable("XDG_CURRENT_DESKTOP").toLower();
    if (!desktop.contains("gnome")) {
        return;
    }
    const QString cacheDir = QDir::homePath() + "/.cache/live-wallpaper-widgets";
    QDir().mkpath(cacheDir);
    gnomeOverviewFlip_ = 1 - gnomeOverviewFlip_;
    const QString tmpPath = cacheDir + "/gnome_overview_tmp.png";
    const QString outPath = QString("%1/gnome_overview_%2.png").arg(cacheDir).arg(gnomeOverviewFlip_);

    QImage frame(size(), QImage::Format_RGB32);
    frame.fill(Qt::black);
    {
        QPainter p(&frame);
        if (colorBackdrop_ && colorBackdrop_->isVisible()) {
            colorBackdrop_->render(&p);
        } else if (!currentImage_.isNull()) {
            const QImage scaled = currentImage_.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            p.drawImage(0, 0, scaled, qMax(0, (scaled.width() - width()) / 2), qMax(0, (scaled.height() - height()) / 2), width(), height());
        } else if (mpvGl_) {
            const QImage fb = grabFramebuffer();
            if (!fb.isNull()) {
                p.drawImage(rect(), fb);
            }
        }
        if (edgeOverlay_ && edgeOverlay_->isVisible()) {
            edgeOverlay_->render(&p, QPoint(), QRegion(), QWidget::DrawChildren);
        }
        if (widgetOverlay_ && widgetOverlay_->isVisible()) {
            widgetOverlay_->render(&p, QPoint(), QRegion(), QWidget::DrawChildren);
        }
        if (terminal_ && terminal_->isVisible()) {
            terminal_->render(&p, QPoint(), QRegion(), QWidget::DrawChildren);
        }
    }

    const QImage opaque = frame.convertToFormat(QImage::Format_RGB888);
    std::thread([opaque, tmpPath, outPath]() {
        if (opaque.save(tmpPath, "PNG")) {
            QFile::remove(outPath);
            if (QFile::rename(tmpPath, outPath)) {
                const QString uri = "file://" + outPath;
                QProcess::execute("gsettings", {"set", "org.gnome.desktop.background", "picture-options", "zoom"});
                QProcess::execute("gsettings", {"set", "org.gnome.desktop.background", "picture-uri", uri});
                QProcess::execute("gsettings", {"set", "org.gnome.desktop.background", "picture-uri-dark", uri});
            }
        }
    }).detach();
}

void WallpaperWindow::reloadConfigLive() {
    if (configFilePath_.isEmpty()) return;
    const AppConfig updated = AppConfig::loadFromFile(configFilePath_);
    config_.widgets = updated.widgets;
    config_.workspaceMode = updated.workspaceMode;
    config_.workspaces = updated.workspaces;
    config_.defaultWorkspace = updated.defaultWorkspace;
    config_.hasWorkspaceRules = updated.hasWorkspaceRules;
    config_.pauseWhenCovered = updated.pauseWhenCovered;
    if (config_.disableGnomeBg != updated.disableGnomeBg) {
        config_.disableGnomeBg = updated.disableGnomeBg;
        setGnomeBackgroundDisabled(config_.disableGnomeBg);
    }

    if (widgetOverlay_) {
        const QString quotesPath = QCoreApplication::applicationDirPath() + "/../config/quotes.json";
        widgetOverlay_->applyConfig(config_.widgets, quotesPath);
    }

    const int fps = config_.widgets.liveContrastFps;
    contrastTimer_.start(fps >= 30 ? qMax(6, 1000 / fps) : 500);

    if (adapter_) {
        std::map<HotkeyAction, std::string> hkMap;
        const auto& h = config_.widgets.hotkeys;
        if (h.contains("toggle_game_input")) hkMap[HotkeyAction::ToggleGameInput] = h.value("toggle_game_input").toStdString();
        if (h.contains("next_wallpaper")) hkMap[HotkeyAction::NextWallpaper] = h.value("next_wallpaper").toStdString();
        if (h.contains("toggle_pause")) hkMap[HotkeyAction::TogglePause] = h.value("toggle_pause").toStdString();
        if (h.contains("next_quote")) hkMap[HotkeyAction::NextQuote] = h.value("next_quote").toStdString();
        if (h.contains("toggle_hotkey_sheet")) hkMap[HotkeyAction::ToggleHotkeySheet] = h.value("toggle_hotkey_sheet").toStdString();
        if (h.contains("toggle_net_peek")) hkMap[HotkeyAction::ToggleNetPeek] = h.value("toggle_net_peek").toStdString();
        if (h.contains("task_next")) hkMap[HotkeyAction::TaskNext] = h.value("task_next").toStdString();
        if (h.contains("task_toggle")) hkMap[HotkeyAction::TaskToggle] = h.value("task_toggle").toStdString();
        adapter_->setHotkeyBindings(hkMap);
    }

    if (!config_.cliOverride) {
        const int ws = adapter_ ? qMax(0, adapter_->currentWorkspace()) : 0;
        applyScene(config_.sceneForWorkspace(ws));
    }
}

WallpaperWindow::~WallpaperWindow() {
    setGnomeBackgroundDisabled(false);
    makeCurrent();
    if (mpvGl_) {
        mpv_render_context_free(mpvGl_);
        mpvGl_ = nullptr;
    }
    doneCurrent();

    if (mpv_) {
        mpv_terminate_destroy(mpv_);
        mpv_ = nullptr;
    }
}

void WallpaperWindow::resizeEvent(QResizeEvent* event) {
    QOpenGLWidget::resizeEvent(event);
    if (colorBackdrop_) {
        colorBackdrop_->setGeometry(rect());
    }
    if (edgeOverlay_) {
        edgeOverlay_->setGeometry(rect());
    }
    if (transitionOverlay_) {
        transitionOverlay_->setGeometry(rect());
    }
    if (widgetOverlay_) {
        widgetOverlay_->setGeometry(rect());
    }
    if (terminal_) {
        terminal_->setGeometry(rect());
    }
}

void WallpaperWindow::showEvent(QShowEvent* event) {
    QOpenGLWidget::showEvent(event);
    if (const QScreen* screen = QApplication::primaryScreen()) {
        setGeometry(screen->geometry());
        if (colorBackdrop_) {
            colorBackdrop_->setGeometry(rect());
        }
        if (edgeOverlay_) {
            edgeOverlay_->setGeometry(rect());
        }
        if (transitionOverlay_) {
            transitionOverlay_->setGeometry(rect());
        }
        if (widgetOverlay_) {
            widgetOverlay_->setGeometry(rect());
        }
        if (terminal_) {
            terminal_->setGeometry(rect());
        }
    }
    if (adapter_) {
        const auto id = static_cast<std::uintptr_t>(winId());
        if (!attachedToDesktop_) {
            attachedToDesktop_ = adapter_->attachToDesktop(id);
        }
        adapter_->lowerToBottom(id);
        // Re-lower shortly after map so Mutter keeps it below Conky/desktop icons.
        QTimer::singleShot(100, this, [this, id]() {
            if (adapter_) {
                adapter_->lowerToBottom(id);
            }
        });
    }
}

void WallpaperWindow::initializeGL() {
    if (!mpv_) {
        return;
    }

    mpv_opengl_init_params glInitParams{getProcAddress, nullptr};
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_OPENGL)},
        {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &glInitParams},
        {MPV_RENDER_PARAM_INVALID, nullptr}
    };

    if (mpv_render_context_create(&mpvGl_, mpv_, params) < 0) {
        qWarning() << "Failed to initialize mpv OpenGL render context";
        return;
    }

    mpv_render_context_set_update_callback(mpvGl_, &WallpaperWindow::onMpvRenderUpdate, this);
    if (config_.workspaceMode == "per_workspace" && currentWorkspace_ >= 0 && !playlist_.isEmpty()) {
        loadMediaForWorkspace(currentWorkspace_);
    } else {
        loadCurrentItem();
    }
}

void WallpaperWindow::paintGL() {
    if (!mpvGl_) {
        return;
    }

    const qreal dpr = devicePixelRatioF();
    const int fboWidth = static_cast<int>(width() * dpr);
    const int fboHeight = static_cast<int>(height() * dpr);

    mpv_opengl_fbo fbo{
        static_cast<int>(defaultFramebufferObject()),
        fboWidth,
        fboHeight,
        0
    };
    int flipY = 1;

    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
        {MPV_RENDER_PARAM_FLIP_Y, &flipY},
        {MPV_RENDER_PARAM_INVALID, nullptr}
    };

    mpv_render_context_render(mpvGl_, params);
    if (transitionStage_ == 2 && mpvFileLoaded_) {
        mpvFileLoaded_ = false;
        QMetaObject::invokeMethod(this, [this]() {
            if (transitionStage_ == 2) {
                mpvFileLoaded_ = true;
                update();
            }
        }, Qt::QueuedConnection);
    }
}

void WallpaperWindow::onMpvRenderUpdate(void* ctx) {
    auto* self = static_cast<WallpaperWindow*>(ctx);
    QMetaObject::invokeMethod(self, &WallpaperWindow::onMpvUpdate, Qt::QueuedConnection);
}

void WallpaperWindow::onMpvUpdate() {
    update();
}

void WallpaperWindow::reloadPlaylist() {
    playlist_.clear();
    if (activeScene_.mediaSelectionMode == "single" && !activeScene_.singleMediaPath.isEmpty()) {
        const MediaType t = MediaScanner::classifyExtension(activeScene_.singleMediaPath);
        if (t != MediaType::Unknown) {
            playlist_.append({activeScene_.singleMediaPath, t});
        }
    } else if (activeScene_.mediaSelectionMode == "multi") {
        for (const QString& p : activeScene_.mediaFiles) {
            const MediaType t = MediaScanner::classifyExtension(p);
            if (t != MediaType::Unknown) {
                playlist_.append({p, t});
            }
        }
        if (activeScene_.shuffle && playlist_.size() > 1) {
            MediaScanner::shuffleItems(playlist_);
        }
    } else {
        QStringList folders = activeScene_.mediaFolders;
        if (folders.isEmpty() && !activeScene_.mediaFolder.isEmpty()) {
            folders.append(activeScene_.mediaFolder);
        }
        for (const QString& folder : folders) {
            playlist_.append(MediaScanner::scanFolder(folder, activeScene_.recursive));
        }
        if (activeScene_.shuffle && playlist_.size() > 1) {
            MediaScanner::shuffleItems(playlist_);
        }
    }

    workspaceMedia_.clear();
    currentIndex_ = 0;

    if (playlist_.isEmpty()) {
        qWarning() << "No supported media files found for current scene.";
    } else if (mpvGl_) {
        if (config_.workspaceMode == "per_workspace" && currentWorkspace_ >= 0) {
            loadMediaForWorkspace(currentWorkspace_);
        } else {
            loadCurrentItem();
        }
    }
}

void WallpaperWindow::nextMedia() {
    if (playlist_.isEmpty()) {
        return;
    }
    currentIndex_ = (currentIndex_ + 1) % playlist_.size();
    if (currentIndex_ == 0 && activeScene_.shuffle && playlist_.size() > 1) {
        MediaScanner::shuffleItems(playlist_);
    }
    if (activeScene_.shuffleIntervalSeconds > 0 &&
        activeScene_.type != "color" && activeScene_.type != "terminal_only") {
        shuffleTimer_.start(activeScene_.shuffleIntervalSeconds * 1000);
    }
    loadCurrentItem();
}

void WallpaperWindow::loadMediaForWorkspace(int ws) {
    if (playlist_.isEmpty() || ws < 0) {
        return;
    }
    if (!workspaceMedia_.contains(ws)) {
        // Assign a distinct item from the shuffled playlist once and keep it pinned to this workspace.
        const qsizetype idx = static_cast<qsizetype>(ws) % playlist_.size();
        workspaceMedia_.insert(ws, playlist_[idx].path);
    }
    loadMediaPath(workspaceMedia_.value(ws));
}

void WallpaperWindow::applyScene(const WorkspaceScene& scene) {
    const bool sourceChanged =
        (activeScene_.mediaSelectionMode != scene.mediaSelectionMode) ||
        (activeScene_.mediaFolders != scene.mediaFolders) ||
        (activeScene_.mediaFolder != scene.mediaFolder) ||
        (activeScene_.singleMediaPath != scene.singleMediaPath) ||
        (activeScene_.mediaFiles != scene.mediaFiles) ||
        (activeScene_.recursive != scene.recursive) ||
        (activeScene_.shuffle != scene.shuffle) ||
        playlist_.isEmpty();
    activeScene_ = scene;

    if (mpv_) {
        mpv_set_option_string(mpv_, "mute", activeScene_.muteVideo ? "yes" : "no");
        applyScaleOptions(currentMediaSize_);
    }
    if (activeScene_.scaleMode == "parallax") {
        parallaxTimer_.start(16);
    } else {
        parallaxTimer_.stop();
    }
    if (activeScene_.scaleMode == "collage") {
        rebuildCollageTiles();
    } else {
        collageTiles_.clear();
    }
    shuffleTimer_.start(activeScene_.shuffleIntervalSeconds * 1000);

    // Handle solid color / gradient or terminal-only backdrop
    if (activeScene_.type == "color" || activeScene_.type == "terminal_only") {
        if (mpv_) {
            mpv_set_property_string(mpv_, "pause", "yes");
        }
        if (!colorBackdrop_) {
            colorBackdrop_ = new QWidget(this);
        }
        colorBackdrop_->setGeometry(rect());
        if (activeScene_.type == "color") {
            if (activeScene_.useGradient) {
                colorBackdrop_->setStyleSheet(QString(
                    "background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 %1, stop:1 %2);"
                ).arg(activeScene_.color1, activeScene_.color2));
            } else {
                colorBackdrop_->setStyleSheet(QString("background-color: %1;").arg(activeScene_.color1));
            }
        } else {
            colorBackdrop_->setStyleSheet("background-color: #0b0e14;");
        }
        colorBackdrop_->show();
        colorBackdrop_->lower();
    } else {
        if (colorBackdrop_) {
            colorBackdrop_->hide();
        }
        if (mpv_ && !manualPaused_ && !isPausedByGate_) {
            mpv_set_property_string(mpv_, "pause", "no");
        }
        if (sourceChanged) {
            reloadPlaylist();
        } else if (config_.workspaceMode == "per_workspace" && currentWorkspace_ >= 0 && !playlist_.isEmpty()) {
            loadMediaForWorkspace(currentWorkspace_);
        }
    }

    if ((activeScene_.type == "terminal" || activeScene_.type == "terminal_only") &&
        !activeScene_.terminalCommand.isEmpty()) {
        if (!terminal_) {
            terminal_ = new TerminalWidget(this);
        }
        terminal_->setGeometry(rect());
        terminal_->setBackgroundAlpha(activeScene_.type == "terminal_only" ? 255 : activeScene_.terminalAlpha);
        terminal_->setAutoRestart(
            activeScene_.autoRestart,
            activeScene_.restartDelayMs,
            activeScene_.restartTriggerText
        );
        terminal_->setMouseToArrows(activeScene_.mouseToArrows);
        terminal_->show();
        terminal_->raise();
        if (osdLabel_) osdLabel_->raise();
        terminal_->startCommand(activeScene_.terminalCommand);
    } else if (terminal_) {
        terminal_->stopCommand();
        terminal_->hide();
    }
    updateEdgeOverlay();
}

void WallpaperWindow::updateEdgeOverlay() {
    auto* ov = static_cast<EdgeOverlayWidget*>(edgeOverlay_);
    if (!ov) return;

    const bool needed = (activeScene_.type != "color" && activeScene_.type != "terminal_only") &&
                        (activeScene_.scaleMode == "collage" ||
                         activeScene_.edgeMirrorEnabled ||
                         activeScene_.edgeFadeEnabled);
    if (!needed) {
        ov->hide();
        return;
    }

    ov->scene = activeScene_;
    ov->mediaSize = currentMediaSize_;
    ov->centerImage = currentImage_;
    ov->edgeLeft = edgeLeft_;
    ov->edgeRight = edgeRight_;
    ov->edgeTop = edgeTop_;
    ov->edgeBottom = edgeBottom_;
    ov->collageTiles = collageTiles_;
    ov->panX = curPanX_;
    ov->panY = curPanY_;
    ov->setGeometry(rect());
    ov->show();
    if (transitionOverlay_ && transitionOverlay_->isVisible()) transitionOverlay_->raise();
    if (widgetOverlay_ && widgetOverlay_->isVisible()) widgetOverlay_->raise();
    if (terminal_ && terminal_->isVisible()) terminal_->raise();
    if (osdLabel_ && osdLabel_->isVisible()) osdLabel_->raise();
    ov->update();
}

void WallpaperWindow::checkWorkspaceChange() {
    if (!adapter_) {
        return;
    }
    const int ws = adapter_->currentWorkspace();
    if (ws >= 0 && ws != currentWorkspace_) {
        currentWorkspace_ = ws;
        const WorkspaceScene wsScene = config_.sceneForWorkspace(ws);
        if (!wsScene.adoptWorkspaceMode) {
            applyScene(wsScene);
        } else if (config_.workspaceMode == "shuffle_on_switch") {
            nextMedia();
        } else if (config_.workspaceMode == "per_workspace" && ws < config_.maxWorkspaces) {
            applyScene(wsScene);
        }
    }
}

void WallpaperWindow::loadCurrentItem() {
    if (playlist_.isEmpty()) {
        return;
    }
    loadMediaPath(playlist_[currentIndex_].path);
}

void WallpaperWindow::loadMediaPath(const QString& path) {
    if (!mpv_ || path.isEmpty()) {
        return;
    }
    if (activeScene_.transitionEnabled && !currentMediaPath_.isEmpty() && currentMediaPath_ != path && mpvGl_) {
        pendingMediaPath_ = path;
        if (transitionStage_ == 0 || transitionStage_ == 3) {
            transitionStage_ = 1; // Fade to black
            if (transitionOverlay_) {
                transitionOverlay_->setGeometry(rect());
                transitionOverlay_->show();
                if (widgetOverlay_ && widgetOverlay_->isVisible()) widgetOverlay_->raise();
                if (terminal_ && terminal_->isVisible()) terminal_->raise();
                if (osdLabel_ && osdLabel_->isVisible()) osdLabel_->raise();
            }
            transitionTimer_.start(16);
        }
        return;
    }
    applyLoadedMediaImmediate(path);
}

void WallpaperWindow::onTransitionTick() {
    auto* tov = static_cast<TransitionOverlayWidget*>(transitionOverlay_);
    const int halfMs = qMax(50, activeScene_.transitionDurationMs / 2);
    const double step = 16.0 / static_cast<double>(halfMs);

    if (transitionStage_ == 1) {
        transitionAlpha_ = qMin(1.0, transitionAlpha_ + step);
        if (tov) {
            tov->blackAlpha = transitionAlpha_;
            tov->update();
        }
        if (transitionAlpha_ >= 1.0) {
            transitionStage_ = 2;
            mpvFileLoaded_ = false;
            const int gen = ++transitionGen_;
            const QString target = pendingMediaPath_;
            pendingMediaPath_.clear();
            applyLoadedMediaImmediate(target);
            // Safety fallback only if mpv fails to load/render within 1.5s
            QTimer::singleShot(1500, this, [this, gen]() {
                if (transitionGen_ == gen && transitionStage_ == 2) {
                    transitionStage_ = 3;
                }
            });
        }
    } else if (transitionStage_ == 3) {
        transitionAlpha_ = qMax(0.0, transitionAlpha_ - step);
        if (tov) {
            tov->blackAlpha = transitionAlpha_;
            tov->update();
        }
        if (transitionAlpha_ <= 0.0) {
            transitionStage_ = 0;
            transitionTimer_.stop();
            if (tov) tov->hide();
        }
    }
}

void WallpaperWindow::sampleStaticBackground(bool animate) {
    if (!widgetOverlay_) return;
    if (!currentImage_.isNull()) {
        const QImage scaled = (currentImage_.size() == size())
            ? currentImage_
            : currentImage_.scaled(size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        widgetOverlay_->setBackgroundSample(scaled, animate);
    } else if (mpvGl_ && isVisible()) {
        const QImage fb = grabFramebuffer();
        if (!fb.isNull()) {
            const QImage scaled = (fb.size() == size())
                ? fb
                : fb.scaled(size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            widgetOverlay_->setBackgroundSample(scaled, animate);
        }
    }
}

void WallpaperWindow::pumpMpvEvents() {
    if (!mpv_) return;
    while (true) {
        mpv_event* ev = mpv_wait_event(mpv_, 0);
        if (!ev || ev->event_id == MPV_EVENT_NONE) break;
        if (ev->event_id == MPV_EVENT_FILE_LOADED || ev->event_id == MPV_EVENT_VIDEO_RECONFIG) {
            int64_t vw = 0, vh = 0;
            if (mpv_get_property(mpv_, "width", MPV_FORMAT_INT64, &vw) >= 0 &&
                mpv_get_property(mpv_, "height", MPV_FORMAT_INT64, &vh) >= 0 &&
                vw > 0 && vh > 0) {
                const QSize mpvSz(static_cast<int>(vw), static_cast<int>(vh));
                if (mpvSz != currentMediaSize_) {
                    currentMediaSize_ = mpvSz;
                    applyScaleOptions(currentMediaSize_);
                    updateEdgeOverlay();
                }
            }
            if (transitionStage_ == 2) {
                mpvFileLoaded_ = true;
                update();
            }
            if (activeScene_.scaleMode != "parallax" && currentImage_.isNull()) {
                QTimer::singleShot(150, this, [this]() {
                    if (activeScene_.scaleMode != "parallax") {
                        sampleStaticBackground(true);
                    }
                });
            }
        }
    }
}

void WallpaperWindow::applyLoadedMediaImmediate(const QString& path) {
    if (!mpv_ || path.isEmpty()) {
        return;
    }
    currentMediaPath_ = path;
    QImageReader reader(path);
    reader.setAutoTransform(true);
    currentMediaSize_ = reader.canRead() ? reader.size() : QSize();

    currentImage_ = QImage();
    edgeLeft_ = edgeRight_ = edgeTop_ = edgeBottom_ = Qt::black;
    if (reader.canRead() && MediaScanner::classifyExtension(path) == MediaType::Image) {
        QImage img = reader.read();
        if (!img.isNull()) {
            currentImage_ = img.convertToFormat(QImage::Format_RGBA8888);
            currentMediaSize_ = currentImage_.size();
            auto avgEdge = [](const QImage& im, int x0, int y0, int x1, int y1) -> QColor {
                long r = 0, g = 0, b = 0, cnt = 0;
                const int stepX = qMax(1, (x1 - x0) / 16);
                const int stepY = qMax(1, (y1 - y0) / 16);
                for (int y = y0; y <= y1; y += stepY) {
                    for (int x = x0; x <= x1; x += stepX) {
                        const QColor c = im.pixelColor(x, y);
                        r += c.red(); g += c.green(); b += c.blue();
                        ++cnt;
                    }
                }
                return cnt > 0 ? QColor(r / cnt, g / cnt, b / cnt) : QColor(Qt::black);
            };
            const int w = currentImage_.width();
            const int h = currentImage_.height();
            if (w > 2 && h > 2) {
                edgeLeft_ = avgEdge(currentImage_, 0, 0, qMin(3, w - 1), h - 1);
                edgeRight_ = avgEdge(currentImage_, qMax(0, w - 4), 0, w - 1, h - 1);
                edgeTop_ = avgEdge(currentImage_, 0, 0, w - 1, qMin(3, h - 1));
                edgeBottom_ = avgEdge(currentImage_, 0, qMax(0, h - 4), w - 1, h - 1);

                if (widgetOverlay_) {
                    const QColor centerCol = avgEdge(currentImage_, w / 3, h / 3, (2 * w) / 3, (2 * h) / 3);
                    const double luma = (0.299 * centerCol.red() + 0.587 * centerCol.green() + 0.114 * centerCol.blue()) / 255.0;
                    widgetOverlay_->setBackgroundLuminance(luma);
                }
            }
        }
    }

    applyScaleOptions(currentMediaSize_);
    if (activeScene_.scaleMode == "collage") {
        rebuildCollageTiles();
    }

    const QByteArray pathUtf8 = path.toUtf8();
    const char* cmd[] = {"loadfile", pathUtf8.constData(), "replace", nullptr};
    mpv_command_async(mpv_, 0, cmd);
    updateEdgeOverlay();
    if (activeScene_.scaleMode != "parallax" && !currentImage_.isNull()) {
        sampleStaticBackground(true);
    }
    if (config_.disableGnomeBg) {
        QTimer::singleShot(250, this, &WallpaperWindow::syncGnomeOverview);
    }
}

void WallpaperWindow::applyScaleOptions(const QSize& mediaSize) {
    if (!mpv_) {
        return;
    }
    const QString& m = activeScene_.scaleMode;
    curPanX_ = 0.0;
    curPanY_ = 0.0;
    mpv_set_property_string(mpv_, "video-pan-x", "0.0");
    mpv_set_property_string(mpv_, "video-pan-y", "0.0");
    mpv_set_property_string(mpv_, "video-zoom", "0.0");

    if (m == "stretch") {
        mpv_set_property_string(mpv_, "keepaspect", "no");
        mpv_set_property_string(mpv_, "panscan", "0.0");
        mpv_set_property_string(mpv_, "video-unscaled", "no");
    } else if (m == "fit") {
        mpv_set_property_string(mpv_, "keepaspect", "yes");
        mpv_set_property_string(mpv_, "panscan", "0.0");
        mpv_set_property_string(mpv_, "video-unscaled", "no");
    } else if (m == "center") {
        mpv_set_property_string(mpv_, "keepaspect", "yes");
        mpv_set_property_string(mpv_, "panscan", "0.0");
        mpv_set_property_string(mpv_, "video-unscaled", "yes");
    } else if (m == "smart_center" || m == "collage") {
        mpv_set_property_string(mpv_, "keepaspect", "yes");
        mpv_set_property_string(mpv_, "panscan", "0.0");
        mpv_set_property_string(mpv_, "video-unscaled", "downscale-big");
    } else if (m == "parallax") {
        mpv_set_property_string(mpv_, "keepaspect", "yes");
        const bool hasSize = mediaSize.isValid() && !mediaSize.isEmpty();
        const bool isSmall = hasSize && mediaSize.width() < width() * 0.9 && mediaSize.height() < height() * 0.9;
        const bool isBigBoth = hasSize && mediaSize.width() > width() * 1.1 && mediaSize.height() > height() * 1.1;
        if (isSmall || isBigBoth) {
            mpv_set_property_string(mpv_, "panscan", "0.0");
            mpv_set_property_string(mpv_, "video-unscaled", "yes");
            mpv_set_property_string(mpv_, "video-zoom", "0.0");
        } else {
            // Equal/near screen size or mismatched aspect ratio: fill + zoom so both axes overflow cleanly
            mpv_set_property_string(mpv_, "panscan", "1.0");
            mpv_set_property_string(mpv_, "video-unscaled", "no");
            const QByteArray zoomStr = QByteArray::number(activeScene_.parallaxEqualZoom, 'f', 3);
            mpv_set_property_string(mpv_, "video-zoom", zoomStr.constData());
        }
    } else {
        mpv_set_property_string(mpv_, "keepaspect", "yes");
        mpv_set_property_string(mpv_, "panscan", "1.0");
        mpv_set_property_string(mpv_, "video-unscaled", "no");
    }
}

void WallpaperWindow::rebuildCollageTiles() {
    collageTiles_.clear();
    QList<QString> imagePaths;
    for (const MediaItem& item : playlist_) {
        if (item.type == MediaType::Image) {
            imagePaths.append(item.path);
        }
    }
    if (imagePaths.isEmpty()) {
        return;
    }
    auto* rng = QRandomGenerator::global();
    const int count = qMin(6, imagePaths.size());
    for (int i = 0; i < count; ++i) {
        const QString& p = imagePaths[rng->bounded(imagePaths.size())];
        QImage img(p);
        if (!img.isNull()) {
            // Convert to RGBA8888 so QOpenGLWidget QPainter never swaps R/B channels
            collageTiles_.append(img.convertToFormat(QImage::Format_RGBA8888));
        }
    }
}

void WallpaperWindow::updateParallax() {
    if (!mpv_ || activeScene_.scaleMode != "parallax" || isPausedByGate_) {
        return;
    }
    const QPoint pos = QCursor::pos();
    const double rawNx = qBound(-1.0, (static_cast<double>(pos.x()) / qMax(1, width())) * 2.0 - 1.0, 1.0);
    const double rawNy = qBound(-1.0, (static_cast<double>(pos.y()) / qMax(1, height())) * 2.0 - 1.0, 1.0);

    auto applyEase = [&](double v) -> double {
        const double s = (v >= 0.0) ? 1.0 : -1.0;
        const double a = qAbs(v);
        if (activeScene_.parallaxEasing == "ease_in") {
            return s * (a * a);
        }
        if (activeScene_.parallaxEasing == "ease_out") {
            return s * (1.0 - (1.0 - a) * (1.0 - a));
        }
        return v;
    };
    const double nx = applyEase(rawNx);
    const double ny = applyEase(rawNy);

    const bool hasSize = currentMediaSize_.isValid() && !currentMediaSize_.isEmpty();
    const double scrW = qMax(1, width());
    const double scrH = qMax(1, height());
    const bool isSmall = hasSize && currentMediaSize_.width() < scrW * 0.9 && currentMediaSize_.height() < scrH * 0.9;
    const bool isBigBoth = hasSize && currentMediaSize_.width() > scrW * 1.1 && currentMediaSize_.height() > scrH * 1.1;

    double targetX = 0.0;
    double targetY = 0.0;

    if (isSmall) {
        targetX = nx * activeScene_.parallaxSmallStrength;
        targetY = ny * activeScene_.parallaxSmallStrength;
    } else {
        const double strength = isBigBoth ? activeScene_.parallaxBigStrength : activeScene_.parallaxEqualStrength;
        targetX = -nx * strength;
        targetY = -ny * strength;

        double renW = scrW;
        double renH = scrH;
        if (isBigBoth && hasSize) {
            renW = currentMediaSize_.width();
            renH = currentMediaSize_.height();
        } else if (hasSize) {
            const double fillScale = qMax(scrW / currentMediaSize_.width(), scrH / currentMediaSize_.height());
            const double zoomFactor = std::pow(2.0, activeScene_.parallaxEqualZoom);
            renW = currentMediaSize_.width() * fillScale * zoomFactor;
            renH = currentMediaSize_.height() * fillScale * zoomFactor;
        } else {
            const double zoomFactor = std::pow(2.0, activeScene_.parallaxEqualZoom);
            renW = scrW * zoomFactor;
            renH = scrH * zoomFactor;
        }

        double allowPxX = 0.0;
        double allowPxY = 0.0;
        if (activeScene_.parallaxAllowBlank) {
            if (activeScene_.parallaxBlankUnit == "pixels") {
                allowPxX = activeScene_.parallaxBlankValue;
                allowPxY = activeScene_.parallaxBlankValue;
            } else {
                allowPxX = scrW * (activeScene_.parallaxBlankValue / 100.0);
                allowPxY = scrH * (activeScene_.parallaxBlankValue / 100.0);
            }
        }

        const double maxPanX = qMax(0.0, (renW - scrW) / (2.0 * renW) + (allowPxX / renW));
        const double maxPanY = qMax(0.0, (renH - scrH) / (2.0 * renH) + (allowPxY / renH));
        targetX = qBound(-maxPanX, targetX, maxPanX);
        targetY = qBound(-maxPanY, targetY, maxPanY);
    }

    const double alpha = qBound(0.01, activeScene_.parallaxSmoothness, 1.0);
    curPanX_ += (targetX - curPanX_) * alpha;
    curPanY_ += (targetY - curPanY_) * alpha;

    const QByteArray panX = QByteArray::number(curPanX_, 'f', 4);
    const QByteArray panY = QByteArray::number(curPanY_, 'f', 4);
    mpv_set_property_string(mpv_, "video-pan-x", panX.constData());
    mpv_set_property_string(mpv_, "video-pan-y", panY.constData());

    if (edgeOverlay_ && edgeOverlay_->isVisible()) {
        auto* ov = static_cast<EdgeOverlayWidget*>(edgeOverlay_);
        ov->panX = curPanX_;
        ov->panY = curPanY_;
        ov->update();
    }
}

void WallpaperWindow::checkVisibilityGate() {
    if (!mpv_ || !adapter_) {
        return;
    }
    const bool covered = adapter_->isDesktopCoveredByFullscreen();
    if (covered != isPausedByGate_) {
        isPausedByGate_ = covered;
        mpv_set_property_string(mpv_, "pause", (covered || manualPaused_) ? "yes" : "no");
    }
}

void WallpaperWindow::showOsd(const QString& text) {
    if (!osdLabel_) {
        return;
    }
    osdLabel_->setText(text);
    osdLabel_->adjustSize();
    osdLabel_->move(width() - osdLabel_->width() - 24, 24);
    osdLabel_->raise();
    osdLabel_->show();
    osdTimer_.start(1500);
}

void WallpaperWindow::checkHotkeys() {
    if (!adapter_) {
        return;
    }
    if (widgetOverlay_) {
        widgetOverlay_->setHotkeySheetVisible(adapter_->isHotkeyHeld(HotkeyAction::ToggleHotkeySheet));
    }
    while (true) {
        const HotkeyAction action = adapter_->pollHotkeyAction();
        if (action == HotkeyAction::NoAction) {
            break;
        }
        switch (action) {
            case HotkeyAction::ToggleGameInput:
                gameInputActive_ = !gameInputActive_;
                if (evdevMonitor_) {
                    evdevMonitor_->setActive(gameInputActive_);
                }
                if (terminal_) {
                    terminal_->setMouseToArrows(gameInputActive_);
                }
                showOsd(gameInputActive_ ? "Game Input: ON" : "Game Input: OFF");
                break;
            case HotkeyAction::NextWallpaper:
                nextMedia();
                showOsd("Next Wallpaper");
                break;
            case HotkeyAction::TogglePause:
                manualPaused_ = !manualPaused_;
                if (mpv_) {
                    mpv_set_property_string(mpv_, "pause", (manualPaused_ || isPausedByGate_) ? "yes" : "no");
                }
                showOsd(manualPaused_ ? "Wallpaper: PAUSED" : "Wallpaper: PLAYING");
                break;
            case HotkeyAction::NextQuote:
                if (widgetOverlay_) {
                    widgetOverlay_->nextQuote();
                }
                showOsd("Next Quote");
                break;
            case HotkeyAction::ToggleHotkeySheet:
                if (widgetOverlay_) {
                    widgetOverlay_->setHotkeySheetVisible(true);
                }
                break;
            case HotkeyAction::ToggleNetPeek:
                if (widgetOverlay_) {
                    widgetOverlay_->triggerNetPeek();
                }
                break;
            case HotkeyAction::TaskNext:
                if (widgetOverlay_) {
                    widgetOverlay_->selectNextTask();
                }
                break;
            case HotkeyAction::TaskToggle:
                if (widgetOverlay_) {
                    widgetOverlay_->toggleSelectedTask();
                }
                break;
            case HotkeyAction::NoAction:
                break;
        }
    }
}

} // namespace lww
