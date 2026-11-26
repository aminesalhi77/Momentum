// src/assets_proc/trophyfx.cpp — see trophyfx.h
#include "trophyfx.h"

#include "achievements.h"
#include "emblem.h"
#include "leagues.h"

#include <QPainterPath>
#include <QRadialGradient>
#include <QtMath>

#include <cmath>

namespace mom::art {

namespace {
// stable pseudo-random 0..1 from an integer (no state, same picture every frame)
double h1(int i) { const double v = std::sin(i * 127.1 + 311.7) * 43758.5453; return v - std::floor(v); }
double h2(int i) { const double v = std::sin(i * 269.5 + 183.3) * 43758.5453; return v - std::floor(v); }
double frac(double x) { return x - std::floor(x); }
QColor withA(QColor c, double a) { c.setAlphaF(qBound(0.0, a, 1.0)); return c; }

void glowDot(QPainter *p, const QPointF &c, double r, const QColor &col, double a)
{
    QRadialGradient g(c, r);
    g.setColorAt(0, withA(col, a));
    g.setColorAt(0.35, withA(col, a * 0.55));
    g.setColorAt(1, withA(col, 0));
    p->setBrush(g);
    p->drawEllipse(c, r, r);
}

void twinkle(QPainter *p, const QPointF &c, double size, const QColor &col, double a)
{
    if (a <= 0.01) return;
    glowDot(p, c, size * 1.6, col, a * 0.6);
    p->setBrush(withA(Qt::white, a));
    p->drawPath(starPath(c, 4, size, size * 0.16, 0));
}
} // namespace

TrophyFxStyle trophyFxStyle(const QString &key)
{
    TrophyFxStyle s;
    if (key.startsWith(QLatin1String("league:"))) {
        const QString k = key.mid(7);
        for (const League &l : Leagues::all()) {
            if (l.key() != k) continue;
            s.glow = l.palette.glow;
            s.spark = l.palette.light;
            s.deep = l.palette.dark;
            switch (l.family) {
            case LeagueFamily::Wood: case LeagueFamily::Bronze:
                s.kind = TrophyFxKind::Warm; s.rarity = 0; break;
            case LeagueFamily::Silver:
                s.kind = TrophyFxKind::Cool; s.rarity = 1; break;
            case LeagueFamily::Gold:
                s.kind = TrophyFxKind::Gold; s.rarity = 2; break;
            case LeagueFamily::Platinum: case LeagueFamily::Diamond:
                s.kind = TrophyFxKind::Prism; s.rarity = 3; break;
            case LeagueFamily::Master: case LeagueFamily::Grandmaster: case LeagueFamily::Elite: case LeagueFamily::Legend:
                s.kind = TrophyFxKind::Royal; s.rarity = 3; break;
            default:
                s.kind = TrophyFxKind::Mythic; s.rarity = 4; break;
            }
            return s;
        }
    } else if (const AchievementDef *a = Achievements::find(key.mid(4))) {
        static const TrophyFxKind kinds[] = {TrophyFxKind::Warm, TrophyFxKind::Cool, TrophyFxKind::Gold, TrophyFxKind::Prism};
        static const QColor glows[] = {QColor(0xF59E0B), QColor(0xCBD5E1), QColor(0xFCD34D), QColor(0x67E8F9)};
        const int t = qBound(0, a->tier, 3);
        s.kind = kinds[t];
        s.glow = glows[t];
        s.spark = glows[t].lighter(130);
        s.deep = glows[t].darker(220);
        s.rarity = t;
    }
    if (!s.glow.isValid()) { s.glow = QColor(0xF59E0B); s.spark = QColor(0xFDE68A); s.deep = QColor(0x78350F); }
    return s;
}

void paintTrophyFxBack(QPainter *p, const QRectF &art, const TrophyFxStyle &s, double t, double intensity)
{
    p->save();
    p->setPen(Qt::NoPen);
    const QPointF c = art.center();
    const double R = qMin(art.width(), art.height()) / 2;
    const double k = 0.55 + 0.45 * intensity;

    // spotlight cone from above, landing on the shelf
    QLinearGradient cone(QPointF(c.x(), art.top() - R * 0.2), QPointF(c.x(), art.bottom()));
    cone.setColorAt(0, withA(Qt::white, 0.16 * k));
    cone.setColorAt(1, withA(Qt::white, 0.0));
    QPolygonF beam;
    beam << QPointF(c.x() - R * 0.16, art.top() - R * 0.2) << QPointF(c.x() + R * 0.16, art.top() - R * 0.2)
         << QPointF(c.x() + R * 0.95, art.bottom()) << QPointF(c.x() - R * 0.95, art.bottom());
    p->setBrush(cone);
    p->drawPolygon(beam);

    // slow rays behind rare trophies
    if (s.rarity >= 3) {
        const int n = s.rarity >= 4 ? 14 : 10;
        const double rot = t * (s.rarity >= 4 ? 9.0 : 6.0);
        for (int i = 0; i < n; ++i) {
            const double a = qDegreesToRadians(rot + i * 360.0 / n);
            const double w = qDegreesToRadians(360.0 / n * 0.22);
            QPainterPath ray;
            ray.moveTo(c);
            ray.lineTo(c + QPointF(std::cos(a - w), std::sin(a - w)) * R * 1.25);
            ray.lineTo(c + QPointF(std::cos(a + w), std::sin(a + w)) * R * 1.25);
            ray.closeSubpath();
            QRadialGradient rg(c, R * 1.25);
            rg.setColorAt(0, withA(s.spark, 0.20 * k));
            rg.setColorAt(1, withA(s.spark, 0.0));
            p->setBrush(rg);
            p->drawPath(ray);
        }
    }

    // halo: a soft pulse in the family colour; the aura of mythic trophies is darker at its core
    const double pulse = 0.75 + 0.25 * std::sin(t * (s.kind == TrophyFxKind::Warm ? 1.6 : 2.2));
    QRadialGradient g(c - QPointF(0, R * 0.08), R * (0.95 + 0.08 * intensity));
    if (s.kind == TrophyFxKind::Mythic) {
        g.setColorAt(0, withA(s.glow, 0.45 * pulse * k));
        g.setColorAt(0.5, withA(s.deep, 0.35 * pulse * k));
        g.setColorAt(1, withA(s.deep, 0.0));
    } else {
        g.setColorAt(0, withA(s.glow, (0.22 + 0.08 * s.rarity) * pulse * k));
        g.setColorAt(1, withA(s.glow, 0.0));
    }
    p->setBrush(g);
    p->drawEllipse(c - QPointF(0, R * 0.08), R * 1.05, R * 1.05);

    // energy aura: flickering tongues around the silhouette (mythic only)
    if (s.kind == TrophyFxKind::Mythic) {
        QPainterPath flame;
        const int n = 48;
        for (int i = 0; i <= n; ++i) {
            const double a = i * 2 * M_PI / n;
            const double wob = 0.10 * std::sin(a * 5 + t * 3.1) + 0.07 * std::sin(a * 9 - t * 4.3) + 0.05 * std::sin(a * 13 + t * 6.0);
            const double up = std::max(0.0, -std::sin(a)) * 0.25;   // taller at the top
            const QPointF q = c + QPointF(std::cos(a) * R * (0.78 + wob), std::sin(a) * R * (0.86 + wob + up));
            if (i == 0) flame.moveTo(q); else flame.lineTo(q);
        }
        QRadialGradient fg(c, R * 1.1);
        fg.setColorAt(0.55, withA(s.glow, 0.0));
        fg.setColorAt(0.8, withA(s.glow, 0.35 * k));
        fg.setColorAt(1, withA(s.spark, 0.0));
        p->setBrush(fg);
        p->drawPath(flame);
    }

    // reflection on the shelf
    QRadialGradient fl(QPointF(c.x(), art.bottom() - R * 0.05), R * 0.7);
    fl.setColorAt(0, withA(s.glow, 0.28 * k));
    fl.setColorAt(1, withA(s.glow, 0.0));
    p->setBrush(fl);
    p->save();
    p->translate(c.x(), art.bottom() - R * 0.05);
    p->scale(1.0, 0.18);
    p->drawEllipse(QPointF(0, 0), R * 0.7, R * 0.7);
    p->restore();
    p->restore();
}

void paintTrophyFxFront(QPainter *p, const QRectF &art, const TrophyFxStyle &s, double t, double intensity)
{
    p->save();
    p->setPen(Qt::NoPen);
    p->setRenderHint(QPainter::Antialiasing);
    const QPointF c = art.center();
    const double R = qMin(art.width(), art.height()) / 2;
    const double k = 0.6 + 0.4 * intensity;

    // dust motes drifting in the spotlight (every trophy)
    for (int i = 0; i < 7 + 2 * s.rarity; ++i) {
        const double ph = frac(t * (0.05 + 0.04 * h1(i)) + h2(i));
        const QPointF q(c.x() + (h1(i + 40) - 0.5) * R * 1.5 + std::sin(t * 0.7 + i) * R * 0.04, art.bottom() - ph * art.height() * 1.05);
        glowDot(p, q, R * 0.022, Qt::white, 0.35 * std::sin(ph * M_PI) * k);
    }

    switch (s.kind) {
    case TrophyFxKind::Warm:   // slow warm sparks floating up
        for (int i = 0; i < 6; ++i) {
            const double ph = frac(t * 0.18 + h1(i));
            const QPointF q(c.x() + (h2(i) - 0.5) * R * 1.2, c.y() + R * 0.6 - ph * R * 1.6);
            glowDot(p, q, R * 0.05, s.spark, 0.55 * std::sin(ph * M_PI) * k);
        }
        break;
    case TrophyFxKind::Cool: { // a cool glint that travels round the rim
        const double a = t * 1.3;
        const QPointF q = c + QPointF(std::cos(a) * R * 0.62, std::sin(a) * R * 0.75 - R * 0.1);
        twinkle(p, q, R * 0.09, s.spark, 0.75 * (0.5 + 0.5 * std::sin(t * 2.6)) * k);
        for (int i = 0; i < 4; ++i) {
            const double ph = frac(t * 0.4 + h1(i + 5));
            twinkle(p, c + QPointF((h1(i) - 0.5) * R * 1.1, (h2(i) - 0.65) * R * 1.2), R * 0.06, s.spark, std::sin(ph * M_PI) * 0.8 * k);
        }
        break;
    }
    case TrophyFxKind::Gold:   // embers rising + star twinkles
        for (int i = 0; i < 14; ++i) {
            const double ph = frac(t * (0.22 + 0.12 * h1(i)) + h2(i));
            const QPointF q(c.x() + (h1(i + 9) - 0.5) * R * 1.3 + std::sin(t * 2 + i) * R * 0.05, c.y() + R * 0.7 - ph * R * 1.9);
            glowDot(p, q, R * (0.03 + 0.02 * h2(i + 3)), QColor(0xFFB547), 0.85 * std::sin(ph * M_PI) * k);
        }
        for (int i = 0; i < 5; ++i) {
            const double ph = frac(t * 0.55 + h1(i + 20));
            twinkle(p, c + QPointF((h1(i + 30) - 0.5) * R * 1.0, (h2(i + 30) - 0.7) * R * 1.0), R * 0.08, s.spark,
                    std::pow(std::sin(ph * M_PI), 3) * k);
        }
        break;
    case TrophyFxKind::Prism:  // rainbow sparkles (gems catching light)
        for (int i = 0; i < 10; ++i) {
            const double ph = frac(t * 0.6 + h1(i + 11));
            QColor col = QColor::fromHsvF(frac(t * 0.08 + i * 0.13), 0.55, 1.0);
            twinkle(p, c + QPointF((h1(i + 60) - 0.5) * R * 1.3, (h2(i + 60) - 0.6) * R * 1.4), R * (0.06 + 0.05 * h1(i)), col,
                    std::pow(std::sin(ph * M_PI), 4) * k);
        }
        break;
    case TrophyFxKind::Royal:  // sparks orbiting on a tilted ring, nearer ones brighter
    case TrophyFxKind::Mythic:
        for (int i = 0; i < (s.kind == TrophyFxKind::Mythic ? 16 : 10); ++i) {
            const double a = t * (0.9 + 0.2 * h1(i)) + i * 2 * M_PI / 10.0;
            const double depth = std::sin(a);
            const QPointF q = c + QPointF(std::cos(a) * R * 0.92, depth * R * 0.22 - R * 0.05 + (h2(i) - 0.5) * R * 0.3);
            glowDot(p, q, R * (0.035 + 0.02 * (depth + 1)), s.kind == TrophyFxKind::Mythic ? s.glow.lighter(140) : s.spark,
                    (0.35 + 0.45 * (depth + 1) / 2) * k);
        }
        if (s.kind == TrophyFxKind::Mythic) {
            for (int i = 0; i < 8; ++i) {
                const double ph = frac(t * 0.35 + h1(i + 70));
                const QPointF q(c.x() + (h1(i + 80) - 0.5) * R * 1.2, c.y() + R * 0.5 - ph * R * 1.8);
                glowDot(p, q, R * 0.04, s.glow, 0.7 * std::sin(ph * M_PI) * k);
            }
        }
        break;
    }
    // gems: a sharp twinkle near the crown of the trophy on a slow, irregular beat
    const double beat = std::pow(std::max(0.0, std::sin(t * 1.7 + 1.3) * std::sin(t * 0.63)), 6);
    twinkle(p, c + QPointF(R * 0.12, -R * 0.42), R * 0.12, s.spark, beat * (0.6 + 0.1 * s.rarity));
    p->restore();
}

void paintTrophyProgressRing(QPainter *p, const QRectF &art, double progress, const QColor &color)
{
    if (progress < 0) return;
    p->save();
    const double R = qMin(art.width(), art.height()) / 2 * 0.98;
    const QRectF ring(art.center().x() - R, art.center().y() - R, 2 * R, 2 * R);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(withA(color, 0.18), qMax(2.0, R * 0.05), Qt::SolidLine, Qt::RoundCap));
    p->drawEllipse(ring);
    p->setPen(QPen(withA(color, 0.85), qMax(2.0, R * 0.05), Qt::SolidLine, Qt::RoundCap));
    p->drawArc(ring, 90 * 16, -int(qBound(0.0, progress, 1.0) * 360 * 16));
    p->restore();
}

void paintTrophyUnlockBurst(QPainter *p, const QPointF &c, double size, const TrophyFxStyle &s, double k)
{
    if (k <= 0 || k >= 1.6) return;
    p->save();
    p->setPen(Qt::NoPen);
    // light floods in from behind the trophy, then settles
    const double flood = k < 0.25 ? k / 0.25 : std::max(0.0, 1.0 - (k - 0.25) / 0.9);
    QRadialGradient g(c, size * (0.6 + 1.6 * std::min(1.0, k)));
    g.setColorAt(0, withA(Qt::white, 0.85 * flood));
    g.setColorAt(0.25, withA(s.spark, 0.55 * flood));
    g.setColorAt(1, withA(s.glow, 0.0));
    p->setBrush(g);
    p->drawEllipse(c, size * 2.4, size * 2.4);
    // shockwave ring(s)
    for (int i = 0; i < 2; ++i) {
        const double kk = k - i * 0.18;
        if (kk <= 0 || kk >= 1) continue;
        const double r = size * (0.3 + 1.9 * kk);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(withA(i ? s.glow : Qt::white, 0.7 * (1 - kk)), size * 0.05 * (1 - kk) + 1.0));
        p->drawEllipse(c, r, r * 0.92);
    }
    p->restore();
}

} // namespace mom::art
