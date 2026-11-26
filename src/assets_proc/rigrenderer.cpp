// src/assets_proc/rigrenderer.cpp
#include "rigrenderer.h"
#include "avatar.h"
#include "figure.h"
#include "rigclips.h"
#include "coach2d.h"

#include <QPainterPath>
#include <QtMath>
#include <algorithm>

namespace mom::art {

namespace {

RigVec3 v3(double x, double y, double z) { return RigVec3{float(x), float(y), float(z)}; }
RigVec3 add(RigVec3 a, RigVec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
RigVec3 sub(RigVec3 a, RigVec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
RigVec3 mul(RigVec3 a, double k) { return v3(a.x * k, a.y * k, a.z * k); }
RigVec3 dirDeg(double deg) { const double a = qDegreesToRadians(deg); return v3(std::cos(a), std::sin(a), 0); }
double len(QPointF p) { return std::hypot(p.x(), p.y()); }
QPointF unit(QPointF p) { const double l = len(p); return l > 1e-9 ? p / l : QPointF(1, 0); }
QPointF perp(QPointF p) { return QPointF(-p.y(), p.x()); }
QColor alpha(QColor c, double a) { c.setAlphaF(qBound(0.0, a, 1.0)); return c; }

// Polished cylinder (bars, tubes, handles) drawn between two screen points.
void rod(QPainter *p, QPointF a, QPointF b, double w, const QColor &base, bool chrome = true)
{
    const QPointF n = perp(unit(b - a));
    QLinearGradient g((a + b) / 2 + n * (w / 2), (a + b) / 2 - n * (w / 2));
    if (chrome) {
        g.setColorAt(0.00, base.darker(160));
        g.setColorAt(0.25, base.lighter(165));
        g.setColorAt(0.45, base.lighter(115));
        g.setColorAt(0.75, base.darker(135));
        g.setColorAt(1.00, base.darker(190));
    } else {
        g.setColorAt(0, base.lighter(125));
        g.setColorAt(1, base.darker(150));
    }
    p->setPen(QPen(QBrush(g), w, Qt::SolidLine, Qt::RoundCap));
    p->drawLine(a, b);
}

// Olympic plate (normal along the lateral axis): full disc in side view, edge-on in front view.
void plate(QPainter *p, const Projector &pr, RigVec3 c, double radius, double thick, const QColor &rubber)
{
    const QPointF C = pr.pt(c);
    const double R = radius * pr.scale;
    if (pr.view == RIG_VIEW_FRONT) {
        const double t = thick * pr.scale;
        QLinearGradient g(C - QPointF(t, 0), C + QPointF(t, 0));
        g.setColorAt(0, rubber.lighter(150));
        g.setColorAt(0.5, rubber);
        g.setColorAt(1, rubber.darker(170));
        p->setPen(QPen(QColor(0, 0, 0, 90), 1));
        p->setBrush(g);
        p->drawRoundedRect(QRectF(C.x() - t, C.y() - R, 2 * t, 2 * R), t * 0.7, t * 0.7);
        return;
    }
    QRadialGradient g(C - QPointF(R * 0.35, R * 0.45), R * 1.4);
    g.setColorAt(0, rubber.lighter(170));
    g.setColorAt(0.5, rubber);
    g.setColorAt(1, rubber.darker(180));
    p->setPen(Qt::NoPen);
    p->setBrush(g);
    p->drawEllipse(C, R, R);
    // raised lip + inner well
    p->setPen(QPen(alpha(Qt::white, 0.16), qMax(1.0, R * 0.05)));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(C, R * 0.90, R * 0.90);
    p->setPen(QPen(alpha(Qt::black, 0.35), qMax(1.0, R * 0.04)));
    p->drawEllipse(C, R * 0.62, R * 0.62);
    // chrome hub
    QRadialGradient hub(C - QPointF(R * 0.06, R * 0.08), R * 0.24);
    hub.setColorAt(0, QColor(0xF1F5F9));
    hub.setColorAt(1, QColor(0x64748B));
    p->setPen(Qt::NoPen);
    p->setBrush(hub);
    p->drawEllipse(C, R * 0.22, R * 0.22);
    p->setBrush(QColor(0x0B0F19));
    p->drawEllipse(C, R * 0.09, R * 0.09);
}

void hexHead(QPainter *p, const Projector &pr, RigVec3 c, double r, double thick)
{
    const QPointF C = pr.pt(c);
    const double R = r * pr.scale;
    if (pr.view == RIG_VIEW_FRONT) {
        const double t = thick * pr.scale;
        QLinearGradient g(C - QPointF(0, R), C + QPointF(0, R));
        g.setColorAt(0, QColor(0x475569));
        g.setColorAt(0.5, QColor(0x1F2937));
        g.setColorAt(1, QColor(0x0B0F19));
        p->setPen(Qt::NoPen);
        p->setBrush(g);
        p->drawRoundedRect(QRectF(C.x() - t, C.y() - R, 2 * t, 2 * R), 2, 2);
        return;
    }
    QPolygonF hex;
    for (int i = 0; i < 6; ++i) hex << C + QPointF(std::cos(i * M_PI / 3) * R, std::sin(i * M_PI / 3) * R);
    QLinearGradient g(C - QPointF(R, R), C + QPointF(R, R));
    g.setColorAt(0, QColor(0x64748B));
    g.setColorAt(0.5, QColor(0x1F2937));
    g.setColorAt(1, QColor(0x05070C));
    p->setPen(QPen(alpha(Qt::white, 0.12), 1));
    p->setBrush(g);
    p->drawPolygon(hex);
}

void pad(QPainter *p, const QRectF &r, const QColor &leather = QColor(0x7F1D1D))
{
    QLinearGradient g(r.topLeft(), r.bottomLeft());
    g.setColorAt(0, leather.lighter(145));
    g.setColorAt(0.25, leather);
    g.setColorAt(1, leather.darker(170));
    p->setPen(Qt::NoPen);
    p->setBrush(g);
    const double rr = qMin(r.height(), r.width()) * 0.35;
    p->drawRoundedRect(r, rr, rr);
    p->setPen(QPen(alpha(Qt::white, 0.18), 1, Qt::DashLine));
    p->drawLine(QPointF(r.left() + rr, r.top() + r.height() * 0.22), QPointF(r.right() - rr, r.top() + r.height() * 0.22));
}

QColor kSteel(0x94A3B8);
QColor kFrame(0x334155);

} // namespace

RigRenderer::RigRenderer() { rig_default_dims(&m_dims); }

void RigRenderer::setExercise(const ExerciseRig *rig, MuscleMask primary, MuscleMask secondary)
{
    m_rig = rig ? rig : &PoseLibrary::fallback();
    m_primary = primary;
    m_secondary = secondary;
    m_stage.clear();
}

QRectF RigRenderer::stage(int view)
{
    if (m_stage.contains(view)) return m_stage.value(view);
    double minX = 1e9, maxX = -1e9, minY = -0.04, maxY = -1e9;
    auto add2 = [&](const RigVec3 &v, double padM) {
        float sx, sy, d;
        rig_project_point(v, view, &sx, &sy, &d);
        minX = qMin(minX, double(sx) - padM); maxX = qMax(maxX, double(sx) + padM);
        minY = qMin(minY, double(sy) - padM); maxY = qMax(maxY, double(sy) + padM);
    };
    for (int i = 0; i < 24; ++i) {
        RigSkeleton s;
        m_rig->solve(i / 24.0f, m_dims, &s);
        for (int j = 0; j < RJ_COUNT; ++j) add2(s.j[j], j == RJ_HEAD ? m_dims.headR + 0.06 : 0.12);
    }
    auto addW = [&](double x, double y, double z = 0) { add2(v3(x, y, z), 0.05); };
    switch (m_rig->prop) {
    case RigProp::Barbell: case RigProp::BarbellBack: addW(0, 0.0, 1.0); addW(0, 0.0, -1.0); break;
    case RigProp::BenchBarbell: addW(-0.62, 0.46); addW(0.48, 0.46); addW(0, 0.5, 1.0); addW(0, 0.5, -1.0); break;
    case RigProp::PullupBar: addW(0, m_rig->params.anchorY + 0.12, 1.0); addW(0, m_rig->params.anchorY + 0.12, -1.0); break;
    case RigProp::DipBars: addW(-0.5, 0.0); addW(0.5, 0.0); break;
    case RigProp::CableFace: if (view == RIG_VIEW_SIDE) addW(1.18, 2.05); break;
    case RigProp::CableHigh: if (view == RIG_VIEW_SIDE) addW(0.84, 2.15); break;
    case RigProp::LegPress: addW(1.05, 1.32); addW(-0.65, 0.0); break;
    case RigProp::LegCurl: addW(-1.05, 0.5); addW(0.70, 0.5); break;
    default: break;
    }
    const double w = qMax(maxX - minX, 1.1), h = qMax(maxY - minY, 1.5);
    const QRectF st((minX + maxX) / 2 - w / 2, (minY + maxY) / 2 - h / 2, w, h);
    m_stage.insert(view, st);
    return st;
}

bool RigRenderer::hasClip() const
{
    return m_rig && RigClips::instance().has(m_rig->poseId);
}

// Places the square clip frame inside r: covers r where possible, but never crops the subject.
static QRectF clipTarget(const QRectF &r, const QRectF &subject, QSizeF img)
{
    const double cover = qMax(r.width() / img.width(), r.height() / img.height());
    const double fit = qMin(r.width() / (subject.width() * img.width()), r.height() / (subject.height() * img.height()));
    const double s = qMin(cover, fit);
    const QSizeF sz(img.width() * s, img.height() * s);
    // centre on the subject, then clamp so the image edges stay outside r when it covers
    QPointF c(subject.center().x() * sz.width(), subject.center().y() * sz.height());
    double x = r.center().x() - c.x(), y = r.center().y() - c.y();
    if (sz.width() >= r.width()) x = qBound(r.right() - sz.width(), x, r.left());
    else x = r.center().x() - sz.width() / 2;
    if (sz.height() >= r.height()) y = qBound(r.bottom() - sz.height(), y, r.top());
    else y = r.center().y() - sz.height() / 2;
    return QRectF(QPointF(x, y), sz);
}

void RigRenderer::paintClip(QPainter *p, const QRectF &r, float phase, const RigRenderOptions &o)
{
    RigClips &clips = RigClips::instance();
    const QString &id = m_rig->poseId;
    const int view = qBound(0, o.view, 1);
    const int n = clips.frameCount(id);
    const double fpos = double(phase) * n;
    const int i0 = int(std::floor(fpos)) % n, i1 = (i0 + 1) % n;
    // hold each rendered frame crisp and blend only around the midpoint: smooth playback without
    // the double image a full-length crossfade gives on fast moves
    const double raw = fpos - std::floor(fpos);
    const double u = qBound(0.0, (raw - 0.3) / 0.4, 1.0);
    const double t = u * u * (3 - 2 * u);
    const QImage a = clips.frame(id, view, i0), b = clips.frame(id, view, i1);
    if (a.isNull()) return;
    const QRectF target = clipTarget(r, clips.subjectBounds(id, view), a.size());

    p->save();
    p->setClipRect(r, Qt::IntersectClip);
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);
    if (!target.contains(r)) {
        // letterbox: stretch the frame's outer backdrop columns/rows so the studio continues seamlessly
        const int sw = qMax(2, a.width() / 60), sh = qMax(2, a.height() / 60);
        if (target.left() > r.left())
            p->drawImage(QRectF(r.left(), target.top(), target.left() - r.left() + 1, target.height()), a, QRectF(0, 0, sw, a.height()));
        if (target.right() < r.right())
            p->drawImage(QRectF(target.right() - 1, target.top(), r.right() - target.right() + 1, target.height()), a,
                         QRectF(a.width() - sw, 0, sw, a.height()));
        if (target.top() > r.top())
            p->drawImage(QRectF(r.left(), r.top(), r.width(), target.top() - r.top() + 1), a, QRectF(0, 0, a.width(), sh));
        if (target.bottom() < r.bottom())
            p->drawImage(QRectF(r.left(), target.bottom() - 1, r.width(), r.bottom() - target.bottom() + 1), a,
                         QRectF(0, a.height() - sh, a.width(), sh));
    }
    p->drawImage(target, a);
    if (!b.isNull() && t > 0.03) {     // crossfade to the next rendered frame
        p->setOpacity(t);
        p->drawImage(target, b);
        p->setOpacity(1.0);
    }
    if (o.muscles && (m_primary | m_secondary)) {
        // multiply keeps the 3D shading under the tint (reads as coloured muscle, not paint)
        const QColor pc(255, 70, 60, 230), sc(255, 196, 60, 200);
        p->setCompositionMode(QPainter::CompositionMode_Multiply);
        const QImage ma = clips.muscleOverlay(id, view, i0, m_primary, m_secondary, pc, sc);
        if (!ma.isNull()) {
            p->setOpacity(t > 0.5 ? 1.0 - (t - 0.5) : 1.0);
            p->drawImage(target, ma);
            if (t > 0.5) {
                const QImage mb = clips.muscleOverlay(id, view, i1, m_primary, m_secondary, pc, sc);
                if (!mb.isNull()) {
                    p->setOpacity(t - 0.5);
                    p->drawImage(target, mb);
                }
            }
            p->setOpacity(1.0);
        }
        p->setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
    if (o.skeleton) {
        const QVector<QPointF> ja = clips.joints(id, view, i0), jb = clips.joints(id, view, i1);
        if (ja.size() == RJ_COUNT && jb.size() == RJ_COUNT) {
            auto P = [&](int j) {
                const QPointF q = ja[j] * (1 - t) + jb[j] * t;
                return QPointF(target.left() + q.x() * target.width(), target.top() + q.y() * target.height());
            };
            static const int bones[][2] = {
                {RJ_PELVIS, RJ_NECK}, {RJ_NECK, RJ_HEAD}, {RJ_NECK, RJ_SHOULDER_L}, {RJ_NECK, RJ_SHOULDER_R},
                {RJ_SHOULDER_L, RJ_ELBOW_L}, {RJ_ELBOW_L, RJ_HAND_L}, {RJ_SHOULDER_R, RJ_ELBOW_R}, {RJ_ELBOW_R, RJ_HAND_R},
                {RJ_PELVIS, RJ_HIP_L}, {RJ_PELVIS, RJ_HIP_R}, {RJ_HIP_L, RJ_KNEE_L}, {RJ_KNEE_L, RJ_ANKLE_L},
                {RJ_ANKLE_L, RJ_TOE_L}, {RJ_HIP_R, RJ_KNEE_R}, {RJ_KNEE_R, RJ_ANKLE_R}, {RJ_ANKLE_R, RJ_TOE_R}};
            p->setRenderHint(QPainter::Antialiasing, true);
            const double w = qMax(1.5, target.width() * 0.006);
            p->setPen(QPen(QColor(15, 23, 42, 170), w + 2.5, Qt::SolidLine, Qt::RoundCap));
            for (const auto &bn : bones) p->drawLine(P(bn[0]), P(bn[1]));
            p->setPen(QPen(QColor(125, 211, 252, 235), w, Qt::SolidLine, Qt::RoundCap));
            for (const auto &bn : bones) p->drawLine(P(bn[0]), P(bn[1]));
            p->setPen(QPen(QColor(15, 23, 42), 1.2));
            p->setBrush(QColor(0xF59E0B));
            for (int j = 0; j < RJ_COUNT; ++j)
                if (j != RJ_HEEL_L && j != RJ_HEEL_R) p->drawEllipse(P(j), w * 1.6, w * 1.6);
        }
    }
    p->restore();
}

void RigRenderer::paint(QPainter *p, const QRectF &r, float phase, const RigRenderOptions &o)
{
    if (!m_rig) setExercise(&PoseLibrary::fallback(), 0, 0);
    if (o.coach) {
        CoachScene sc;
        sc.view = o.view;
        sc.props = o.props;
        sc.background = o.background;
        sc.skeleton = o.skeleton;
        if (o.muscles) {
            sc.primary = m_primary;
            sc.secondary = m_secondary;
            sc.pulse = 0.5 + 0.5 * std::sin(phase * 2 * M_PI * 2);
        }
        paintCoach(p, r, *m_rig, phase, sc);
        return;
    }
    if (o.clips && hasClip()) {
        paintClip(p, r, phase, o);
        return;
    }
    RigSkeleton sk;
    RigPose pose;
    m_rig->solve(phase, m_dims, &sk, &pose);

    const QRectF st = stage(o.view);
    const double padF = 0.07;
    const double scale = qMin(r.width() * (1 - 2 * padF) / st.width(), r.height() * (1 - 2 * padF) / st.height());
    Projector pr;
    pr.view = o.view;
    pr.scale = scale;
    pr.origin = QPointF(r.center().x() - st.center().x() * scale, r.center().y() + st.center().y() * scale);

    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setClipRect(r);
    const bool side = o.view == RIG_VIEW_SIDE;
    auto J = [&](int j) { return sk.j[j]; };
    const RigVec3 up = dirDeg(sk.trunkAngle), fwd = dirDeg(sk.trunkAngle - 90.0), lat = v3(0, 0, 1);
    const double S = scale;

    // ---- floor: soft reflective band + contact shadow -------------------------------
    if (o.floor) {
        const double gy = pr.pt(v3(0, 0, 0)).y();
        QLinearGradient fl(QPointF(0, gy), QPointF(0, r.bottom()));
        fl.setColorAt(0, QColor(255, 255, 255, 16));
        fl.setColorAt(1, QColor(255, 255, 255, 0));
        p->fillRect(QRectF(r.left(), gy, r.width(), r.bottom() - gy), fl);
        QLinearGradient line(QPointF(r.left(), gy), QPointF(r.right(), gy));
        line.setColorAt(0, QColor(255, 255, 255, 0));
        line.setColorAt(0.5, QColor(255, 255, 255, 40));
        line.setColorAt(1, QColor(255, 255, 255, 0));
        p->setPen(QPen(QBrush(line), 1.2));
        p->drawLine(QPointF(r.left(), gy), QPointF(r.right(), gy));
        double minX = 1e9, maxX = -1e9;
        for (int j : {RJ_HEEL_L, RJ_TOE_L, RJ_HEEL_R, RJ_TOE_R, RJ_HAND_L, RJ_HAND_R, RJ_PELVIS}) {
            const QPointF q = pr.pt(J(j));
            if (q.y() > gy - 0.45 * S) { minX = qMin(minX, q.x()); maxX = qMax(maxX, q.x()); }
        }
        if (maxX > minX - 1) {
            const QPointF c((minX + maxX) / 2, gy);
            const double rx = (maxX - minX) / 2 + 0.12 * S;
            QRadialGradient g(c, rx);
            g.setColorAt(0, QColor(0, 0, 0, 120));
            g.setColorAt(1, QColor(0, 0, 0, 0));
            p->setPen(Qt::NoPen);
            p->setBrush(g);
            p->drawEllipse(c, rx, 0.05 * S);
        }
    }

    QVector<DrawItem> items;
    const RigVec3 hl = J(RJ_HAND_L), hr = J(RJ_HAND_R), hm = mul(add(hl, hr), 0.5);
    const RigVec3 neck = J(RJ_NECK), pel = J(RJ_PELVIS);

    // ---- environment props (behind the body) --------------------------------------
    if (o.props) {
        switch (m_rig->prop) {
        case RigProp::Mat:
            items.push_back({-5, [=](QPainter *q) {
                const QPointF a = pr.pt(v3(-1.15, 0, side ? 0 : -0.45)), b = pr.pt(v3(1.45, 0, side ? 0 : 0.45));
                const QRectF m(QPointF(qMin(a.x(), b.x()), a.y() - 0.022 * S), QPointF(qMax(a.x(), b.x()), a.y() + 0.006 * S));
                QLinearGradient g(m.topLeft(), m.bottomLeft());
                g.setColorAt(0, QColor(0x155E75));
                g.setColorAt(1, QColor(0x083344));
                q->setPen(Qt::NoPen);
                q->setBrush(g);
                q->drawRoundedRect(m, 0.012 * S, 0.012 * S);
            }});
            break;
        case RigProp::BenchBarbell:
            items.push_back({-5, [=](QPainter *q) {
                const double top = 0.45;
                if (side) {
                    rod(q, pr.pt(v3(-0.29, 1.30, 0)), pr.pt(v3(-0.29, 0.02, 0)), 0.035 * S, kFrame, false);   // rack upright
                    rod(q, pr.pt(v3(-0.29, 1.12, 0)), pr.pt(v3(-0.20, 1.12, 0)), 0.03 * S, kSteel);           // J-hook
                    for (double x : {-0.46, 0.33}) rod(q, pr.pt(v3(x, top - 0.08, 0)), pr.pt(v3(x, 0.02, 0)), 0.04 * S, kFrame, false);
                    rod(q, pr.pt(v3(-0.55, 0.02, 0)), pr.pt(v3(0.42, 0.02, 0)), 0.035 * S, kFrame, false);
                    pad(q, QRectF(pr.pt(v3(-0.62, top, 0)), pr.pt(v3(0.48, top - 0.085, 0))).normalized());
                } else {
                    rod(q, pr.pt(v3(0, top - 0.08, 0)), pr.pt(v3(0, 0.02, 0)), 0.05 * S, kFrame, false);
                    pad(q, QRectF(pr.pt(v3(0, top, -0.16)), pr.pt(v3(0, top - 0.085, 0.16))).normalized());
                }
            }});
            break;
        case RigProp::DipBars:
            items.push_back({-5, [=](QPainter *q) {
                const double h = 0.5 * (J(RJ_HAND_L).y + J(RJ_HAND_R).y);
                for (double z : {0.24, -0.24}) {
                    if (side) {
                        rod(q, pr.pt(v3(-0.42, h, z)), pr.pt(v3(-0.42, 0.01, z)), 0.04 * S, kFrame, false);
                        rod(q, pr.pt(v3(0.40, h, z)), pr.pt(v3(0.40, 0.01, z)), 0.04 * S, kFrame, false);
                        rod(q, pr.pt(v3(-0.48, h, z)), pr.pt(v3(0.46, h, z)), 0.038 * S, kSteel);
                    } else {
                        rod(q, pr.pt(v3(0, h, z)), pr.pt(v3(0, 0.01, z)), 0.04 * S, kFrame, false);
                    }
                }
            }});
            break;
        case RigProp::PullupBar:
            items.push_back({-5, [=](QPainter *q) {
                const double y = m_rig->params.anchorY, x = m_rig->params.anchorX;
                if (!side) {
                    for (double z : {-0.92, 0.92}) rod(q, pr.pt(v3(x, y - 0.02, z)), pr.pt(v3(x, y + 0.42, z)), 0.05 * S, kFrame, false);
                } else {
                    rod(q, pr.pt(v3(x, y, 0)), pr.pt(v3(x - 0.30, y + 0.40, 0)), 0.045 * S, kFrame, false);
                }
            }});
            break;
        case RigProp::CableFace:
        case RigProp::CableHigh:
            if (side) {
                items.push_back({-5, [=](QPainter *q) {
                    const bool high = m_rig->prop == RigProp::CableHigh;
                    const double tx = high ? 0.74 : 1.08;
                    const QRectF tower(pr.pt(v3(tx, 2.12, 0)), pr.pt(v3(tx + 0.12, 0, 0)));
                    QLinearGradient g(tower.normalized().topLeft(), tower.normalized().topRight());
                    g.setColorAt(0, kFrame.lighter(140));
                    g.setColorAt(1, kFrame.darker(160));
                    q->setPen(Qt::NoPen);
                    q->setBrush(g);
                    q->drawRect(tower.normalized());
                    for (int i = 0; i < 12; ++i) {   // weight stack
                        const double y = 0.40 + i * 0.05;
                        q->fillRect(QRectF(pr.pt(v3(tx + 0.015, y + 0.042, 0)), pr.pt(v3(tx + 0.105, y, 0))).normalized(),
                                    i % 2 ? QColor(0x111827) : QColor(0x1F2937));
                    }
                    const QPointF pul = pr.pt(high ? v3(0.70, 2.02, 0) : v3(1.04, 1.52, 0));
                    q->setPen(QPen(QColor(0x0B0F19), 1));
                    q->setBrush(QColor(0x64748B));
                    q->drawEllipse(pul, 0.035 * S, 0.035 * S);
                }});
            }
            break;
        case RigProp::LegPress:
            items.push_back({-5, [=](QPainter *q) {
                rod(q, pr.pt(v3(-0.05, 0.42, 0)), pr.pt(v3(1.05, 1.30, 0)), 0.05 * S, kFrame, false);
                rod(q, pr.pt(v3(-0.65, 0.02, 0)), pr.pt(v3(1.10, 0.02, 0)), 0.04 * S, kFrame, false);
                rod(q, pr.pt(v3(0.95, 1.22, 0)), pr.pt(v3(0.95, 0.02, 0)), 0.04 * S, kFrame, false);
                const RigVec3 base = sub(pel, mul(fwd, 0.12));
                QPolygonF back;
                for (RigVec3 v : {sub(base, mul(up, 0.08)), add(base, mul(up, 0.66)),
                                  add(sub(base, mul(fwd, 0.10)), mul(up, 0.66)), sub(sub(base, mul(fwd, 0.10)), mul(up, 0.08))})
                    back << pr.pt(v);
                QLinearGradient g(back[0], back[3]);
                g.setColorAt(0, QColor(0x991B1B));
                g.setColorAt(1, QColor(0x450A0A));
                q->setPen(Qt::NoPen);
                q->setBrush(g);
                q->drawPolygon(back);
                rod(q, pr.pt(v3(pel.x - 0.1, pel.y - 0.14, 0)), pr.pt(v3(pel.x - 0.1, 0.02, 0)), 0.06 * S, kFrame, false);
            }});
            break;
        case RigProp::LegCurl:
            items.push_back({-5, [=](QPainter *q) {
                const double top = 0.49;
                if (side) {
                    for (double x : {-0.85, 0.45}) rod(q, pr.pt(v3(x, top - 0.08, 0)), pr.pt(v3(x, 0.02, 0)), 0.04 * S, kFrame, false);
                    pad(q, QRectF(pr.pt(v3(-1.0, top, 0)), pr.pt(v3(0.62, top - 0.08, 0))).normalized());
                } else {
                    pad(q, QRectF(pr.pt(v3(0, top, -0.17)), pr.pt(v3(0, top - 0.08, 0.17))).normalized());
                }
            }});
            break;
        default: break;
        }

        // ---- handheld / moving props (depth sorted with the limbs) -----------------
        switch (m_rig->prop) {
        case RigProp::Barbell:
        case RigProp::BarbellBack:
        case RigProp::BenchBarbell: {
            RigVec3 bc = hm;
            if (m_rig->prop == RigProp::BarbellBack) bc = sub(sub(neck, mul(fwd, 0.10)), mul(up, 0.05));
            items.push_back({0.0, [=](QPainter *q) {
                rod(q, pr.pt(sub(bc, mul(lat, 0.56))), pr.pt(add(bc, mul(lat, 0.56))), 0.028 * S, QColor(0xCBD5E1));
                // knurl marks
                if (!side) {
                    q->setPen(QPen(alpha(Qt::black, 0.25), 1));
                    for (double z = -0.40; z <= 0.40; z += 0.03)
                        if (std::abs(z) > 0.08) {
                            const QPointF k = pr.pt(add(bc, mul(lat, z)));
                            q->drawLine(k + QPointF(0, -0.012 * S), k + QPointF(0, 0.012 * S));
                        }
                }
            }});
            for (double sgn : {-1.0, 1.0}) {
                const RigVec3 sleeveA = add(bc, mul(lat, 0.56 * sgn)), sleeveB = add(bc, mul(lat, 1.0 * sgn));
                // In side view the near-side plates sit between the camera and the lifter. Draw them as an
                // "x-ray" disc (translucent body, crisp rim) so the torso and the bar path stay readable.
                const bool ghost = side && pr.depth(sleeveB) > pr.depth(bc) + 0.2;
                items.push_back({pr.depth(sleeveB) - 0.001, [=](QPainter *q) {
                    if (ghost) q->setOpacity(0.35);
                    rod(q, pr.pt(sleeveA), pr.pt(sleeveB), 0.044 * S, QColor(0xE2E8F0));
                    q->setOpacity(1.0);
                }});
                for (double z : {0.62, 0.70}) {
                    const RigVec3 pc = add(bc, mul(lat, z * sgn));
                    const double rad = z > 0.65 ? 0.17 : 0.225;
                    const QColor rubber = z > 0.65 ? QColor(0x1E3A8A) : QColor(0x1F2937);
                    items.push_back({pr.depth(pc), [=](QPainter *q) {
                        if (!ghost) { plate(q, pr, pc, rad, 0.032, rubber); return; }
                        q->setOpacity(0.26);
                        plate(q, pr, pc, rad, 0.032, rubber);
                        q->setOpacity(1.0);
                        if (z < 0.65) {   // one outline for the plate stack
                            const QPointF c = pr.pt(pc);
                            q->setBrush(Qt::NoBrush);
                            q->setPen(QPen(alpha(QColor(0xE2E8F0), 0.55), qMax(1.0, 0.006 * S)));
                            q->drawEllipse(c, rad * S, rad * S);
                            q->setPen(QPen(alpha(QColor(0xE2E8F0), 0.35), qMax(1.0, 0.004 * S)));
                            q->drawEllipse(c, 0.035 * S, 0.035 * S);
                        }
                    }});
                }
            }
            break;
        }
        case RigProp::Dumbbells:
            for (RigVec3 h : {hl, hr}) {
                items.push_back({pr.depth(h) - 0.001, [=](QPainter *q) {
                    rod(q, pr.pt(sub(h, mul(lat, 0.11))), pr.pt(add(h, mul(lat, 0.11))), 0.022 * S, QColor(0xCBD5E1));
                }});
                for (double z : {-0.11, 0.11}) {
                    const RigVec3 pc = add(h, mul(lat, z));
                    items.push_back({pr.depth(pc), [=](QPainter *q) { hexHead(q, pr, pc, 0.068, 0.035); }});
                }
            }
            break;
        case RigProp::DumbbellTwoHand:
            items.push_back({pr.depth(hm) - 0.001, [=](QPainter *q) {
                rod(q, pr.pt(sub(hm, mul(lat, 0.13))), pr.pt(add(hm, mul(lat, 0.13))), 0.026 * S, QColor(0xCBD5E1));
            }});
            for (double z : {-0.13, 0.13}) {
                const RigVec3 pc = add(hm, mul(lat, z));
                items.push_back({pr.depth(pc), [=](QPainter *q) { hexHead(q, pr, pc, 0.09, 0.045); }});
            }
            break;
        case RigProp::PullupBar: {
            const RigVec3 bc = v3(m_rig->params.anchorX, m_rig->params.anchorY, 0);
            items.push_back({0.0, [=](QPainter *q) {
                if (side) {
                    const QPointF c = pr.pt(bc);
                    QRadialGradient g(c - QPointF(0.01 * S, 0.01 * S), 0.03 * S);
                    g.setColorAt(0, QColor(0xF1F5F9));
                    g.setColorAt(1, QColor(0x475569));
                    q->setPen(Qt::NoPen);
                    q->setBrush(g);
                    q->drawEllipse(c, 0.026 * S, 0.026 * S);
                } else {
                    rod(q, pr.pt(sub(bc, mul(lat, 0.95))), pr.pt(add(bc, mul(lat, 0.95))), 0.04 * S, QColor(0xCBD5E1));
                }
            }});
            break;
        }
        case RigProp::CableFace:
        case RigProp::CableHigh: {
            const bool high = m_rig->prop == RigProp::CableHigh;
            const RigVec3 pulley = high ? v3(0.70, 2.02, 0) : v3(1.04, 1.52, 0);
            items.push_back({side ? -0.5 : 2.0, [=](QPainter *q) {
                const QPointF H = pr.pt(hm);
                if (side) {
                    q->setPen(QPen(QColor(0xCBD5E1), 1.3));
                    q->drawLine(pr.pt(pulley), H);
                }
                const QPointF knot = pr.pt(add(hm, mul(sub(pulley, hm), 0.08)));
                q->setPen(QPen(QColor(0x0B0F19), 0.026 * S, Qt::SolidLine, Qt::RoundCap));
                q->drawLine(pr.pt(hl), knot);
                q->drawLine(pr.pt(hr), knot);
                q->setPen(QPen(QColor(0x334155), 0.016 * S, Qt::SolidLine, Qt::RoundCap));
                q->drawLine(pr.pt(hl), knot);
                q->drawLine(pr.pt(hr), knot);
            }});
            break;
        }
        case RigProp::LegPress: {
            const RigVec3 am = mul(add(J(RJ_ANKLE_L), J(RJ_ANKLE_R)), 0.5);
            const double rl = std::hypot(1.10, 0.88);
            const RigVec3 rail = v3(1.10 / rl, 0.88 / rl, 0), nrm = v3(-0.88 / rl, 1.10 / rl, 0);
            const RigVec3 pc = add(am, mul(rail, 0.07));
            items.push_back({side ? 0.6 : 1.5, [=](QPainter *q) {
                QPolygonF pl;
                for (RigVec3 v : {add(add(pc, mul(nrm, 0.30)), mul(lat, -0.32)), add(add(pc, mul(nrm, 0.30)), mul(lat, 0.32)),
                                  add(sub(pc, mul(nrm, 0.22)), mul(lat, 0.32)), add(sub(pc, mul(nrm, 0.22)), mul(lat, -0.32))})
                    pl << pr.pt(v);
                QLinearGradient g(pl.boundingRect().topLeft(), pl.boundingRect().bottomRight());
                g.setColorAt(0, QColor(0x64748B));
                g.setColorAt(1, QColor(0x1E293B));
                q->setPen(Qt::NoPen);
                q->setBrush(g);
                q->drawPolygon(pl);
                if (side) plate(q, pr, add(add(pc, mul(rail, 0.14)), v3(0, 0, -0.4)), 0.20, 0.03, QColor(0x1F2937));
            }});
            break;
        }
        case RigProp::LegCurl: {
            const RigVec3 am = mul(add(J(RJ_ANKLE_L), J(RJ_ANKLE_R)), 0.5);
            const RigVec3 km = mul(add(J(RJ_KNEE_L), J(RJ_KNEE_R)), 0.5);
            items.push_back({side ? 0.6 : 1.0, [=](QPainter *q) {
                rod(q, pr.pt(add(km, v3(0, -0.07, 0))), pr.pt(add(am, v3(0, 0.08, 0))), 0.03 * S, kSteel);
                const QPointF R = pr.pt(add(am, v3(0.02, 0.075, 0)));
                if (side) {
                    QRadialGradient g(R - QPointF(0.015 * S, 0.015 * S), 0.07 * S);
                    g.setColorAt(0, QColor(0xB91C1C));
                    g.setColorAt(1, QColor(0x450A0A));
                    q->setPen(Qt::NoPen);
                    q->setBrush(g);
                    q->drawEllipse(R, 0.055 * S, 0.055 * S);
                } else {
                    pad(q, QRectF(R.x() - 0.2 * S, R.y() - 0.05 * S, 0.4 * S, 0.1 * S));
                }
            }});
            break;
        }
        case RigProp::JumpRope: {
            const double psi = qDegreesToRadians(90.0 - pose.prop);
            const double Rr = qMax(0.55, double(hm.y) - 0.02);
            const RigVec3 apex = v3(hm.x + std::cos(psi) * 0.55, hm.y + std::sin(psi) * Rr, 0);
            // the rope trails behind its rotation, so each half bows backwards along the swing
            const RigVec3 trail = v3(std::cos(psi + M_PI / 2) * 0.22, std::sin(psi + M_PI / 2) * 0.22, 0);
            items.push_back({pr.depth(apex) * 3.0, [=](QPainter *q) {
                QPainterPath rope;
                for (int i = 0; i <= 32; ++i) {
                    const double t = i / 32.0, b = std::sin(t * M_PI), bow = std::sin(t * M_PI) * std::sin(t * M_PI);
                    const RigVec3 base = add(hl, mul(sub(hr, hl), t));
                    const double sideBow = (t < 0.5 ? 1.0 : -1.0) * std::sin(t * 2 * M_PI) * 0.5;
                    const RigVec3 pp = v3(base.x + (apex.x - base.x) * b + trail.x * (bow * 0.3 + sideBow),
                                          base.y + (apex.y - base.y) * b + trail.y * (bow * 0.3 + sideBow),
                                          base.z * (1.0 - 0.15 * b));
                    const QPointF P = pr.pt(pp);
                    if (i == 0) rope.moveTo(P); else rope.lineTo(P);
                }
                q->setPen(QPen(QColor(0x0B0F19), 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                q->setBrush(Qt::NoBrush);
                q->drawPath(rope);
                q->setPen(QPen(QColor(0xF59E0B), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                q->drawPath(rope);
                for (RigVec3 h : {hl, hr}) rod(q, pr.pt(sub(h, v3(0, 0.05, 0))), pr.pt(add(h, v3(0, 0.06, 0))), 0.03 * S, QColor(0x334155), false);
            }});
            break;
        }
        default: break;
        }
    }

    // ---- the figure ----------------------------------------------------------------
    FigureStyle fs;
    if (o.useAvatar) {
        fs.skin = skinColor(o.look.skinTone);
        fs.hair = hairColor(o.look.hairColor);
        fs.hairStyle = o.look.hairStyle;
        fs.eye = eyeColor(o.look.eyeColor);
        fs.beard = o.look.beard;
        fs.glasses = o.look.glasses;
        fs.muscleDef = o.look.muscleDefLevel;
        fs.fat = bodyFat(o.look);
        fs.face = true;
        fs.shirt = true;
        fs.top = outfitBaseColor(o.look.outfitColor);
        fs.sleeves = 1;
    } else {
        fs.skin = QColor(0xC3CCD8);
        fs.muscleDef = 3;
        fs.face = false;
        fs.hairStyle = 2;
        fs.hair = QColor(0x273142);
        fs.shoe = QColor(0xE5E7EB);
        fs.sole = QColor(0x64748B);
    }
    fs.rim = o.rim;
    fs.rimStrength = 0.40;
    if (o.muscles) {
        fs.primary = m_primary;
        fs.secondary = m_secondary;
        fs.pulse = 0.85 + 0.15 * std::sin(phase * 2 * M_PI * 2);
    }
    buildFigure(items, pr, sk, m_dims, fs);

    std::stable_sort(items.begin(), items.end(), [](const DrawItem &a, const DrawItem &b) { return a.depth < b.depth; });
    for (const DrawItem &it : items) it.draw(p);

    // ---- skeleton overlay -----------------------------------------------------------
    if (o.skeleton) {
        static const int bones[][2] = {
            {RJ_PELVIS, RJ_NECK}, {RJ_NECK, RJ_HEAD},
            {RJ_NECK, RJ_SHOULDER_L}, {RJ_SHOULDER_L, RJ_ELBOW_L}, {RJ_ELBOW_L, RJ_HAND_L},
            {RJ_NECK, RJ_SHOULDER_R}, {RJ_SHOULDER_R, RJ_ELBOW_R}, {RJ_ELBOW_R, RJ_HAND_R},
            {RJ_PELVIS, RJ_HIP_L}, {RJ_HIP_L, RJ_KNEE_L}, {RJ_KNEE_L, RJ_ANKLE_L}, {RJ_ANKLE_L, RJ_HEEL_L}, {RJ_ANKLE_L, RJ_TOE_L},
            {RJ_PELVIS, RJ_HIP_R}, {RJ_HIP_R, RJ_KNEE_R}, {RJ_KNEE_R, RJ_ANKLE_R}, {RJ_ANKLE_R, RJ_HEEL_R}, {RJ_ANKLE_R, RJ_TOE_R}};
        p->setPen(QPen(QColor(34, 211, 238, 200), 1.6, Qt::SolidLine, Qt::RoundCap));
        for (const auto &b : bones) p->drawLine(pr.pt(J(b[0])), pr.pt(J(b[1])));
        p->setPen(QPen(QColor(0x0B0F19), 1.0));
        p->setBrush(QColor(0x67E8F9));
        for (int j = 0; j < RJ_COUNT; ++j) p->drawEllipse(pr.pt(J(j)), 3.2, 3.2);
    }
    p->restore();
}

} // namespace mom::art
