#pragma once

#include "Config.hpp"
#include "EvdevInputMonitor.hpp"
#include "MediaScanner.hpp"
#include "PlatformAdapter.hpp"
#include "TerminalWidget.hpp"
#include "WidgetOverlay.hpp"

#include <QColor>
#include <QFileSystemWatcher>
#include <QImage>
#include <QLabel>
#include <QMap>
#include <QOpenGLWidget>
#include <QSize>
#include <QTimer>
#include <memory>

struct mpv_handle;
struct mpv_render_context;

namespace lww {

/**
 * @brief Hardware-accelerated desktop background window using Qt6 QOpenGLWidget + libmpv.
 *        Supports images, GIFs, and videos from a folder with shuffle & fullscreen pause.
 */
class WallpaperWindow : public QOpenGLWidget {
    Q_OBJECT

public:
    explicit WallpaperWindow(
        AppConfig config,
        std::unique_ptr<PlatformAdapter> adapter,
        const QString& configFilePath = QString(),
        QWidget* parent = nullptr
    );
    ~WallpaperWindow() override;

    void reloadPlaylist();
    void nextMedia();

protected:
    void initializeGL() override;
    void paintGL() override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

private slots:
    void onMpvUpdate();
    void checkVisibilityGate();
    void checkWorkspaceChange();
    void checkHotkeys();
    void updateParallax();
    void reloadConfigLive();
    void pumpMpvEvents();
    void onTransitionTick();

private:
    void applyScene(const WorkspaceScene& scene);
    void applyScaleOptions(const QSize& mediaSize);
    void rebuildCollageTiles();
    void updateEdgeOverlay();
    void showOsd(const QString& text);
    void loadMediaForWorkspace(int ws);
    void loadMediaPath(const QString& path);
    void applyLoadedMediaImmediate(const QString& path);
    void sampleStaticBackground(bool animate);
    void setGnomeBackgroundDisabled(bool disable);
    void syncGnomeOverview();
    void loadCurrentItem();
    static void onMpvRenderUpdate(void* ctx);

    AppConfig config_;
    QString configFilePath_;
    QFileSystemWatcher configWatcher_;
    QTimer configDebounceTimer_;
    WorkspaceScene activeScene_;
    std::unique_ptr<PlatformAdapter> adapter_;
    QList<MediaItem> playlist_;
    QMap<int, QString> workspaceMedia_;
    qsizetype currentIndex_ = 0;

    mpv_handle* mpv_ = nullptr;
    mpv_render_context* mpvGl_ = nullptr;

    QTimer shuffleTimer_;
    QTimer visibilityTimer_;
    QTimer workspaceTimer_;
    QTimer hotkeyTimer_;
    QTimer osdTimer_;
    QTimer parallaxTimer_;
    QTimer contrastTimer_;
    QTimer mpvEventTimer_;
    QTimer transitionTimer_;
    QTimer gnomeOverviewTimer_;
    int gnomeOverviewFlip_ = 0;
    int transitionStage_ = 0; // 0=idle, 1=fading out to black, 2=waiting swap, 3=fading in from black
    double transitionAlpha_ = 0.0;
    bool mpvFileLoaded_ = false;
    int transitionGen_ = 0;
    QString pendingMediaPath_;
    QString currentMediaPath_;
    QSize currentMediaSize_;
    QImage currentImage_;
    QColor edgeLeft_ = Qt::black;
    QColor edgeRight_ = Qt::black;
    QColor edgeTop_ = Qt::black;
    QColor edgeBottom_ = Qt::black;
    QList<QImage> collageTiles_;
    double curPanX_ = 0.0;
    double curPanY_ = 0.0;
    int currentWorkspace_ = -1;
    bool isPausedByGate_ = false;
    bool manualPaused_ = false;
    bool gameInputActive_ = false;
    bool attachedToDesktop_ = false;
    TerminalWidget* terminal_ = nullptr;
    QWidget* colorBackdrop_ = nullptr;
    QWidget* edgeOverlay_ = nullptr;
    QWidget* transitionOverlay_ = nullptr;
    WidgetOverlay* widgetOverlay_ = nullptr;
    EvdevInputMonitor* evdevMonitor_ = nullptr;
    QLabel* osdLabel_ = nullptr;
};

} // namespace lww
