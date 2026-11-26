// src/assets_proc/coach2d.cpp — see coach2d.h
#include "coach2d.h"

#include <QHash>
#include <QPainterPath>
#include <QPolygonF>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <functional>

namespace mom::art {

namespace {

// ------------------------------------------------------------------ vector maths
struct V3 {
    double x = 0, y = 0, z = 0;
    V3() = default;
    V3(double a, double b, double c) : x(a), y(b), z(c) {}
    V3(const RigVec3 &v) : x(v.x), y(v.y), z(v.z) {}
    V3 operator+(const V3 &o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(const V3 &o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(double k) const { return {x * k, y * k, z * k}; }
    V3 operator-() const { return {-x, -y, -z}; }
    double dot(const V3 &o) const { return x * o.x + y * o.y + z * o.z; }
    V3 cross(const V3 &o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
    double len() const { return std::sqrt(dot(*this)); }
    V3 n() const { const double l = len(); return l > 1e-9 ? *this * (1.0 / l) : V3(0, 1, 0); }
};
V3 lerp(const V3 &a, const V3 &b, double t) { return a + (b - a) * t; }
V3 dirDeg(double deg) { const double a = qDegreesToRadians(deg); return {std::cos(a), std::sin(a), 0}; }
const V3 kLat(0, 0, 1);                          // character's left

// ------------------------------------------------------------------ camera
// Orthographic three-quarter camera. yaw 0 = pure side view (character faces screen right, his
// right side towards the camera), yaw 90 = straight front.
struct Cam {
    double ca = 1, sa = 0, S = 100;
    double cp = 0.985, sp = 0.17;               // ~10 degree downward tilt: floor and mats read as surfaces
    QPointF O;
    double sx(const V3 &p) const { return p.x * ca + p.z * sa; }
    double sy(const V3 &p) const { return p.y * cp - depth(p) * sp; }
    QPointF pt(const V3 &p) const { return O + QPointF(sx(p) * S, -sy(p) * S); }
    double depth(const V3 &p) const { return -p.z * ca + p.x * sa; }
    V3 viewDir() const { return {sa, 0, -ca}; }  // towards the camera
};

// ------------------------------------------------------------------ silhouettes
struct Ball {
    V3 c;
    double r;
};

QVector<QPointF> hull(QVector<QPointF> pts)
{
    std::sort(pts.begin(), pts.end(), [](const QPointF &a, const QPointF &b) {
        return a.x() < b.x() || (a.x() == b.x() && a.y() < b.y());
    });
    const int n = int(pts.size());
    if (n < 3) return pts;
    auto cross = [](const QPointF &o, const QPointF &a, const QPointF &b) {
        return (a.x() - o.x()) * (b.y() - o.y()) - (a.y() - o.y()) * (b.x() - o.x());
    };
    QVector<QPointF> h(2 * n);
    int k = 0;
    for (int i = 0; i < n; ++i) {
        while (k >= 2 && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k;
        h[k++] = pts[i];
    }
    for (int i = n - 2, t = k + 1; i >= 0; --i) {
        while (k >= t && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k;
        h[k++] = pts[i];
    }
    h.resize(k - 1);
    return h;
}

QPainterPath polyPath(const QVector<QPointF> &h)
{
    QPainterPath p;
    if (h.isEmpty()) return p;
    p.moveTo(h[0]);
    for (int i = 1; i < h.size(); ++i) p.lineTo(h[i]);
    p.closeSubpath();
    return p;
}

// Convex silhouette of a set of balls.
QPainterPath blob(const Cam &cam, const QVector<Ball> &balls)
{
    QVector<QPointF> pts;
    pts.reserve(balls.size() * 28);
    for (const Ball &b : balls) {
        const QPointF c = cam.pt(b.c);
        const double r = b.r * cam.S;
        for (int i = 0; i < 28; ++i) {
            const double a = i * 2 * M_PI / 28;
            pts << c + QPointF(std::cos(a) * r, std::sin(a) * r);
        }
    }
    return polyPath(hull(pts));
}

// Convex silhouette of arbitrary 3D points (ellipse sections, boxes, discs).
QPainterPath shape3(const Cam &cam, const QVector<V3> &pts)
{
    QVector<QPointF> q;
    q.reserve(pts.size());
    for (const V3 &p : pts) q << cam.pt(p);
    return polyPath(hull(q));
}

// Tapered tube A->B: radii along the bone, plus an optional bulge on one side (muscle belly).
QVector<Ball> tube(const V3 &a, const V3 &b, std::initializer_list<double> radii, const V3 &bulgeDir = V3(),
                   double bulge = 0, double bulgeAt = 0.4)
{
    QVector<Ball> out;
    const int n = int(radii.size());
    int i = 0;
    for (double r : radii) {
        const double t = n > 1 ? double(i) / (n - 1) : 0.0;
        V3 c = lerp(a, b, t);
        const double k = std::exp(-std::pow((t - bulgeAt) / 0.22, 2));
        c = c + bulgeDir * (bulge * k);
        out.push_back({c, r});
        ++i;
    }
    return out;
}

// Half-plane (screen) on the side of the line through p0 with direction d that contains `keep`.
QPainterPath halfPlane(QPointF p0, QPointF d, QPointF keep, double big = 4000)
{
    const double l = std::hypot(d.x(), d.y());
    if (l < 1e-6) d = QPointF(1, 0); else d /= l;
    QPointF nrm(-d.y(), d.x());
    if ((keep - p0).x() * nrm.x() + (keep - p0).y() * nrm.y() < 0) nrm = -nrm;
    QPolygonF poly;
    poly << p0 - d * big << p0 + d * big << p0 + d * big + nrm * big << p0 - d * big + nrm * big;
    QPainterPath p;
    p.addPolygon(poly);
    p.closeSubpath();
    return p;
}

// "Front" of a limb: perpendicular to the bone inside the sagittal plane.
V3 limbFront(const V3 &dir, const V3 &fallback)
{
    V3 f = kLat.cross(dir);
    if (f.len() < 0.35) f = fallback - dir * fallback.dot(dir);
    return f.n();
}

// ------------------------------------------------------------------ draw items
struct Item {
    double depth;
    std::function<void(QPainter *)> draw;
};

struct Paint {
    QColor fill, shade;
    QColor line;
};

void fillShaded(QPainter *p, const QPainterPath &path, const Paint &pt, const Cam &cam, double shadeK = 1.0)
{
    if (path.isEmpty()) return;
    p->setPen(Qt::NoPen);
    p->setBrush(pt.fill);
    p->drawPath(path);
    // flat shading: the crescent that is left when the shape is slid towards the key light
    const QPointF toLight(-0.030 * cam.S * shadeK, -0.034 * cam.S * shadeK);
    const QPainterPath shade = path.subtracted(path.translated(toLight));
    p->setBrush(pt.shade);
    p->drawPath(shade);
    if (pt.line.isValid()) {
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(pt.line, qMax(1.0, 0.0055 * cam.S), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->drawPath(path);
    }
}

// ------------------------------------------------------------------ muscles
struct MuscleSpot {
    quint32 bit;
    V3 c;
    double r;
    V3 face;     // outward direction of the muscle surface (visibility test)
};

// ------------------------------------------------------------------ framing cache
struct Frame {
    double minX, maxX, minY, maxY;
};

QHash<QString, Frame> &frameCache()
{
    static QHash<QString, Frame> c;
    return c;
}

} // namespace

double coachYaw(const ExerciseRig &rig, int view)
{
    if (view == RIG_VIEW_FRONT) return rig.prop == RigProp::Mat ? 58.0 : 72.0;
    switch (rig.prop) {
    case RigProp::Barbell:
    case RigProp::BarbellBack:
    case RigProp::Dumbbells:
        return 42.0;       // swings the near plates/dumbbell off the body
    case RigProp::BenchBarbell:
        return 50.0;
    case RigProp::LegCurl:
    case RigProp::Mat:
        return 28.0;
    default:
        return 32.0;
    }
}

namespace {

// Extra 3D points that bound the props (framing).
void propBounds(const ExerciseRig &rig, const RigSkeleton &sk, QVector<V3> &pts)
{
    const V3 hl(sk.j[RJ_HAND_L]), hr(sk.j[RJ_HAND_R]), hm = (hl + hr) * 0.5, neck(sk.j[RJ_NECK]);
    const V3 up = dirDeg(sk.trunkAngle), fwd = dirDeg(sk.trunkAngle - 90.0);
    switch (rig.prop) {
    case RigProp::Barbell:
    case RigProp::BenchBarbell:
    case RigProp::BarbellBack: {
        const V3 bc = rig.prop == RigProp::BarbellBack ? neck - fwd * 0.10 - up * 0.05 : hm;
        for (double s : {-1.0, 1.0})
            for (double dy : {-0.23, 0.23}) pts << bc + kLat * (0.9 * s) + V3(0, dy, 0);
        if (rig.prop == RigProp::BenchBarbell) { pts << V3(-0.62, 0, 0) << V3(0.48, 0, 0) << V3(-0.29, 1.3, 0); }
        break;
    }
    case RigProp::PullupBar:
        pts << V3(rig.params.anchorX, rig.params.anchorY + 0.08, 0) << V3(rig.params.anchorX, 0, 0);
        break;
    case RigProp::CableFace:
    case RigProp::CableHigh:
        pts << V3(rig.prop == RigProp::CableHigh ? 0.86 : 1.20, 2.15, 0) << V3(0.74, 0, 0);
        break;
    case RigProp::LegPress:
        pts << V3(1.10, 1.35, 0) << V3(-0.65, 0, 0);
        break;
    case RigProp::LegCurl:
        pts << V3(-1.0, 0.5, 0) << V3(0.62, 0, 0);
        break;
    case RigProp::Mat:
        pts << V3(-1.0, 0, 0) << V3(1.3, 0, 0);
        break;
    case RigProp::DipBars:
        pts << V3(-0.48, 0, 0.24) << V3(0.46, 0, -0.24);
        break;
    default:
        break;
    }
}

Frame computeFrame(const ExerciseRig &rig, const RigDims &dims, const Cam &cam0)
{
    Frame f{1e9, -1e9, 1e9, -1e9};
    for (int i = 0; i < 24; ++i) {
        RigSkeleton sk;
        rig.solve(i / 24.0f, dims, &sk);
        QVector<V3> pts;
        for (int j = 0; j < RJ_COUNT; ++j) pts << V3(sk.j[j]);
        const V3 hu = dirDeg(sk.headAngle);
        pts << V3(sk.j[RJ_HEAD]) + hu * 0.17;            // cap top
        propBounds(rig, sk, pts);
        for (const V3 &p : pts) {
            const double x = cam0.sx(p), y = cam0.sy(p);
            f.minX = qMin(f.minX, x); f.maxX = qMax(f.maxX, x);
            f.minY = qMin(f.minY, y); f.maxY = qMax(f.maxY, y);
        }
    }
    return f;
}

// ------------------------------------------------------------------ props
const QColor kSteel(0xC6CBD3), kSteelDark(0x8D939D), kFrameC(0x2E323A), kFrameShade(0x1F2228);
const QColor kPlate(0x1F2127), kPlateFace(0x2B2E35), kRubberRed(0xE3283A);
const QColor kPad(0x26282E), kPadTop(0x34373F);

void rod3(QPainter *p, const Cam &cam, const V3 &a, const V3 &b, double w, const QColor &c, const QColor &edge)
{
    const QPointF A = cam.pt(a), B = cam.pt(b);
    p->setPen(QPen(edge, w * cam.S + qMax(1.0, 0.006 * cam.S), Qt::SolidLine, Qt::RoundCap));
    p->drawLine(A, B);
    p->setPen(QPen(c, w * cam.S, Qt::SolidLine, Qt::RoundCap));
    p->drawLine(A, B);
}

QVector<V3> circle3(const V3 &c, const V3 &axis, double r, int n = 36)
{
    const V3 a = axis.n();
    const V3 u = (std::abs(a.y) < 0.9 ? a.cross(V3(0, 1, 0)) : a.cross(V3(1, 0, 0))).n();
    const V3 v = a.cross(u).n();
    QVector<V3> pts;
    for (int i = 0; i < n; ++i) {
        const double t = i * 2 * M_PI / n;
        pts << c + u * (std::cos(t) * r) + v * (std::sin(t) * r);
    }
    return pts;
}

// Disc (plate / dumbbell head) centred at c, perpendicular to axis.
void disc(QPainter *p, const Cam &cam, const V3 &c, const V3 &axis, double r, double thick, const QColor &body,
          const QColor &face, bool redRing)
{
    const V3 a = axis.n();
    const V3 c0 = c - a * (thick / 2), c1 = c + a * (thick / 2);
    QVector<V3> both = circle3(c0, a, r);
    both += circle3(c1, a, r);
    p->setPen(QPen(QColor(0x101114), qMax(1.0, 0.005 * cam.S)));
    p->setBrush(body);
    p->drawPath(shape3(cam, both));
    // visible face: the one nearer the camera
    const V3 fc = cam.depth(c0) > cam.depth(c1) ? c0 : c1;
    p->setPen(Qt::NoPen);
    p->setBrush(face);
    p->drawPath(shape3(cam, circle3(fc, a, r * 0.96)));
    if (redRing) {
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(kRubberRed, qMax(1.0, 0.012 * cam.S)));
        p->drawPath(shape3(cam, circle3(fc, a, r * 0.62)));
    }
    p->setPen(Qt::NoPen);
    p->setBrush(kSteelDark);
    p->drawPath(shape3(cam, circle3(fc, a, qMin(r * 0.25, 0.03))));
}

// Axis-aligned box with a lighter top face.
void box3(QPainter *p, const Cam &cam, V3 lo, V3 hi, const QColor &side, const QColor &top, double /*round*/ = 0)
{
    QVector<V3> c;
    for (double x : {lo.x, hi.x})
        for (double y : {lo.y, hi.y})
            for (double z : {lo.z, hi.z}) c << V3(x, y, z);
    p->setPen(Qt::NoPen);
    p->setBrush(side);
    p->drawPath(shape3(cam, c));
    p->setBrush(top);
    p->drawPath(shape3(cam, {V3(lo.x, hi.y, lo.z), V3(hi.x, hi.y, lo.z), V3(hi.x, hi.y, hi.z), V3(lo.x, hi.y, hi.z)}));
}

// Oriented box: centre, three half-axes.
void obox(QPainter *p, const Cam &cam, const V3 &c, const V3 &ax, const V3 &ay, const V3 &az, const QColor &side,
          const QColor &top)
{
    QVector<V3> pts;
    for (int i : {-1, 1})
        for (int j : {-1, 1})
            for (int k : {-1, 1}) pts << c + ax * i + ay * j + az * k;
    p->setPen(Qt::NoPen);
    p->setBrush(side);
    p->drawPath(shape3(cam, pts));
    p->setBrush(top);
    p->drawPath(shape3(cam, {c + ay - ax - az, c + ay + ax - az, c + ay + ax + az, c + ay - ax + az}));
}

void addProps(QVector<Item> &items, const ExerciseRig &rig, const RigSkeleton &sk, const RigPose &pose, const Cam &cam)
{
    const V3 hl(sk.j[RJ_HAND_L]), hr(sk.j[RJ_HAND_R]), hm = (hl + hr) * 0.5;
    const V3 neck(sk.j[RJ_NECK]), pel(sk.j[RJ_PELVIS]);
    const V3 up = dirDeg(sk.trunkAngle), fwd = dirDeg(sk.trunkAngle - 90.0);
    const double far = -100;

    auto barbell = [&](const V3 &bc) {
        items.push_back({cam.depth(bc) - 0.02, [=](QPainter *q) {
            rod3(q, cam, bc - kLat * 0.62, bc + kLat * 0.62, 0.026, kSteel, kSteelDark);
        }});
        for (double s : {-1.0, 1.0}) {
            const V3 a = bc + kLat * (0.56 * s), b = bc + kLat * (1.0 * s);
            items.push_back({cam.depth(b), [=](QPainter *q) {
                rod3(q, cam, a, b, 0.040, kSteel, kSteelDark);
                // inner plate (big bumper), outer plate (smaller), collar
                disc(q, cam, bc + kLat * (0.63 * s), kLat, 0.225, 0.055, kPlate, kPlateFace, true);
                disc(q, cam, bc + kLat * (0.71 * s), kLat, 0.165, 0.035, kPlate, kPlateFace, false);
                rod3(q, cam, bc + kLat * (0.735 * s), bc + kLat * (0.76 * s), 0.055, kSteelDark, QColor(0x5E636C));
            }});
        }
    };

    switch (rig.prop) {
    case RigProp::Mat:
        items.push_back({far, [=](QPainter *q) {
            box3(q, cam, V3(-1.0, 0, -0.34), V3(1.25, 0.02, 0.34), QColor(0x2A2E36), QColor(0x3D434E));
        }});
        break;
    case RigProp::BenchBarbell:
        items.push_back({far, [=](QPainter *q) {
            const double top = 0.45;
            for (double z : {-0.56, 0.56}) {   // rack uprights + J-hooks
                rod3(q, cam, V3(-0.29, 0.02, z), V3(-0.29, 1.30, z), 0.045, kFrameC, kFrameShade);
                rod3(q, cam, V3(-0.29, 1.12, z), V3(-0.19, 1.12, z), 0.03, kSteel, kSteelDark);
            }
            rod3(q, cam, V3(-0.29, 0.02, -0.56), V3(-0.29, 0.02, 0.56), 0.045, kFrameC, kFrameShade);
            for (double x : {-0.46, 0.33}) box3(q, cam, V3(x - 0.025, 0, -0.12), V3(x + 0.025, top - 0.08, 0.12), kFrameC, kFrameC);
            box3(q, cam, V3(-0.62, top - 0.085, -0.15), V3(0.48, top, 0.15), kPad, kPadTop);
        }});
        barbell(hm);
        break;
    case RigProp::DipBars:
        items.push_back({far, [=](QPainter *q) {
            const double h = 0.5 * (hl.y + hr.y);
            for (double z : {0.24, -0.24}) {
                for (double x : {-0.42, 0.40}) rod3(q, cam, V3(x, 0.01, z), V3(x, h, z), 0.04, kFrameC, kFrameShade);
                rod3(q, cam, V3(-0.48, h, z), V3(0.46, h, z), 0.038, kSteel, kSteelDark);
            }
        }});
        break;
    case RigProp::PullupBar: {
        const double y = rig.params.anchorY, x = rig.params.anchorX;
        items.push_back({far, [=](QPainter *q) {
            for (double z : {-0.92, 0.92}) rod3(q, cam, V3(x - 0.05, 0.0, z), V3(x - 0.05, y + 0.06, z), 0.05, kFrameC, kFrameShade);
            rod3(q, cam, V3(x, y, -0.95), V3(x, y, 0.95), 0.034, kSteel, kSteelDark);
        }});
        break;
    }
    case RigProp::CableFace:
    case RigProp::CableHigh: {
        const bool high = rig.prop == RigProp::CableHigh;
        const double tx = high ? 0.74 : 1.08;
        const V3 pulley = high ? V3(0.70, 2.02, 0) : V3(1.04, 1.52, 0);
        items.push_back({far, [=](QPainter *q) {
            box3(q, cam, V3(tx, 0, -0.14), V3(tx + 0.12, 2.12, 0.14), kFrameC, QColor(0x3A3F48));
            for (int i = 0; i < 10; ++i) {
                const double yy = 0.32 + i * 0.055;
                box3(q, cam, V3(tx - 0.012, yy, -0.10), V3(tx + 0.03, yy + 0.045, 0.10), i % 2 ? QColor(0x1B1D22) : QColor(0x2A2D34),
                     QColor(0x40444D));
            }
            disc(q, cam, pulley, kLat, 0.045, 0.03, kSteelDark, kSteel, false);
        }});
        items.push_back({cam.depth(hm) + 0.01, [=](QPainter *q) {
            q->setPen(QPen(QColor(0x4B5059), qMax(1.0, 0.007 * cam.S)));
            q->drawLine(cam.pt(pulley), cam.pt(hm + (pulley - hm) * 0.08));
            const QPointF knot = cam.pt(hm + (pulley - hm) * 0.08);
            q->setPen(QPen(QColor(0x1D1F24), 0.022 * cam.S, Qt::SolidLine, Qt::RoundCap));
            q->drawLine(cam.pt(hl), knot);
            q->drawLine(cam.pt(hr), knot);
        }});
        break;
    }
    case RigProp::LegPress: {
        const V3 am = (V3(sk.j[RJ_ANKLE_L]) + V3(sk.j[RJ_ANKLE_R])) * 0.5;
        const double rl = std::hypot(1.10, 0.88);
        const V3 rail(1.10 / rl, 0.88 / rl, 0), nrm(-0.88 / rl, 1.10 / rl, 0);
        const V3 pc = am + rail * 0.07;
        items.push_back({far, [=](QPainter *q) {
            rod3(q, cam, V3(-0.05, 0.42, -0.2), V3(1.05, 1.30, -0.2), 0.05, kFrameC, kFrameShade);
            rod3(q, cam, V3(-0.05, 0.42, 0.2), V3(1.05, 1.30, 0.2), 0.05, kFrameC, kFrameShade);
            rod3(q, cam, V3(-0.65, 0.02, 0), V3(1.10, 0.02, 0), 0.05, kFrameC, kFrameShade);
            rod3(q, cam, V3(0.95, 0.02, 0), V3(0.95, 1.22, 0), 0.045, kFrameC, kFrameShade);
            rod3(q, cam, V3(pel.x - 0.1, 0.02, 0), V3(pel.x - 0.1, pel.y - 0.12, 0), 0.06, kFrameC, kFrameShade);
            const V3 base = pel - fwd * 0.16;
            obox(q, cam, base + up * 0.30, up * 0.40, fwd * 0.05, kLat * 0.22, kPad, kPadTop);
            obox(q, cam, pel - up * 0.12 + fwd * 0.08, fwd * 0.22, up * 0.04, kLat * 0.22, kPad, kPadTop);
        }});
        items.push_back({cam.depth(am) + 0.3, [=](QPainter *q) {
            obox(q, cam, pc, nrm * 0.21, rail * 0.03, kLat * 0.26, QColor(0x3A3F48), QColor(0x4A505A));
        }});
        break;
    }
    case RigProp::LegCurl: {
        const V3 am = (V3(sk.j[RJ_ANKLE_L]) + V3(sk.j[RJ_ANKLE_R])) * 0.5;
        const V3 km = (V3(sk.j[RJ_KNEE_L]) + V3(sk.j[RJ_KNEE_R])) * 0.5;
        items.push_back({far, [=](QPainter *q) {
            const double top = 0.49;
            for (double x : {-0.85, 0.45}) box3(q, cam, V3(x - 0.025, 0, -0.12), V3(x + 0.025, top - 0.08, 0.12), kFrameC, kFrameC);
            box3(q, cam, V3(-1.0, top - 0.08, -0.17), V3(0.62, top, 0.17), kPad, kPadTop);
        }});
        items.push_back({cam.depth(am) + 0.3, [=](QPainter *q) {
            rod3(q, cam, km + V3(0, -0.07, 0.2), am + V3(0, 0.08, 0.2), 0.03, kSteel, kSteelDark);
            rod3(q, cam, am + V3(0.02, 0.075, -0.24), am + V3(0.02, 0.075, 0.24), 0.11, kPad, QColor(0x101114));
        }});
        break;
    }
    case RigProp::Barbell:
        barbell(hm);
        break;
    case RigProp::BarbellBack:
        barbell(neck - fwd * 0.10 - up * 0.05);
        break;
    case RigProp::Dumbbells:
        for (const V3 &h : {hl, hr}) {
            items.push_back({cam.depth(h) + 0.004, [=](QPainter *q) {
                rod3(q, cam, h - kLat * 0.10, h + kLat * 0.10, 0.024, kSteel, kSteelDark);
                for (double z : {-0.10, 0.10}) disc(q, cam, h + kLat * z, kLat, 0.068, 0.05, kPlate, kPlateFace, false);
            }});
        }
        break;
    case RigProp::DumbbellTwoHand:
        items.push_back({cam.depth(hm) + 0.004, [=](QPainter *q) {
            rod3(q, cam, hm - kLat * 0.13, hm + kLat * 0.13, 0.028, kSteel, kSteelDark);
            for (double z : {-0.13, 0.13}) disc(q, cam, hm + kLat * z, kLat, 0.09, 0.06, kPlate, kPlateFace, true);
        }});
        break;
    case RigProp::JumpRope: {
        const double psi = qDegreesToRadians(90.0 - pose.prop);
        const double Rr = qMax(0.55, hm.y - 0.02);
        const V3 apex(hm.x + std::cos(psi) * 0.55, hm.y + std::sin(psi) * Rr, 0);
        const V3 trail(std::cos(psi + M_PI / 2) * 0.22, std::sin(psi + M_PI / 2) * 0.22, 0);
        items.push_back({cam.depth(apex) * 3.0, [=](QPainter *q) {
            QPainterPath rope;
            for (int i = 0; i <= 40; ++i) {
                const double t = i / 40.0, b = std::sin(t * M_PI), bow = b * b;
                const V3 base = lerp(hl, hr, t);
                const double sideBow = (t < 0.5 ? 1.0 : -1.0) * std::sin(t * 2 * M_PI) * 0.5;
                const V3 pp(base.x + (apex.x - base.x) * b + trail.x * (bow * 0.3 + sideBow),
                            base.y + (apex.y - base.y) * b + trail.y * (bow * 0.3 + sideBow), base.z * (1.0 - 0.15 * b));
                if (i == 0) rope.moveTo(cam.pt(pp)); else rope.lineTo(cam.pt(pp));
            }
            q->setBrush(Qt::NoBrush);
            q->setPen(QPen(QColor(0x1D1F24), qMax(1.6, 0.010 * cam.S), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            q->drawPath(rope);
            for (const V3 &h : {hl, hr}) rod3(q, cam, h - V3(0, 0.05, 0), h + V3(0, 0.07, 0), 0.032, kRubberRed, QColor(0x8E1220));
        }});
        break;
    }
    default:
        break;
    }
}

// ------------------------------------------------------------------ the coach
void addCoach(QVector<Item> &items, const RigSkeleton &sk, const Cam &cam, const CoachLook &L, const CoachScene &sc,
              QHash<quint32, QPainterPath> * /*unused*/ = nullptr)
{
    auto J = [&](int j) { return V3(sk.j[j]); };
    const V3 up = dirDeg(sk.trunkAngle), fwd = dirDeg(sk.trunkAngle - 90.0);
    const V3 hu = dirDeg(sk.headAngle), hf = dirDeg(sk.headAngle - 90.0);
    const V3 pel = J(RJ_PELVIS), neck = J(RJ_NECK), headC = J(RJ_HEAD);
    const V3 view = cam.viewDir();
    const Paint skinP{L.skin, L.skinShade, QColor()};
    const Paint shirtP{L.shirt, L.shirtShade, QColor()};
    const Paint shortsP{L.shorts, L.shortsShade, QColor()};
    const Paint shoeP{L.shoe, L.shoeShade, QColor()};
    const double eps = 1e-4;

    // ----- muscle glow helper: soft spots clipped to the part they sit on
    auto glow = [&](QPainter *q, const QPainterPath &clip, const QVector<MuscleSpot> &spots) {
        if (!(sc.primary | sc.secondary)) return;
        q->save();
        q->setClipPath(clip, Qt::IntersectClip);
        q->setPen(Qt::NoPen);
        for (const MuscleSpot &m : spots) {
            const bool prim = sc.primary & m.bit, sec = sc.secondary & m.bit;
            if (!prim && !sec) continue;
            if (m.face.len() > 0.1 && m.face.n().dot(view) < -0.15) continue;   // on the hidden side
            const QPointF c = cam.pt(m.c);
            const double r = m.r * cam.S * 1.25;
            QRadialGradient g(c, r);
            QColor a = prim ? QColor(255, 106, 61) : QColor(255, 176, 64);
            a.setAlphaF((prim ? 0.80 : 0.50) * (0.75 + 0.25 * sc.pulse));
            g.setColorAt(0, a);
            QColor b = a;
            b.setAlphaF(a.alphaF() * 0.45);
            g.setColorAt(0.55, b);
            b.setAlphaF(0);
            g.setColorAt(1, b);
            q->setBrush(g);
            q->drawEllipse(c, r, r);
        }
        q->restore();
    };

    // ----- legs ---------------------------------------------------------------------
    for (int s = 0; s < 2; ++s) {
        const int H = s ? RJ_HIP_R : RJ_HIP_L, K = s ? RJ_KNEE_R : RJ_KNEE_L, A = s ? RJ_ANKLE_R : RJ_ANKLE_L;
        const int He = s ? RJ_HEEL_R : RJ_HEEL_L, T = s ? RJ_TOE_R : RJ_TOE_L;
        const V3 h = J(H), k = J(K), a = J(A), he = J(He), t = J(T);
        const V3 tf = limbFront((k - h).n(), fwd), sf = limbFront((a - k).n(), fwd);
        const V3 side = s ? -kLat : kLat;
        const double d = cam.depth((h + k + a) * (1.0 / 3.0));
        const QVector<Ball> thigh = tube(h + side * 0.012, k, {0.090, 0.086, 0.078, 0.066, 0.054}, tf, 0.012, 0.35);
        QVector<Ball> shin = tube(k, a, {0.053, 0.056, 0.048, 0.040, 0.034}, -sf, 0.016, 0.28);
        QPainterPath leg = blob(cam, thigh).united(blob(cam, shin));
        // shoe
        const V3 fd = (t - he).n(), fu = kLat.cross(fd).n().dot(V3(0, 1, 0)) >= 0 ? kLat.cross(fd).n() : -kLat.cross(fd).n();
        const QVector<Ball> shoeB = {{a + fu * 0.005, 0.046}, {he + fu * 0.040, 0.043}, {lerp(he, t, 0.55) + fu * 0.034, 0.040},
                                     {lerp(he, t, 0.82) + fu * 0.030, 0.034}, {t + fu * 0.024, 0.025}};
        const QPainterPath shoe = blob(cam, shoeB);
        const QPainterPath sole = shoe.intersected(halfPlane(cam.pt(he + fu * 0.016), cam.pt(t + fu * 0.016) - cam.pt(he + fu * 0.016),
                                                             cam.pt(he - fu * 0.5)));
        // shorts leg: flared tube over the top of the thigh, flat hem
        const V3 hem = lerp(h, k, 0.50);
        const QPainterPath shortLeg = blob(cam, tube(h + side * 0.006, lerp(h, k, 0.60), {0.098, 0.094, 0.092, 0.091}, tf, 0.008, 0.3))
                                          .intersected(halfPlane(cam.pt(hem), QPointF(-(cam.pt(k) - cam.pt(h)).y(), (cam.pt(k) - cam.pt(h)).x()),
                                                                 cam.pt(h)));
        const QVector<MuscleSpot> spots = {
            {MQuads, lerp(h, k, 0.45) + tf * 0.05, 0.065, tf},
            {MHamstrings, lerp(h, k, 0.55) - tf * 0.05, 0.06, -tf},
            {MGlutes, h - fwd * 0.06 + V3(0, 0.03, 0), 0.075, -fwd},
            {MCalves, lerp(k, a, 0.28) - sf * 0.04, 0.05, -sf},
        };
        items.push_back({d, [=](QPainter *q) {
            fillShaded(q, leg, skinP, cam);
            glow(q, leg, spots);
            fillShaded(q, shortLeg, shortsP, cam);
            glow(q, shortLeg, spots);
            fillShaded(q, shoe, shoeP, cam, 0.6);
            q->setPen(Qt::NoPen);
            q->setBrush(L.sole);
            q->drawPath(sole);
            // a crimson accent stripe on the trainer
            q->setPen(QPen(L.accent, qMax(1.0, 0.009 * cam.S), Qt::SolidLine, Qt::RoundCap));
            q->drawLine(cam.pt(lerp(he, t, 0.35) + fu * 0.045), cam.pt(lerp(he, t, 0.62) + fu * 0.030));
        }});
    }

    // ----- pelvis (shorts) + torso (t-shirt) + neck --------------------------------------
    {
        auto section = [&](const V3 &c, double halfW, double halfD, const V3 &f) {
            QVector<V3> pts;
            for (int i = 0; i < 24; ++i) {
                const double a = i * 2 * M_PI / 24;
                pts << c + kLat * (std::cos(a) * halfW) + f * (std::sin(a) * halfD);
            }
            return pts;
        };
        const V3 hipL = J(RJ_HIP_L), hipR = J(RJ_HIP_R);
        QVector<V3> pelvisPts = section(pel - up * 0.055, 0.136, 0.100, fwd);
        pelvisPts += section(pel + up * 0.07, 0.134, 0.096, fwd);
        pelvisPts += section(pel - up * 0.03 - fwd * 0.03, 0.12, 0.105, fwd);   // glutes
        const QPainterPath pelvis = shape3(cam, pelvisPts);
        const V3 sL = J(RJ_SHOULDER_L), sR = J(RJ_SHOULDER_R);
        // athletic V taper: narrow waist, broad chest, sloping trapezius into the neck
        QVector<V3> torsoPts = section(pel + up * 0.07, 0.128, 0.094, fwd);
        torsoPts += section(pel + up * 0.22, 0.138, 0.100, fwd);
        torsoPts += section(pel + up * 0.36 + fwd * 0.014, 0.160, 0.110, fwd);
        torsoPts += section(lerp(pel, neck, 0.90) - fwd * 0.004, 0.135, 0.090, fwd);
        torsoPts += section(neck - up * 0.005 - fwd * 0.01, 0.075, 0.060, fwd);
        QPainterPath torso = shape3(cam, torsoPts);
        torso = torso.united(blob(cam, {{sL - up * 0.012, 0.058}, {sR - up * 0.012, 0.058}}));
        // waistband: thin crimson-dark band where the shirt meets the shorts
        const QPainterPath neckP = blob(cam, tube(neck - up * 0.02, headC - hu * 0.06, {0.052, 0.050, 0.048}));
        const QVector<MuscleSpot> spots = {
            {MChest, neck - up * 0.13 + fwd * 0.10 + kLat * 0.07, 0.06, fwd}, {MChest, neck - up * 0.13 + fwd * 0.10 - kLat * 0.07, 0.06, fwd},
            {MAbs, pel + up * 0.20 + fwd * 0.10, 0.075, fwd},
            {MObliques, pel + up * 0.17 + fwd * 0.05 + kLat * 0.12, 0.05, kLat}, {MObliques, pel + up * 0.17 + fwd * 0.05 - kLat * 0.12, 0.05, -kLat},
            {MLats, neck - up * 0.20 - fwd * 0.05 + kLat * 0.12, 0.07, kLat - fwd}, {MLats, neck - up * 0.20 - fwd * 0.05 - kLat * 0.12, 0.07, -kLat - fwd},
            {MTraps, neck - fwd * 0.05 + up * 0.01, 0.07, -fwd + up},
            {MLowerBack, pel + up * 0.14 - fwd * 0.09, 0.07, -fwd},
            {MGlutes, pel - fwd * 0.08 - up * 0.03 + kLat * 0.07, 0.07, -fwd}, {MGlutes, pel - fwd * 0.08 - up * 0.03 - kLat * 0.07, 0.07, -fwd},
        };
        const double d = cam.depth(pel) + eps;
        items.push_back({d, [=](QPainter *q) {
            fillShaded(q, neckP, skinP, cam);
            fillShaded(q, pelvis, shortsP, cam);
            glow(q, pelvis, spots);
            fillShaded(q, torso, shirtP, cam);
            glow(q, torso, spots);
            // collar: a skin-coloured crew-neck notch
            const QPainterPath collar = neckP.intersected(torso);
            q->setPen(QPen(L.shirt.lighter(135), qMax(1.0, 0.009 * cam.S)));
            q->setBrush(L.skinShade);
            q->drawPath(collar);
            q->setPen(Qt::NoPen);
            // subtle crimson brand mark on the chest (visible from the front three-quarter)
            const V3 mark = neck - up * 0.11 + fwd * 0.115 + kLat * 0.06;
            if ((fwd + kLat * 0.3).n().dot(view) > 0.15) {
                q->setBrush(L.accent);
                q->drawEllipse(cam.pt(mark), 0.011 * cam.S, 0.011 * cam.S);
            }
        }});
    }

    // ----- head: faceless, hair, cap -----------------------------------------------------
    {
        const V3 skull = headC + hu * 0.010;
        const QPainterPath head = blob(cam, {{skull, 0.100}, {headC - hu * 0.050 + hf * 0.028, 0.072}, {headC - hu * 0.02 + hf * 0.05, 0.07}});
        // hair: short taper. Back and sides of the skull, below the cap, above the nape.
        // short taper: fuller at the back and sides, tight sideburns, clean neckline
        const QPainterPath hairBlob = blob(cam, {{skull - hf * 0.014 + hu * 0.008, 0.114}, {skull - hf * 0.03 - hu * 0.03, 0.094}});
        const QPainterPath faceMask = blob(cam, {{skull + hf * 0.070 - hu * 0.030, 0.088}, {headC + hf * 0.05 - hu * 0.06, 0.07}});
        const QPointF nape = cam.pt(headC - hu * 0.068);
        const QPointF hu2 = cam.pt(headC) - cam.pt(headC - hu);
        QPainterPath hair = hairBlob.subtracted(faceMask)
                                .intersected(halfPlane(nape, QPointF(-hu2.y(), hu2.x()), cam.pt(headC + hu * 0.2)));
        // ear (only on the side facing the camera)
        const V3 earSide = kLat.dot(view) > 0 ? kLat : -kLat;
        const V3 ear = headC + earSide * 0.096 - hf * 0.004 - hu * 0.012;
        const bool earVisible = std::abs(earSide.dot(view)) > 0.25;
        // cap: dome sliced by a plane that is higher at the brow than at the nape
        const V3 cc = headC + hu * 0.018;
        const double R = 0.110;
        const V3 cn = (hu - hf * 0.42).n();
        QVector<V3> crown;
        for (int i = 0; i <= 14; ++i)
            for (int j = 0; j < 28; ++j) {
                const double th = i * M_PI / 14, ph = j * 2 * M_PI / 28;
                const V3 dd = hu * std::cos(th) + (hf * std::cos(ph) + kLat * std::sin(ph)) * std::sin(th);
                if (dd.dot(cn) > -0.05) crown << cc + dd * R;
            }
        const QPainterPath crownP = shape3(cam, crown);
        // brim: front arc of the rim pushed forward and tipped down a little
        const V3 rimC = cc + cn * (-0.05 * R);
        const V3 bf = (hf - cn * hf.dot(cn)).n();
        const V3 bl = cn.cross(bf).n();
        QVector<V3> brim;
        for (int j = -9; j <= 9; ++j) {
            const double a = j * (M_PI * 0.42) / 9;
            const V3 dir = bf * std::cos(a) + bl * std::sin(a);
            brim << rimC + dir * (R * 0.98);
            brim << rimC + dir * (R * 0.98) + bf * (0.078 * std::cos(a) * std::cos(a)) - hu * 0.016;
        }
        const QPainterPath brimP = shape3(cam, brim);
        const QPainterPath button = blob(cam, {{cc + cn * (R * 1.0), 0.012}});
        const V3 brimTip = rimC + bf * (R + 0.078);
        const bool brimFront = cam.depth(brimTip) >= cam.depth(cc) - 0.02;
        const double d = cam.depth(headC) + 2 * eps;
        const QVector<MuscleSpot> none;
        items.push_back({d, [=](QPainter *q) {
            fillShaded(q, head, skinP, cam, 0.7);
            const Paint hairP{L.hair, L.hairShade, QColor()};
            fillShaded(q, hair, hairP, cam, 0.5);
            if (earVisible) {
                const QPointF e = cam.pt(ear);
                const double ew = 0.022 * cam.S * std::abs(earSide.dot(view)), eh = 0.030 * cam.S;
                q->setPen(Qt::NoPen);
                q->setBrush(L.skinShade);
                q->drawEllipse(e, ew, eh);
                q->setBrush(L.skin);
                q->drawEllipse(e + QPointF(-ew * 0.15, -eh * 0.1), ew * 0.6, eh * 0.65);
            }
            const Paint capP{L.cap, L.capShade, QColor()};
            if (!brimFront) {
                q->setPen(Qt::NoPen);
                q->setBrush(L.capBrimUnder);
                q->drawPath(brimP);
            }
            fillShaded(q, crownP, capP, cam, 0.55);
            if (brimFront) {
                q->setPen(Qt::NoPen);
                q->setBrush(L.capBrimUnder);
                q->drawPath(brimP);
                q->setBrush(L.cap);
                q->drawPath(brimP.translated(0, -0.006 * cam.S));
            }
            q->setPen(Qt::NoPen);
            q->setBrush(L.accent);
            q->drawPath(button);
        }});
    }

    // ----- arms ---------------------------------------------------------------------------
    for (int s = 0; s < 2; ++s) {
        const int S = s ? RJ_SHOULDER_R : RJ_SHOULDER_L, E = s ? RJ_ELBOW_R : RJ_ELBOW_L, Hd = s ? RJ_HAND_R : RJ_HAND_L;
        const V3 sh = J(S), el = J(E), ha = J(Hd);
        const V3 ud = (el - sh).n(), fd = (ha - el).n();
        const V3 af = limbFront(ud, fwd), ff = limbFront(fd, fwd);
        const V3 wrist = ha - fd * 0.075;
        const QPainterPath arm = blob(cam, tube(sh, el, {0.060, 0.056, 0.050, 0.043}, af, 0.010, 0.45))
                                     .united(blob(cam, tube(el, wrist, {0.042, 0.044, 0.038, 0.030}, af, 0.006, 0.25)));
        // hand: palm + fist
        const QPainterPath hand = blob(cam, {{wrist + fd * 0.025, 0.033}, {ha + fd * 0.01, 0.036}, {ha + fd * 0.035 - ff * 0.01, 0.028}});
        // short sleeve with a flat hem at 45 % of the upper arm
        const V3 hemC = lerp(sh, el, 0.46);
        const QPointF sd = cam.pt(el) - cam.pt(sh);
        const QPainterPath sleeve = blob(cam, tube(sh - ud * 0.012, lerp(sh, el, 0.56), {0.066, 0.064, 0.061}, af, 0.005, 0.4))
                                        .intersected(halfPlane(cam.pt(hemC), QPointF(-sd.y(), sd.x()), cam.pt(sh)));
        const V3 side = s ? -kLat : kLat;
        const QVector<MuscleSpot> spots = {
            {MBiceps, lerp(sh, el, 0.55) + af * 0.035, 0.045, af}, {MTriceps, lerp(sh, el, 0.55) - af * 0.035, 0.045, -af},
            {MForearms, lerp(el, wrist, 0.35), 0.045, V3()},
            {MFrontDelt, sh + fwd * 0.035, 0.05, fwd}, {MSideDelt, sh + side * 0.03, 0.05, side},
            {MRearDelt, sh - fwd * 0.035, 0.05, -fwd},
        };
        const double d = cam.depth((sh + el + ha) * (1.0 / 3.0)) + 3 * eps
                         + (cam.ca < 0.5 ? 0.05 : 0.0);   // near-front view: arms in front of the torso
        items.push_back({d, [=](QPainter *q) {
            fillShaded(q, arm, skinP, cam);
            glow(q, arm, spots);
            fillShaded(q, hand, skinP, cam, 0.6);
            fillShaded(q, sleeve, shirtP, cam, 0.45);
            glow(q, sleeve, spots);
        }});
    }
}

} // namespace

void paintCoach(QPainter *p, const QRectF &r, const ExerciseRig &rig, float phase, const CoachScene &sc, const CoachLook &look)
{
    RigDims dims;
    rig_default_dims(&dims);
    const double yaw = qDegreesToRadians(coachYaw(rig, sc.view));
    Cam cam;
    cam.ca = std::cos(yaw);
    cam.sa = std::sin(yaw);

    const QString key = rig.poseId + QLatin1Char('/') + QString::number(sc.view);
    auto &cache = frameCache();
    if (!cache.contains(key)) cache.insert(key, computeFrame(rig, dims, cam));
    const Frame f = cache.value(key);

    // fit: subject fills the card with a little air; the floor sits at ~90 % of the height
    // a minimum stage size keeps the coach roughly the same size across exercises
    const double w = qMax(f.maxX - f.minX + 0.30, 1.55), h = qMax(f.maxY - f.minY + 0.22, 1.55);
    cam.S = qMin(r.width() / w, r.height() / h);
    const double cx = (f.minX + f.maxX) / 2, cy = (f.minY + f.maxY) / 2;
    cam.O = QPointF(r.center().x() - cx * cam.S, r.center().y() + cy * cam.S + 0.02 * r.height());

    RigSkeleton sk;
    RigPose pose;
    rig.solve(phase, dims, &sk, &pose);

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setClipRect(r);
    if (sc.background) {
        QLinearGradient bg(r.topLeft(), r.bottomLeft());
        bg.setColorAt(0, sc.cardTop);
        bg.setColorAt(1, sc.cardBottom);
        p->fillRect(r, bg);
    }
    if (sc.shadow) {
        double minX = 1e9, maxX = -1e9;
        for (int j : {RJ_HEEL_L, RJ_TOE_L, RJ_HEEL_R, RJ_TOE_R, RJ_HAND_L, RJ_HAND_R, RJ_PELVIS, RJ_HEAD, RJ_KNEE_L, RJ_KNEE_R}) {
            if (sk.j[j].y > 0.35) continue;
            const double x = cam.sx(V3(sk.j[j]));
            minX = qMin(minX, x);
            maxX = qMax(maxX, x);
        }
        if (maxX >= minX) {
            const QPointF c = cam.pt(V3(0, 0, 0)) + QPointF((minX + maxX) / 2 * cam.S, 0);
            const double rx = ((maxX - minX) / 2 + 0.16) * cam.S, ry = 0.045 * cam.S;
            QRadialGradient g(c, rx);
            g.setColorAt(0, QColor(20, 22, 30, 46));
            g.setColorAt(0.7, QColor(20, 22, 30, 18));
            g.setColorAt(1, QColor(20, 22, 30, 0));
            p->save();
            p->translate(c);
            p->scale(1.0, ry / rx);
            p->translate(-c);
            p->setPen(Qt::NoPen);
            p->setBrush(g);
            p->drawEllipse(c, rx, rx);
            p->restore();
        }
    }

    QVector<Item> items;
    if (sc.props) addProps(items, rig, sk, pose, cam);
    addCoach(items, sk, cam, look, sc);
    std::stable_sort(items.begin(), items.end(), [](const Item &a, const Item &b) { return a.depth < b.depth; });
    for (const Item &it : items) it.draw(p);

    if (sc.skeleton) {
        static const int bones[][2] = {
            {RJ_PELVIS, RJ_NECK}, {RJ_NECK, RJ_HEAD},
            {RJ_NECK, RJ_SHOULDER_L}, {RJ_SHOULDER_L, RJ_ELBOW_L}, {RJ_ELBOW_L, RJ_HAND_L},
            {RJ_NECK, RJ_SHOULDER_R}, {RJ_SHOULDER_R, RJ_ELBOW_R}, {RJ_ELBOW_R, RJ_HAND_R},
            {RJ_PELVIS, RJ_HIP_L}, {RJ_HIP_L, RJ_KNEE_L}, {RJ_KNEE_L, RJ_ANKLE_L}, {RJ_ANKLE_L, RJ_HEEL_L}, {RJ_ANKLE_L, RJ_TOE_L},
            {RJ_PELVIS, RJ_HIP_R}, {RJ_HIP_R, RJ_KNEE_R}, {RJ_KNEE_R, RJ_ANKLE_R}, {RJ_ANKLE_R, RJ_HEEL_R}, {RJ_ANKLE_R, RJ_TOE_R}};
        p->setPen(QPen(QColor(14, 165, 233, 220), qMax(1.5, 0.008 * cam.S), Qt::SolidLine, Qt::RoundCap));
        for (const auto &b : bones) p->drawLine(cam.pt(V3(sk.j[b[0]])), cam.pt(V3(sk.j[b[1]])));
        p->setPen(QPen(Qt::white, 1.2));
        p->setBrush(QColor(0x0EA5E9));
        for (int j = 0; j < RJ_COUNT; ++j) p->drawEllipse(cam.pt(V3(sk.j[j])), 3.2, 3.2);
    }
    p->restore();
}

} // namespace mom::art
