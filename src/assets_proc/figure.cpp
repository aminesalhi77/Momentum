// src/assets_proc/figure.cpp — anatomical figure, see figure.h.
#include "figure.h"

#include <QtMath>
#include <algorithm>
#include <cmath>
#include <vector>

namespace mom::art {

QPointF Projector::pt(const RigVec3 &w, double *depth) const
{
    float sx, sy, d;
    rig_project_point(w, view, &sx, &sy, &d);
    if (depth) *depth = d;
    return origin + QPointF(sx * scale, -sy * scale);
}

double Projector::depth(const RigVec3 &w) const
{
    double d;
    pt(w, &d);
    return d;
}

QPainterPath smoothClosed(const QVector<QPointF> &p, double tension)
{
    QPainterPath path;
    const int n = int(p.size());
    if (n < 3) {
        if (n > 0) path.addEllipse(p[0], 1, 1);
        return path;
    }
    path.moveTo(p[0]);
    for (int i = 0; i < n; ++i) {
        const QPointF &p0 = p[(i - 1 + n) % n], &p1 = p[i], &p2 = p[(i + 1) % n], &p3 = p[(i + 2) % n];
        const QPointF c1 = p1 + (p2 - p0) * (tension / 6.0);
        const QPointF c2 = p2 - (p3 - p1) * (tension / 6.0);
        path.cubicTo(c1, c2, p2);
    }
    path.closeSubpath();
    return path;
}

namespace {

// ---------------------------------------------------------------- small maths

RigVec3 v3(double x, double y, double z) { return RigVec3{float(x), float(y), float(z)}; }
RigVec3 add(RigVec3 a, RigVec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
RigVec3 sub(RigVec3 a, RigVec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
RigVec3 mul(RigVec3 a, double k) { return v3(a.x * k, a.y * k, a.z * k); }
RigVec3 dirDeg(double deg) { const double a = qDegreesToRadians(deg); return v3(std::cos(a), std::sin(a), 0); }
double len(QPointF p) { return std::hypot(p.x(), p.y()); }
QPointF unit(QPointF p) { const double l = len(p); return l > 1e-9 ? p / l : QPointF(1, 0); }
QPointF perp(QPointF p) { return QPointF(-p.y(), p.x()); }
double dot(QPointF a, QPointF b) { return a.x() * b.x() + a.y() * b.y(); }

const QPointF kToLight = unit(QPointF(-0.55, -0.83));   // key light from the upper left

QColor withAlpha(QColor c, double a) { c.setAlphaF(qBound(0.0, a, 1.0)); return c; }
QColor mixc(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

// ---------------------------------------------------------------- muscle profiles

struct Prof { double t, w; };
using Profile = std::vector<Prof>;

double sample(const Profile &P, double t)
{
    if (t <= P.front().t) return P.front().w;
    for (size_t i = 1; i < P.size(); ++i) {
        if (t <= P[i].t) {
            const double k = (t - P[i - 1].t) / (P[i].t - P[i - 1].t);
            const double s = k * k * (3 - 2 * k);                       // smoothstep between keys
            return P[i - 1].w + (P[i].w - P[i - 1].w) * s;
        }
    }
    return P.back().w;
}

Profile scaled(Profile p, double k) { for (auto &x : p) x.w *= k; return p; }

struct LimbProfiles { Profile ant, post, lat, med; };

// k = muscle factor (0.9 … 1.16), w = overall width scale (height + body fat)
LimbProfiles upperArm(double k, double w)
{
    return {scaled({{0, .047}, {.30, .048 * k}, {.55, .052 * k}, {.82, .038}, {1, .033}}, w),
            scaled({{0, .054}, {.28, .057 * k}, {.55, .047 * k}, {.85, .037}, {1, .034}}, w),
            scaled({{0, .064 * k}, {.20, .061 * k}, {.45, .046 * k}, {.80, .038}, {1, .034}}, w),
            scaled({{0, .044}, {.40, .047 * k}, {.80, .037}, {1, .033}}, w)};
}
LimbProfiles foreArm(double k, double w)
{
    return {scaled({{0, .040}, {.22, .047 * k}, {.55, .036}, {.85, .027}, {1, .025}}, w),
            scaled({{0, .037}, {.25, .041 * k}, {.60, .032}, {1, .025}}, w),
            scaled({{0, .042}, {.20, .048 * k}, {.60, .033}, {1, .026}}, w),
            scaled({{0, .036}, {.30, .040}, {1, .025}}, w)};
}
LimbProfiles thigh(double k, double w)
{
    return {scaled({{0, .078}, {.30, .086 * k}, {.70, .070 * k}, {.90, .056}, {1, .050}}, w),
            scaled({{0, .090}, {.18, .087}, {.50, .074 * k}, {.85, .056}, {1, .051}}, w),
            scaled({{0, .094}, {.25, .085 * k}, {.70, .066}, {1, .051}}, w),
            scaled({{0, .064}, {.25, .070}, {.65, .058}, {.86, .057 * k}, {1, .049}}, w)};
}
LimbProfiles shin(double k, double w)
{
    return {scaled({{0, .048}, {.25, .046}, {.80, .032}, {1, .029}}, w),
            scaled({{0, .050}, {.26, .066 * k}, {.55, .046}, {.85, .032}, {1, .030}}, w),
            scaled({{0, .049}, {.28, .058 * k}, {.70, .036}, {1, .030}}, w),
            scaled({{0, .048}, {.24, .060 * k}, {.70, .036}, {1, .030}}, w)};
}

// A bone projected to screen with the profile for each side of its axis.
struct Limb {
    QPointF A, B, u, n;
    double L = 0, px = 1;
    Profile sa, sb;           // +n side, -n side
    int antSide = 1;          // which side (+1 = sa, -1 = sb) is anterior; 0 in front view
    bool degenerate = false;

    QPointF at(double t, double s) const
    {
        const double w = s >= 0 ? sample(sa, t) * s : sample(sb, t) * s;
        return A + u * (t * L) + n * (w * px);
    }
    double halfWidthPx(double t) const { return 0.5 * (sample(sa, t) + sample(sb, t)) * px; }
};

Limb makeLimb(const Projector &pr, RigVec3 a, RigVec3 b, const LimbProfiles &P, QPointF fwd2, QPointF up2, QPointF out2)
{
    Limb g;
    g.A = pr.pt(a);
    g.B = pr.pt(b);
    g.px = pr.scale;
    const QPointF d = g.B - g.A;
    g.L = len(d);
    g.u = unit(d);
    g.n = perp(g.u);
    g.degenerate = g.L < 0.025 * pr.scale;
    if (pr.view == RIG_VIEW_SIDE) {
        double s = dot(g.n, fwd2);
        if (std::abs(s) < 0.30) s = dot(g.n, up2);
        g.antSide = s >= 0 ? 1 : -1;
        g.sa = g.antSide > 0 ? P.ant : P.post;
        g.sb = g.antSide > 0 ? P.post : P.ant;
    } else {
        const bool latOnN = dot(g.n, out2) >= 0;
        g.antSide = 0;
        g.sa = latOnN ? P.lat : P.med;
        g.sb = latOnN ? P.med : P.lat;
    }
    return g;
}

QPainterPath limbPath(const Limb &g, double t0 = 0.0, double t1 = 1.0, bool capStart = true, bool capEnd = true)
{
    if (g.degenerate) {
        QPainterPath e;
        const double r = qMax(sample(g.sa, 0.5), sample(g.sb, 0.5)) * g.px;
        e.addEllipse((g.A + g.B) / 2, r, r);
        return e;
    }
    QVector<QPointF> pts;
    const int N = 9;
    if (capStart) {
        const double w = qMin(sample(g.sa, t0), sample(g.sb, t0)) * g.px;
        pts << g.A + g.u * (t0 * g.L - w * 0.62) + g.n * ((sample(g.sa, t0) - sample(g.sb, t0)) * 0.5 * g.px);
    }
    for (int i = 0; i <= N; ++i) pts << g.at(t0 + (t1 - t0) * i / N, 1.0);
    if (capEnd) {
        const double w = qMin(sample(g.sa, t1), sample(g.sb, t1)) * g.px;
        pts << g.A + g.u * (t1 * g.L + w * 0.62) + g.n * ((sample(g.sa, t1) - sample(g.sb, t1)) * 0.5 * g.px);
    }
    for (int i = N; i >= 0; --i) pts << g.at(t0 + (t1 - t0) * i / N, -1.0);
    return smoothClosed(pts, 0.9);
}

// Region of a limb between t0..t1 and sides s0..s1 (lens-shaped ends when `lens`).
QPainterPath limbBand(const Limb &g, double t0, double t1, double s0, double s1, bool lens)
{
    QVector<QPointF> pts;
    const int N = 10;
    for (int i = 0; i <= N; ++i) {
        const double tau = double(i) / N, t = t0 + (t1 - t0) * tau;
        const double shrink = lens ? std::sin(M_PI * tau) : 1.0;
        const double mid = (s0 + s1) / 2;
        pts << g.at(t, mid + (s1 - mid) * (lens ? 0.25 + 0.75 * shrink : 1.0));
    }
    for (int i = N; i >= 0; --i) {
        const double tau = double(i) / N, t = t0 + (t1 - t0) * tau;
        const double shrink = lens ? std::sin(M_PI * tau) : 1.0;
        const double mid = (s0 + s1) / 2;
        pts << g.at(t, mid + (s0 - mid) * (lens ? 0.25 + 0.75 * shrink : 1.0));
    }
    return smoothClosed(pts, 1.0);
}

// Three-tone cylindrical shading + rim light on the shadow side + soft contact edge.
void shadePath(QPainter *p, const QPainterPath &path, QPointF mid, QPointF across, double halfW,
               const QColor &base, const FigureStyle &st, double edgeAlpha = 0.16)
{
    const double s = dot(across, kToLight) >= 0 ? 1.0 : -1.0;
    const QPointF lit = mid + across * (halfW * s), dark = mid - across * (halfW * s);
    QLinearGradient g(lit, dark);
    g.setColorAt(0.00, base.lighter(124));
    g.setColorAt(0.30, base.lighter(108));
    g.setColorAt(0.62, base);
    g.setColorAt(0.88, base.darker(128));
    g.setColorAt(1.00, base.darker(150));
    p->fillPath(path, g);
    if (st.rimStrength > 0) {
        QLinearGradient r(dark, dark + (lit - dark) * 0.22);
        r.setColorAt(0, withAlpha(st.rim, st.rimStrength));
        r.setColorAt(1, withAlpha(st.rim, 0.0));
        p->fillPath(path, r);
    }
    p->setPen(QPen(QColor(4, 8, 16, int(255 * edgeAlpha)), 1.0));
    p->setBrush(Qt::NoBrush);
    p->drawPath(path);
}

void fillMuscle(QPainter *p, const QPainterPath &region, const QPainterPath &clip, bool primary, double pulse, double alphaK = 1.0)
{
    p->save();
    p->setClipPath(clip, Qt::IntersectClip);
    const QRectF b = region.boundingRect();
    QLinearGradient g(b.topLeft(), b.bottomRight());
    if (primary) {
        g.setColorAt(0, withAlpha(QColor(0xFF5A36), 0.88 * pulse * alphaK));
        g.setColorAt(1, withAlpha(QColor(0xE11D48), 0.80 * pulse * alphaK));
    } else {
        g.setColorAt(0, withAlpha(QColor(0xFBBF24), 0.55 * pulse * alphaK));
        g.setColorAt(1, withAlpha(QColor(0xF59E0B), 0.45 * pulse * alphaK));
    }
    p->fillPath(region, g);
    // fibre striations for the anatomical look
    p->setClipPath(region, Qt::IntersectClip);
    p->setPen(QPen(withAlpha(QColor(0x7F1D1D), 0.22 * alphaK), 0.8));
    const QPointF c = b.center();
    const double R = qMax(b.width(), b.height());
    for (double k = -R; k <= R; k += 3.2) p->drawLine(c + QPointF(k, -R), c + QPointF(k + R * 0.35, R));
    p->restore();
}

// ---------------------------------------------------------------- torso

struct Torso {
    QPointF pelvis, up;         // up = pelvis → neck, in px
    QPointF across;             // px per metre; side view: forward, front view: character's left
    bool side = true;
    Profile front, back, half;
    QPointF at(double u, double s) const
    {
        const QPointF base = pelvis + up * u;
        double v;
        if (side) {
            const double f = sample(front, u), b = -sample(back, u);
            v = b + (f - b) * (s + 1) / 2;
        } else {
            v = s * sample(half, u);
        }
        return base + across * v;
    }
    QPainterPath region(double u0, double u1, double s0, double s1, int N = 10) const
    {
        QVector<QPointF> pts;
        for (int i = 0; i <= N; ++i) pts << at(u0 + (u1 - u0) * i / N, s1);
        for (int i = N; i >= 0; --i) pts << at(u0 + (u1 - u0) * i / N, s0);
        return smoothClosed(pts, 0.9);
    }
};

// ---------------------------------------------------------------- head pieces (metres, y up)

QPainterPath frontHeadShape(double fat)
{
    const double j = 1.0 + 0.08 * fat;
    QVector<QPointF> r{{0, .125}, {.048, .119}, {.074, .098}, {.084, .062}, {.085, .028}, {.082 * j, -.005},
                       {.077 * j, -.035}, {.068 * j, -.065}, {.052 * j, -.090}, {.030, -.106}, {0, -.112}};
    QVector<QPointF> pts;
    for (const QPointF &q : r) pts << q;
    for (int i = int(r.size()) - 2; i >= 1; --i) pts << QPointF(-r[i].x(), r[i].y());
    return smoothClosed(pts, 0.85);
}

QPainterPath sideHeadShape(double fat)
{
    const double j = 1.0 + 0.10 * fat;
    const QVector<QPointF> pts{{-.098, .030}, {-.092, .075}, {-.065, .112}, {-.020, .128}, {.030, .124},
                               {.068, .104}, {.088, .070}, {.094, .036}, {.091, .019}, {.085, .009},
                               {.091, -.004}, {.104, -.024}, {.095, -.032}, {.096, -.044}, {.092, -.056},
                               {.087, -.068}, {.091, -.084}, {.080 * j, -.103}, {.050 * j, -.110},
                               {.004, -.094}, {-.030, -.070}, {-.075, -.036}, {-.096, .000}};
    return smoothClosed(pts, 0.8);
}

QPainterPath hairPathFront(int style, double t)
{
    // t = small idle sway for long hair
    auto mirror = [](const QVector<QPointF> &right) {
        QVector<QPointF> pts = right;
        for (int i = int(right.size()) - 1; i >= 0; --i)
            if (std::abs(right[i].x()) > 1e-6) pts << QPointF(-right[i].x(), right[i].y());
        return pts;
    };
    switch (style) {
    case 1: return smoothClosed(mirror({{0, .131}, {.044, .126}, {.072, .104}, {.084, .066}, {.083, .034},
                                         {.071, .046}, {.050, .060}, {0, .066}}), 0.9);
    case 2: return smoothClosed(mirror({{0, .146}, {.050, .140}, {.080, .114}, {.090, .070}, {.087, .030},
                                         {.074, .052}, {.056, .066}, {.030, .070}, {.012, .064}, {0, .068}}), 0.9);
    case 3: return smoothClosed({{-.086, .030}, {-.090, .086}, {-.068, .132}, {-.022, .170}, {.034, .182},
                                 {.078, .156}, {.094, .104}, {.088, .030}, {.074, .054}, {.040, .080},
                                 {.005, .086}, {-.035, .078}, {-.072, .052}}, 0.9);
    case 4: return smoothClosed({{-.088, .028}, {-.090, .090}, {-.060, .136}, {-.028, .148}, {.030, .146},
                                 {.072, .126}, {.091, .086}, {.088, .022}, {.072, .040}, {.050, .052},
                                 {.020, .070}, {-.030, .082}, {-.032, .060}, {-.060, .058}, {-.078, .046}}, 0.9);
    case 5: {
        QPainterPath cloud;
        cloud.addEllipse(QPointF(0, .085), .080, .062);
        for (int i = 0; i <= 12; ++i) {
            const double a = M_PI * (1.0 - i / 12.0) * 1.18 - 0.09 * M_PI;
            QPainterPath curl;
            curl.addEllipse(QPointF(std::cos(a) * .088, .040 + std::sin(a) * .096), .030, .028);
            cloud = cloud.united(curl);
        }
        QPainterPath face;
        face.addEllipse(QPointF(0, .010), .070, .062);
        return cloud.subtracted(face);
    }
    case 6: return smoothClosed({{-.096, -.120 + t}, {-.098, .020}, {-.092, .098}, {-.056, .140}, {.000, .150},
                                 {.056, .140}, {.092, .098}, {.098, .020}, {.096, -.120 - t}, {.078, -.100},
                                 {.080, .010}, {.066, .062}, {.030, .076}, {-.020, .074}, {-.064, .060},
                                 {-.080, .010}, {-.078, -.100}}, 0.85);
    case 7: {
        QPainterPath cap = smoothClosed(mirror({{0, .136}, {.046, .130}, {.076, .108}, {.086, .066}, {.084, .030},
                                                 {.070, .052}, {.040, .066}, {0, .068}}), 0.9);
        QPainterPath bun;
        bun.addEllipse(QPointF(0, .160), .030, .026);
        return cap.united(bun);
    }
    default: return {};
    }
}

QPainterPath hairPathSide(int style)
{
    switch (style) {
    case 1: return smoothClosed({{.078, .080}, {.050, .114}, {.000, .134}, {-.055, .120}, {-.096, .080},
                                 {-.104, .020}, {-.090, .004}, {-.080, .050}, {-.040, .100}, {.020, .108}, {.060, .090}}, 0.9);
    case 2: return smoothClosed({{.084, .078}, {.060, .126}, {.000, .146}, {-.060, .132}, {-.102, .086},
                                 {-.108, .012}, {-.090, .000}, {-.080, .050}, {-.040, .100}, {.020, .106}, {.070, .086}}, 0.9);
    case 3: return smoothClosed({{.094, .086}, {.098, .146}, {.050, .178}, {-.010, .164}, {-.070, .136},
                                 {-.106, .080}, {-.106, .010}, {-.090, .000}, {-.080, .050}, {-.030, .104}, {.050, .110}, {.084, .084}}, 0.9);
    case 4: return smoothClosed({{.092, .060}, {.080, .124}, {.010, .150}, {-.060, .136}, {-.104, .086},
                                 {-.108, .010}, {-.090, .000}, {-.080, .050}, {-.040, .100}, {.040, .108}, {.076, .070}}, 0.9);
    case 5: {
        QPainterPath cloud;
        cloud.addEllipse(QPointF(-.02, .07), .08, .06);
        for (int i = 0; i <= 10; ++i) {
            const double a = M_PI * 0.15 + M_PI * 0.95 * i / 10.0;
            QPainterPath curl;
            curl.addEllipse(QPointF(std::cos(a) * .095 - .008, .035 + std::sin(a) * .098), .030, .028);
            cloud = cloud.united(curl);
        }
        return cloud;
    }
    case 6: return smoothClosed({{.086, .074}, {.060, .132}, {.000, .150}, {-.066, .134}, {-.106, .080},
                                 {-.118, -.020}, {-.110, -.200}, {-.080, -.210}, {-.070, -.040}, {-.060, .040},
                                 {-.020, .100}, {.050, .106}}, 0.85);
    case 7: {
        QPainterPath bun;
        bun.addEllipse(QPointF(-.070, .132), .034, .030);
        return hairPathSide(1).united(bun);
    }
    default: return {};
    }
}

QPainterPath beardPathFront(int style)
{
    switch (style) {
    case 1:
    case 2:
    case 3: {
        const double drop = style == 3 ? .030 : style == 2 ? .010 : .0;
        const double w = style == 3 ? 1.06 : 1.0;
        QVector<QPointF> outer{{.080 * w, -.002}, {.078 * w, -.036}, {.068 * w, -.068 - drop * .5},
                               {.050 * w, -.096 - drop}, {.026, -.112 - drop}, {0, -.118 - drop}};
        QVector<QPointF> pts = outer;
        for (int i = int(outer.size()) - 2; i >= 0; --i) pts << QPointF(-outer[i].x(), outer[i].y());
        // inner edge: cheek line up to the moustache
        pts << QPointF(-.064, -.016) << QPointF(-.040, -.034) << QPointF(-.020, -.040) << QPointF(0, -.037)
            << QPointF(.020, -.040) << QPointF(.040, -.034) << QPointF(.064, -.016);
        QPainterPath b = smoothClosed(pts, 0.85);
        if (style >= 2) {
            QPainterPath mouth;
            mouth.addEllipse(QPointF(0, -.056), .019, .0075);
            b = b.subtracted(mouth);
        }
        return b;
    }
    case 4: {
        QPainterPath g = smoothClosed({{-.024, -.062}, {-.026, -.088}, {-.014, -.112}, {0, -.118},
                                       {.014, -.112}, {.026, -.088}, {.024, -.062}, {0, -.066}}, 0.85);
        return g.united(smoothClosed({{-.030, -.050}, {-.014, -.040}, {0, -.042}, {.014, -.040}, {.030, -.050},
                                      {.014, -.047}, {0, -.048}, {-.014, -.047}}, 0.9));
    }
    case 5: return smoothClosed({{-.032, -.052}, {-.016, -.039}, {0, -.041}, {.016, -.039}, {.032, -.052},
                                 {.016, -.048}, {0, -.049}, {-.016, -.048}}, 0.9);
    default: return {};
    }
}

QPainterPath beardPathSide(int style)
{
    switch (style) {
    case 1:
    case 2:
    case 3: {
        const double drop = style == 3 ? .028 : style == 2 ? .010 : .0;
        return smoothClosed({{-.004, -.012}, {.010, -.050}, {.040, -.084}, {.075, -.100 - drop}, {.094, -.090 - drop},
                             {.096, -.066}, {.092, -.058}, {.090, -.050}, {.097, -.040}, {.088, -.036},
                             {.060, -.050}, {.040, -.030}, {.014, -.006}}, 0.85);
    }
    case 4: return smoothClosed({{.070, -.064}, {.092, -.062}, {.095, -.092}, {.080, -.108}, {.066, -.090}}, 0.9);
    case 5: return smoothClosed({{.074, -.040}, {.098, -.038}, {.096, -.048}, {.078, -.050}}, 0.9);
    default: return {};
    }
}

void paintStrands(QPainter *p, const QPainterPath &region, const QColor &hair, double scaleM)
{
    // fine strand texture: thin lighter and darker strokes following a soft wave
    p->save();
    p->setClipPath(region, Qt::IntersectClip);
    const QRectF b = region.boundingRect();
    for (int i = 0; i < 26; ++i) {
        const double x = b.left() + b.width() * (i + 0.5) / 26.0;
        QPainterPath s;
        s.moveTo(x, b.top());
        s.cubicTo(x + b.width() * 0.04, b.top() + b.height() * 0.35, x - b.width() * 0.05, b.top() + b.height() * 0.7,
                  x + b.width() * 0.02, b.bottom());
        p->setPen(QPen(withAlpha(i % 2 ? hair.lighter(150) : hair.darker(150), 0.30), scaleM * 0.0016));
        p->drawPath(s);
    }
    p->restore();
}

void paintHairRegion(QPainter *p, const QPainterPath &region, const QColor &hair, double scaleM)
{
    if (region.isEmpty()) return;
    const QRectF b = region.boundingRect();
    QLinearGradient g(QPointF(b.left(), b.bottom()), QPointF(b.right(), b.top()));
    g.setColorAt(0, hair.darker(130));
    g.setColorAt(0.55, hair);
    g.setColorAt(1, hair.lighter(135));
    p->fillPath(region, g);
    paintStrands(p, region, hair, scaleM);
    // glossy band
    p->save();
    p->setClipPath(region, Qt::IntersectClip);
    QLinearGradient sheen(QPointF(b.left(), b.top() + b.height() * 0.15), QPointF(b.left(), b.top() + b.height() * 0.45));
    sheen.setColorAt(0, withAlpha(Qt::white, 0.0));
    sheen.setColorAt(0.5, withAlpha(Qt::white, 0.16));
    sheen.setColorAt(1, withAlpha(Qt::white, 0.0));
    p->fillRect(b, sheen);
    p->restore();
}

void paintFaceFront(QPainter *p, const FigureStyle &st, const QColor &skin)
{
    const QColor ink(0x1B120E);
    // eye sockets + cheek contour
    for (int s : {-1, 1}) {
        QRadialGradient sock(QPointF(s * .030, .010), .026);
        sock.setColorAt(0, withAlpha(skin.darker(140), 0.32));
        sock.setColorAt(1, withAlpha(skin.darker(140), 0.0));
        p->setPen(Qt::NoPen);
        p->setBrush(sock);
        p->drawEllipse(QPointF(s * .030, .010), .026, .022);
        QRadialGradient cheek(QPointF(s * .060, -.040), .040);
        cheek.setColorAt(0, withAlpha(skin.darker(125), 0.25));
        cheek.setColorAt(1, withAlpha(skin.darker(125), 0.0));
        p->setBrush(cheek);
        p->drawEllipse(QPointF(s * .060, -.040), .040, .040);
    }
    // eyes
    const double h = .0060 * qBound(0.0, st.blink, 1.0);
    for (int s : {-1, 1}) {
        const QPointF e(s * .030, .008);
        const double a = .0128;
        QPainterPath upper;
        upper.moveTo(e.x() - a * s, e.y());
        upper.cubicTo(e.x() - a * 0.4 * s, e.y() + h * 1.7, e.x() + a * 0.5 * s, e.y() + h * 1.6, e.x() + a * s, e.y() + h * 0.35 + .0006);
        QPainterPath eye = upper;
        eye.cubicTo(e.x() + a * 0.5 * s, e.y() - h * 1.15, e.x() - a * 0.5 * s, e.y() - h * 1.05, e.x() - a * s, e.y());
        if (h > .0008) {
            p->fillPath(eye, QColor(0xEFE9E1));
            p->save();
            p->setClipPath(eye);
            QRadialGradient iris(e + QPointF(0, .0006), .0062);
            iris.setColorAt(0, st.eye.lighter(150));
            iris.setColorAt(0.65, st.eye);
            iris.setColorAt(1, st.eye.darker(180));
            p->setPen(Qt::NoPen);
            p->setBrush(iris);
            p->drawEllipse(e + QPointF(0, .0006), .0060, .0060);
            p->setBrush(QColor(0x0B0B0F));
            p->drawEllipse(e + QPointF(0, .0006), .0026, .0026);
            p->setBrush(withAlpha(Qt::white, 0.9));
            p->drawEllipse(e + QPointF(.0018, .0026), .0012, .0012);
            // lid shadow
            QLinearGradient lid(QPointF(0, e.y() + h * 1.6), QPointF(0, e.y()));
            lid.setColorAt(0, withAlpha(skin.darker(160), 0.55));
            lid.setColorAt(1, withAlpha(skin.darker(160), 0.0));
            p->fillRect(QRectF(e.x() - .02, e.y() - .01, .04, .02), lid);
            p->restore();
        }
        p->setPen(QPen(ink, .0020, Qt::SolidLine, Qt::RoundCap));
        p->setBrush(Qt::NoBrush);
        p->drawPath(upper);
        // crease
        p->setPen(QPen(withAlpha(skin.darker(150), 0.5), .0012, Qt::SolidLine, Qt::RoundCap));
        QPainterPath crease;
        crease.moveTo(e.x() - a * 0.8 * s, e.y() + .0062);
        crease.quadTo(e.x(), e.y() + .0102, e.x() + a * 0.9 * s, e.y() + .0060);
        p->drawPath(crease);
        // brow
        QPainterPath brow;
        brow.moveTo(s * .012, .0235);
        brow.cubicTo(s * .022, .0315, s * .036, .0330, s * .048, .0262);
        brow.cubicTo(s * .036, .0298, s * .022, .0280, s * .012, .0185);
        brow.closeSubpath();
        p->setPen(Qt::NoPen);
        p->setBrush(st.hair.darker(115));
        p->drawPath(brow);
    }
    // nose: bridge highlight, tip, nostril wings
    p->setPen(QPen(withAlpha(Qt::white, 0.18), .0030, Qt::SolidLine, Qt::RoundCap));
    p->drawLine(QPointF(-.002, .010), QPointF(-.002, -.018));
    QRadialGradient side(QPointF(.010, -.012), .016);
    side.setColorAt(0, withAlpha(skin.darker(140), 0.35));
    side.setColorAt(1, withAlpha(skin.darker(140), 0.0));
    p->setPen(Qt::NoPen);
    p->setBrush(side);
    p->drawEllipse(QPointF(.010, -.012), .016, .022);
    QPainterPath tip;
    tip.moveTo(-.012, -.027);
    tip.cubicTo(-.008, -.033, .008, -.033, .012, -.027);
    p->setPen(QPen(withAlpha(skin.darker(165), 0.75), .0022, Qt::SolidLine, Qt::RoundCap));
    p->setBrush(Qt::NoBrush);
    p->drawPath(tip);
    p->setPen(QPen(withAlpha(skin.darker(150), 0.5), .0016, Qt::SolidLine, Qt::RoundCap));
    p->drawArc(QRectF(-.016, -.032, .010, .010), 90 * 16, 120 * 16);
    p->drawArc(QRectF(.006, -.032, .010, .010), 330 * 16, 120 * 16);
    // mouth
    const double sm = qBound(-0.5, st.smile, 1.0);
    const QColor lip = mixc(skin.darker(118), QColor(0xB4534B), 0.35);
    QPainterPath lower;
    lower.moveTo(-.016, -.0555 + sm * .002);
    lower.cubicTo(-.008, -.0635, .008, -.0635, .016, -.0555 + sm * .002);
    lower.cubicTo(.006, -.0570, -.006, -.0570, -.016, -.0555 + sm * .002);
    p->setPen(Qt::NoPen);
    p->setBrush(withAlpha(lip.lighter(108), 0.8));
    p->drawPath(lower);
    QPainterPath line;
    line.moveTo(-.019, -.0545 + sm * .003);
    line.cubicTo(-.008, -.0575 - sm * .002, .008, -.0575 - sm * .002, .019, -.0545 + sm * .003);
    p->setPen(QPen(withAlpha(lip.darker(170), 0.9), .0020, Qt::SolidLine, Qt::RoundCap));
    p->drawPath(line);
    QPainterPath upperLip;
    upperLip.moveTo(-.017, -.0548);
    upperLip.cubicTo(-.010, -.0505, -.004, -.0500, 0, -.0512);
    upperLip.cubicTo(.004, -.0500, .010, -.0505, .017, -.0548);
    p->setPen(QPen(withAlpha(lip.darker(130), 0.45), .0014));
    p->drawPath(upperLip);
    // chin highlight
    QRadialGradient chin(QPointF(-.004, -.090), .018);
    chin.setColorAt(0, withAlpha(Qt::white, 0.14));
    chin.setColorAt(1, withAlpha(Qt::white, 0.0));
    p->setPen(Qt::NoPen);
    p->setBrush(chin);
    p->drawEllipse(QPointF(-.004, -.090), .018, .012);
}

void paintGlassesFront(QPainter *p, int style)
{
    if (style <= 0) return;
    const QColor frame = style == 4 ? QColor(0xC8A24A) : QColor(0x111827);
    auto lensFill = [&](const QPainterPath &lens) {
        QLinearGradient g(lens.boundingRect().topLeft(), lens.boundingRect().bottomRight());
        if (style == 3) {
            g.setColorAt(0, QColor(10, 14, 24, 235));
            g.setColorAt(0.45, QColor(40, 60, 110, 235));
            g.setColorAt(1, QColor(10, 14, 24, 235));
        } else if (style == 4) {
            g.setColorAt(0, QColor(90, 60, 20, 150));
            g.setColorAt(1, QColor(40, 25, 10, 190));
        } else {
            g.setColorAt(0, QColor(255, 255, 255, 50));
            g.setColorAt(0.5, QColor(180, 220, 255, 20));
            g.setColorAt(1, QColor(255, 255, 255, 40));
        }
        p->setPen(Qt::NoPen);
        p->fillPath(lens, g);
        p->save();
        p->setClipPath(lens);
        p->setPen(QPen(withAlpha(Qt::white, 0.35), .0030));
        const QRectF b = lens.boundingRect();
        p->drawLine(QPointF(b.left() + b.width() * 0.2, b.bottom()), QPointF(b.left() + b.width() * 0.55, b.top()));
        p->restore();
    };
    QPainterPath lenses;
    if (style == 1) {
        for (int s : {-1, 1}) lenses.addEllipse(QPointF(s * .030, .008), .0168, .0168);
    } else if (style == 2) {
        for (int s : {-1, 1}) lenses.addRoundedRect(QRectF(s * .030 - .0180, .008 - .0118, .036, .0236), .006, .006);
    } else if (style == 3) {
        lenses = smoothClosed({{-.062, .024}, {-.030, .028}, {0, .022}, {.030, .028}, {.062, .024}, {.058, .002},
                               {.040, -.008}, {.016, -.004}, {0, .006}, {-.016, -.004}, {-.040, -.008}, {-.058, .002}}, 0.9);
    } else {
        for (int s : {-1, 1})
            lenses.addPath(smoothClosed({{s * .012, .021}, {s * .046, .022}, {s * .048, .004}, {s * .036, -.010},
                                         {s * .020, -.008}, {s * .013, .004}}, 0.9));
    }
    lensFill(lenses);
    p->setPen(QPen(frame, style == 3 ? .0030 : .0024, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->setBrush(Qt::NoBrush);
    p->drawPath(lenses);
    if (style != 3) {
        QPainterPath bridge;
        bridge.moveTo(-.0135, .012);
        bridge.quadTo(0, .019, .0135, .012);
        if (style == 4) { bridge.moveTo(-.014, .021); bridge.lineTo(.014, .021); }
        p->drawPath(bridge);
    }
    p->drawLine(QPointF(-.047, .015), QPointF(-.084, .018));
    p->drawLine(QPointF(.047, .015), QPointF(.084, .018));
}

} // namespace

// ================================================================== buildFigure

void buildFigure(QVector<DrawItem> &items, const Projector &pr, const RigSkeleton &sk, const RigDims &d,
                 const FigureStyle &st)
{
    const int def = qBound(0, st.muscleDef, 5);
    const double k = 0.90 + 0.052 * def;                    // muscle bulge
    const double fat = qBound(-0.4, st.fat, 1.4);
    const double hs = d.thigh / 0.43;                        // height scale relative to the base rig
    const double W = std::sqrt(hs) * (1.0 + 0.13 * fat);     // limb width scale
    const bool side = pr.view == RIG_VIEW_SIDE;
    const double S = pr.scale;

    auto J = [&](int j) { return sk.j[j]; };
    const RigVec3 upW = dirDeg(sk.trunkAngle), fwdW = dirDeg(sk.trunkAngle - 90.0);
    const QPointF pel2 = pr.pt(J(RJ_PELVIS)), neck2 = pr.pt(J(RJ_NECK));
    const QPointF up2 = unit(neck2 - pel2);
    const QPointF fwd2 = side ? unit(pr.pt(add(J(RJ_PELVIS), fwdW)) - pel2) : QPointF(0, 0);
    const QPointF lat2 = pr.pt(add(J(RJ_PELVIS), v3(0, 0, 1))) - pel2;   // px per metre of +z

    auto partColor = [&](const QColor &base, double depth) {
        // far-side parts sit in shadow so near/far limbs separate without outlines
        return (side && depth < -0.03) ? base.darker(128) : base;
    };

    // ---------------------------------------------------------------- legs
    struct LegIds { int hip, knee, ankle, heel, toe, side; };
    for (const LegIds &L : {LegIds{RJ_HIP_L, RJ_KNEE_L, RJ_ANKLE_L, RJ_HEEL_L, RJ_TOE_L, 1},
                            LegIds{RJ_HIP_R, RJ_KNEE_R, RJ_ANKLE_R, RJ_HEEL_R, RJ_TOE_R, -1}}) {
        const QPointF out2 = side ? QPointF() : unit(lat2) * L.side;
        const Limb th = makeLimb(pr, J(L.hip), J(L.knee), thigh(k, W), fwd2, up2, out2);
        const Limb sh = makeLimb(pr, J(L.knee), J(L.ankle), shin(k, W), fwd2, up2, out2);
        const double dTh = pr.depth(mul(add(J(L.hip), J(L.knee)), 0.5));
        const double dSh = pr.depth(mul(add(J(L.knee), J(L.ankle)), 0.5));

        items.push_back({dTh, [=](QPainter *p) {
            const QColor base = partColor(st.skin, dTh);
            const QPainterPath path = limbPath(th);
            shadePath(p, path, (th.A + th.B) / 2, th.n, th.halfWidthPx(0.5), base, st);
            if (def >= 2) {   // vastus medialis / quad sweep lines
                p->save();
                p->setClipPath(path);
                p->setPen(QPen(withAlpha(base.darker(150), 0.10 + 0.05 * def), 1.2, Qt::SolidLine, Qt::RoundCap));
                QPainterPath sweep;
                const double sgn = side ? th.antSide : 1.0;
                sweep.moveTo(th.at(0.35, 0.25 * sgn));
                sweep.quadTo(th.at(0.75, 0.55 * sgn), th.at(0.92, 0.1 * sgn));
                p->drawPath(sweep);
                p->restore();
            }
            // muscles
            auto hl = [&](Muscle m, double t0, double t1, bool anterior) {
                const bool pri = st.primary & m, sec = st.secondary & m;
                if (!pri && !sec) return;
                if (side) {
                    const double sg = anterior ? th.antSide : -th.antSide;
                    fillMuscle(p, limbBand(th, t0, t1, 0.05 * sg, 1.1 * sg, true), path, pri, st.pulse);
                } else if (anterior) {
                    fillMuscle(p, limbBand(th, t0, t1, -0.8, 0.8, true), path, pri, st.pulse);
                } else {
                    fillMuscle(p, limbBand(th, t0, t1, 0.55, 1.1, true), path, pri, st.pulse, 0.6);
                    fillMuscle(p, limbBand(th, t0, t1, -1.1, -0.55, true), path, pri, st.pulse, 0.6);
                }
            };
            hl(MQuads, 0.12, 0.95, true);
            hl(MHamstrings, 0.18, 0.92, false);
            // shorts
            const QPainterPath shorts = limbPath(th, 0.0, 0.40, true, false);
            shadePath(p, shorts, th.at(0.2, 0), th.n, th.halfWidthPx(0.2) * 1.05, partColor(st.bottom, dTh), st, 0.2);
            p->save();
            p->setClipPath(shorts);
            p->setPen(QPen(withAlpha(st.trim, 0.85), 1.6));
            p->drawLine(th.at(0.0, side ? -0.9 * th.antSide : 0.9), th.at(0.40, side ? -0.9 * th.antSide : 0.9));
            p->restore();
        }});

        items.push_back({dSh, [=](QPainter *p) {
            const QColor base = partColor(st.skin, dSh);
            const QPainterPath path = limbPath(sh);
            shadePath(p, path, (sh.A + sh.B) / 2, sh.n, sh.halfWidthPx(0.4), base, st);
            const bool pri = st.primary & MCalves, sec = st.secondary & MCalves;
            if (pri || sec) {
                if (side) fillMuscle(p, limbBand(sh, 0.08, 0.66, -0.05 * sh.antSide, -1.1 * sh.antSide, true), path, pri, st.pulse);
                else {
                    fillMuscle(p, limbBand(sh, 0.08, 0.66, 0.45, 1.1, true), path, pri, st.pulse, 0.8);
                    fillMuscle(p, limbBand(sh, 0.08, 0.66, -1.1, -0.45, true), path, pri, st.pulse, 0.8);
                }
            }
            if (def >= 3) {
                p->save();
                p->setClipPath(path);
                p->setPen(QPen(withAlpha(base.darker(150), 0.18), 1.1));
                QPainterPath split;
                const double sg = side ? -sh.antSide : 0.0;
                split.moveTo(sh.at(0.12, 0.6 * sg));
                split.quadTo(sh.at(0.35, 0.2 * sg), sh.at(0.55, 0.45 * sg));
                p->drawPath(split);
                p->restore();
            }
        }});

        // shoe
        const RigVec3 heel = J(L.heel), toe = J(L.toe), ank = J(L.ankle);
        const double dFoot = pr.depth(mul(add(heel, toe), 0.5)) + 0.001;
        items.push_back({dFoot, [=](QPainter *p) {
            const QPointF H = pr.pt(heel), T = pr.pt(toe), A = pr.pt(ank);
            const QColor upper = partColor(st.shoe, dFoot);
            QPointF f = T - H;
            const double fl = len(f);
            p->save();
            if (fl > 0.10 * S) {
                f /= fl;
                QPointF nn = perp(f);
                if (dot(A - H, nn) < 0) nn = -nn;
                QTransform t(f.x() * fl, f.y() * fl, nn.x() * S, nn.y() * S, H.x(), H.y());
                // shoe profile in (along 0..1, up metres)
                const QPainterPath body = smoothClosed({{-.03, -.005}, {-.04, .03}, {.08, .095}, {.30, .105},
                                                        {.58, .070}, {.86, .046}, {1.03, .022}, {1.02, -.006},
                                                        {.50, -.010}}, 0.85);
                const QPainterPath mapped = t.map(body);
                QLinearGradient g(t.map(QPointF(0.5, .10)), t.map(QPointF(0.5, -.01)));
                g.setColorAt(0, upper.lighter(135));
                g.setColorAt(1, upper.darker(130));
                p->fillPath(mapped, g);
                const QPainterPath sole = t.map(smoothClosed({{-.035, .012}, {1.03, .010}, {1.02, -.010}, {-.03, -.012}}, 0.8));
                p->fillPath(sole, partColor(st.sole, dFoot));
                p->setPen(QPen(withAlpha(st.trim, 0.9), 1.4));
                p->drawPath(t.map([] { QPainterPath s; s.moveTo(0.20, .030); s.quadTo(0.45, .075, 0.62, .040); return s; }()));
                p->setPen(QPen(QColor(4, 8, 16, 70), 1.0));
                p->drawPath(mapped);
            } else {
                // toe pointing at the camera: front view of the shoe
                const double w = 0.060 * S * std::sqrt(hs), h = 0.105 * S;
                const QPointF c = (H + T) / 2;
                QPainterPath front;
                front.addRoundedRect(QRectF(c.x() - w, c.y() - h * 0.75, 2 * w, h), w * 0.8, w * 0.8);
                QLinearGradient g(c + QPointF(-w, 0), c + QPointF(w, 0));
                g.setColorAt(0, upper.lighter(130));
                g.setColorAt(1, upper.darker(140));
                p->fillPath(front, g);
                p->fillRect(QRectF(c.x() - w, c.y() + h * 0.13, 2 * w, h * 0.12), partColor(st.sole, dFoot));
            }
            p->restore();
        }});
    }

    // ---------------------------------------------------------------- torso
    Torso T;
    T.pelvis = pel2;
    T.up = neck2 - pel2;
    T.side = side;
    T.across = side ? fwd2 * S : lat2;
    const double kg = 0.92 + 0.04 * def;
    const double tw = std::sqrt(hs);
    T.front = {{-.16, .045 * tw}, {-.05, .075 * tw}, {.05, (.090 + .055 * fat) * tw}, {.25, (.092 + .070 * fat) * tw},
               {.45, (.098 + .040 * fat) * tw}, {.62, .118 * k * tw}, {.74, .128 * k * tw}, {.86, .108 * tw},
               {.96, .075 * tw}, {1.04, .055 * tw}};
    T.back = {{-.16, .055 * tw}, {-.08, .118 * kg * tw}, {.02, .100 * tw}, {.14, .082 * tw}, {.30, (.090 + .02 * fat) * tw},
              {.55, .112 * k * tw}, {.75, .122 * k * tw}, {.90, .110 * tw}, {1.0, .075 * tw}, {1.04, .050 * tw}};
    T.half = {{-.16, (.150 + .03 * fat) * tw}, {-.04, (.165 + .03 * fat) * tw}, {.08, (.160 + .045 * fat) * tw},
              {.20, (.148 + .055 * fat) * tw}, {.35, (.150 + .045 * fat) * tw}, {.52, .170 * k * tw},
              {.68, .192 * k * tw}, {.82, .204 * k * tw}, {.90, .196 * k * tw}, {.97, .150 * tw}, {1.02, .090 * tw},
              {1.05, .066 * tw}};
    const double dTorso = pr.depth(mul(add(J(RJ_PELVIS), J(RJ_NECK)), 0.5)) - 0.025;

    items.push_back({dTorso, [=](QPainter *p) {
        const QPainterPath body = T.region(-0.16, 1.05, -1.0, 1.0, 16);
        const QPointF mid = T.at(0.5, 0);
        const QPointF acrossU = unit(T.across);
        shadePath(p, body, mid, acrossU, len(T.at(0.5, 1) - T.at(0.5, -1)) / 2, st.skin, st);
        // vertical light falloff toward the waist
        p->save();
        p->setClipPath(body);
        QLinearGradient v(T.at(1.0, 0), T.at(-0.1, 0));
        v.setColorAt(0, withAlpha(Qt::white, 0.10));
        v.setColorAt(0.6, withAlpha(Qt::black, 0.0));
        v.setColorAt(1, withAlpha(Qt::black, 0.22));
        p->fillPath(body, v);

        // sculpt lines (definition grows with rank)
        const double a = def >= 1 ? 0.07 + 0.045 * def : 0.0;
        auto sculpt = [&](const QPainterPath &path, double w = 1.3) {
            p->setPen(QPen(withAlpha(st.skin.darker(170), a), w, Qt::SolidLine, Qt::RoundCap));
            p->drawPath(path);
            p->setPen(QPen(withAlpha(Qt::white, a * 0.5), w * 0.8, Qt::SolidLine, Qt::RoundCap));
            p->drawPath(path.translated(-0.8, -0.8));
        };
        if (a > 0) {
            if (!side) {
                for (int s : {-1, 1}) {
                    QPainterPath pec;
                    pec.moveTo(T.at(0.70, 0.04 * s));
                    pec.cubicTo(T.at(0.62, 0.30 * s), T.at(0.62, 0.62 * s), T.at(0.74, 0.86 * s));
                    sculpt(pec, 1.6);
                }
                if (def >= 2) {
                    QPainterPath alba;
                    alba.moveTo(T.at(0.64, 0));
                    alba.lineTo(T.at(0.14, 0));
                    sculpt(alba);
                }
                if (def >= 3)
                    for (double u : {0.50, 0.39, 0.28}) {
                        QPainterPath row;
                        row.moveTo(T.at(u, -0.30));
                        row.quadTo(T.at(u - 0.015, 0), T.at(u, 0.30));
                        sculpt(row);
                    }
                if (def >= 4)
                    for (int s : {-1, 1}) {
                        QPainterPath obl;
                        obl.moveTo(T.at(0.56, 0.62 * s));
                        obl.cubicTo(T.at(0.40, 0.50 * s), T.at(0.22, 0.42 * s), T.at(0.06, 0.30 * s));
                        sculpt(obl);
                    }
            } else {
                QPainterPath pec;
                pec.moveTo(T.at(0.80, 0.25));
                pec.quadTo(T.at(0.60, 0.55), T.at(0.64, 0.98));
                sculpt(pec, 1.5);
                if (def >= 3) {
                    QPainterPath lat;
                    lat.moveTo(T.at(0.86, -0.4));
                    lat.quadTo(T.at(0.55, -0.55), T.at(0.32, -0.80));
                    sculpt(lat);
                    for (double u : {0.48, 0.36, 0.24}) {
                        QPainterPath ab;
                        ab.moveTo(T.at(u, 0.72));
                        ab.lineTo(T.at(u - 0.01, 0.98));
                        sculpt(ab, 1.1);
                    }
                }
            }
        }
        p->restore();

        // highlighted torso muscles
        auto hl = [&](Muscle m, double u0, double u1, double s0, double s1, double alphaK = 1.0) {
            const bool pri = st.primary & m, sec = st.secondary & m;
            if (!pri && !sec) return;
            fillMuscle(p, T.region(u0, u1, s0, s1), body, pri, st.pulse, alphaK);
        };
        if (side) {
            hl(MChest, 0.60, 0.95, 0.25, 1.06);
            hl(MAbs, 0.10, 0.60, 0.55, 1.06);
            hl(MObliques, 0.12, 0.52, -0.15, 0.60, 0.7);
            hl(MLats, 0.38, 0.88, -1.06, -0.30);
            hl(MTraps, 0.85, 1.05, -1.06, -0.20);
            hl(MLowerBack, 0.02, 0.38, -1.06, -0.45);
            hl(MGlutes, -0.16, 0.10, -1.06, -0.15);
        } else {
            hl(MChest, 0.62, 0.94, 0.04, 0.86);
            hl(MChest, 0.62, 0.94, -0.86, -0.04);
            hl(MAbs, 0.12, 0.60, -0.32, 0.32);
            hl(MObliques, 0.10, 0.55, 0.55, 1.03, 0.85);
            hl(MObliques, 0.10, 0.55, -1.03, -0.55, 0.85);
            hl(MLats, 0.45, 0.85, 0.80, 1.05, 0.9);
            hl(MLats, 0.45, 0.85, -1.05, -0.80, 0.9);
            hl(MTraps, 0.90, 1.06, 0.30, 0.96);
            hl(MTraps, 0.90, 1.06, -0.96, -0.30);
            hl(MLowerBack, 0.02, 0.32, -0.6, 0.6, 0.35);
            hl(MGlutes, -0.16, 0.06, -0.95, 0.95, 0.35);
        }
        if (st.primary & MCardio) {
            const QPointF hc = side ? T.at(0.74, 0.86) : T.at(0.74, 0.30);
            const double hs2 = 0.030 * S * (1.0 + 0.22 * st.pulse);
            QPainterPath heart;
            heart.moveTo(hc + QPointF(0, hs2 * 0.9));
            heart.cubicTo(hc + QPointF(-hs2 * 1.6, -hs2 * 0.2), hc + QPointF(-hs2 * 0.6, -hs2 * 1.3), hc + QPointF(0, -hs2 * 0.45));
            heart.cubicTo(hc + QPointF(hs2 * 0.6, -hs2 * 1.3), hc + QPointF(hs2 * 1.6, -hs2 * 0.2), hc + QPointF(0, hs2 * 0.9));
            QRadialGradient g(hc, hs2 * 2.4);
            g.setColorAt(0, withAlpha(QColor(0xFF5A36), 0.55));
            g.setColorAt(1, withAlpha(QColor(0xFF5A36), 0.0));
            p->setPen(Qt::NoPen);
            p->setBrush(g);
            p->drawEllipse(hc, hs2 * 2.4, hs2 * 2.4);
            p->setBrush(QColor(0xE11D48));
            p->drawPath(heart);
        }

        // shorts over the hips
        const QPainterPath shorts = T.region(-0.16, 0.10, -1.03, 1.03, 8);
        shadePath(p, shorts, T.at(0, 0), acrossU, len(T.at(0, 1) - T.at(0, -1)) / 2, st.bottom, st, 0.2);
        // waistband
        p->setPen(QPen(st.bottom.lighter(150), 0.018 * S));
        QPainterPath band;
        band.moveTo(T.at(0.10, -1.0));
        band.quadTo(T.at(0.08, 0), T.at(0.10, 1.0));
        p->drawPath(band);

        // shirt
        if (st.shirt) {
            QPainterPath shirt;
            if (!side && st.sleeves == 0) {
                QVector<QPointF> pts;
                for (double u : {0.08, 0.30, 0.55, 0.66}) pts << T.at(u, 1.03);
                pts << T.at(0.78, 0.70) << T.at(1.04, 0.56) << T.at(0.93, 0.26) << T.at(0.90, 0.0)
                    << T.at(0.93, -0.26) << T.at(1.04, -0.56) << T.at(0.78, -0.70);
                for (double u : {0.66, 0.55, 0.30, 0.08}) pts << T.at(u, -1.03);
                shirt = smoothClosed(pts, 0.8);
            } else {
                QVector<QPointF> pts;
                for (int i = 0; i <= 12; ++i) pts << T.at(0.08 + 0.97 * i / 12.0, 1.04);
                if (!side) pts << T.at(1.06, 0.40) << T.at(0.98, 0.0) << T.at(1.06, -0.40);
                for (int i = 12; i >= 0; --i) pts << T.at(0.08 + 0.97 * i / 12.0, -1.04);
                shirt = smoothClosed(pts, 0.8);
            }
            shadePath(p, shirt, mid, acrossU, len(T.at(0.5, 1) - T.at(0.5, -1)) / 2, st.top, st, 0.25);
            p->save();
            p->setClipPath(shirt);
            // fabric folds + definition showing through
            p->setPen(QPen(withAlpha(st.top.darker(160), 0.25 + 0.04 * def), 1.2));
            if (!side) {
                for (int s : {-1, 1}) {
                    QPainterPath pec;
                    pec.moveTo(T.at(0.70, 0.04 * s));
                    pec.cubicTo(T.at(0.62, 0.30 * s), T.at(0.62, 0.62 * s), T.at(0.74, 0.86 * s));
                    if (def >= 2) p->drawPath(pec);
                    QPainterPath fold;
                    fold.moveTo(T.at(0.30, 0.75 * s));
                    fold.quadTo(T.at(0.20, 0.45 * s), T.at(0.12, 0.62 * s));
                    p->drawPath(fold);
                }
            }
            if (st.pattern == 1) {
                p->setPen(QPen(st.trim, 0.02 * S));
                p->drawLine(T.at(0.08, 0.86), T.at(0.68, 0.86));
                p->drawLine(T.at(0.08, -0.86), T.at(0.68, -0.86));
            } else if (st.pattern == 2) {
                p->setPen(QPen(withAlpha(st.trim, 0.85), 0.007 * S));
                QPainterPath seam;
                seam.moveTo(T.at(0.94, 0)); seam.lineTo(T.at(0.55, -0.45)); seam.lineTo(T.at(0.12, 0));
                seam.lineTo(T.at(0.55, 0.45)); seam.closeSubpath();
                p->drawPath(seam);
                QRadialGradient core(T.at(0.55, 0), 0.05 * S);
                core.setColorAt(0, withAlpha(st.trim, 0.9));
                core.setColorAt(1, withAlpha(st.trim, 0.0));
                p->setBrush(core);
                p->setPen(Qt::NoPen);
                p->drawEllipse(T.at(0.55, 0), 0.05 * S, 0.05 * S);
            } else if (st.pattern == 3) {
                p->setPen(QPen(st.trim, 0.016 * S, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                QPainterPath ch;
                ch.moveTo(T.at(0.86, -0.45)); ch.lineTo(T.at(0.76, 0)); ch.lineTo(T.at(0.86, 0.45));
                p->drawPath(ch);
            }
            p->restore();
        }
        if (st.belt) {
            const QPainterPath belt = T.region(0.06, 0.16, -1.04, 1.04, 6);
            p->fillPath(belt, QColor(0x111827));
            const QPointF bc = side ? T.at(0.11, 1.0) : T.at(0.11, 0);
            QRadialGradient g(bc, 0.05 * S);
            g.setColorAt(0, st.trim.lighter(140));
            g.setColorAt(1, st.trim.darker(140));
            p->setPen(QPen(QColor(4, 8, 16, 120), 1));
            p->setBrush(g);
            p->drawRoundedRect(QRectF(bc.x() - 0.045 * S, bc.y() - 0.035 * S, 0.09 * S, 0.07 * S), 4, 4);
        }
    }});

    // ---------------------------------------------------------------- arms
    struct ArmIds { int sh, el, ha, side; };
    for (const ArmIds &A : {ArmIds{RJ_SHOULDER_L, RJ_ELBOW_L, RJ_HAND_L, 1}, ArmIds{RJ_SHOULDER_R, RJ_ELBOW_R, RJ_HAND_R, -1}}) {
        const QPointF out2 = side ? QPointF() : unit(lat2) * A.side;
        const Limb ua = makeLimb(pr, J(A.sh), J(A.el), upperArm(k, W), fwd2, up2, out2);
        const Limb fa = makeLimb(pr, J(A.el), J(A.ha), foreArm(k, W), fwd2, up2, out2);
        const double dUa = pr.depth(mul(add(J(A.sh), J(A.el)), 0.5));
        const double dFa = pr.depth(mul(add(J(A.el), J(A.ha)), 0.5));
        const QPointF shoulder2 = pr.pt(J(A.sh));

        items.push_back({dUa, [=](QPainter *p) {
            const QColor base = partColor(st.skin, dUa);
            QPainterPath path = limbPath(ua);
            // deltoid cap merges the arm into the shoulder line
            QPainterPath delt;
            const double dr = 0.066 * k * W * S;
            delt.addEllipse(shoulder2 + ua.u * (dr * 0.15), dr, dr);
            path = path.united(delt);
            shadePath(p, path, (ua.A + ua.B) / 2, ua.n, ua.halfWidthPx(0.4), base, st);
            if (def >= 2) {
                p->save();
                p->setClipPath(path);
                p->setPen(QPen(withAlpha(base.darker(155), 0.10 + 0.05 * def), 1.2, Qt::SolidLine, Qt::RoundCap));
                QPainterPath sep;
                sep.moveTo(ua.at(0.18, 0.1));
                sep.quadTo(ua.at(0.5, -0.15), ua.at(0.86, 0.05));
                p->drawPath(sep);
                p->restore();
            }
            auto hl = [&](Muscle m, double t0, double t1, int where) {   // where: 1 ant, -1 post, 0 cap
                const bool pri = st.primary & m, sec = st.secondary & m;
                if (!pri && !sec) return;
                if (where == 0) {
                    QPainterPath cap;
                    cap.addEllipse(shoulder2 + ua.u * (dr * 0.15), dr * 1.05, dr * 1.05);
                    fillMuscle(p, cap, path, pri, st.pulse);
                } else if (side) {
                    const double sg = where > 0 ? ua.antSide : -ua.antSide;
                    fillMuscle(p, limbBand(ua, t0, t1, 0.0, 1.1 * sg, true), path, pri, st.pulse);
                } else if (where > 0) {
                    fillMuscle(p, limbBand(ua, t0, t1, -0.75, 0.75, true), path, pri, st.pulse);
                } else {
                    fillMuscle(p, limbBand(ua, t0, t1, 0.5, 1.1, true), path, pri, st.pulse, 0.6);
                    fillMuscle(p, limbBand(ua, t0, t1, -1.1, -0.5, true), path, pri, st.pulse, 0.6);
                }
            };
            hl(MBiceps, 0.22, 0.90, 1);
            hl(MTriceps, 0.12, 0.88, -1);
            if (st.primary & MSideDelt || st.secondary & MSideDelt) hl(MSideDelt, 0, 0, 0);
            if (side) {
                hl(MFrontDelt, -0.10, 0.32, 1);
                hl(MRearDelt, -0.10, 0.32, -1);
            } else {
                hl(MFrontDelt, -0.05, 0.30, 1);
                hl(MRearDelt, -0.05, 0.30, -1);
            }
            if (st.shirt && st.sleeves >= 1) {
                QPainterPath sleeve = limbPath(ua, 0.0, st.sleeves == 2 ? 1.0 : 0.42, true, st.sleeves == 2);
                sleeve = sleeve.united(delt);
                shadePath(p, sleeve, (ua.A + ua.B) / 2, ua.n, ua.halfWidthPx(0.3) * 1.08, partColor(st.top, dUa), st, 0.25);
            }
            if (st.shoulderPads) {
                // layered angular pauldron: three overlapping plates following the arm
                const QPointF dn = ua.u, nr = ua.n;
                for (int layer = 2; layer >= 0; --layer) {
                    const double off = layer * 0.035 * S, w0 = dr * (1.45 - 0.12 * layer);
                    const QPointF c = shoulder2 + dn * off - up2 * (dr * 0.25);
                    const QPainterPath plate = smoothClosed({c - nr * w0 - dn * (dr * 0.35), c - up2 * (dr * 0.55),
                                                             c + nr * w0 - dn * (dr * 0.35), c + nr * (w0 * 0.92) + dn * (dr * 0.55),
                                                             c + dn * (dr * 0.75), c - nr * (w0 * 0.92) + dn * (dr * 0.55)}, 0.35);
                    QLinearGradient g(c - up2 * dr, c + up2 * dr);
                    g.setColorAt(0, st.trim.lighter(115));
                    g.setColorAt(0.18, QColor(0x2A2238));
                    g.setColorAt(1, QColor(0x05030A));
                    p->setPen(QPen(withAlpha(st.trim, 0.85), 1.1));
                    p->setBrush(g);
                    p->drawPath(plate);
                }
            }
        }});

        items.push_back({dFa, [=](QPainter *p) {
            const QColor base = partColor(st.skin, dFa);
            const QPainterPath path = limbPath(fa);
            shadePath(p, path, (fa.A + fa.B) / 2, fa.n, fa.halfWidthPx(0.3), base, st);
            const bool pri = st.primary & MForearms, sec = st.secondary & MForearms;
            if (pri || sec) fillMuscle(p, limbBand(fa, 0.05, 0.70, -0.9, 0.9, true), path, pri, st.pulse);
            if (st.shirt && st.sleeves == 2) {
                const QPainterPath sl = limbPath(fa, 0.0, 0.86, true, false);
                shadePath(p, sl, (fa.A + fa.B) / 2, fa.n, fa.halfWidthPx(0.3) * 1.1, partColor(st.top, dFa), st, 0.25);
            }
            if (st.wristbands) {
                const QPainterPath wb = limbBand(fa, 0.78, 0.92, -1.15, 1.15, false);
                p->fillPath(wb, st.trim);
            }
            // fist
            const QPointF H = pr.pt(J(A.ha));
            const QPointF dir = fa.u;
            QTransform t(dir.x() * S, dir.y() * S, fa.n.x() * S, fa.n.y() * S, H.x(), H.y());
            const double hw = std::sqrt(hs);
            const QPainterPath fist = t.map(smoothClosed({{-.012, -.030 * hw}, {.040 * hw, -.034 * hw}, {.075 * hw, -.022 * hw},
                                                          {.080 * hw, .012 * hw}, {.060 * hw, .034 * hw}, {.010, .032 * hw}}, 0.9));
            QLinearGradient g(t.map(QPointF(0.03, .03)), t.map(QPointF(0.03, -.03)));
            g.setColorAt(0, base.lighter(115));
            g.setColorAt(1, base.darker(135));
            p->fillPath(fist, g);
            p->setPen(QPen(withAlpha(base.darker(170), 0.45), 1.0));
            p->drawPath(t.map([] { QPainterPath k2; k2.moveTo(.055, -.025); k2.quadTo(.068, 0, .058, .025); return k2; }()));
        }});
    }

    // ---------------------------------------------------------------- neck + head
    const RigVec3 head = J(RJ_HEAD), neckJ = J(RJ_NECK);
    const RigVec3 hup = dirDeg(sk.headAngle), hfw = dirDeg(sk.headAngle - 90.0);
    const double dHead = pr.depth(head);
    const QPointF H2 = pr.pt(head);
    const QPointF hu2 = pr.pt(add(head, hup)) - H2;       // px per metre, includes foreshortening
    const QPointF hf2 = pr.pt(add(head, hfw)) - H2;
    const double hsc = d.headR / 0.115;
    const bool profile = len(hf2) > 0.45 * S;
    const bool facingCamera = !profile && pr.depth(add(head, mul(hfw, 0.05))) > dHead;

    if (!profile && st.hairStyle == 6) {   // long hair falls behind the shoulders
        items.push_back({dTorso - 0.01, [=](QPainter *p) {
            QTransform t(lat2.x() * hsc, lat2.y() * hsc, -hu2.x() * hsc, -hu2.y() * hsc, H2.x(), H2.y());
            t = QTransform(lat2.x() * hsc, lat2.y() * hsc, hu2.x() * hsc, hu2.y() * hsc, H2.x(), H2.y());
            const QPainterPath back = t.map(smoothClosed({{-.100, .060}, {-.112, -.120}, {-.100, -.300}, {.100, -.300},
                                                          {.112, -.120}, {.100, .060}, {0, .14}}, 0.85));
            paintHairRegion(p, back, st.hair.darker(115), S);
        }});
    }

    items.push_back({dTorso - 0.004, [=](QPainter *p) {
        const QPointF N2 = pr.pt(neckJ);
        const QPointF nd = unit(H2 - N2);
        const QPointF nn = perp(nd);
        const double nw = (0.040 + 0.005 * def + 0.008 * fat) * std::sqrt(hs) * S;
        const QPainterPath neck = smoothClosed({N2 + nn * (nw * 1.35) - nd * (0.03 * S), N2 + nn * nw + nd * (0.09 * S),
                                                N2 - nn * nw + nd * (0.09 * S), N2 - nn * (nw * 1.35) - nd * (0.03 * S)}, 0.6);
        shadePath(p, neck, (N2 + H2) / 2, nn, nw, st.skin.darker(112), st, 0.10);
        // shadow cast by the jaw
        QLinearGradient jaw(N2 + nd * (0.09 * S), N2 + nd * (0.03 * S));
        jaw.setColorAt(0, QColor(0, 0, 0, 70));
        jaw.setColorAt(1, QColor(0, 0, 0, 0));
        p->fillPath(neck, jaw);
    }});

    items.push_back({dHead - 0.01, [=](QPainter *p) {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (profile) {
            const QTransform t(hf2.x() * hsc, hf2.y() * hsc, hu2.x() * hsc, hu2.y() * hsc, H2.x(), H2.y());
            p->setTransform(t, true);
            const QPainterPath shape = sideHeadShape(fat);
            QRadialGradient g(QPointF(.03, .07), .16);
            g.setColorAt(0, st.skin.lighter(114));
            g.setColorAt(0.6, st.skin);
            g.setColorAt(1, st.skin.darker(135));
            p->setPen(Qt::NoPen);
            p->fillPath(shape, g);
            // jaw shadow + rim
            QLinearGradient rim(QPointF(-.10, 0), QPointF(-.07, 0));
            rim.setColorAt(0, withAlpha(st.rim, st.rimStrength));
            rim.setColorAt(1, withAlpha(st.rim, 0.0));
            p->fillPath(shape, rim);
            p->setPen(QPen(QColor(4, 8, 16, 70), 1.0 / S / hsc));
            p->drawPath(shape);
            // ear
            p->setPen(Qt::NoPen);
            p->setBrush(st.skin.darker(112));
            p->drawEllipse(QPointF(-.012, .002), .016, .028);
            p->setPen(QPen(withAlpha(st.skin.darker(160), 0.7), .0025));
            p->setBrush(Qt::NoBrush);
            p->drawArc(QRectF(-.022, -.020, .020, .044), 60 * 16, 220 * 16);
            if (st.face) {
                // eye in profile
                QPainterPath eye;
                eye.moveTo(.068, .010);
                eye.quadTo(.078, .018 * st.blink + .006, .085, .012);
                eye.quadTo(.078, .004, .068, .010);
                p->setPen(Qt::NoPen);
                p->setBrush(QColor(0xEFE9E1));
                p->drawPath(eye);
                p->setBrush(st.eye.darker(110));
                if (st.blink > 0.2) p->drawEllipse(QPointF(.080, .011), .0042, .0042 * st.blink);
                p->setPen(QPen(QColor(0x1B120E), .0020, Qt::SolidLine, Qt::RoundCap));
                p->setBrush(Qt::NoBrush);
                QPainterPath lid;
                lid.moveTo(.068, .010);
                lid.quadTo(.078, .018 * st.blink + .006, .086, .012);
                p->drawPath(lid);
                QPainterPath brow;
                brow.moveTo(.064, .026);
                brow.quadTo(.078, .032, .092, .026);
                p->setPen(QPen(st.hair.darker(115), .0045, Qt::SolidLine, Qt::RoundCap));
                p->drawPath(brow);
                p->setPen(QPen(withAlpha(mixc(st.skin.darker(160), QColor(0x8B3A33), 0.4), 0.8), .0020, Qt::SolidLine, Qt::RoundCap));
                p->drawLine(QPointF(.082, -.051), QPointF(.095, -.050 + st.smile * .002));
            }
            if (st.beard > 0) {
                const QPainterPath bd = beardPathSide(st.beard);
                p->setPen(Qt::NoPen);
                p->fillPath(bd, withAlpha(st.hair, st.beard == 1 ? 0.45 : 0.95));
                if (st.beard > 1) paintStrands(p, bd, st.hair, 1.0);
            }
            paintHairRegion(p, hairPathSide(st.hairStyle), st.hair, 1.0);
            if (st.hairStyle == 0) {
                p->setPen(Qt::NoPen);
                p->setBrush(withAlpha(Qt::white, 0.18));
                p->drawEllipse(QPointF(.01, .10), .04, .015);
            }
            if (st.glasses > 0) {
                const QColor frame = st.glasses == 4 ? QColor(0xC8A24A) : QColor(0x111827);
                p->setPen(QPen(frame, .0028, Qt::SolidLine, Qt::RoundCap));
                p->drawLine(QPointF(.086, .016), QPointF(-.006, .018));
                p->setBrush(st.glasses == 3 ? QColor(15, 20, 35, 230) : QColor(200, 230, 255, 60));
                p->drawRoundedRect(QRectF(.084, -.004, .010, .026), .004, .004);
            }
        } else {
            const QPointF across = unit(QPointF(hu2.y(), -hu2.x())) * S;   // screen-right perpendicular to head-up
            const QPointF ax = dot(across, lat2) >= 0 ? across : -across;
            const QTransform t(ax.x() * hsc, ax.y() * hsc, hu2.x() * hsc, hu2.y() * hsc, H2.x(), H2.y());
            p->setTransform(t, true);
            // ears
            for (int s : {-1, 1}) {
                p->setPen(Qt::NoPen);
                p->setBrush(st.skin.darker(110));
                p->drawEllipse(QPointF(s * .083, .004), .013, .025);
            }
            const QPainterPath shape = frontHeadShape(fat);
            QRadialGradient g(QPointF(-.03, .05), .17);
            g.setColorAt(0, st.skin.lighter(114));
            g.setColorAt(0.55, st.skin);
            g.setColorAt(1, st.skin.darker(132));
            p->setPen(Qt::NoPen);
            p->fillPath(shape, g);
            QLinearGradient rim(QPointF(.085, 0), QPointF(.060, 0));
            rim.setColorAt(0, withAlpha(st.rim, st.rimStrength));
            rim.setColorAt(1, withAlpha(st.rim, 0.0));
            p->fillPath(shape, rim);
            p->setPen(QPen(QColor(4, 8, 16, 70), 1.0 / S / hsc));
            p->drawPath(shape);
            if (facingCamera && st.face) paintFaceFront(p, st, st.skin);
            if (facingCamera && st.beard > 0) {
                const QPainterPath bd = beardPathFront(st.beard);
                if (st.beard == 1) {
                    p->fillPath(bd, withAlpha(st.hair, 0.38));
                    p->setPen(Qt::NoPen);
                    p->setBrush(withAlpha(st.hair.darker(120), 0.55));
                    for (int i = 0; i < 160; ++i) {
                        const double x = -0.08 + 0.16 * std::fmod(i * 0.618034, 1.0);
                        const double y = -0.12 + 0.12 * std::fmod(i * 0.414214 + 0.13, 1.0);
                        if (bd.contains(QPointF(x, y))) p->drawEllipse(QPointF(x, y), .0010, .0010);
                    }
                } else {
                    QLinearGradient bg(QPointF(0, -.03), QPointF(0, -.13));
                    bg.setColorAt(0, st.hair.lighter(110));
                    bg.setColorAt(1, st.hair.darker(125));
                    p->fillPath(bd, bg);
                    paintStrands(p, bd, st.hair, 1.0);
                }
            }
            const QPainterPath hair = hairPathFront(st.hairStyle, 0.0);
            if (!facingCamera && st.hairStyle != 0) {
                QPainterPath backHair;
                backHair.addEllipse(QPointF(0, .03), .088, .098);
                paintHairRegion(p, backHair, st.hair, 1.0);
            }
            paintHairRegion(p, hair, st.hair, 1.0);
            if (st.hairStyle == 0) {
                QRadialGradient sh(QPointF(-.02, .10), .04);
                sh.setColorAt(0, withAlpha(Qt::white, 0.22));
                sh.setColorAt(1, withAlpha(Qt::white, 0.0));
                p->setPen(Qt::NoPen);
                p->setBrush(sh);
                p->drawEllipse(QPointF(-.02, .10), .045, .025);
            }
            if (facingCamera) paintGlassesFront(p, st.glasses);
        }
        p->restore();
    }});
}

} // namespace mom::art
