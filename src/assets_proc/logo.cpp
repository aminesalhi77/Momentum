// src/assets_proc/logo.cpp — every curve below is hand-authored in skull-unit space:
// skull width = 1.0, origin at the skull centre, y grows downward (Qt convention).
#include "logo.h"
#include "rendered.h"

#include <QFont>
#include <QPainterPath>
#include <QtMath>

namespace mom::art {

namespace {

QColor withAlphaF(QColor c, double a) { c.setAlphaF(qBound(0.0, a, 1.0)); return c; }

// ---- skull geometry -----------------------------------------------------------

QPainterPath mirrorClose(const QVector<std::array<QPointF, 3>> &rightCubics, const QPointF &start)
{
    // Builds a symmetric closed path from cubic segments describing the right half
    // (start at top-centre, end on the centre line at the bottom).
    QPainterPath full;
    full.moveTo(start);
    for (const auto &c : rightCubics) full.cubicTo(c[0], c[1], c[2]);
    // mirrored, walked backwards
    for (int i = int(rightCubics.size()) - 1; i >= 0; --i) {
        const auto &c = rightCubics[i];
        const QPointF end = i > 0 ? rightCubics[i - 1][2] : start;
        full.cubicTo(QPointF(-c[1].x(), c[1].y()), QPointF(-c[0].x(), c[0].y()), QPointF(-end.x(), end.y()));
    }
    full.closeSubpath();
    return full;
}

QPainterPath craniumPath()
{
    // dome → temple (concave) → zygomatic flare → sharp under-cheek → maxilla → tooth line
    return mirrorClose({
        {{QPointF(0.31, -0.625), QPointF(0.475, -0.48), QPointF(0.482, -0.25)}},
        {{QPointF(0.488, -0.12), QPointF(0.455, -0.045), QPointF(0.478, 0.035)}},
        {{QPointF(0.502, 0.095), QPointF(0.478, 0.172), QPointF(0.405, 0.198)}},
        {{QPointF(0.345, 0.218), QPointF(0.312, 0.248), QPointF(0.300, 0.305)}},
        {{QPointF(0.292, 0.350), QPointF(0.272, 0.390), QPointF(0.250, 0.412)}},
        {{QPointF(0.17, 0.412), QPointF(0.08, 0.412), QPointF(0.0, 0.412)}},
    }, QPointF(0.0, -0.625));
}

QPainterPath mandiblePath()
{
    // the ramus rises behind the cheekbones, so this is drawn before the cranium
    return mirrorClose({
        {{QPointF(0.10, 0.412), QPointF(0.20, 0.412), QPointF(0.262, 0.405)}},
        {{QPointF(0.30, 0.38), QPointF(0.345, 0.30), QPointF(0.372, 0.265)}},
        {{QPointF(0.388, 0.36), QPointF(0.372, 0.46), QPointF(0.352, 0.512)}},
        {{QPointF(0.322, 0.585), QPointF(0.25, 0.618), QPointF(0.145, 0.650)}},
        {{QPointF(0.09, 0.668), QPointF(0.04, 0.672), QPointF(0.0, 0.672)}},
    }, QPointF(0.0, 0.412));
}

QPainterPath socketPath(bool rightSide)
{
    // angular, glaring orbit: the brow line drops toward the nose
    const double s = rightSide ? 1.0 : -1.0;
    QPainterPath p;
    p.moveTo(s * 0.052, -0.020);
    p.cubicTo(s * 0.12, -0.060, s * 0.28, -0.130, s * 0.372, -0.142);
    p.cubicTo(s * 0.418, -0.146, s * 0.430, -0.105, s * 0.410, -0.040);
    p.cubicTo(s * 0.392, 0.025, s * 0.372, 0.095, s * 0.318, 0.122);
    p.cubicTo(s * 0.250, 0.152, s * 0.130, 0.140, s * 0.088, 0.096);
    p.cubicTo(s * 0.055, 0.062, s * 0.040, 0.020, s * 0.052, -0.020);
    p.closeSubpath();
    return p;
}

QPainterPath nosePath()
{
    return mirrorClose({
        {{QPointF(0.024, 0.120), QPointF(0.088, 0.196), QPointF(0.072, 0.252)}},
        {{QPointF(0.060, 0.272), QPointF(0.022, 0.270), QPointF(0.0, 0.244)}},
    }, QPointF(0.0, 0.082));
}

QPainterPath toothRow(double top, double bottom, double halfWidth, int count, bool upper)
{
    // individual teeth with rounded biting edges; outer teeth are shorter (dental arch)
    QPainterPath row;
    const double step = 2.0 * halfWidth / count, gap = step * 0.11;
    for (int i = 0; i < count; ++i) {
        const double x0 = -halfWidth + i * step + gap / 2, x1 = x0 + step - gap;
        const double cx = (x0 + x1) / 2;
        const double shrink = std::pow(std::abs(cx) / halfWidth, 2.0) * (bottom - top) * 0.32;
        const double t = upper ? top + shrink * 0.4 : top;
        const double b = upper ? bottom : bottom - shrink;
        QPainterPath tooth;
        tooth.addRoundedRect(QRectF(x0, t, x1 - x0, b - t), (x1 - x0) * 0.42, (x1 - x0) * 0.42);
        row.addPath(tooth);
    }
    return row;
}

} // namespace

void paintSkull(QPainter *p, const QPointF &c, double size, const SkullStyle &s)
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->translate(c);
    p->scale(size, size);

    const QPainterPath cranium = craniumPath();
    const double drop = 0.12 * qBound(0.0, s.jawOpen, 1.0);
    QTransform jawT;
    jawT.translate(0, 0.30);
    jawT.rotate(drop * 55.0 * 0.0);
    jawT.translate(0, -0.30 + drop);
    const QPainterPath jaw = jawT.map(mandiblePath());
    const bool mono = s.bone == s.boneShade;

    QRadialGradient bone(QPointF(-0.16, -0.30), 1.0);
    bone.setColorAt(0.0, s.bone.lighter(110));
    bone.setColorAt(0.45, s.bone);
    bone.setColorAt(0.85, s.boneShade);
    bone.setColorAt(1.0, s.boneShade.darker(120));

    // mouth cavity when open
    if (drop > 0.001) {
        QPainterPath mouth;
        mouth.addRoundedRect(QRectF(-0.25, 0.36, 0.5, 0.08 + drop), 0.04, 0.04);
        p->fillPath(mouth, s.ink);
    }

    // mandible first (ramus tucks behind the cheekbones)
    p->fillPath(jaw, bone);
    if (!mono) {
        p->save();
        p->setClipPath(jaw);
        QLinearGradient jg(QPointF(0, 0.40), QPointF(0, 0.68));
        jg.setColorAt(0, QColor(0, 0, 0, 90));
        jg.setColorAt(0.35, QColor(0, 0, 0, 0));
        jg.setColorAt(1, QColor(0, 0, 0, 70));
        p->fillPath(jaw, jg);
        p->restore();
    }
    if (s.outline) {
        p->setPen(QPen(s.ink, 0.030, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        p->drawPath(jaw);
    }

    p->fillPath(cranium, bone);

    // sculpted shading: temporal fossa, under-cheek crescent, brow shadow, forehead highlight
    if (!mono) {
        p->save();
        p->setClipPath(cranium);
        const QColor sh = s.boneShade.darker(150);
        for (int side : {-1, 1}) {
            QRadialGradient temple(QPointF(side * 0.50, -0.10), 0.22);
            temple.setColorAt(0, withAlphaF(sh, 0.75));
            temple.setColorAt(1, withAlphaF(sh, 0.0));
            p->fillRect(QRectF(-0.7, -0.7, 1.4, 1.4), temple);
            QPainterPath crescent;
            crescent.moveTo(side * 0.44, 0.17);
            crescent.cubicTo(side * 0.36, 0.22, side * 0.30, 0.26, side * 0.29, 0.34);
            crescent.lineTo(side * 0.22, 0.30);
            crescent.cubicTo(side * 0.27, 0.22, side * 0.34, 0.18, side * 0.44, 0.17);
            p->fillPath(crescent, withAlphaF(sh, 0.55));
            QRadialGradient brow(QPointF(side * 0.22, -0.13), 0.22);
            brow.setColorAt(0.35, withAlphaF(sh, 0.45));
            brow.setColorAt(1.0, withAlphaF(sh, 0.0));
            p->fillRect(QRectF(-0.7, -0.5, 1.4, 0.6), brow);
            // engraved hatching in the temple hollow
            p->setPen(QPen(withAlphaF(s.ink, 0.35), 0.008, Qt::SolidLine, Qt::RoundCap));
            for (int k = 0; k < 5; ++k) {
                const double y = -0.22 + k * 0.05;
                p->drawLine(QPointF(side * (0.47 - k * 0.006), y), QPointF(side * (0.40 - k * 0.004), y + 0.03));
            }
            // temporal line
            QPainterPath tl;
            tl.moveTo(side * 0.30, -0.42);
            tl.cubicTo(side * 0.40, -0.36, side * 0.43, -0.26, side * 0.42, -0.16);
            p->setPen(QPen(withAlphaF(s.ink, 0.30), 0.010, Qt::SolidLine, Qt::RoundCap));
            p->drawPath(tl);
        }
        QRadialGradient fore(QPointF(-0.10, -0.40), 0.30);
        fore.setColorAt(0, withAlphaF(Qt::white, 0.35));
        fore.setColorAt(1, withAlphaF(Qt::white, 0.0));
        p->fillRect(QRectF(-0.6, -0.7, 1.2, 0.8), fore);
        for (int side : {-1, 1}) {
            QRadialGradient cheek(QPointF(side * 0.40, 0.10), 0.09);
            cheek.setColorAt(0, withAlphaF(Qt::white, 0.28));
            cheek.setColorAt(1, withAlphaF(Qt::white, 0.0));
            p->fillRect(QRectF(-0.6, -0.1, 1.2, 0.4), cheek);
        }
        p->restore();
    }

    // orbits: dark socket, bevelled rim, ember glow deep inside
    for (bool right : {false, true}) {
        const QPainterPath sock = socketPath(right);
        p->fillPath(sock, s.ink);
        if (!mono) {
            p->save();
            p->setClipPath(sock);
            p->setPen(QPen(withAlphaF(s.bone.lighter(115), 0.26), 0.012));
            p->setBrush(Qt::NoBrush);
            p->drawPath(sock.translated(right ? -0.008 : 0.008, -0.012));
            p->restore();
        }
        if (s.eyeGlow > 0.01) {
            p->save();
            p->setClipPath(sock);
            const QPointF ec((right ? 1 : -1) * 0.235, 0.010);
            QRadialGradient g(ec, 0.125);
            QColor core = QColor(0xFFF4C7);
            core.setAlphaF(qMin(1.0, 0.95 * s.eyeGlow));
            QColor mid = s.eye;
            mid.setAlphaF(qMin(1.0, 0.92 * s.eyeGlow));
            QColor edge = s.eye.darker(260);
            edge.setAlphaF(qMin(1.0, 0.30 * s.eyeGlow));
            g.setColorAt(0.0, core);
            g.setColorAt(0.16, mid);
            g.setColorAt(0.52, edge);
            g.setColorAt(1.0, Qt::transparent);
            p->fillRect(QRectF(-0.5, -0.3, 1.0, 0.6), g);
            p->restore();
        }
        if (s.outline) {
            p->setPen(QPen(s.ink, 0.022, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p->setBrush(Qt::NoBrush);
            p->drawPath(sock);
        }
    }

    // nasal cavity with septum
    const QPainterPath nose = nosePath();
    p->fillPath(nose, s.ink);
    if (!mono) {
        p->setPen(QPen(withAlphaF(s.boneShade, 0.85), 0.014, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(QPointF(0, 0.16), QPointF(0, 0.236));
    }

    // teeth: dark gum band, then individual teeth
    {
        QPainterPath gum;
        gum.addRoundedRect(QRectF(-0.235, 0.300, 0.47, 0.115), 0.03, 0.03);
        p->fillPath(gum, s.ink);
        const QPainterPath upper = toothRow(0.312, 0.410, 0.222, 8, true);
        QLinearGradient tg(QPointF(0, 0.31), QPointF(0, 0.41));
        tg.setColorAt(0, s.boneShade);
        tg.setColorAt(0.5, s.bone.lighter(106));
        tg.setColorAt(1, s.boneShade);
        p->fillPath(upper, tg);
        p->save();
        p->setTransform(jawT, true);
        QPainterPath lowGum;
        lowGum.addRoundedRect(QRectF(-0.215, 0.405, 0.43, 0.10), 0.03, 0.03);
        p->fillPath(lowGum, s.ink);
        const QPainterPath lower = toothRow(0.414, 0.498, 0.205, 8, false);
        QLinearGradient lg(QPointF(0, 0.41), QPointF(0, 0.50));
        lg.setColorAt(0, s.bone.lighter(104));
        lg.setColorAt(1, s.boneShade);
        p->fillPath(lower, lg);
        p->restore();
    }

    if (s.crack) {
        QPainterPath crack;
        crack.moveTo(-0.15, -0.612);
        crack.lineTo(-0.105, -0.50);
        crack.lineTo(-0.150, -0.43);
        crack.lineTo(-0.095, -0.35);
        crack.moveTo(-0.105, -0.50);
        crack.lineTo(-0.045, -0.475);
        p->setPen(QPen(s.ink, 0.013, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->drawPath(crack);
        p->setPen(QPen(withAlphaF(Qt::white, 0.35), 0.006, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->drawPath(crack.translated(0.008, 0.004));
    }

    if (s.outline) {
        p->setPen(QPen(s.ink, 0.034, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        p->drawPath(cranium);
    }
    p->restore();
}

// ---- the full mark ------------------------------------------------------------------

namespace {
QImage brandImage()
{
    static const QImage img = QImage(QStringLiteral(":/brand/logo.png")).convertToFormat(QImage::Format_ARGB32_Premultiplied);
    return img;
}

QFont wordmarkFont(double px)
{
    QFont f;
    f.setFamilies({QStringLiteral("Inter Display"), QStringLiteral("Inter"), QStringLiteral("Segoe UI"), QStringLiteral("Arial")});
    f.setWeight(QFont::ExtraBold);
    f.setPixelSize(qMax(1, int(px)));
    f.setLetterSpacing(QFont::PercentageSpacing, 112);
    return f;
}

// The official crimson skull-and-dumbbell badge. eyeGlow drives a red halo, jawOpen a small punch.
bool paintBrand(QPainter *p, const QRectF &target, const LogoOptions &o)
{
    const QImage img = brandImage();
    if (img.isNull()) return false;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setRenderHint(QPainter::TextAntialiasing, true);
    auto badge = [&](const QRectF &sq) {
        if (o.eyeGlow > 0.01 && !o.monochrome) {
            QRadialGradient g(sq.center(), sq.width() * 0.68);
            g.setColorAt(0.0, QColor(255, 32, 48, int(qBound(0.0, 70 * o.eyeGlow, 150.0))));
            g.setColorAt(1.0, QColor(255, 32, 48, 0));
            p->setPen(Qt::NoPen);
            p->setBrush(g);
            p->drawEllipse(sq.center(), sq.width() * 0.68, sq.width() * 0.68);
        }
        const double s = sq.width() * (1.0 + 0.05 * o.jawOpen);
        drawArt(p, QRectF(sq.center() - QPointF(s / 2, s / 2), QSizeF(s, s)), QStringLiteral("brand-logo"), img);
    };
    const QSizeF design = logoAspect(o.wordmark, o.horizontal);
    const double sc = qMin(target.width() / design.width(), target.height() / design.height());
    const QRectF box(target.center() - QPointF(design.width() * sc / 2, design.height() * sc / 2), design * sc);
    const QString word = QStringLiteral("MOMENTUM");
    if (!o.wordmark) {
        badge(box);
    } else if (o.horizontal) {
        badge(QRectF(box.topLeft(), QSizeF(box.height(), box.height())));
        p->setFont(wordmarkFont(box.height() * 0.36));
        p->setPen(o.wordmarkColor);
        p->drawText(QRectF(box.left() + box.height() * 1.14, box.top(), box.width() - box.height() * 1.14, box.height()),
                    Qt::AlignLeft | Qt::AlignVCenter, word);
    } else {
        badge(QRectF(box.left() + box.width() * 0.1, box.top(), box.width() * 0.8, box.width() * 0.8));
        p->setFont(wordmarkFont(box.width() * 0.135));
        p->setPen(o.wordmarkColor);
        p->drawText(QRectF(box.left(), box.top() + box.width() * 0.84, box.width(), box.height() - box.width() * 0.84),
                    Qt::AlignHCenter | Qt::AlignVCenter, word);
    }
    p->restore();
    return true;
}
} // namespace

bool hasBrandLogo() { return !brandImage().isNull(); }

QSizeF logoAspect(bool wordmark, bool horizontal)
{
    if (hasBrandLogo()) return !wordmark ? QSizeF(1000, 1000) : horizontal ? QSizeF(1000, 230) : QSizeF(1000, 1040);
    return wordmark ? QSizeF(1000, 650) : QSizeF(1000, 488);
}

namespace {

void steelBar(QPainter *p, const QRectF &r, const LogoOptions &o, bool knurl)
{
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    if (o.monochrome) {
        g.setColorAt(0, o.monoColor);
        g.setColorAt(1, o.monoColor.darker(140));
    } else {
        g.setColorAt(0.00, QColor(0xF3F4F6));
        g.setColorAt(0.35, QColor(0xA7AFBC));
        g.setColorAt(0.70, QColor(0x4B5563));
        g.setColorAt(1.00, QColor(0x1F2937));
    }
    const double rad = r.height() * 0.32;
    p->setPen(QPen(o.monochrome ? o.monoCutout : QColor(0x0B0F19), r.height() * 0.10));
    p->setBrush(g);
    p->drawRoundedRect(r, rad, rad);
    if (knurl) {
        p->save();
        QPainterPath clip;
        clip.addRoundedRect(r.adjusted(r.height() * 0.6, 2, -r.height() * 0.6, -2), rad, rad);
        p->setClipPath(clip);
        QColor k(0x0B0F19);
        k.setAlphaF(0.30);
        p->setPen(QPen(k, r.height() * 0.05));
        const double step = r.height() * 0.32;
        for (double x = r.left() - r.height(); x < r.right() + r.height(); x += step) {
            p->drawLine(QPointF(x, r.top()), QPointF(x + r.height(), r.bottom()));
            p->drawLine(QPointF(x + r.height(), r.top()), QPointF(x, r.bottom()));
        }
        p->restore();
    }
}

} // namespace

void paintLogo(QPainter *p, const QRectF &target, const LogoOptions &o)
{
    if (paintBrand(p, target, o)) return;
    const QSizeF design = logoAspect(o.wordmark);
    const double sc = qMin(target.width() / design.width(), target.height() / design.height());
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setRenderHint(QPainter::TextAntialiasing, true);
    p->translate(target.center().x() - design.width() * sc / 2.0,
                 target.center().y() - design.height() * sc / 2.0);
    p->scale(sc, sc);

    const double barY = 244.0;
    const double skullSize = 262.0;
    const double skullCy = barY + 0.14 * skullSize;
    const QPointF left(200, skullCy), right(800, skullCy);

    SkullStyle st;
    st.eyeGlow = o.eyeGlow;
    st.eye = o.eyeColor;
    st.jawOpen = o.jawOpen;
    if (o.monochrome) {
        st.bone = o.monoColor;
        st.boneShade = o.monoColor;
        st.ink = o.monoCutout;
        st.outline = false;
        st.eyeGlow = 0;
        st.crack = false;
    }

    // ambient glow so the mark pops on dark surfaces
    if (!o.monochrome && o.eyeGlow > 0.01) {
        for (const QPointF &c : {left, right}) {
            QRadialGradient g(c + QPointF(0, -20), 210);
            QColor a = o.eyeColor;
            a.setAlphaF(0.16 * qMin(1.5, o.eyeGlow));
            g.setColorAt(0, a);
            g.setColorAt(1, Qt::transparent);
            p->fillRect(QRectF(c.x() - 220, c.y() - 240, 440, 480), g);
        }
    }

    // full-length bar first: it passes behind both skulls
    steelBar(p, QRectF(18, barY - 17, 964, 34), o, false);
    steelBar(p, QRectF(336, barY - 21, 328, 42), o, true);   // knurled handle

    // skull plates, leaning outward
    for (int side : {-1, 1}) {
        const QPointF c = side < 0 ? left : right;
        p->save();
        p->translate(c.x(), barY);
        p->rotate(side * o.tilt);
        p->translate(-c.x(), -barY);
        paintSkull(p, c, skullSize, st);
        p->restore();
    }

    // inner collars lock the skulls against the handle, outer caps finish the bar
    for (int side : {-1, 1}) {
        const double cx = 500 + side * 182;
        steelBar(p, QRectF(cx - 15, barY - 36, 30, 72), o, false);
        const double ex = 500 + side * 468;
        steelBar(p, QRectF(ex - 13, barY - 29, 26, 58), o, false);
    }

    if (o.wordmark) {
        QFont f;
        f.setFamilies({QStringLiteral("Segoe UI Black"), QStringLiteral("Inter"), QStringLiteral("Montserrat"),
                       QStringLiteral("DejaVu Sans"), QStringLiteral("Arial")});
        f.setWeight(QFont::Black);
        f.setPixelSize(104);
        f.setLetterSpacing(QFont::PercentageSpacing, 118);
        p->setFont(f);
        p->setPen(o.monochrome ? o.monoColor : o.wordmarkColor);
        p->drawText(QRectF(0, 500, 1000, 140), Qt::AlignHCenter | Qt::AlignVCenter, QStringLiteral("MOMENTUM"));
    }
    p->restore();
}

void paintLogoIcon(QPainter *p, const QRectF &r, const LogoOptions &o)
{
    if (hasBrandLogo()) {
        LogoOptions b = o;
        b.wordmark = false;
        b.eyeGlow = 0;
        paintBrand(p, r, b);
        return;
    }
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    const double side = qMin(r.width(), r.height());
    const QRectF tile(r.center().x() - side / 2, r.center().y() - side / 2, side, side);
    const double rad = side * 0.22;

    QLinearGradient bg(tile.topLeft(), tile.bottomRight());
    bg.setColorAt(0, QColor(0x1E293B));
    bg.setColorAt(1, QColor(0x030712));
    p->setPen(Qt::NoPen);
    p->setBrush(bg);
    p->drawRoundedRect(tile, rad, rad);

    QRadialGradient glow(tile.center(), side * 0.55);
    QColor a = o.eyeColor;
    a.setAlphaF(0.22);
    glow.setColorAt(0, a);
    glow.setColorAt(1, Qt::transparent);
    p->setBrush(glow);
    p->drawRoundedRect(tile, rad, rad);

    QColor rim = o.eyeColor;
    rim.setAlphaF(0.65);
    p->setPen(QPen(rim, side * 0.018));
    p->setBrush(Qt::NoBrush);
    p->drawRoundedRect(tile.adjusted(side * 0.02, side * 0.02, -side * 0.02, -side * 0.02), rad * 0.9, rad * 0.9);

    // diagonal mark
    p->translate(tile.center());
    p->rotate(-32);
    const double w = side * 1.08;
    LogoOptions io = o;
    io.wordmark = false;
    io.tilt = 4;
    paintLogo(p, QRectF(-w / 2, -w * 0.25, w, w * 0.5), io);
    p->restore();
}

QPixmap logoPixmap(const QSize &size, const LogoOptions &o, qreal dpr)
{
    QPixmap pm(size * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paintLogo(&p, QRectF(QPointF(0, 0), QSizeF(size)), o);
    return pm;
}

QIcon appIcon()
{
    QIcon icon;
    if (hasBrandLogo()) {
        for (int s : {16, 24, 32, 48, 64, 128, 256, 512})
            icon.addPixmap(QPixmap::fromImage(brandImage().scaled(s, s, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        return icon;
    }
    for (int s : {16, 24, 32, 48, 64, 128, 256, 512}) {
        QPixmap pm(s, s);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        paintLogoIcon(&p, QRectF(0, 0, s, s));
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

} // namespace mom::art
