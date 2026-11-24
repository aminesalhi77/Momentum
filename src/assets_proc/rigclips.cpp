// src/assets_proc/rigclips.cpp
#include "rigclips.h"

#include <QFile>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

void momentumInitRenderedResources();   // resources.cpp

namespace mom::art {

RigClips &RigClips::instance()
{
    momentumInitRenderedResources();
    static RigClips c;
    return c;
}

const RigClips::Meta &RigClips::meta(const QString &poseId)
{
    auto it = m_meta.find(poseId);
    if (it != m_meta.end()) return it.value();
    Meta m;
    QFile f(QStringLiteral(":/rigs/%1/meta.json").arg(poseId));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        m.frames = o.value(QStringLiteral("frames")).toInt();
        m.loopSeconds = o.value(QStringLiteral("loopSeconds")).toDouble(2.0);
        const QJsonObject views = o.value(QStringLiteral("views")).toObject();
        m.joints.resize(2);
        for (int v = 0; v < 2; ++v) {
            const QJsonArray frames = views.value(QString::number(v)).toObject().value(QStringLiteral("joints")).toArray();
            double x0 = 1, y0 = 1, x1 = 0, y1 = 0;
            for (const QJsonValue &fv : frames) {
                QVector<QPointF> js;
                for (const QJsonValue &jv : fv.toArray()) {
                    const QJsonArray a = jv.toArray();
                    const QPointF pt(a.at(0).toDouble(), a.at(1).toDouble());
                    js << pt;
                    x0 = qMin(x0, pt.x()); y0 = qMin(y0, pt.y());
                    x1 = qMax(x1, pt.x()); y1 = qMax(y1, pt.y());
                }
                m.joints[v] << js;
            }
            // pad for the head top, hands, feet and anything held
            m.bounds[v] = x1 > x0 ? QRectF(QPointF(x0, y0), QPointF(x1, y1)).adjusted(-0.09, -0.11, 0.09, 0.05)
                                  : QRectF(0.1, 0.1, 0.8, 0.8);
        }
        m.ok = m.frames > 0 && m.joints[0].size() == m.frames;
    }
    return m_meta.insert(poseId, m).value();
}

bool RigClips::has(const QString &poseId) { return meta(poseId).ok; }
int RigClips::frameCount(const QString &poseId) { return meta(poseId).frames; }
double RigClips::loopSeconds(const QString &poseId) { return meta(poseId).loopSeconds; }

QImage RigClips::load(const QString &path)
{
    if (QImage *img = m_images.object(path)) return *img;
    QImageReader r(path);
    QImage img = r.read();
    if (img.isNull()) return {};
    m_images.insert(path, new QImage(img));
    return img;
}

QImage RigClips::frame(const QString &poseId, int view, int index)
{
    const Meta &m = meta(poseId);
    if (!m.ok) return {};
    index = ((index % m.frames) + m.frames) % m.frames;
    return load(QStringLiteral(":/rigs/%1/v%2/f%3.jpg").arg(poseId).arg(view).arg(index, 3, 10, QLatin1Char('0')));
}

QImage RigClips::muscleOverlay(const QString &poseId, int view, int index, MuscleMask primary, MuscleMask secondary,
                               const QColor &pc, const QColor &sc)
{
    const Meta &m = meta(poseId);
    if (!m.ok || !(primary | secondary)) return {};
    index = ((index % m.frames) + m.frames) % m.frames;
    const QString key = QStringLiteral("%1/%2/%3/%4/%5/%6/%7")
                            .arg(poseId).arg(view).arg(index).arg(primary).arg(secondary).arg(pc.rgba()).arg(sc.rgba());
    if (QImage *img = m_overlays.object(key)) return *img;
    const QImage src = load(QStringLiteral(":/rigs/%1/v%2/m%3.png").arg(poseId).arg(view).arg(index, 3, 10, QLatin1Char('0')))
                           .convertToFormat(QImage::Format_ARGB32);
    if (src.isNull()) return {};
    QImage out(src.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    bool any = false;
    for (int y = 0; y < src.height(); ++y) {
        const QRgb *in = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < src.width(); ++x) {
            const int a = qAlpha(in[x]);
            if (a < 3) continue;
            const int idx = (qRed(in[x]) + 7) / 15;
            if (idx < 1 || idx > 16) continue;
            const quint32 bit = 1u << (idx - 1);
            const QColor *c = (primary & bit) ? &pc : (secondary & bit) ? &sc : nullptr;
            if (!c) continue;
            const int aa = a * c->alpha() / 255;
            o[x] = qRgba(c->red() * aa / 255, c->green() * aa / 255, c->blue() * aa / 255, aa);
            any = true;
        }
    }
    if (!any) out = QImage();
    m_overlays.insert(key, new QImage(out));
    return out;
}

QVector<QPointF> RigClips::joints(const QString &poseId, int view, int index)
{
    const Meta &m = meta(poseId);
    if (!m.ok || view < 0 || view > 1 || m.joints[view].isEmpty()) return {};
    index = ((index % m.frames) + m.frames) % m.frames;
    return m.joints[view].value(index);
}

QRectF RigClips::subjectBounds(const QString &poseId, int view)
{
    const Meta &m = meta(poseId);
    return m.ok ? m.bounds[qBound(0, view, 1)] : QRectF(0, 0, 1, 1);
}

} // namespace mom::art
