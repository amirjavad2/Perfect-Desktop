#include "EffectRenderer.hpp"

#include <QFontMetricsF>
#include <QLinearGradient>
#include <QPainterPath>
#include <QRandomGenerator>
#include <cmath>

namespace lww {

namespace {

QColor safeColor(const QString& hex, const QColor& fallback) {
    QColor c(hex);
    return c.isValid() ? c : fallback;
}

double pulseFactor(bool pulse, double animPhase) {
    return pulse ? (0.65 + 0.35 * std::sin(animPhase * 2.2)) : 1.0;
}

} // namespace

bool EffectRenderer::hasAnimatedEffects(const WidgetStyleConfig& s) {
    return s.boxFx.waterEnabled || s.boxFx.lightningEnabled || (s.boxFx.neonEnabled && s.boxFx.neonPulse) ||
           (s.textFx.neonEnabled && s.textFx.neonPulse) ||
           s.barFx.waterEnabled || s.barFx.lightningEnabled || (s.barFx.neonEnabled && s.barFx.neonPulse);
}

QImage EffectRenderer::blurImage(const QImage& src, int radius) {
    if (src.isNull() || radius <= 1) return src;
    // Fast downscale-upscale multi-pass blur for crisp, zero-lag frosted glass
    const double factor = qBound(0.08, 1.0 / (1.0 + radius * 0.25), 0.5);
    const QSize smallSize(qMax(4, qRound(src.width() * factor)), qMax(4, qRound(src.height() * factor)));
    QImage tmp = src.scaled(smallSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    tmp = tmp.scaled(src.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    return tmp;
}

void EffectRenderer::drawBox(
    QPainter& p,
    const QRect& r,
    const WidgetStyleConfig& s,
    const QImage& bgSample,
    const QSize& screenSize,
    double animPhase
) {
    const auto& fx = s.boxFx;
    if (s.bgAlpha <= 0 && s.borderThickness <= 0 && !fx.glassEnabled && !fx.neonEnabled &&
        !fx.waterEnabled && !fx.lightningEnabled && !fx.shadowEnabled && !fx.gradientEnabled) {
        return;
    }

    // 1. Box Drop Shadow
    if (fx.shadowEnabled) {
        QColor sc = safeColor(fx.shadowColor, Qt::black);
        sc.setAlpha(qBound(10, fx.shadowAlpha, 255));
        p.setPen(Qt::NoPen);
        p.setBrush(sc);
        p.drawRoundedRect(r.translated(fx.shadowOffsetX, fx.shadowOffsetY), s.cornerRadius, s.cornerRadius);
    }

    // 2. Box Outer Neon Glow
    if (fx.neonEnabled) {
        const QColor nc = safeColor(fx.neonColor, QColor(56, 189, 248));
        const double pf = pulseFactor(fx.neonPulse, animPhase);
        const int maxG = qBound(2, fx.neonRadius, 30);
        const int steps = 5;
        p.setBrush(Qt::NoBrush);
        for (int i = steps; i >= 1; --i) {
            const double t = static_cast<double>(i) / steps;
            QColor gc = nc;
            gc.setAlpha(qRound((fx.neonIntensity * pf * 0.45) * (1.0 - t * 0.75)));
            p.setPen(QPen(gc, s.borderThickness + t * maxG));
            const int exp = qRound(t * maxG * 0.5);
            p.drawRoundedRect(r.adjusted(-exp, -exp, exp, exp), s.cornerRadius + exp, s.cornerRadius + exp);
        }
    }

    // 3. Clipped Interior (Glass Blur / Solid / Gradient / Water)
    p.save();
    QPainterPath clip;
    clip.addRoundedRect(r, s.cornerRadius, s.cornerRadius);
    p.setClipPath(clip);

    if (fx.glassEnabled && !bgSample.isNull() && screenSize.width() > 0 && screenSize.height() > 0) {
        const QRect mapped(
            qBound(0, (r.x() * bgSample.width()) / screenSize.width(), bgSample.width() - 1),
            qBound(0, (r.y() * bgSample.height()) / screenSize.height(), bgSample.height() - 1),
            qMax(4, (r.width() * bgSample.width()) / screenSize.width()),
            qMax(4, (r.height() * bgSample.height()) / screenSize.height())
        );
        const QImage crop = bgSample.copy(mapped.intersected(bgSample.rect()));
        const QImage blurred = blurImage(crop, fx.glassBlurRadius);
        p.drawImage(r, blurred);

        QColor tint = safeColor(s.bgColor, QColor(14, 18, 26));
        tint.setAlpha(qBound(0, fx.glassTintAlpha, 240));
        p.fillRect(r, tint);

        // Specular top sheen
        p.setPen(QPen(QColor(255, 255, 255, 95), 1.5));
        p.drawLine(r.left() + s.cornerRadius, r.top() + 1, r.right() - s.cornerRadius, r.top() + 1);
    } else if (fx.gradientEnabled) {
        const double rad = qDegreesToRadians(static_cast<double>(fx.gradientAngle));
        const QPointF c = r.center();
        const double len = qMax(r.width(), r.height()) * 0.5;
        QLinearGradient lg(
            c.x() - std::cos(rad) * len, c.y() - std::sin(rad) * len,
            c.x() + std::cos(rad) * len, c.y() + std::sin(rad) * len
        );
        QColor c1 = safeColor(fx.gradientColor1, QColor(56, 189, 248));
        QColor c2 = safeColor(fx.gradientColor2, QColor(168, 85, 247));
        c1.setAlpha(qBound(0, s.bgAlpha, 255));
        c2.setAlpha(qBound(0, s.bgAlpha, 255));
        lg.setColorAt(0.0, c1);
        lg.setColorAt(1.0, c2);
        p.fillRect(r, lg);
    } else if (s.bgAlpha > 0) {
        QColor bg = safeColor(s.bgColor, QColor(14, 18, 26));
        bg.setAlpha(qBound(0, s.bgAlpha, 255));
        p.fillRect(r, bg);
    }

    if (fx.waterEnabled) {
        const QColor wc = safeColor(fx.waterColor, QColor(14, 165, 233));
        const double phase = animPhase * fx.waterSpeed;
        const double baseY = r.top() + r.height() * 0.52;
        QPainterPath wave1;
        wave1.moveTo(r.left(), r.bottom());
        for (int x = r.left(); x <= r.right(); x += 5) {
            const double dx = (x - r.left()) * 0.04;
            const double y = baseY + fx.waterWaveHeight * std::sin(dx + phase) + (fx.waterWaveHeight * 0.4) * std::cos(dx * 1.8 - phase * 1.3);
            wave1.lineTo(x, y);
        }
        wave1.lineTo(r.right(), r.bottom());
        wave1.closeSubpath();
        QColor wFill = wc;
        wFill.setAlpha(qBound(10, fx.waterOpacity, 255));
        p.fillPath(wave1, wFill);
        p.setPen(QPen(QColor(255, 255, 255, qMin(160, fx.waterOpacity)), 1.5));
        p.drawPath(wave1);
    }
    p.restore();

    // 4. Lightning Arcs
    if (fx.lightningEnabled) {
        p.save();
        const QColor lc = safeColor(fx.lightningColor, QColor(125, 211, 252));
        auto* rng = QRandomGenerator::global();
        QPainterPath bolt;
        bolt.moveTo(r.left() + 8, r.top() + 1);
        for (int x = r.left() + 24; x < r.right() - 8; x += 18) {
            bolt.lineTo(x, r.top() + rng->bounded(-6, 7));
        }
        bolt.lineTo(r.right() - 8, r.top() + 1);
        QColor outer = lc;
        outer.setAlpha(qBound(20, fx.lightningIntensity, 255));
        p.setPen(QPen(outer, 3.0));
        p.drawPath(bolt);
        p.setPen(QPen(QColor(255, 255, 255, 220), 1.0));
        p.drawPath(bolt);
        p.restore();
    }

    // 5. Box Border (or Neon Core Tube)
    if (fx.neonEnabled) {
        QColor core = safeColor(fx.neonColor, QColor(56, 189, 248)).lighter(145);
        core.setAlpha(qRound(240 * pulseFactor(fx.neonPulse, animPhase)));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(core, qMax(1, s.borderThickness)));
        p.drawRoundedRect(r, s.cornerRadius, s.cornerRadius);
    } else if (s.borderThickness > 0 && s.borderAlpha > 0) {
        QColor bc = safeColor(s.borderColor, Qt::white);
        bc.setAlpha(qBound(0, s.borderAlpha, 255));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(bc, s.borderThickness));
        p.drawRoundedRect(r, s.cornerRadius, s.cornerRadius);
    }
}

void EffectRenderer::drawText(
    QPainter& p,
    const QRect& r,
    int flags,
    const QString& text,
    const WidgetStyleConfig& s,
    const QColor& baseTextColor,
    const QImage& bgSample,
    const QSize& screenSize,
    double animPhase
) {
    if (text.isEmpty() || r.width() <= 0 || r.height() <= 0) return;
    const auto& fx = s.textFx;

    auto renderPlain = [&](QPainter& tp, const QRect& tr) {
        if (s.wordSpacing == 0.0 || !text.contains(' ') || (flags & Qt::TextWordWrap)) {
            tp.drawText(tr, flags, text);
            return;
        }
        const QFontMetricsF fm(tp.font());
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
        const double y = tr.y() + (tr.height() + fm.ascent() - fm.descent()) / 2.0;
        for (int i = 0; i < words.size(); ++i) {
            tp.drawText(QPointF(x, y), words[i]);
            x += fm.horizontalAdvance(words[i]) + spaceW;
        }
    };

    // Build vector glyph path for single-line text (enables crisp vector neon, outline, gradient, chromatic)
    const bool useVector = !(flags & Qt::TextWordWrap) && s.wordSpacing == 0.0 &&
                           (fx.neonEnabled || fx.outlineEnabled || fx.gradientEnabled || fx.chromaticEnabled || fx.shadowEnabled);

    if (useVector) {
        const QFontMetricsF fm(p.font());
        const double textW = fm.horizontalAdvance(text);
        double x = r.x();
        if (flags & Qt::AlignHCenter) x = r.x() + (r.width() - textW) / 2.0;
        else if (flags & Qt::AlignRight) x = r.right() - textW;
        const double y = r.y() + (r.height() + fm.ascent() - fm.descent()) / 2.0;

        QPainterPath path;
        path.addText(QPointF(x, y), p.font(), text);

        if (fx.chromaticEnabled) {
            const int off = qBound(1, fx.chromaticOffset, 10);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 40, 90, 175));
            p.drawPath(path.translated(-off, 0));
            p.setBrush(QColor(40, 220, 255, 175));
            p.drawPath(path.translated(off, 0));
        }
        if (fx.shadowEnabled) {
            QColor sc = safeColor(fx.shadowColor, Qt::black);
            sc.setAlpha(qBound(10, fx.shadowAlpha, 255));
            p.setPen(Qt::NoPen);
            p.setBrush(sc);
            p.drawPath(path.translated(fx.shadowOffsetX, fx.shadowOffsetY));
        }
        if (fx.neonEnabled) {
            const QColor nc = safeColor(fx.neonColor, QColor(56, 189, 248));
            const double pf = pulseFactor(fx.neonPulse, animPhase);
            const int steps = 5;
            p.setBrush(Qt::NoBrush);
            for (int i = steps; i >= 1; --i) {
                const double t = static_cast<double>(i) / steps;
                QColor gc = nc;
                gc.setAlpha(qRound((fx.neonIntensity * pf * 0.5) * (1.0 - t * 0.72)));
                p.setPen(QPen(gc, t * fx.neonRadius * 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPath(path);
            }
        }
        if (fx.outlineEnabled) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(safeColor(fx.outlineColor, Qt::black), fx.outlineWidth * 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPath(path);
        }

        if (fx.gradientEnabled) {
            const double rad = qDegreesToRadians(static_cast<double>(fx.gradientAngle));
            const QPointF c = r.center();
            const double len = qMax(r.width(), r.height()) * 0.5;
            QLinearGradient lg(
                c.x() - std::cos(rad) * len, c.y() - std::sin(rad) * len,
                c.x() + std::cos(rad) * len, c.y() + std::sin(rad) * len
            );
            lg.setColorAt(0.0, safeColor(fx.gradientColor1, QColor(56, 189, 248)));
            lg.setColorAt(1.0, safeColor(fx.gradientColor2, QColor(168, 85, 247)));
            p.setPen(Qt::NoPen);
            p.setBrush(lg);
            p.drawPath(path);
            return;
        }

        if (!s.adaptiveColor) {
            p.setPen(Qt::NoPen);
            p.setBrush(fx.neonEnabled ? safeColor(fx.neonColor, baseTextColor).lighter(165) : baseTextColor);
            p.drawPath(path);
            return;
        }
    }

    // Adaptive Photoshop Blend / Per-Pixel Contrast path
    if (s.adaptiveColor && !bgSample.isNull() && screenSize.width() > 0 && screenSize.height() > 0) {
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

        const QPainter::CompositionMode compMode = blendModeFor(s.adaptiveMode);
        if (compMode != QPainter::CompositionMode_SourceOver) {
            QImage mask(r.size(), QImage::Format_ARGB32_Premultiplied);
            mask.fill(Qt::transparent);
            {
                QPainter mp(&mask);
                mp.setFont(p.font());
                mp.setPen(Qt::white);
                renderPlain(mp, QRect(QPoint(0, 0), r.size()));
            }
            const QRect clamped = r.intersected(bgSample.rect());
            if (!clamped.isEmpty()) {
                QImage blended(r.size(), QImage::Format_ARGB32_Premultiplied);
                blended.fill(Qt::transparent);
                {
                    QPainter bp(&blended);
                    bp.drawImage(clamped.topLeft() - r.topLeft(), bgSample, clamped);
                    bp.setCompositionMode(compMode);
                    QImage fgLayer(r.size(), QImage::Format_ARGB32_Premultiplied);
                    fgLayer.fill(Qt::transparent);
                    {
                        QPainter fp(&fgLayer);
                        fp.setFont(p.font());
                        fp.setPen(baseTextColor);
                        renderPlain(fp, QRect(QPoint(0, 0), r.size()));
                    }
                    bp.drawImage(0, 0, fgLayer);
                    bp.setCompositionMode(QPainter::CompositionMode_DestinationIn);
                    bp.drawImage(0, 0, mask);
                }
                p.drawImage(r.topLeft(), blended);
                return;
            }
        }
    }

    // Fallback wrapped / spaced text with shadow/neon
    if (fx.shadowEnabled) {
        QColor sc = safeColor(fx.shadowColor, Qt::black);
        sc.setAlpha(qBound(10, fx.shadowAlpha, 255));
        p.setPen(sc);
        renderPlain(p, r.translated(fx.shadowOffsetX, fx.shadowOffsetY));
    }
    p.setPen(baseTextColor);
    renderPlain(p, r);
}

void EffectRenderer::drawBar(
    QPainter& p,
    const QRect& r,
    double pct,
    const WidgetStyleConfig& s,
    double animPhase
) {
    const double frac = qBound(0.0, pct / 100.0, 1.0);
    const auto& fx = s.barFx;
    QColor accent = safeColor(s.accentColor, QColor(56, 189, 248));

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
            } else if (fx.neonEnabled) {
                QColor glow = segCol;
                glow.setAlpha(qRound(95 * pulseFactor(fx.neonPulse, animPhase)));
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
        if (fx.neonEnabled) {
            const QColor nc = safeColor(fx.neonColor, accent);
            QColor glow = nc;
            glow.setAlpha(qRound(fx.neonIntensity * 0.45 * pulseFactor(fx.neonPulse, animPhase)));
            p.setBrush(glow);
            p.drawRoundedRect(fill.adjusted(-2, -2, 2, 2), r.height() / 2.0, r.height() / 2.0);
        }
        if (fx.gradientEnabled) {
            QLinearGradient lg(fill.topLeft(), fill.topRight());
            lg.setColorAt(0.0, safeColor(fx.gradientColor1, accent));
            lg.setColorAt(1.0, safeColor(fx.gradientColor2, QColor(168, 85, 247)));
            p.setBrush(lg);
        } else if (fx.waterEnabled) {
            QLinearGradient wg(fill.topLeft(), fill.topRight());
            const QColor wc = safeColor(fx.waterColor, accent);
            const double shift = 0.5 + 0.4 * std::sin(animPhase * fx.waterSpeed);
            wg.setColorAt(0.0, wc.darker(120));
            wg.setColorAt(qBound(0.1, shift, 0.9), wc.lighter(145));
            wg.setColorAt(1.0, wc);
            p.setBrush(wg);
        } else {
            p.setBrush(fx.neonEnabled ? safeColor(fx.neonColor, accent).lighter(135) : accent);
        }
        p.drawRoundedRect(fill, r.height() / 2.0, r.height() / 2.0);
    }
}

void EffectRenderer::drawRing(
    QPainter& p,
    const QRect& r,
    double pct,
    const QString& label,
    const WidgetStyleConfig& s,
    const QColor& textCol,
    double animPhase
) {
    const double frac = qBound(0.0, pct / 100.0, 1.0);
    const auto& fx = s.barFx;
    QColor accent = safeColor(s.accentColor, QColor(56, 189, 248));
    const int thick = qBound(2, s.ringThickness, 20);
    const int side = qMin(r.width(), r.height()) - 10;
    const QRect arcRect(r.x() + (r.width() - side) / 2, r.y() + 5, side, side);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 35), thick));
    p.drawArc(arcRect, 0, 360 * 16);

    if (fx.neonEnabled) {
        QColor glow = safeColor(fx.neonColor, accent);
        glow.setAlpha(qRound(fx.neonIntensity * 0.4 * pulseFactor(fx.neonPulse, animPhase)));
        p.setPen(QPen(glow, thick + fx.neonRadius, Qt::SolidLine, Qt::RoundCap));
        p.drawArc(arcRect, 90 * 16, -qRound(360.0 * 16.0 * frac));
    }

    const QColor ringCol = fx.neonEnabled ? safeColor(fx.neonColor, accent).lighter(140) : accent;
    p.setPen(QPen(ringCol, thick, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(arcRect, 90 * 16, -qRound(360.0 * 16.0 * frac));

    p.setPen(textCol);
    p.drawText(arcRect, Qt::AlignCenter, label);
}

} // namespace lww
