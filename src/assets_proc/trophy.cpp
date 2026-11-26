// src/assets_proc/trophy.cpp — trophy space is [-1, 1]², y down.
#include "trophy.h"
#include "rendered.h"
#include "artutil.h"
#include "emblem.h"
#include "leagues.h"

#include <QPainterPath>
#include <QtMath>

namespace mom::art {

namespace {

using F = LeagueFamily;

QLinearGradient cylinder(const LeaguePalette &pal, double halfW)
{
    QLinearGradient g(QPointF(-halfW, 0), QPointF(halfW, 0));
    g.setColorAt(0.00, pal.dark.darker(130));
    g.setColorAt(0.28, pal.light.lighter(115));
    g.setColorAt(0.45, pal.base.lighter(108));
    g.setColorAt(0.80, pal.dark);
    g.setColorAt(1.00, pal.dark.darker(150));
    return g;
}

void pedestal(QPainter *p, const LeaguePalette &pal, const QString &plaque)
{
    QLinearGradient stone(QPointF(0, 0.62), QPointF(0, 0.94));
    stone.setColorAt(0, QColor(0x334155));
    stone.setColorAt(1, QColor(0x0F172A));
    p->setPen(QPen(QColor(0x020617), 0.02));
    p->setBrush(stone);
    p->drawRoundedRect(QRectF(-0.50, 0.70, 1.00, 0.24), 0.04, 0.04);
    p->setBrush(QColor(0x475569));
    p->drawRoundedRect(QRectF(-0.40, 0.62, 0.80, 0.10), 0.03, 0.03);
    // plaque
    p->setPen(QPen(pal.accent, 0.012));
    p->setBrush(cylinder(pal, 0.24));
    p->drawRoundedRect(QRectF(-0.24, 0.755, 0.48, 0.14), 0.02, 0.02);
    if (!plaque.isEmpty()) drawUnitText(p, QRectF(-0.24, 0.75, 0.48, 0.15), plaque, 0.095, pal.dark.darker(170), QFont::Black);
}

QPainterPath bowlPath(double w, double top, double bottom)
{
    QPainterPath b;
    b.moveTo(-w, top);
    b.lineTo(w, top);
    b.cubicTo(w, top + (bottom - top) * 0.55, 0.22, bottom - 0.05, 0.07, bottom);
    b.lineTo(-0.07, bottom);
    b.cubicTo(-0.22, bottom - 0.05, -w, top + (bottom - top) * 0.55, -w, top);
    b.closeSubpath();
    return b;
}

void stem(QPainter *p, const LeaguePalette &pal, double top, double bottom, double w = 0.07)
{
    QPainterPath s;
    s.moveTo(-w, top);
    s.lineTo(w, top);
    s.quadTo(w * 0.6, (top + bottom) / 2, w * 2.2, bottom);
    s.lineTo(-w * 2.2, bottom);
    s.quadTo(-w * 0.6, (top + bottom) / 2, -w, top);
    s.closeSubpath();
    p->setPen(QPen(pal.dark.darker(170), 0.018));
    p->setBrush(cylinder(pal, w * 2.2));
    p->drawPath(s);
    p->drawEllipse(QPointF(0, (top + bottom) / 2 - 0.02), w * 1.5, w * 0.8);   // knop
}

void handles(QPainter *p, const LeaguePalette &pal, double w, double top, double size)
{
    p->setBrush(Qt::NoBrush);
    for (int side : {-1, 1}) {
        QPainterPath h;
        h.moveTo(side * (w - 0.04), top + 0.08);
        h.cubicTo(side * (w + size), top + 0.02, side * (w + size), top + 0.42, side * (w - 0.12), top + 0.46);
        p->setPen(QPen(pal.dark.darker(170), 0.085, Qt::SolidLine, Qt::RoundCap));
        p->drawPath(h);
        p->setPen(QPen(pal.light, 0.045, Qt::SolidLine, Qt::RoundCap));
        p->drawPath(h);
    }
}

QPainterPath cupTrophy(QPainter *p, const League &l, const LeaguePalette &pal, const TrophyOptions &o)
{
    double w = 0.44, top = -0.58, bottom = 0.22;
    bool hasHandles = false;
    switch (l.family) {
    case F::Wood: w = 0.40; break;
    case F::Bronze: w = 0.44; hasHandles = true; break;
    case F::Silver: w = 0.34; top = -0.74; bottom = 0.08; break;
    case F::Gold: w = 0.50; top = -0.50; hasHandles = true; break;
    case F::Platinum: w = 0.42; break;
    case F::Diamond: w = 0.42; top = -0.50; break;
    default: break;
    }
    stem(p, pal, bottom, 0.64, l.family == F::Silver ? 0.05 : 0.07);
    if (hasHandles) handles(p, pal, w, top, l.family == F::Gold ? 0.30 : 0.22);
    const QPainterPath bowl = bowlPath(w, top, bottom);
    p->setPen(QPen(pal.dark.darker(170), 0.022));
    p->setBrush(cylinder(pal, w));
    p->drawPath(bowl);
    // rim lip
    p->setBrush(cylinder(pal, w + 0.03));
    p->drawRoundedRect(QRectF(-w - 0.03, top - 0.035, 2 * w + 0.06, 0.07), 0.03, 0.03);
    if (l.family == F::Wood) {
        QColor grain = pal.dark.darker(140);
        grain.setAlphaF(0.6);
        p->setPen(QPen(grain, 0.015));
        for (int i = 1; i <= 3; ++i) {
            const double y = top + (bottom - top) * (0.15 + i * 0.12);
            const double hw = w * (1.0 - i * 0.07);
            p->drawLine(QPointF(-hw, y), QPointF(hw, y));
        }
    }
    // emblem medallion on the bowl
    EmblemOptions eo;
    eo.phase = o.phase;
    eo.showNumeral = false;
    eo.glow = false;
    eo.locked = o.locked;
    const double es = (bottom - top) * 0.62;
    paintEmblem(p, QRectF(-es / 2, top + (bottom - top) * 0.40 - es / 2, es, es), l.index, eo);

    // toppers
    if (l.family == F::Gold) {
        p->setPen(QPen(pal.dark.darker(170), 0.02));
        p->setBrush(cylinder(pal, w * 0.8));
        p->drawChord(QRectF(-w * 0.8, top - 0.22, w * 1.6, 0.4), 0, 180 * 16);
        p->drawEllipse(QPointF(0, top - 0.26), 0.06, 0.06);
    } else if (l.family == F::Platinum) {
        p->setPen(QPen(pal.dark.darker(150), 0.02));
        p->setBrush(pal.accent);
        p->drawPath(starPath(QPointF(0, top - 0.20), 6, 0.17, 0.08, -90 + o.phase * 60));
    } else if (l.family == F::Diamond) {
        const double bob = o.still ? 0.0 : 0.03 * std::sin(o.phase * 2 * M_PI);
        QPainterPath gem;
        gem.moveTo(-0.10, top - 0.30 + bob);
        gem.lineTo(0.10, top - 0.30 + bob);
        gem.lineTo(0.17, top - 0.22 + bob);
        gem.lineTo(0, top - 0.04 + bob);
        gem.lineTo(-0.17, top - 0.22 + bob);
        gem.closeSubpath();
        p->setPen(QPen(Qt::white, 0.015));
        p->setBrush(pal.glow);
        p->drawPath(gem);
    }
    QPainterPath all = bowl;
    all.addRect(QRectF(-w - 0.03, top - 0.035, 2 * w + 0.06, 0.07));
    return all;
}

QPainterPath statueTrophy(QPainter *p, const League &l, const LeaguePalette &pal, const TrophyOptions &o)
{
    stem(p, pal, 0.18, 0.64, 0.06);
    // halo ring
    const double bob = o.still ? 0.0 : 0.035 * std::sin(o.phase * 2 * M_PI);
    QColor ring = pal.glow;
    ring.setAlphaF(o.locked ? 0.2 : 0.7);
    p->setPen(QPen(ring, 0.025));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(QPointF(0, 0.16), 0.36, 0.08);
    EmblemOptions eo;
    eo.phase = o.phase;
    eo.showNumeral = false;
    eo.locked = o.locked;
    eo.glow = !o.locked;
    const double s = 1.18;
    paintEmblem(p, QRectF(-s / 2, -0.82 + bob, s, s), l.index, eo);
    QPainterPath body;
    body.addEllipse(QPointF(0, -0.23 + bob), 0.5, 0.5);
    return body;
}

QPainterPath medalShape(QPainter *p, const LeaguePalette &pal, int tier, double swing)
{
    p->save();
    p->rotate(swing);
    // ribbon
    const QColor r1 = tier == 0 ? QColor(0xB91C1C) : tier == 1 ? QColor(0x1D4ED8) : tier == 2 ? QColor(0x7C3AED) : QColor(0x0F766E);
    const QColor r2 = tier == 0 ? QColor(0xFDE68A) : tier == 1 ? QColor(0xE0E7FF) : tier == 2 ? QColor(0xFDE68A) : QColor(0xF5D0FE);
    for (int side : {-1, 1}) {
        QPainterPath rb;
        rb.moveTo(side * 0.05, -0.95);
        rb.lineTo(side * 0.42, -0.95);
        rb.lineTo(side * 0.16, -0.12);
        rb.lineTo(side * -0.10, -0.12);
        rb.closeSubpath();
        p->setPen(QPen(r1.darker(150), 0.015));
        p->setBrush(r1);
        p->drawPath(rb);
        p->setPen(QPen(r2, 0.05));
        p->drawLine(QPointF(side * 0.24, -0.95), QPointF(side * 0.03, -0.14));
    }
    QPainterPath disc;
    disc.addEllipse(QPointF(0, 0.32), 0.56, 0.56);
    QRadialGradient g(QPointF(-0.18, 0.12), 0.85);
    g.setColorAt(0, pal.light.lighter(120));
    g.setColorAt(0.5, pal.base);
    g.setColorAt(1, pal.dark);
    p->setPen(QPen(pal.dark.darker(170), 0.03));
    p->setBrush(g);
    p->drawPath(disc);
    p->setPen(QPen(pal.accent, 0.02));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(QPointF(0, 0.32), 0.47, 0.47);
    // tick marks around the rim
    p->setPen(QPen(pal.dark, 0.015));
    for (int i = 0; i < 24; ++i) {
        const double a = 2 * M_PI * i / 24;
        p->drawLine(QPointF(std::cos(a) * 0.49, 0.32 + std::sin(a) * 0.49), QPointF(std::cos(a) * 0.53, 0.32 + std::sin(a) * 0.53));
    }
    p->restore();
    QTransform t;
    t.rotate(swing);
    return t.map(disc);
}

LeaguePalette tierPalette(int tier)
{
    switch (tier) {
    case 0: return Leagues::at(10).palette;     // bronze
    case 1: return Leagues::at(17).palette;     // silver
    case 2: return Leagues::at(24).palette;     // gold
    default: return Leagues::at(46).palette;    // obsidian crystal
    }
}

} // namespace

void paintAchievementGlyph(QPainter *p, const QPointF &c, double s, AchievementIcon icon, const QColor &col)
{
    p->save();
    p->translate(c);
    p->scale(s, s);
    const QPen line(col, 0.09, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p->setPen(Qt::NoPen);
    p->setBrush(col);
    switch (icon) {
    case AchievementIcon::Footprint:
        p->drawEllipse(QPointF(0, 0.12), 0.22, 0.36);
        for (int i = 0; i < 5; ++i) p->drawEllipse(QPointF(-0.2 + i * 0.1, -0.36 + std::abs(i - 1.5) * 0.04), 0.045 + (i == 0) * 0.02, 0.05 + (i == 0) * 0.02);
        break;
    case AchievementIcon::Dumbbell:
        p->drawRoundedRect(QRectF(-0.36, -0.05, 0.72, 0.10), 0.04, 0.04);
        for (int side : {-1, 1}) {
            p->drawRoundedRect(QRectF(side * 0.36 - 0.07, -0.30, 0.14, 0.60), 0.05, 0.05);
            p->drawRoundedRect(QRectF(side * 0.52 - 0.05, -0.20, 0.10, 0.40), 0.04, 0.04);
        }
        break;
    case AchievementIcon::Flame: {
        QPainterPath f;
        f.moveTo(0, 0.45);
        f.cubicTo(-0.38, 0.42, -0.40, 0.0, -0.12, -0.25);
        f.cubicTo(-0.10, -0.05, 0.0, -0.05, 0.02, -0.45);
        f.cubicTo(0.30, -0.2, 0.42, 0.10, 0.30, 0.30);
        f.cubicTo(0.24, 0.40, 0.14, 0.45, 0, 0.45);
        p->drawPath(f);
        p->setBrush(col.darker(160));
        p->drawEllipse(QPointF(0.0, 0.25), 0.12, 0.17);
        break;
    }
    case AchievementIcon::Calendar:
        p->setBrush(Qt::NoBrush);
        p->setPen(line);
        p->drawRoundedRect(QRectF(-0.40, -0.30, 0.80, 0.72), 0.08, 0.08);
        p->drawLine(QPointF(-0.40, -0.10), QPointF(0.40, -0.10));
        p->drawLine(QPointF(-0.2, -0.42), QPointF(-0.2, -0.22));
        p->drawLine(QPointF(0.2, -0.42), QPointF(0.2, -0.22));
        p->setPen(Qt::NoPen);
        p->setBrush(col);
        for (int r = 0; r < 2; ++r)
            for (int k = 0; k < 3; ++k) p->drawEllipse(QPointF(-0.2 + k * 0.2, 0.06 + r * 0.18), 0.05, 0.05);
        break;
    case AchievementIcon::Weight:
        p->drawEllipse(QPointF(0, 0.12), 0.34, 0.32);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(col, 0.10));
        p->drawArc(QRectF(-0.20, -0.42, 0.40, 0.40), 0, 180 * 16);
        p->drawLine(QPointF(-0.2, -0.22), QPointF(-0.22, -0.12));
        p->drawLine(QPointF(0.2, -0.22), QPointF(0.22, -0.12));
        break;
    case AchievementIcon::Sunrise:
        p->drawChord(QRectF(-0.26, -0.10, 0.52, 0.52), 0, 180 * 16);
        p->setPen(line);
        p->drawLine(QPointF(-0.46, 0.16), QPointF(0.46, 0.16));
        for (int i = 0; i < 5; ++i) {
            const double a = M_PI + M_PI * (i + 1) / 6;
            p->drawLine(QPointF(std::cos(a) * 0.34, 0.16 + std::sin(a) * 0.34), QPointF(std::cos(a) * 0.46, 0.16 + std::sin(a) * 0.46));
        }
        break;
    case AchievementIcon::Moon: {
        QPainterPath m;
        m.addEllipse(QPointF(0, 0), 0.38, 0.38);
        QPainterPath cut;
        cut.addEllipse(QPointF(0.18, -0.12), 0.32, 0.32);
        p->drawPath(m.subtracted(cut));
        p->drawPath(starPath(QPointF(0.26, 0.18), 4, 0.10, 0.03));
        break;
    }
    case AchievementIcon::Star:
        p->drawPath(starPath(QPointF(0, 0.02), 5, 0.44, 0.19));
        break;
    case AchievementIcon::House: {
        QPainterPath h;
        h.moveTo(0, -0.42); h.lineTo(0.42, -0.04); h.lineTo(0.30, -0.04); h.lineTo(0.30, 0.40);
        h.lineTo(-0.30, 0.40); h.lineTo(-0.30, -0.04); h.lineTo(-0.42, -0.04); h.closeSubpath();
        p->drawPath(h);
        p->setBrush(col.darker(200));
        p->drawRect(QRectF(-0.08, 0.12, 0.16, 0.28));
        break;
    }
    case AchievementIcon::Building:
        p->drawRect(QRectF(-0.30, -0.42, 0.60, 0.84));
        p->setBrush(col.darker(200));
        for (int r = 0; r < 4; ++r)
            for (int k = 0; k < 3; ++k) p->drawRect(QRectF(-0.22 + k * 0.16, -0.34 + r * 0.18, 0.10, 0.10));
        break;
    case AchievementIcon::Compass: {
        p->setBrush(Qt::NoBrush);
        p->setPen(line);
        p->drawEllipse(QPointF(0, 0), 0.40, 0.40);
        QPainterPath n; n.moveTo(0, -0.32); n.lineTo(0.09, 0); n.lineTo(-0.09, 0); n.closeSubpath();
        QPainterPath sN; sN.moveTo(0, 0.32); sN.lineTo(0.09, 0); sN.lineTo(-0.09, 0); sN.closeSubpath();
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0xEF4444));
        p->drawPath(n);
        p->setBrush(col);
        p->drawPath(sN);
        break;
    }
    case AchievementIcon::Phoenix: {
        QPainterPath b;
        b.moveTo(0, 0.30);
        b.cubicTo(-0.12, 0.08, -0.40, 0.0, -0.46, -0.28);
        b.cubicTo(-0.24, -0.14, -0.10, -0.12, 0, -0.24);
        b.cubicTo(0.10, -0.12, 0.24, -0.14, 0.46, -0.28);
        b.cubicTo(0.40, 0.0, 0.12, 0.08, 0, 0.30);
        p->drawPath(b);
        p->drawEllipse(QPointF(0, -0.34), 0.07, 0.07);
        break;
    }
    case AchievementIcon::Scroll:
        p->drawRect(QRectF(-0.28, -0.30, 0.56, 0.60));
        p->drawEllipse(QPointF(-0.28, -0.30), 0.08, 0.08);
        p->drawEllipse(QPointF(0.28, 0.30), 0.08, 0.08);
        p->setPen(QPen(col.darker(200), 0.05));
        for (int i = 0; i < 3; ++i) p->drawLine(QPointF(-0.16, -0.14 + i * 0.14), QPointF(0.16, -0.14 + i * 0.14));
        break;
    case AchievementIcon::Ruler:
        p->rotate(-35);
        p->drawRect(QRectF(-0.46, -0.12, 0.92, 0.24));
        p->setPen(QPen(col.darker(200), 0.035));
        for (int i = 0; i < 9; ++i) p->drawLine(QPointF(-0.38 + i * 0.095, -0.12), QPointF(-0.38 + i * 0.095, -0.12 + (i % 2 ? 0.08 : 0.14)));
        break;
    case AchievementIcon::Bolt: {
        QPainterPath b;
        b.moveTo(0.08, -0.46); b.lineTo(-0.24, 0.06); b.lineTo(-0.02, 0.06);
        b.lineTo(-0.10, 0.46); b.lineTo(0.26, -0.08); b.lineTo(0.04, -0.08); b.closeSubpath();
        p->drawPath(b);
        break;
    }
    case AchievementIcon::Hourglass: {
        QPainterPath h;
        h.moveTo(-0.28, -0.42); h.lineTo(0.28, -0.42); h.lineTo(0.04, 0); h.lineTo(0.28, 0.42);
        h.lineTo(-0.28, 0.42); h.lineTo(-0.04, 0); h.closeSubpath();
        p->drawPath(h);
        break;
    }
    case AchievementIcon::Crown: {
        QPainterPath c;
        c.moveTo(-0.42, 0.28); c.lineTo(-0.42, -0.20); c.lineTo(-0.20, 0.0); c.lineTo(0, -0.36);
        c.lineTo(0.20, 0.0); c.lineTo(0.42, -0.20); c.lineTo(0.42, 0.28); c.closeSubpath();
        p->drawPath(c);
        break;
    }
    case AchievementIcon::Shield: {
        QPainterPath sh;
        sh.moveTo(0, -0.44); sh.lineTo(0.36, -0.30); sh.cubicTo(0.36, 0.10, 0.20, 0.32, 0, 0.44);
        sh.cubicTo(-0.20, 0.32, -0.36, 0.10, -0.36, -0.30); sh.closeSubpath();
        p->drawPath(sh);
        break;
    }
    }
    p->restore();
}

void paintLeagueTrophy(QPainter *p, const QRectF &r, int leagueIndex, const TrophyOptions &oIn)
{
    // still: the trophy never moves (no lift, bob, spin or drop-in); light and effects do the work
    TrophyOptions o = oIn;
    if (o.still) { o.hover = 0; o.spin = 0; o.appear = 1.0; }
    const League &l = Leagues::at(leagueIndex);
    LeaguePalette pal = o.locked ? greyPalette(l.palette) : l.palette;
    const double half = qMin(r.width(), r.height()) / 2.0;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->translate(r.center());
    p->scale(half, half);
    p->translate(0, -0.06 * o.hover - 0.025 * std::sin(o.phase * 2 * M_PI) * (o.locked || o.still ? 0 : 1));
    if (o.appear < 1.0) {
        const double a = qBound(0.0, o.appear, 1.0);
        const double sc = 1.0 + 0.25 * std::sin(a * M_PI) * (1.0 - a) * 2.0;   // overshoot
        p->translate(0, -0.9 * (1.0 - a) * (1.0 - a));
        p->scale(sc * a, sc * a);
    }

    if (!o.locked) {
        const double pulse = 0.7 + 0.3 * std::sin(o.phase * 2 * M_PI) + 0.4 * o.hover;
        QRadialGradient g(QPointF(0, -0.2), 0.95);
        QColor c = pal.glow;
        c.setAlphaF(qMin(1.0, 0.30 * pulse));
        g.setColorAt(0, c);
        g.setColorAt(1, Qt::transparent);
        p->setPen(Qt::NoPen);
        p->setBrush(g);
        p->drawEllipse(QPointF(0, -0.2), 0.95, 0.95);
    }

    const QImage art = renderedTrophy(l.family);
    if (!art.isNull()) {
        // 3D-rendered cup (one per family); the tier numeral is engraved on its plaque here
        const QRectF box(-1.05, -1.1, 2.1, 2.1);
        p->save();
        const double flip = std::cos(o.spin);
        if (std::abs(flip) < 0.999) p->scale(qMax(0.05, std::abs(flip)), 1.0);
        ArtFx fx;
        fx.sheen = o.locked ? -1.0 : o.phase;
        fx.sheenStrength = 0.30;
        fx.grey = o.locked;
        fx.darken = flip < 0 ? 0.45 * std::abs(flip) : 0.0;
        drawArt(p, box, QStringLiteral("trophy:%1").arg(int(l.family)), art, fx);
        const QRectF pl = trophyPlaqueRect(l.family);
        const QRectF plate(box.left() + pl.left() * box.width(), box.top() + pl.top() * box.height(),
                           pl.width() * box.width(), pl.height() * box.height());
        const QString label = l.numeral > 0 ? l.roman() : QStringLiteral("★");
        const double ts = plate.height() * 0.72;
        drawUnitText(p, plate.translated(0, ts * 0.06), label, ts, QColor(255, 255, 255, o.locked ? 40 : 90));
        drawUnitText(p, plate, label, ts, o.locked ? QColor(0x475569) : QColor(0x1A1410));
        p->restore();
        if (!o.locked) {
            p->save();
            p->translate(0, -0.2);
            paintSparkles(p, o.phase, 5 + l.index / 8, 0.78, pal.accent.lighter(140), l.index + 7);
            p->restore();
        }
        if (o.locked) paintPadlock(p, QPointF(0, -0.05), 0.42, QColor(0xE2E8F0));
        p->restore();
        return;
    }

    pedestal(p, pal, l.numeral > 0 ? l.roman() : QStringLiteral("★"));
    const bool cup = int(l.family) <= int(F::Diamond);
    p->save();
    const double flip = std::cos(o.spin);
    if (std::abs(flip) < 0.999) {   // turntable: squash around the vertical axis above the pedestal
        p->translate(0, 0.62);
        p->scale(qMax(0.05, std::abs(flip)), 1.0);
        p->translate(0, -0.62);
    }
    const QPainterPath body = cup ? cupTrophy(p, l, pal, o) : statueTrophy(p, l, pal, o);
    p->restore();
    if (!o.locked) paintShineSweep(p, body, o.phase, 0.5);
    if (!o.locked) {
        p->save();
        p->translate(0, -0.2);
        paintSparkles(p, o.phase, 5 + l.index / 8, 0.78, pal.accent.lighter(140), l.index + 7);
        p->restore();
    }
    if (o.locked) paintPadlock(p, QPointF(0, -0.05), 0.42, QColor(0xE2E8F0));
    p->restore();
}

void paintAchievementTrophy(QPainter *p, const QRectF &r, const AchievementDef &a, const TrophyOptions &oIn)
{
    // still: the trophy never moves (no lift, bob, spin or drop-in); light and effects do the work
    TrophyOptions o = oIn;
    if (o.still) { o.hover = 0; o.spin = 0; o.appear = 1.0; }
    LeaguePalette pal = tierPalette(a.tier);
    if (o.locked) pal = greyPalette(pal);
    const double half = qMin(r.width(), r.height()) / 2.0;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->translate(r.center());
    p->scale(half, half);
    p->translate(0, -0.05 * o.hover);
    if (!o.locked) {
        QRadialGradient g(QPointF(0, 0.3), 0.9);
        QColor c = pal.glow;
        c.setAlphaF(0.25 + 0.25 * o.hover);
        g.setColorAt(0, c);
        g.setColorAt(1, Qt::transparent);
        p->setPen(Qt::NoPen);
        p->setBrush(g);
        p->drawEllipse(QPointF(0, 0.3), 0.9, 0.9);
    }
    if (o.appear < 1.0) {
        const double ap = qBound(0.0, o.appear, 1.0);
        p->translate(0, -0.9 * (1.0 - ap) * (1.0 - ap));
        p->scale(ap, ap);
    }
    const double swing = o.locked ? 0.0 : 4.0 * std::sin(o.phase * 2 * M_PI);
    // coin flip around the ribbon axis
    const double flip = std::cos(o.spin);
    const QImage engraved = renderedAchievementMedal(a.key);
    const QImage art = engraved.isNull() ? renderedMedal(a.tier) : engraved;
    if (!art.isNull()) {
        // 3D-rendered medal blank; the achievement glyph is embossed onto its face here
        const QRectF box(-1.05, -1.1, 2.1, 2.1);
        p->save();
        p->translate(0, box.top() + 0.08);
        p->rotate(swing);
        p->translate(0, -(box.top() + 0.08));
        if (std::abs(flip) < 0.999) {
            const QPointF c(0, box.top() + medalFaceCenter().y() * box.height());
            p->translate(c);
            p->scale(qMax(0.04, std::abs(flip)), 1.0);
            p->translate(-c);
        }
        ArtFx fx;
        fx.sheen = o.locked ? -1.0 : o.phase;
        fx.sheenStrength = 0.32;
        fx.grey = o.locked;
        fx.darken = flip < 0 ? 0.4 * std::abs(flip) : 0.0;
        drawArt(p, box, engraved.isNull() ? QStringLiteral("medal:%1").arg(a.tier) : QStringLiteral("medal:") + a.key, art, fx);
        const QPointF fc(box.left() + medalFaceCenter().x() * box.width(), box.top() + medalFaceCenter().y() * box.height());
        const double fr = medalFaceRadius() * box.width();
        if (engraved.isNull() || flip < 0) {   // blank medal (translated UI) or the back face: emboss a glyph
            const AchievementIcon icon = flip >= 0 ? a.icon : AchievementIcon::Star;
            const double gs = fr * (flip >= 0 ? 1.25 : 0.9);
            if (flip < 0) {   // back face hides the engraving
                p->setPen(Qt::NoPen);
                p->setBrush(o.locked ? QColor(0x334155) : pal.base);
                p->drawEllipse(fc, fr * 0.98, fr * 0.98);
            }
            paintAchievementGlyph(p, fc + QPointF(0.012, 0.016), gs, icon, QColor(255, 255, 255, o.locked ? 30 : 110));
            paintAchievementGlyph(p, fc, gs, icon, o.locked ? QColor(0x64748B) : pal.dark.darker(185));
        }
        p->restore();
        if (!o.locked) paintSparkles(p, o.phase, 4, 0.75, pal.light.lighter(150), int(a.icon) + 3);
        if (o.locked) paintPadlock(p, fc, 0.40, QColor(0xE2E8F0));
        p->restore();
        return;
    }
    p->save();
    if (std::abs(flip) < 0.999) {
        p->translate(0, 0.32);
        p->scale(qMax(0.04, std::abs(flip)), 1.0);
        p->translate(0, -0.32);
    }
    const QPainterPath disc = medalShape(p, pal, a.tier, swing);
    p->save();
    p->rotate(swing);
    if (flip >= 0) paintAchievementGlyph(p, QPointF(0, 0.32), 0.62, a.icon, o.locked ? QColor(0x94A3B8) : pal.dark.darker(170));
    else paintAchievementGlyph(p, QPointF(0, 0.32), 0.40, AchievementIcon::Star, pal.dark.darker(150));
    p->restore();
    p->restore();
    if (!o.locked) paintShineSweep(p, disc, o.phase, 0.55);
    if (!o.locked) paintSparkles(p, o.phase, 4, 0.75, pal.light.lighter(150), int(a.icon) + 3);
    if (o.locked) paintPadlock(p, QPointF(0, 0.34), 0.40, QColor(0xE2E8F0));
    p->restore();
}

void paintTrophyByKey(QPainter *p, const QRectF &r, const QString &key, const TrophyOptions &o)
{
    if (key.startsWith(QLatin1String("league:"))) {
        const QString k = key.mid(7);
        for (const League &l : Leagues::all())
            if (l.key() == k) { paintLeagueTrophy(p, r, l.index, o); return; }
    } else if (key.startsWith(QLatin1String("ach:"))) {
        if (const AchievementDef *a = Achievements::find(key.mid(4))) paintAchievementTrophy(p, r, *a, o);
    }
}

QPixmap trophyPixmap(const QString &key, int size, const TrophyOptions &o, qreal dpr)
{
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paintTrophyByKey(&p, QRectF(0, 0, size, size), key, o);
    return pm;
}

} // namespace mom::art
