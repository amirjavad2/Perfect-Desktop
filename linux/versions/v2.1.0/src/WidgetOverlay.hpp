#pragma once

#include "Config.hpp"

#include <QImage>
#include <QList>
#include <QMap>
#include <QPair>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QWidget>

namespace lww {

struct QuoteItem {
    QString text;
    QString author;
    QString category;
};

/**
 * @brief Transparent desktop overlay rendering fully customizable Time, Date,
 *        Conky-style Adaptive Weekday, System Stats, Quotes, and Task widgets.
 */
class WidgetOverlay : public QWidget {
    Q_OBJECT

public:
    explicit WidgetOverlay(QWidget* parent = nullptr);

    void applyConfig(const WidgetSettings& settings, const QString& quotesFilePath);
    void setBackgroundLuminance(double luma);
    void setBackgroundSample(const QImage& sample, bool animate = false);
    void nextQuote();
    void selectNextTask();
    void toggleSelectedTask();
    void setHotkeySheetVisible(bool visible);
    void triggerNetPeek();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private slots:
    void onTick();
    void onAnimTick();
    void onQuoteRotate();
    void checkNetGuard();

private:
    void loadQuotes(const QString& quotesFilePath);
    void sampleSystemStats();
    void sampleGpuAsync();
    void sampleNetworkSpeed();
    void sampleAdapters();
    QRect resolveRect(const WidgetStyleConfig& s) const;
    void drawStyledBox(QPainter& p, const QRect& r, const WidgetStyleConfig& s) const;
    void drawProgressBar(QPainter& p, const QRect& r, double pct, const WidgetStyleConfig& s) const;
    void drawProgressRing(QPainter& p, const QRect& r, double pct, const QString& label, const WidgetStyleConfig& s, const QColor& textCol) const;
    void updateScreenPeek();

    WidgetSettings settings_;
    QList<QuoteItem> quotes_;
    int quoteIndex_ = 0;
    double bgLuminance_ = 0.2;
    QImage bgSample_;
    QImage prevBgSample_;
    double bgBlend_ = 1.0;
    QTimer bgFadeTimer_;
    int selectedTaskIndex_ = 0;
    bool showHotkeySheet_ = false;
    bool showNetPeek_ = false;
    double animPhase_ = 0.0;

    QTimer tickTimer_;
    QTimer animTimer_;
    QTimer quoteTimer_;
    QTimer netGuardTimer_;
    QTimer netPeekHideTimer_;
    QWidget* screenPeekWindow_ = nullptr;

    double cpuPercent_ = 0.0;
    QString cpuModel_;
    int cpuCoreCount_ = 0;
    QList<double> cpuCorePcts_;
    QList<long long> prevCoreIdle_;
    QList<long long> prevCoreTotal_;
    double cpuFreqGhz_ = 0.0;
    double cpuTempC_ = -1.0;
    QString cpuLoadAvg_;

    double ramUsedGb_ = 0.0;
    double ramTotalGb_ = 0.0;
    double ramAvailGb_ = 0.0;
    double ramCachedGb_ = 0.0;
    double swapUsedGb_ = 0.0;
    double swapTotalGb_ = 0.0;

    double gpuPercent_ = -1.0;
    QString gpuName_;
    double gpuVramUsedMb_ = -1.0;
    double gpuVramTotalMb_ = -1.0;
    double gpuTempC_ = -1.0;
    double gpuFanPct_ = -1.0;
    double gpuPowerW_ = -1.0;
    int gpuClockMHz_ = -1;
    int gpuMemClockMHz_ = -1;
    long long prevIdle_ = 0;
    long long prevTotal_ = 0;

    double dlKbps_ = 0.0;
    double ulKbps_ = 0.0;
    unsigned long long prevRxBytes_ = 0;
    unsigned long long prevTxBytes_ = 0;
    QMap<QString, QPair<unsigned long long, unsigned long long>> prevIfaceBytes_;
    QMap<QString, QPair<double, double>> ifaceSpeeds_;

    struct AdapterInfo {
        QString name;
        bool isUp = false;
        bool isVpn = false;
        QString ip;
    };
    QList<AdapterInfo> adapters_;

    QString netLevel_ = "Checking...";
    QString vpnStatus_ = "VPN: Checking...";
    int pingLocalMs_ = -1;
    int pingDnsMs_ = -1;
    int pingGlobalMs_ = -1;
    int pingVpnMs_ = -1;
    int netMatrix_[3][3] = {{-1,-1,-1},{-1,-1,-1},{-1,-1,-1}}; // [col: 0=Eth,1=WiFi,2=VPN][row: 0=Local,1=National,2=Open]
    bool netColUp_[3] = {false, false, false};
    bool netCheckRunning_ = false;
    bool gpuQueryRunning_ = false;

    QRect quoteRect_;
    QList<QPair<QRect, int>> taskHitboxes_;
};

} // namespace lww
