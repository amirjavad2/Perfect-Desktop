#pragma once

#include "Config.hpp"

#include <QImage>
#include <QList>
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
    void setBackgroundSample(const QImage& sample);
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
    double ramUsedGb_ = 0.0;
    double ramTotalGb_ = 0.0;
    double gpuPercent_ = -1.0;
    long long prevIdle_ = 0;
    long long prevTotal_ = 0;

    double dlKbps_ = 0.0;
    double ulKbps_ = 0.0;
    unsigned long long prevRxBytes_ = 0;
    unsigned long long prevTxBytes_ = 0;

    QString netLevel_ = "Checking...";
    QString vpnStatus_ = "VPN: Checking...";
    int pingLocalMs_ = -1;
    int pingDnsMs_ = -1;
    int pingGlobalMs_ = -1;
    int pingVpnMs_ = -1;
    bool netCheckRunning_ = false;
    bool gpuQueryRunning_ = false;

    QRect quoteRect_;
    QList<QPair<QRect, int>> taskHitboxes_;
};

} // namespace lww
