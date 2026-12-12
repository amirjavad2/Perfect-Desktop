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

QList<QColor> resolveGradientColors(const EffectStack& fx, const QColor& fb1, const QColor& fb2) {
    QList<QColor> cols;
    for (const QString& hex : fx.gradientColors) {
        QColor c(hex);
        if (c.isValid()) cols.append(c);
    }
    if (cols.size() < 2) {
        cols.clear();
        cols.append(safeColor(fx.gradientColor1, fb1));
        cols.append(safeColor(fx.gradientColor2, fb2));
    }
    return cols;
}

void applyGradientStops(QGradient& g, const EffectStack& fx, const QColor& fb1, const QColor& fb2) {
    const QList<QColor> cols = resolveGradientColors(fx, fb1, fb2);
    const int n = cols.size();
    for (int i = 0; i < n; ++i) {
        g.setColorAt(static_cast<double>(i) / qMax(1, n - 1), cols[i]);
    }
}

QColor sampleGradientAt(const QList<QColor>& cols, double t) {
    if (cols.isEmpty()) return Qt::white;
    if (cols.size() == 1) return cols.first();
    t = qBound(0.0, t, 1.0);
    const double pos = t * (cols.size() - 1);
    const int idx = qMin(cols.size() - 2, static_cast<int>(pos));
    const double f = pos - idx;
    const QColor& a = cols[idx];
    const QColor& b = cols[idx + 1];
    return QColor(
        qRound(a.red() + (b.red() - a.red()) * f),
        qRound(a.green() + (b.green() - a.green()) * f),
        qRound(a.blue() + (b.blue() - a.blue()) * f),
        qRound(a.alpha() + (b.alpha() - a.alpha()) * f)
    );
}

} // namespace

bool EffectRenderer::hasAnimatedEffects(const WidgetStyleConfig& s) {
    return s.boxFx.waterEnabled || (s.boxFx.neonEnabled && s.boxFx.neonPulse) ||
           s.textFx.lightningEnabled || (s.textFx.neonEnabled && s.textFx.neonPulse) ||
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
        !fx.waterEnabled && !fx.shadowEnabled && !fx.gradientEnabled) {
        return;
    }
    p.save();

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

    // 4. Box Border (or Neon Core Tube)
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
    p.restore();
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
    p.save();
    const auto& fx = s.textFx;
    const bool allowChromatic = fx.chromaticEnabled && !(s.adaptiveColor && baseTextColor.lightnessF() < 0.5);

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
                           (fx.neonEnabled || fx.outlineEnabled || fx.gradientEnabled || fx.chromaticEnabled || fx.shadowEnabled || fx.lightningEnabled);

    if (useVector) {
        const QFontMetricsF fm(p.font());
        const double textW = fm.horizontalAdvance(text);
        double x = r.x();
        if (flags & Qt::AlignHCenter) x = r.x() + (r.width() - textW) / 2.0;
        else if (flags & Qt::AlignRight) x = r.right() - textW;
        const double y = r.y() + (r.height() + fm.ascent() - fm.descent()) / 2.0;

        QPainterPath path;
        path.addText(QPointF(x, y), p.font(), text);

        if (allowChromatic) {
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

        if (fx.lightningEnabled) {
            const QColor lc = safeColor(fx.lightningColor, QColor(125, 211, 252));
            auto* rng = QRandomGenerator::global();
            const QRectF br = path.boundingRect();
            if (br.width() > 8.0) {
                QPainterPath bolt;
                const double cy = br.center().y();
                bolt.moveTo(br.left(), cy);
                for (double bx = br.left() + 12.0; bx < br.right(); bx += 14.0) {
                    bolt.lineTo(bx, cy + rng->bounded(-qMax(4, qRound(br.height() * 0.35)), qMax(5, qRound(br.height() * 0.35))));
                }
                bolt.lineTo(br.right(), cy);
                QColor outer = lc;
                outer.setAlpha(qBound(20, fx.lightningIntensity, 255));
                p.setBrush(Qt::NoBrush);
                p.setPen(QPen(outer, 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawPath(bolt);
                p.setPen(QPen(QColor(255, 255, 255, 225), 1.0));
                p.drawPath(bolt);
            }
        }

        if (fx.gradientEnabled) {
            const double rad = qDegreesToRadians(static_cast<double>(fx.gradientAngle));
            const QPointF c = r.center();
            const double len = qMax(r.width(), r.height()) * 0.5;
            QLinearGradient lg(
                c.x() - std::cos(rad) * len, c.y() - std::sin(rad) * len,
                c.x() + std::cos(rad) * len, c.y() + std::sin(rad) * len
            );
            applyGradientStops(lg, fx, QColor(56, 189, 248), QColor(168, 85, 247));
            p.setPen(Qt::NoPen);
            p.setBrush(lg);
            p.drawPath(path);
            p.restore();
            return;
        }

        if (!s.adaptiveColor) {
            p.setPen(Qt::NoPen);
            p.setBrush(fx.neonEnabled ? safeColor(fx.neonColor, baseTextColor).lighter(165) : baseTextColor);
            p.drawPath(path);
            p.restore();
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
                if (allowChromatic) {
                    const int off = qBound(1, fx.chromaticOffset, 10);
                    p.setPen(QColor(255, 40, 90, 145));
                    renderPlain(p, r.translated(-off, 0));
                    p.setPen(QColor(40, 220, 255, 145));
                    renderPlain(p, r.translated(off, 0));
                }
                p.drawImage(r.topLeft(), blended);
                p.restore();
                return;
            }
        }
    }

    // Fallback wrapped / spaced text with chromatic/shadow/neon
    if (allowChromatic) {
        const int off = qBound(1, fx.chromaticOffset, 10);
        p.setPen(QColor(255, 40, 90, 175));
        renderPlain(p, r.translated(-off, 0));
        p.setPen(QColor(40, 220, 255, 175));
        renderPlain(p, r.translated(off, 0));
    }
    if (fx.shadowEnabled) {
        QColor sc = safeColor(fx.shadowColor, Qt::black);
        sc.setAlpha(qBound(10, fx.shadowAlpha, 255));
        p.setPen(sc);
        renderPlain(p, r.translated(fx.shadowOffsetX, fx.shadowOffsetY));
    }
    p.setPen(baseTextColor);
    renderPlain(p, r);
    p.restore();
}

void EffectRenderer::drawBar(
    QPainter& p,
    const QRect& r,
    double pct,
    const WidgetStyleConfig& s,
    double animPhase
) {
    p.save();
    const double frac = qBound(0.0, pct / 100.0, 1.0);
    const auto& fx = s.barFx;
    QColor accent = safeColor(s.accentColor, QColor(56, 189, 248));
    const double pf = pulseFactor(fx.neonPulse, animPhase);

    auto drawBarLightning = [&](const QRectF& target) {
        if (!fx.lightningEnabled || target.width() < 8.0) return;
        const QColor lc = safeColor(fx.lightningColor, QColor(125, 211, 252));
        auto* rng = QRandomGenerator::global();
        QPainterPath bolt;
        const double cy = target.center().y();
        const int amp = qMax(3, qRound(target.height() * 0.75));
        bolt.moveTo(target.left() + 2.0, cy);
        for (double bx = target.left() + 10.0; bx < target.right() - 2.0; bx += 10.0) {
            bolt.lineTo(bx, cy + rng->bounded(-amp, amp + 1));
        }
        bolt.lineTo(target.right() - 2.0, cy);
        QColor outer = lc;
        outer.setAlpha(qBound(20, fx.lightningIntensity, 255));
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(outer, 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(bolt);
        p.setPen(QPen(QColor(255, 255, 255, 230), 1.1));
        p.drawPath(bolt);
    };

    if (s.displayStyle == "led_bar") {
        const int segs = qBound(3, s.barSegments, 30);
        const int gap = 3;
        const double segW = (r.width() - (segs - 1) * gap) / static_cast<double>(segs);
        const int lit = qRound(frac * segs);
        const QList<QColor> gradCols = resolveGradientColors(fx, accent, QColor(168, 85, 247));
        p.setPen(Qt::NoPen);
        for (int i = 0; i < segs; ++i) {
            const QRectF sr(r.x() + i * (segW + gap), r.y(), segW, r.height());
            const double posRatio = static_cast<double>(i) / qMax(1, segs - 1);
            QColor segCol;
            if (fx.gradientEnabled) {
                const double t = fx.gradientFullSpan ? posRatio : (lit > 1 ? static_cast<double>(i) / (lit - 1) : 0.0);
                segCol = sampleGradientAt(gradCols, t);
            } else {
                segCol = (posRatio < 0.60) ? QColor(34, 197, 94)
                       : (posRatio < 0.85) ? QColor(234, 179, 8)
                                           : QColor(239, 68, 68);
            }
            if (i >= lit) {
                segCol.setAlpha(40);
            } else if (fx.neonEnabled) {
                const QColor nc = safeColor(fx.neonColor, segCol);
                const int steps = 4;
                for (int st = steps; st >= 1; --st) {
                    const double pad = (st / static_cast<double>(steps)) * qMax(3, fx.neonRadius);
                    QColor gc = nc;
                    gc.setAlpha(qRound((fx.neonIntensity * pf * 0.35) * (1.0 - (st - 1) / static_cast<double>(steps)) / steps * 2.0));
                    p.setBrush(gc);
                    p.drawRoundedRect(sr.adjusted(-pad, -pad, pad, pad), 3 + pad * 0.5, 3 + pad * 0.5);
                }
            }
            p.setBrush(segCol);
            p.drawRoundedRect(sr, 2, 2);
        }
        if (lit > 0) {
            const double litW = lit * segW + (lit - 1) * gap;
            drawBarLightning(QRectF(r.x(), r.y(), litW, r.height()));
        }
        p.restore();
        return;
    }

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 35));
    p.drawRoundedRect(r, r.height() / 2.0, r.height() / 2.0);
    if (frac > 0.0) {
        const QRect fill(r.x(), r.y(), qMax(4, qRound(r.width() * frac)), r.height());
        if (fx.neonEnabled) {
            const QColor nc = safeColor(fx.neonColor, accent);
            const QList<QColor> gradCols = resolveGradientColors(fx, accent, QColor(168, 85, 247));
            const QRect span = fx.gradientFullSpan ? r : fill;
            const int steps = 5;
            for (int st = steps; st >= 1; --st) {
                const double t = static_cast<double>(st) / steps;
                const double pad = t * qMax(3, fx.neonRadius);
                const int alpha = qRound((fx.neonIntensity * pf * 0.42) * (1.0 - t * 0.78));
                if (fx.gradientEnabled && fx.neonFollowGradient) {
                    QLinearGradient nlg(span.topLeft(), span.topRight());
                    for (int gi = 0; gi < gradCols.size(); ++gi) {
                        QColor gc = gradCols[gi];
                        gc.setAlpha(alpha);
                        nlg.setColorAt(static_cast<double>(gi) / qMax(1, gradCols.size() - 1), gc);
                    }
                    p.setBrush(nlg);
                } else {
                    QColor gc = nc;
                    gc.setAlpha(alpha);
                    p.setBrush(gc);
                }
                p.drawRoundedRect(QRectF(fill).adjusted(-pad, -pad, pad, pad),
                                  r.height() / 2.0 + pad * 0.5, r.height() / 2.0 + pad * 0.5);
            }
        }

        if (fx.gradientEnabled) {
            const QRect span = fx.gradientFullSpan ? r : fill;
            QLinearGradient lg(span.topLeft(), span.topRight());
            applyGradientStops(lg, fx, accent, QColor(168, 85, 247));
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
        drawBarLightning(fill);
    }
    p.restore();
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
    p.save();
    const double frac = qBound(0.0, pct / 100.0, 1.0);
    const auto& fx = s.barFx;
    QColor accent = safeColor(s.accentColor, QColor(56, 189, 248));
    const int thick = qBound(2, s.ringThickness, 20);
    const int side = qMin(r.width(), r.height()) - 10;
    const QRect arcRect(r.x() + (r.width() - side) / 2, r.y() + 5, side, side);
    const double pf = pulseFactor(fx.neonPulse, animPhase);

    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 35), thick));
    p.drawArc(arcRect, 0, 360 * 16);

    if (fx.neonEnabled && frac > 0.0) {
        const QColor nc = safeColor(fx.neonColor, accent);
        const QList<QColor> gradCols = resolveGradientColors(fx, accent, QColor(168, 85, 247));
        const int steps = 5;
        for (int st = steps; st >= 1; --st) {
            const double t = static_cast<double>(st) / steps;
            const int alpha = qRound((fx.neonIntensity * pf * 0.42) * (1.0 - t * 0.78));
            if (fx.gradientEnabled && fx.neonFollowGradient) {
                QConicalGradient ncg(arcRect.center(), 90.0);
                for (int gi = 0; gi < gradCols.size(); ++gi) {
                    const double pos = fx.gradientFullSpan
                        ? (static_cast<double>(gi) / qMax(1, gradCols.size() - 1))
                        : (static_cast<double>(gi) / qMax(1, gradCols.size() - 1)) * frac;
                    QColor gc = gradCols[gi];
                    gc.setAlpha(alpha);
                    ncg.setColorAt(qBound(0.0, 1.0 - pos, 1.0), gc);
                }
                p.setPen(QPen(QBrush(ncg), thick + t * fx.neonRadius * 1.4, Qt::SolidLine, Qt::RoundCap));
            } else {
                QColor gc = nc;
                gc.setAlpha(alpha);
                p.setPen(QPen(gc, thick + t * fx.neonRadius * 1.4, Qt::SolidLine, Qt::RoundCap));
            }
            p.drawArc(arcRect, 90 * 16, -qRound(360.0 * 16.0 * frac));
        }
    }

    if (frac > 0.0) {
        if (fx.gradientEnabled) {
            QConicalGradient cg(arcRect.center(), 90.0);
            const QList<QColor> cols = resolveGradientColors(fx, accent, QColor(168, 85, 247));
            const int n = cols.size();
            for (int i = 0; i < n; ++i) {
                const double pos = fx.gradientFullSpan ? (static_cast<double>(i) / qMax(1, n - 1))
                                                       : (static_cast<double>(i) / qMax(1, n - 1)) * frac;
                cg.setColorAt(qBound(0.0, 1.0 - pos, 1.0), cols[i]);
            }
            p.setPen(QPen(QBrush(cg), thick, Qt::SolidLine, Qt::RoundCap));
        } else {
            const QColor ringCol = fx.neonEnabled ? safeColor(fx.neonColor, accent).lighter(140) : accent;
            p.setPen(QPen(ringCol, thick, Qt::SolidLine, Qt::RoundCap));
        }
        p.drawArc(arcRect, 90 * 16, -qRound(360.0 * 16.0 * frac));
    }

    if (fx.lightningEnabled && frac > 0.02 && side > 20) {
        const QColor lc = safeColor(fx.lightningColor, QColor(125, 211, 252));
        auto* rng = QRandomGenerator::global();
        QPainterPath bolt;
        const QPointF center = arcRect.center();
        const double rad = side * 0.5;
        const int segs = qMax(4, qRound(frac * 18));
        for (int i = 0; i <= segs; ++i) {
            const double ang = qDegreesToRadians(90.0 - (360.0 * frac * i / segs));
            const double jitter = (i == 0 || i == segs) ? 0.0 : rng->bounded(-4, 5);
            const QPointF pt(center.x() + (rad + jitter) * std::cos(ang),
                             center.y() - (rad + jitter) * std::sin(ang));
            if (i == 0) bolt.moveTo(pt);
            else bolt.lineTo(pt);
        }
        QColor outer = lc;
        outer.setAlpha(qBound(20, fx.lightningIntensity, 255));
        p.setPen(QPen(outer, 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(bolt);
        p.setPen(QPen(QColor(255, 255, 255, 225), 1.0));
        p.drawPath(bolt);
    }

    p.setPen(textCol);
    p.drawText(arcRect, Qt::AlignCenter, label);
    p.restore();
}

} // namespace lww
