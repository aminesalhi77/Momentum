// src/assets_proc/emblem.cpp — emblem space is [-1, 1]², y down.
#include "emblem.h"
#include "rendered.h"
#include "artutil.h"
#include "leagues.h"

#include <QPainterPath>
#include <QtMath>

namespace mom::art {

namespace {

using F = LeagueFamily;

QLinearGradient metal(const LeaguePalette &pal, double top = -0.9, double bottom = 0.9)
{
    QLinearGradient g(QPointF(-0.3, top), QPointF(0.3, bottom));
    g.setColorAt(0.0, pal.light);
    g.setColorAt(0.45, pal.base);
    g.setColorAt(1.0, pal.dark);
    return g;
}

// Bevelled metal edge: thin dark contour, lit inner bevel on the top-left, shadow bevel
// bottom-right, plus a fine brushed texture. Replaces flat cartoon outlines.
void rim(QPainter *p, const QPainterPath &path, const LeaguePalette &pal, double w = 0.05)
{
    const QRectF b = path.boundingRect();
    p->save();
    p->setClipPath(path, Qt::IntersectClip);
    // brushed texture
    QColor line = pal.light;
    line.setAlphaF(0.10);
    p->setPen(QPen(line, 0.006));
    for (double y = b.top(); y < b.bottom(); y += 0.022) p->drawLine(QPointF(b.left(), y), QPointF(b.right(), y + 0.01));
    // inner bevel: light from the upper left, shadow on the lower right
    QLinearGradient bev(b.topLeft(), b.bottomRight());
    QColor hi = Qt::white;
    hi.setAlphaF(0.55);
    QColor lo = pal.dark.darker(220);
    lo.setAlphaF(0.75);
    bev.setColorAt(0.0, hi);
    bev.setColorAt(0.45, QColor(255, 255, 255, 0));
    bev.setColorAt(0.55, QColor(0, 0, 0, 0));
    bev.setColorAt(1.0, lo);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(QBrush(bev), w * 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->drawPath(path);
    // specular band
    QLinearGradient spec(QPointF(b.left(), b.top()), QPointF(b.left() + b.width() * 0.6, b.top() + b.height() * 0.6));
    spec.setColorAt(0.30, QColor(255, 255, 255, 0));
    spec.setColorAt(0.42, QColor(255, 255, 255, 46));
    spec.setColorAt(0.52, QColor(255, 255, 255, 0));
    p->fillRect(b, spec);
    p->restore();
    QColor edge = pal.dark.darker(260);
    edge.setAlphaF(0.85);
    p->setPen(QPen(edge, w * 0.45, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->setBrush(Qt::NoBrush);
    p->drawPath(path);
    QColor acc = pal.accent;
    acc.setAlphaF(0.55);
    p->setPen(QPen(acc, w * 0.18, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->drawPath(path);
}

QPainterPath shieldPath(double w, double top, double shoulder, double tip)
{
    QPainterPath s;
    s.moveTo(-w, top + 0.08);
    s.quadTo(-w, top, -w + 0.08, top);
    s.lineTo(w - 0.08, top);
    s.quadTo(w, top, w, top + 0.08);
    s.lineTo(w, shoulder);
    s.cubicTo(w, shoulder + 0.35, 0.35, tip - 0.12, 0, tip);
    s.cubicTo(-0.35, tip - 0.12, -w, shoulder + 0.35, -w, shoulder);
    s.closeSubpath();
    return s;
}

QPainterPath leafPath(const QPointF &c, double len, double width, double angleDeg)
{
    QPainterPath leaf;
    leaf.moveTo(-len / 2, 0);
    leaf.quadTo(0, -width, len / 2, 0);
    leaf.quadTo(0, width, -len / 2, 0);
    QTransform t;
    t.translate(c.x(), c.y());
    t.rotate(angleDeg);
    return t.map(leaf);
}

// ---- families -------------------------------------------------------------------

QPainterPath paintWood(QPainter *p, const League &l, const LeaguePalette &pal, double)
{
    const QPainterPath body = shieldPath(0.62, -0.72, 0.05, 0.80);
    p->setPen(Qt::NoPen);
    p->fillPath(body, metal(pal));
    p->save();
    p->setClipPath(body);
    // plank grain: wavy lines, count grows with the numeral
    QColor grain = pal.dark.darker(130);
    grain.setAlphaF(0.55);
    p->setPen(QPen(grain, 0.022, Qt::SolidLine, Qt::RoundCap));
    const int lines = 6 + l.numeral;
    for (int i = 0; i < lines; ++i) {
        const double x = -0.7 + 1.4 * (i + 0.5) / lines;
        QPainterPath w;
        w.moveTo(x, -0.8);
        for (double y = -0.8; y <= 0.9; y += 0.1)
            w.lineTo(x + 0.03 * std::sin(y * 7.0 + i * 1.7), y);
        p->drawPath(w);
    }
    // knots
    for (int k = 0; k < (l.numeral + 1) / 2; ++k) {
        const QPointF c(-0.35 + 0.7 * hash01(l.index * 13 + k), -0.4 + 0.8 * hash01(l.index * 7 + k * 3));
        p->setPen(QPen(grain, 0.02));
        p->setBrush(Qt::NoBrush);
        p->drawEllipse(c, 0.07, 0.045);
        p->drawEllipse(c, 0.035, 0.02);
    }
    p->restore();
    rim(p, body, pal);
    // carved sprout: more leaves at higher tiers
    p->setPen(QPen(pal.dark.darker(170), 0.05, Qt::SolidLine, Qt::RoundCap));
    p->drawLine(QPointF(0, 0.38), QPointF(0, -0.22));
    const int leaves = 1 + l.numeral / 2;
    for (int i = 0; i < leaves; ++i) {
        const double y = 0.20 - i * 0.16;
        for (int side : {-1, 1}) {
            const QPainterPath leaf = leafPath(QPointF(side * 0.13, y), 0.24, 0.09, side * -35.0);
            p->setPen(QPen(pal.dark.darker(170), 0.02));
            p->setBrush(pal.accent);
            p->drawPath(leaf);
        }
    }
    // rivets
    p->setPen(Qt::NoPen);
    p->setBrush(pal.dark.darker(200));
    for (const QPointF &c : {QPointF(-0.48, -0.58), QPointF(0.48, -0.58)}) p->drawEllipse(c, 0.045, 0.045);
    return body;
}

QPainterPath paintBronze(QPainter *p, const League &l, const LeaguePalette &pal, double)
{
    QPainterPath body;
    body.addEllipse(QPointF(0, -0.05), 0.6, 0.6);
    // laurel wreath behind the medal
    const int leaves = 3 + l.numeral;
    for (int side : {-1, 1}) {
        for (int i = 0; i < leaves; ++i) {
            const double t = double(i) / (leaves - 1);
            const double th = 100.0 + 130.0 * t;                 // bottom → upper-left
            QPointF c(std::cos(qDegreesToRadians(th)) * 0.74, std::sin(qDegreesToRadians(th)) * 0.74 - 0.05);
            double leafAngle = th + 90.0 + 20.0;
            if (side > 0) { c.setX(-c.x()); leafAngle = 180.0 - leafAngle; }
            p->setPen(QPen(pal.dark.darker(150), 0.018));
            p->setBrush(i % 2 ? pal.light : pal.base);
            p->drawPath(leafPath(c, 0.26, 0.085, leafAngle));
        }
    }
    p->setPen(Qt::NoPen);
    p->fillPath(body, metal(pal));
    rim(p, body, pal);
    QPainterPath inner;
    inner.addEllipse(QPointF(0, -0.05), 0.44, 0.44);
    p->setPen(QPen(pal.dark, 0.03));
    p->setBrush(Qt::NoBrush);
    p->drawPath(inner);
    p->setPen(QPen(pal.dark.darker(140), 0.02));
    p->setBrush(pal.accent);
    p->drawPath(starPath(QPointF(0, -0.05), 5, 0.30, 0.13));
    return body;
}

QPainterPath paintSilver(QPainter *p, const League &l, const LeaguePalette &pal, double phase)
{
    // wings: feather fans, n+2 feathers per side, flapping gently with the phase
    const int feathers = l.numeral + 2;
    const double flap = 4.0 * std::sin(phase * 2 * M_PI);
    for (int side : {-1, 1}) {
        for (int i = feathers - 1; i >= 0; --i) {
            const double t = feathers > 1 ? double(i) / (feathers - 1) : 0.0;
            const double base = 20.0 - 70.0 * t - flap;
            const double len = 0.78 - 0.30 * t;
            QPainterPath f;
            f.moveTo(0, 0);
            f.cubicTo(0.1, -0.08, len - 0.12, -0.10, len, 0.0);
            f.cubicTo(len - 0.12, 0.07, 0.1, 0.07, 0, 0);
            QTransform tr;
            tr.translate(side * 0.30, -0.10);
            tr.rotate(side > 0 ? base : 180.0 - base);
            if (side < 0) tr.scale(1, -1);
            p->setPen(QPen(pal.dark.darker(140), 0.018));
            p->setBrush(i % 2 ? pal.light : pal.base.lighter(110));
            p->drawPath(tr.map(f));
        }
    }
    const QPainterPath body = shieldPath(0.40, -0.66, -0.05, 0.78);
    p->setPen(Qt::NoPen);
    p->fillPath(body, metal(pal));
    rim(p, body, pal);
    const int chevrons = 1 + (l.numeral - 1) / 3;
    p->setPen(QPen(pal.dark.darker(130), 0.075, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    for (int i = 0; i < chevrons; ++i) {
        const double y = -0.30 + i * 0.22;
        QPainterPath c;
        c.moveTo(-0.24, y);
        c.lineTo(0, y + 0.17);
        c.lineTo(0.24, y);
        p->drawPath(c);
    }
    return body;
}

QPainterPath paintGold(QPainter *p, const League &l, const LeaguePalette &pal, double phase)
{
    // sunburst behind
    const int rays = 8 + 2 * l.numeral;
    p->save();
    p->rotate(phase * 360.0 / rays);
    QColor ray = pal.glow;
    ray.setAlphaF(0.55);
    p->setPen(Qt::NoPen);
    p->setBrush(ray);
    for (int i = 0; i < rays; ++i) {
        p->save();
        p->rotate(360.0 * i / rays);
        QPainterPath r;
        r.moveTo(-0.05, 0);
        r.lineTo(0, -0.95);
        r.lineTo(0.05, 0);
        p->drawPath(r);
        p->restore();
    }
    p->restore();

    QPainterPath body = shieldPath(0.55, -0.45, 0.15, 0.82);
    p->setPen(Qt::NoPen);
    p->fillPath(body, metal(pal));
    rim(p, body, pal);
    // crown on top
    const int points = 3 + (l.numeral + 1) / 2;
    QPainterPath crown;
    crown.moveTo(-0.48, -0.42);
    for (int i = 0; i <= points * 2; ++i) {
        const double x = -0.48 + 0.96 * i / (points * 2);
        crown.lineTo(x, (i % 2 == 0) ? -0.86 + (i == 0 || i == points * 2 ? 0.12 : 0) : -0.62);
    }
    crown.lineTo(0.48, -0.42);
    crown.closeSubpath();
    p->fillPath(crown, metal(pal, -0.9, -0.4));
    rim(p, crown, pal, 0.035);
    p->setPen(Qt::NoPen);
    for (int i = 0; i <= points; ++i) {
        const double x = -0.48 + 0.96 * i / points;
        p->setBrush(i % 2 ? QColor(0xEF4444) : QColor(0x3B82F6));
        p->drawEllipse(QPointF(x, -0.83 + (i == 0 || i == points ? 0.12 : 0)), 0.045, 0.045);
    }
    p->setPen(QPen(pal.dark.darker(140), 0.02));
    p->setBrush(pal.accent);
    p->drawPath(starPath(QPointF(0, 0.12), 8, 0.27, 0.12));
    body.addPath(crown);
    return body;
}

QPainterPath paintPlatinum(QPainter *p, const League &l, const LeaguePalette &pal, double)
{
    QPainterPath body;
    QPolygonF hex;
    for (int i = 0; i < 6; ++i) {
        const double a = qDegreesToRadians(-90.0 + 60.0 * i);
        hex << QPointF(std::cos(a) * 0.80, std::sin(a) * 0.80);
    }
    body.addPolygon(hex);
    body.closeSubpath();
    p->setPen(Qt::NoPen);
    p->fillPath(body, metal(pal));
    // bevel facets
    for (int i = 0; i < 6; ++i) {
        QPainterPath tri;
        tri.moveTo(hex[i]);
        tri.lineTo(hex[(i + 1) % 6]);
        tri.lineTo(hex[(i + 1) % 6] * 0.72);
        tri.lineTo(hex[i] * 0.72);
        tri.closeSubpath();
        QColor c = (i < 3) ? pal.light : pal.dark;
        c.setAlphaF(i < 3 ? 0.55 : 0.45);
        p->fillPath(tri, c);
    }
    rim(p, body, pal);
    p->setPen(QPen(pal.dark.darker(130), 0.02));
    p->setBrush(Qt::NoBrush);
    QPolygonF inner;
    for (const QPointF &pt : hex) inner << pt * 0.72;
    p->drawPolygon(inner);
    p->setBrush(pal.accent);
    p->drawPath(starPath(QPointF(0, 0), 4 + l.numeral, 0.42, 0.18));
    return body;
}

QPainterPath paintDiamond(QPainter *p, const League &l, const LeaguePalette &pal, double phase)
{
    const double girdle = -0.18, table = -0.52;
    QPainterPath body;
    body.moveTo(-0.34, table);
    body.lineTo(0.34, table);
    body.lineTo(0.76, girdle);
    body.lineTo(0, 0.80);
    body.lineTo(-0.76, girdle);
    body.closeSubpath();
    p->setPen(Qt::NoPen);
    p->fillPath(body, metal(pal));
    // facets
    const QPointF culet(0, 0.80);
    const QVector<QPointF> g{QPointF(-0.76, girdle), QPointF(-0.38, girdle), QPointF(0, girdle),
                             QPointF(0.38, girdle), QPointF(0.76, girdle)};
    for (int i = 0; i < 4; ++i) {
        QPainterPath f;
        f.moveTo(g[i]);
        f.lineTo(g[i + 1]);
        f.lineTo(culet);
        f.closeSubpath();
        QColor c = i % 2 ? pal.light : pal.dark;
        c.setAlphaF(0.35);
        p->fillPath(f, c);
    }
    QPainterPath crownFacet;
    crownFacet.moveTo(-0.34, table);
    crownFacet.lineTo(-0.38, girdle);
    crownFacet.lineTo(0, girdle - 0.0);
    crownFacet.lineTo(-0.0, table);
    QColor hi = Qt::white;
    hi.setAlphaF(0.30);
    p->fillPath(crownFacet, hi);
    p->setPen(QPen(pal.accent, 0.015));
    p->drawLine(QPointF(-0.76, girdle), QPointF(0.76, girdle));
    for (const QPointF &pt : g) p->drawLine(pt, culet);
    p->drawLine(QPointF(-0.34, table), QPointF(-0.38, girdle));
    p->drawLine(QPointF(0.34, table), QPointF(0.38, girdle));
    p->drawLine(QPointF(0, table), QPointF(0, girdle));
    rim(p, body, pal);
    // sparkles: one per numeral, twinkling with the phase
    for (int i = 0; i < l.numeral; ++i) {
        const double a = qDegreesToRadians(-150.0 + 120.0 * (l.numeral > 1 ? double(i) / (l.numeral - 1) : 0.5));
        const QPointF c(std::cos(a) * 0.86, std::sin(a) * 0.86 - 0.05);
        const double tw = 0.6 + 0.4 * std::sin((phase + i * 0.21) * 2 * M_PI);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(255, 255, 255, int(230 * tw)));
        p->drawPath(starPath(c, 4, 0.11 * tw + 0.03, 0.025));
    }
    return body;
}

void sword(QPainter *p, double angle, const LeaguePalette &pal)
{
    p->save();
    p->rotate(angle);
    QPainterPath blade;
    blade.moveTo(-0.055, 0.55);
    blade.lineTo(-0.055, -0.86);
    blade.lineTo(0, -1.0);
    blade.lineTo(0.055, -0.86);
    blade.lineTo(0.055, 0.55);
    blade.closeSubpath();
    QLinearGradient g(QPointF(-0.05, 0), QPointF(0.05, 0));
    g.setColorAt(0, QColor(0xE5E7EB));
    g.setColorAt(1, QColor(0x6B7280));
    p->setPen(QPen(QColor(0x111827), 0.02));
    p->setBrush(g);
    p->drawPath(blade);
    p->setBrush(pal.accent);
    p->drawRoundedRect(QRectF(-0.18, 0.52, 0.36, 0.06), 0.03, 0.03);
    p->setBrush(pal.dark);
    p->drawRect(QRectF(-0.03, 0.58, 0.06, 0.20));
    p->setBrush(pal.accent);
    p->drawEllipse(QPointF(0, 0.82), 0.05, 0.05);
    p->restore();
}

QPainterPath paintMaster(QPainter *p, const League &, const LeaguePalette &pal, double)
{
    sword(p, -45, pal);
    sword(p, 45, pal);
    // star rotated half a point so the crossed blades show between its tips
    const QPainterPath body = starPath(QPointF(0, -0.02), 8, 0.70, 0.40, -67.5);
    p->setPen(Qt::NoPen);
    p->fillPath(body, metal(pal));
    rim(p, body, pal);
    p->setPen(QPen(pal.accent, 0.03));
    p->setBrush(pal.dark);
    p->drawEllipse(QPointF(0, -0.02), 0.24, 0.24);
    p->setBrush(pal.accent);
    p->setPen(Qt::NoPen);
    p->drawPath(starPath(QPointF(0, -0.02), 5, 0.16, 0.07));
    return body;
}

QPainterPath paintGrandmaster(QPainter *p, const League &, const LeaguePalette &pal, double)
{
    sword(p, -47, pal);
    sword(p, 47, pal);
    QPainterPath body;
    body.addEllipse(QPointF(0, 0.08), 0.52, 0.52);
    p->setPen(Qt::NoPen);
    p->fillPath(body, metal(pal));
    rim(p, body, pal);
    // double crown
    for (int tier = 0; tier < 2; ++tier) {
        const double base = -0.38 - tier * 0.20, w = 0.42 - tier * 0.12;
        QPainterPath c;
        c.moveTo(-w, base);
        c.lineTo(-w, base - 0.22);
        c.lineTo(-w / 2, base - 0.10);
        c.lineTo(0, base - 0.30);
        c.lineTo(w / 2, base - 0.10);
        c.lineTo(w, base - 0.22);
        c.lineTo(w, base);
        c.closeSubpath();
        QLinearGradient gold(QPointF(0, base - 0.3), QPointF(0, base));
        gold.setColorAt(0, QColor(0xFFE58A));
        gold.setColorAt(1, QColor(0xC8961E));
        p->setPen(QPen(QColor(0x3B0A0A), 0.025, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(gold);
        p->drawPath(c);
    }
    p->setPen(QPen(pal.accent, 0.03));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(QPointF(0, 0.08), 0.38, 0.38);
    p->setPen(Qt::NoPen);
    p->setBrush(pal.accent);
    p->drawPath(starPath(QPointF(0, 0.08), 6, 0.24, 0.11));
    return body;
}

QPainterPath paintElite(QPainter *p, const League &, const LeaguePalette &pal, double phase)
{
    // small wings
    for (int side : {-1, 1}) {
        for (int i = 0; i < 4; ++i) {
            QPainterPath f;
            const double len = 0.55 - i * 0.08;
            f.moveTo(0, 0);
            f.quadTo(len * 0.5, -0.12, len, -0.02);
            f.quadTo(len * 0.5, 0.06, 0, 0);
            QTransform t;
            t.translate(side * 0.32, -0.25 + i * 0.12);
            t.scale(side, 1);
            t.rotate(-20 + i * 14 + 3 * std::sin(phase * 2 * M_PI));
            p->setPen(QPen(pal.dark.darker(150), 0.015));
            p->setBrush(i % 2 ? pal.light : pal.base);
            p->drawPath(t.map(f));
        }
    }
    const QPainterPath body = shieldPath(0.42, -0.72, -0.05, 0.82);
    p->setPen(Qt::NoPen);
    p->fillPath(body, metal(pal));
    rim(p, body, pal);
    p->setPen(QPen(pal.accent, 0.08, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    for (int i = 0; i < 3; ++i) {
        const double y = -0.38 + i * 0.24;
        QPainterPath c;
        c.moveTo(-0.26, y + 0.14);
        c.lineTo(0, y);
        c.lineTo(0.26, y + 0.14);
        p->drawPath(c);
    }
    return body;
}

QPainterPath paintLegend(QPainter *p, const League &, const LeaguePalette &pal, double phase)
{
    // flame petals
    const int petals = 11;
    for (int i = 0; i < petals; ++i) {
        const double a = 360.0 * i / petals + 8 * std::sin(phase * 2 * M_PI + i);
        const double len = 0.92 + 0.06 * std::sin(phase * 4 * M_PI + i * 1.3);
        QPainterPath f;
        f.moveTo(-0.14, 0);
        f.cubicTo(-0.16, -len * 0.5, -0.02, -len * 0.75, 0, -len);
        f.cubicTo(0.06, -len * 0.7, 0.18, -len * 0.45, 0.14, 0);
        f.closeSubpath();
        QTransform t;
        t.rotate(a);
        QLinearGradient g(QPointF(0, 0), QPointF(0, -len));
        g.setColorAt(0, QColor(0xDC2626));
        g.setColorAt(0.6, pal.glow);
        g.setColorAt(1, QColor(0xFEF08A));
        p->setPen(Qt::NoPen);
        p->setBrush(g);
        p->drawPath(t.map(f));
    }
    QPainterPath body;
    body.addEllipse(QPointF(0, 0), 0.50, 0.50);
    p->fillPath(body, metal(pal));
    rim(p, body, pal);
    p->setPen(Qt::NoPen);
    p->setBrush(pal.accent);
    // stylised phoenix: V wings + head
    QPainterPath bird;
    bird.moveTo(0, 0.22);
    bird.cubicTo(-0.10, 0.05, -0.30, -0.02, -0.34, -0.20);
    bird.cubicTo(-0.18, -0.10, -0.08, -0.08, 0, -0.18);
    bird.cubicTo(0.08, -0.08, 0.18, -0.10, 0.34, -0.20);
    bird.cubicTo(0.30, -0.02, 0.10, 0.05, 0, 0.22);
    p->drawPath(bird);
    p->drawEllipse(QPointF(0, -0.26), 0.06, 0.06);
    return body;
}

QPainterPath paintMythic(QPainter *p, const League &, const LeaguePalette &pal, double phase)
{
    // eight-point compass rays behind a star-cut gem, circled by two tilted orbit rings
    p->save();
    p->rotate(phase * 22.5);
    QColor ray = pal.glow;
    ray.setAlphaF(0.75);
    p->setPen(Qt::NoPen);
    p->setBrush(ray);
    p->drawPath(starPath(QPointF(0, 0), 8, 0.96, 0.30, -90));
    p->restore();
    QPainterPath body;
    QPolygonF oct;
    for (int i = 0; i < 8; ++i) {
        const double a = qDegreesToRadians(-90.0 + 22.5 + 45.0 * i);
        oct << QPointF(std::cos(a) * 0.52, std::sin(a) * 0.52);
    }
    body.addPolygon(oct);
    body.closeSubpath();
    p->fillPath(body, metal(pal));
    // star-cut facets
    for (int i = 0; i < 8; ++i) {
        QPainterPath f;
        f.moveTo(0, 0);
        f.lineTo(oct[i]);
        f.lineTo(oct[(i + 1) % 8]);
        f.closeSubpath();
        QColor c = (i % 2) ? pal.light : pal.dark;
        c.setAlphaF(0.42);
        p->fillPath(f, c);
    }
    QPolygonF table;
    for (const QPointF &q : oct) table << q * 0.42;
    QRadialGradient tg(QPointF(-0.06, -0.08), 0.3);
    tg.setColorAt(0, pal.accent);
    tg.setColorAt(1, pal.base);
    p->setPen(QPen(QColor(255, 255, 255, 120), 0.012));
    p->setBrush(tg);
    p->drawPolygon(table);
    rim(p, body, pal, 0.04);
    for (int k = 0; k < 2; ++k) {
        p->save();
        p->rotate(k ? 35 : -35);
        QColor rc = pal.accent;
        rc.setAlphaF(0.75);
        p->setPen(QPen(rc, 0.022));
        p->setBrush(Qt::NoBrush);
        p->drawEllipse(QPointF(0, 0), 0.78, 0.22);
        const double a = (phase + k * 0.5) * 2 * M_PI;
        p->setPen(Qt::NoPen);
        p->setBrush(Qt::white);
        p->drawEllipse(QPointF(std::cos(a) * 0.78, std::sin(a) * 0.22), 0.035, 0.035);
        p->restore();
    }
    return body;
}

QPolygonF shardPolygon(int seed, double scale, double jag)
{
    QPolygonF poly;
    const int n = 9;
    for (int i = 0; i < n; ++i) {
        const double a = 2 * M_PI * i / n - M_PI / 2;
        double r = (i % 2 == 0) ? 1.0 : 0.62 + jag * hash01(seed * 31 + i);
        if (i == 0) r = 1.12;
        poly << QPointF(std::cos(a) * r * scale * 0.78, std::sin(a) * r * scale);
    }
    return poly;
}

QPainterPath paintObsidian(QPainter *p, const League &l, const LeaguePalette &pal, double phase)
{
    // orbiting shards = numeral
    for (int i = 0; i < l.numeral; ++i) {
        const double a = (phase * 0.25 + double(i) / l.numeral) * 2 * M_PI;
        const QPointF c(std::cos(a) * 0.86, std::sin(a) * 0.86);
        QPainterPath s;
        s.moveTo(c + QPointF(0, -0.10));
        s.lineTo(c + QPointF(0.05, 0.04));
        s.lineTo(c + QPointF(-0.05, 0.06));
        s.closeSubpath();
        p->setPen(QPen(pal.glow, 0.012));
        p->setBrush(pal.base);
        p->drawPath(s);
    }
    QPainterPath body;
    body.addPolygon(shardPolygon(l.index, 0.80, 0.18));
    body.closeSubpath();
    QLinearGradient g(QPointF(-0.5, -0.8), QPointF(0.5, 0.8));
    g.setColorAt(0, pal.light.lighter(140));
    g.setColorAt(0.4, pal.base);
    g.setColorAt(1, QColor(0x05030A));
    p->setPen(Qt::NoPen);
    p->fillPath(body, g);
    // facets
    const QPolygonF poly = shardPolygon(l.index, 0.80, 0.18);
    p->setPen(QPen(QColor(pal.glow.red(), pal.glow.green(), pal.glow.blue(), 120), 0.012));
    for (int i = 0; i < poly.size(); i += 2) p->drawLine(QPointF(0.05, -0.05), poly[i]);
    // magma crack
    QPainterPath crack;
    crack.moveTo(-0.05, -0.55);
    crack.lineTo(0.08, -0.25);
    crack.lineTo(-0.06, 0.02);
    crack.lineTo(0.10, 0.30);
    crack.lineTo(0.0, 0.55);
    const double pulse = 0.6 + 0.4 * std::sin(phase * 2 * M_PI);
    QColor glow = pal.glow;
    glow.setAlphaF(0.35 * pulse);
    p->setPen(QPen(glow, 0.12, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->drawPath(crack);
    p->setPen(QPen(pal.accent, 0.03, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->drawPath(crack);
    rim(p, body, pal, 0.035);
    return body;
}

QPainterPath prism(const QPointF &base, double w, double h, double angle)
{
    QPainterPath c;
    c.moveTo(-w, 0);
    c.lineTo(-w, -h);
    c.lineTo(0, -h - w * 1.4);
    c.lineTo(w, -h);
    c.lineTo(w, 0);
    c.lineTo(0, w * 0.6);
    c.closeSubpath();
    QTransform t;
    t.translate(base.x(), base.y());
    t.rotate(angle);
    return t.map(c);
}

QPainterPath paintBlackCrystal(QPainter *p, const League &l, const LeaguePalette &pal, double phase)
{
    // orbiting crystals = numeral
    for (int i = 0; i < l.numeral; ++i) {
        const double a = (phase * 0.35 + double(i) / l.numeral) * 2 * M_PI;
        const QPointF c(std::cos(a) * 0.88, std::sin(a) * 0.35 + 0.15);
        const bool behind = std::sin(a) < 0;
        if (!behind) continue;
        p->setPen(QPen(pal.glow, 0.012));
        p->setBrush(pal.base.lighter(150));
        p->drawPath(prism(c, 0.035, 0.08, 15));
    }
    const double bob = 0.03 * std::sin(phase * 2 * M_PI);
    QPainterPath body;
    const QVector<std::tuple<QPointF, double, double, double>> cluster{
        {QPointF(-0.28, 0.58 + bob), 0.11, 0.62, -22},
        {QPointF(0.30, 0.58 + bob), 0.11, 0.55, 24},
        {QPointF(0.0, 0.62 + bob), 0.17, 1.02, 0},
    };
    for (const auto &[b, w, h, a] : cluster) {
        const QPainterPath c = prism(b, w, h, a);
        QLinearGradient g(QPointF(b.x() - w, 0), QPointF(b.x() + w, 0));
        g.setColorAt(0, QColor(0x05030A));
        g.setColorAt(0.5, pal.light.lighter(160));
        g.setColorAt(0.52, pal.base);
        g.setColorAt(1, QColor(0x05030A));
        p->setPen(Qt::NoPen);
        p->fillPath(c, g);
        p->setPen(QPen(pal.glow, 0.022, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
        p->drawPath(c);
        body.addPath(c);
    }
    for (int i = 0; i < l.numeral; ++i) {
        const double a = (phase * 0.35 + double(i) / l.numeral) * 2 * M_PI;
        const QPointF c(std::cos(a) * 0.88, std::sin(a) * 0.35 + 0.15);
        if (std::sin(a) < 0) continue;
        p->setPen(QPen(pal.glow, 0.012));
        p->setBrush(pal.base.lighter(170));
        p->drawPath(prism(c, 0.04, 0.09, 15));
    }
    return body;
}

using FamilyPainter = QPainterPath (*)(QPainter *, const League &, const LeaguePalette &, double);

FamilyPainter painterFor(F f)
{
    switch (f) {
    case F::Wood: return paintWood;
    case F::Bronze: return paintBronze;
    case F::Silver: return paintSilver;
    case F::Gold: return paintGold;
    case F::Platinum: return paintPlatinum;
    case F::Diamond: return paintDiamond;
    case F::Master: return paintMaster;
    case F::Grandmaster: return paintGrandmaster;
    case F::Elite: return paintElite;
    case F::Legend: return paintLegend;
    case F::Mythic: return paintMythic;
    case F::Obsidian: return paintObsidian;
    case F::BlackCrystal: return paintBlackCrystal;
    default: return paintWood;
    }
}

void paintRibbon(QPainter *p, const QString &text, const LeaguePalette &pal)
{
    QPainterPath r;
    r.moveTo(-0.64, 0.58);
    r.lineTo(-0.48, 0.74);
    r.lineTo(-0.64, 0.90);
    r.lineTo(0.64, 0.90);
    r.lineTo(0.48, 0.74);
    r.lineTo(0.64, 0.58);
    r.closeSubpath();
    QLinearGradient g(QPointF(0, 0.58), QPointF(0, 0.90));
    g.setColorAt(0, pal.dark.lighter(120));
    g.setColorAt(1, pal.dark.darker(150));
    p->setPen(QPen(pal.accent, 0.02, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->setBrush(g);
    p->drawPath(r);
    drawUnitText(p, QRectF(-0.5, 0.575, 1.0, 0.33), text, 0.27, pal.accent, QFont::Black);
}

} // namespace

QPainterPath starPath(const QPointF &c, int points, double outer, double inner, double rotDeg)
{
    QPainterPath s;
    for (int i = 0; i < points * 2; ++i) {
        const double a = qDegreesToRadians(rotDeg + 180.0 * i / points);
        const double r = (i % 2 == 0) ? outer : inner;
        const QPointF pt = c + QPointF(std::cos(a) * r, std::sin(a) * r);
        if (i == 0) s.moveTo(pt); else s.lineTo(pt);
    }
    s.closeSubpath();
    return s;
}

void paintSparkles(QPainter *p, double phase, int count, double radius, const QColor &color, int seed)
{
    p->save();
    p->setPen(Qt::NoPen);
    for (int i = 0; i < count; ++i) {
        const double a = 2 * M_PI * hash01(seed * 97 + i * 13);
        const double rr = radius * (0.65 + 0.40 * hash01(seed * 31 + i * 7));
        const double tw = std::sin((phase + hash01(i * 17 + seed)) * 2 * M_PI);
        if (tw <= 0.15) continue;
        const QPointF c(std::cos(a) * rr, std::sin(a) * rr);
        QColor col = color;
        col.setAlphaF(qMin(1.0, tw));
        p->setBrush(col);
        p->drawPath(starPath(c, 4, 0.085 * tw, 0.018, -90));
    }
    p->restore();
}

void paintShineSweep(QPainter *p, const QPainterPath &clip, double phase, double strength)
{
    // a diagonal highlight band that crosses the shape during the first 40 % of the loop
    const double t = phase / 0.4;
    if (t < 0 || t > 1) return;
    const QRectF b = clip.boundingRect();
    const double x = b.left() - b.width() * 0.6 + t * b.width() * 2.2;
    QLinearGradient g(QPointF(x - b.width() * 0.25, b.top()), QPointF(x + b.width() * 0.25, b.bottom()));
    QColor c = Qt::white;
    c.setAlphaF(0);
    g.setColorAt(0, c);
    c.setAlphaF(strength);
    g.setColorAt(0.5, c);
    c.setAlphaF(0);
    g.setColorAt(1, c);
    p->save();
    p->setClipPath(clip, Qt::IntersectClip);
    p->fillRect(b, g);
    p->restore();
}

void paintPadlock(QPainter *p, const QPointF &c, double s, const QColor &color)
{
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(color, s * 0.12, Qt::SolidLine, Qt::RoundCap));
    p->setBrush(Qt::NoBrush);
    p->drawArc(QRectF(c.x() - s * 0.28, c.y() - s * 0.62, s * 0.56, s * 0.62), 0, 180 * 16);
    p->drawLine(QPointF(c.x() - s * 0.28, c.y() - s * 0.31), QPointF(c.x() - s * 0.28, c.y() - s * 0.1));
    p->drawLine(QPointF(c.x() + s * 0.28, c.y() - s * 0.31), QPointF(c.x() + s * 0.28, c.y() - s * 0.1));
    p->setPen(Qt::NoPen);
    p->setBrush(color);
    p->drawRoundedRect(QRectF(c.x() - s * 0.42, c.y() - s * 0.12, s * 0.84, s * 0.62), s * 0.1, s * 0.1);
    p->setBrush(QColor(0, 0, 0, 160));
    p->drawEllipse(QPointF(c.x(), c.y() + s * 0.15), s * 0.07, s * 0.07);
    p->restore();
}

void paintEmblem(QPainter *p, const QRectF &r, int leagueIndex, const EmblemOptions &o)
{
    const League &l = Leagues::at(leagueIndex);
    LeaguePalette pal = l.palette;
    if (o.locked) pal = greyPalette(pal);

    const double half = qMin(r.width(), r.height()) / 2.0;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->translate(r.center());
    p->scale(half, half);
    if (o.bob > 0) p->translate(0, -0.04 * o.bob * std::sin(o.phase * 2 * M_PI));
    const double flip = std::cos(o.spin);
    if (std::abs(flip) < 0.999) p->scale(qMax(0.02, std::abs(flip)), 1.0);

    if (o.glow && !o.locked) {
        const double pulse = 0.75 + 0.25 * std::sin(o.phase * 2 * M_PI);
        const double intensity = l.index >= 33 ? 0.55 : 0.32;
        QRadialGradient g(QPointF(0, 0), 1.0);
        QColor c = pal.glow;
        c.setAlphaF(intensity * pulse);
        g.setColorAt(0.0, c);
        c.setAlphaF(intensity * pulse * 0.35);
        g.setColorAt(0.6, c);
        g.setColorAt(1.0, Qt::transparent);
        p->setPen(Qt::NoPen);
        p->setBrush(g);
        p->drawEllipse(QPointF(0, 0), 1.0, 1.0);
    }

    if (o.particles && !o.locked && l.index >= 28) {
        // rising embers behind high-tier emblems
        const int n = 6 + (l.index - 28) / 3;
        p->setPen(Qt::NoPen);
        for (int i = 0; i < n; ++i) {
            const double life = std::fmod(o.phase * (0.8 + hash01(i) * 0.6) + hash01(i * 5 + l.index), 1.0);
            const double x = -0.8 + 1.6 * hash01(i * 11 + l.index) + 0.05 * std::sin((life + i) * 7);
            QColor c = (i % 3) ? pal.glow : pal.accent;
            c.setAlphaF((1.0 - life) * 0.85);
            p->setBrush(c);
            const double rr = 0.012 + 0.018 * hash01(i * 3);
            p->drawEllipse(QPointF(x, 0.85 - life * 1.75), rr, rr);
        }
    }
    const QImage art = renderedEmblem(leagueIndex, o.showNumeral);
    if (!art.isNull()) {
        // 3D-rendered emblem (tools/render/render_art.py); glow, embers and sparkles stay live
        ArtFx fx;
        fx.sheen = o.locked ? -1.0 : o.phase;
        fx.sheenStrength = 0.28;
        fx.grey = o.locked;
        fx.darken = flip < 0 ? 0.5 * std::abs(flip) : 0.0;
        drawArt(p, QRectF(-1.12, -1.12, 2.24, 2.24),
                QStringLiteral("emblem:%1:%2").arg(leagueIndex).arg(o.showNumeral), art, fx);
        if (o.particles && !o.locked && l.index >= 21)
            paintSparkles(p, o.phase, 4 + l.index / 10, 0.92, pal.accent.lighter(130), l.index);
        if (o.locked) paintPadlock(p, QPointF(0, 0.02), 0.5, QColor(0xE2E8F0));
        p->restore();
        return;
    }
    const QPainterPath body = painterFor(l.family)(p, l, pal, o.phase);
    if (flip < 0) {   // back face while flipping: darken
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0, 0, 0, int(120 * std::abs(flip))));
        p->drawPath(body);
    }
    if (!o.locked) paintShineSweep(p, body, o.phase, 0.40);
    if (o.particles && !o.locked && l.index >= 21) paintSparkles(p, o.phase, 4 + l.index / 10, 0.92, pal.accent.lighter(130), l.index);

    if (o.showNumeral && l.numeral > 0) paintRibbon(p, l.roman(), pal);

    if (o.locked) {
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(3, 7, 18, 120));
        p->drawEllipse(QPointF(0, 0), 0.95, 0.95);
        paintPadlock(p, QPointF(0, 0.05), 0.55, QColor(0xCBD5E1));
    }
    p->restore();
}

QPixmap emblemPixmap(int leagueIndex, int size, const EmblemOptions &o, qreal dpr)
{
    QPixmap pm(QSize(size, size) * dpr);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    paintEmblem(&p, QRectF(0, 0, size, size), leagueIndex, o);
    return pm;
}

} // namespace mom::art
