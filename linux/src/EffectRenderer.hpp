#pragma once

#include "Config.hpp"

#include <QColor>
#include <QFont>
#include <QImage>
#include <QPainter>
#include <QRect>
#include <QString>

namespace lww {

/**
 * @brief Modular high-craft renderer for stackable Box, Text, and Bar/Ring visual effects.
 */
class EffectRenderer {
public:
    static bool hasAnimatedEffects(const WidgetStyleConfig& s);

    static void drawBox(
        QPainter& p,
        const QRect& r,
        const WidgetStyleConfig& s,
        const QImage& bgSample,
        const QSize& screenSize,
        double animPhase
    );

    static void drawText(
        QPainter& p,
        const QRect& r,
        int flags,
        const QString& text,
        const WidgetStyleConfig& s,
        const QColor& baseTextColor,
        const QImage& bgSample,
        const QSize& screenSize,
        double animPhase
    );

    static void drawBar(
        QPainter& p,
        const QRect& r,
        double pct,
        const WidgetStyleConfig& s,
        double animPhase
    );

    static void drawRing(
        QPainter& p,
        const QRect& r,
        double pct,
        const QString& label,
        const WidgetStyleConfig& s,
        const QColor& textCol,
        double animPhase
    );

private:
    static QImage blurImage(const QImage& src, int radius);
};

} // namespace lww
