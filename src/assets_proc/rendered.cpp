// src/assets_proc/rendered.cpp
#include "rendered.h"

#include <QCache>
#include <QCoreApplication>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLinearGradient>
#include <QPaintDevice>
#include <QtMath>

void momentumInitRenderedResources();   // resources.cpp

namespace mom::art {

namespace {

QImage loadArt(const QString &path)
{
    momentumInitRenderedResources();
    static QHash<QString, QImage> cache;
    auto it = cache.find(path);
    if (it != cache.end()) return it.value();
    QImage img(path);
    if (!img.isNull()) img = img.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    cache.insert(path, img);
    return img;
}

const QJsonObject &meta()
{
    momentumInitRenderedResources();
    static QJsonObject m = [] {
        QFile f(QStringLiteral(":/art/meta.json"));
        return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject();
    }();
    return m;
}

QImage greyOf(const QImage &src)
{
    QImage g = src.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < g.height(); ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(g.scanLine(y));
        for (int x = 0; x < g.width(); ++x) {
            const int a = qAlpha(row[x]);
            if (!a) continue;
            const int v = (qRed(row[x]) * 11 + qGreen(row[x]) * 16 + qBlue(row[x]) * 5) / 32;
            const int d = v * 62 / 100 + a * 8 / 100;   // dim, keep a little lift so it still reads
            row[x] = qRgba(d, d, qMin(a, d + a * 4 / 100), a);
        }
    }
    return g;
}

} // namespace

QImage renderedEmblem(int leagueIndex, bool withNumeral)
{
    const League &l = Leagues::at(leagueIndex);
    if (withNumeral || l.numeral == 0) {
        QImage img = loadArt(QStringLiteral(":/art/emblems/%1.png").arg(l.key()));
        if (!img.isNull() || withNumeral) return img;
    }
    return loadArt(QStringLiteral(":/art/emblems/plain_%1.png").arg(Leagues::familyKey(l.family)));
}

QImage renderedTrophy(LeagueFamily family)
{
    return loadArt(QStringLiteral(":/art/trophies/%1.png").arg(Leagues::familyKey(family)));
}

QRectF trophyPlaqueRect(LeagueFamily family)
{
    const QJsonArray a = meta().value(QStringLiteral("trophies")).toObject()
                             .value(Leagues::familyKey(family)).toObject().value(QStringLiteral("plaque")).toArray();
    if (a.size() != 4) return QRectF(0.39, 0.80, 0.22, 0.075);
    return QRectF(QPointF(a[0].toDouble(), a[1].toDouble()), QPointF(a[2].toDouble(), a[3].toDouble())).normalized();
}

QImage renderedMedal(int tier) { return loadArt(QStringLiteral(":/art/medals/medal_%1.png").arg(qBound(0, tier, 3))); }

QImage renderedAchievementMedal(const QString &key)
{
    // engraved titles are English: only use them while the UI is untranslated
    if (QCoreApplication::translate("Achievements", "First Rep") != QLatin1String("First Rep")) return {};
    return loadArt(QStringLiteral(":/art/medals/ach_%1.png").arg(key));
}

QPointF medalFaceCenter()
{
    const QJsonArray c = meta().value(QStringLiteral("medal")).toObject().value(QStringLiteral("center")).toArray();
    return c.size() == 2 ? QPointF(c[0].toDouble(), c[1].toDouble()) : QPointF(0.5, 0.675);
}

double medalFaceRadius()
{
    return meta().value(QStringLiteral("medal")).toObject().value(QStringLiteral("radius")).toDouble(0.235);
}

bool hasRenderedAvatar() { return !loadArt(QStringLiteral(":/art/avatar/pose0.png")).isNull(); }

QImage renderedAvatar(int pose, const AvatarTint &t)
{
    pose = qBound(0, pose, 5);
    const QString key = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8%9%10|%11")
                            .arg(pose).arg(t.skin.rgba()).arg(t.top.rgba()).arg(t.topTrim.rgba())
                            .arg(t.bottom.rgba()).arg(t.shoes.rgba()).arg(0)
                            .arg(int(t.sleevesUpper)).arg(int(t.sleevesLower)).arg(int(t.longBottoms))
                            .arg(int(t.definition * 100));
    static QCache<QString, QImage> cache(24);
    if (QImage *c = cache.object(key)) return *c;
    const QImage shade = loadArt(QStringLiteral(":/art/avatar/pose%1.png").arg(pose));
    const QImage parts = QImage(QStringLiteral(":/art/avatar/pose%1_parts.png").arg(pose)).convertToFormat(QImage::Format_ARGB32);
    if (shade.isNull() || parts.size() != shade.size()) return {};

    // part -> colour (invalid = keep the neutral render: joints, eyes)
    QColor col[10];
    for (int i = 1; i <= 9; ++i) col[i] = t.skin;
    if (t.top.isValid()) {
        col[1] = t.top;
        if (t.sleevesUpper) col[2] = t.top;
        if (t.sleevesLower) col[3] = t.top;
    }
    if (t.bottom.isValid()) {
        col[5] = t.bottom;
        if (t.longBottoms) { col[6] = t.bottom; col[7] = t.bottom; }
        else col[6] = t.bottom;   // shorts cover the thigh
    }
    if (t.shoes.isValid()) col[8] = t.shoes;
    const double gain = 1.12 + 0.18 * t.definition;   // shading is ~0.9 grey: lift back to the colour

    QImage out = shade.copy();
    for (int y = 0; y < out.height(); ++y) {
        QRgb *o = reinterpret_cast<QRgb *>(out.scanLine(y));
        const QRgb *m = reinterpret_cast<const QRgb *>(parts.constScanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const int a = qAlpha(o[x]);
            if (!a) continue;
            const int cov = qAlpha(m[x]);
            if (cov < 4) continue;
            const int part = (qRed(m[x]) + 12) / 25;
            if (part < 1 || part > 9) continue;
            const QColor &c = col[part];
            // un-premultiply the shading value, multiply by the tint, keep specular as a lift
            const double s = qMin(1.0, qRed(o[x]) / double(a));
            double sh = s * gain;
            if (t.definition > 0) sh = 0.5 + (sh - 0.5) * (1.0 + 0.45 * t.definition);
            const double spec = qMax(0.0, s - 0.86) * 2.2;
            const double k = cov / 255.0;
            auto ch = [&](int base, int orig) {
                const double tinted = qBound(0.0, base / 255.0 * sh + spec, 1.0) * a;
                return int(orig * (1 - k) + tinted * k);
            };
            o[x] = qRgba(ch(c.red(), qRed(o[x])), ch(c.green(), qGreen(o[x])), ch(c.blue(), qBlue(o[x])), a);
        }
    }
    cache.insert(key, new QImage(out));
    return out;
}

void drawArt(QPainter *p, const QRectF &target, const QString &key, const QImage &img, const ArtFx &fx)
{
    if (img.isNull() || target.isEmpty()) return;
    // device pixels this draw covers (ignore horizontal squash from flips: scale for the full width)
    const QTransform wt = p->worldTransform();
    const double sx = std::hypot(wt.m11(), wt.m12()), sy = std::hypot(wt.m21(), wt.m22());
    const double dpr = p->device() ? p->device()->devicePixelRatioF() : 1.0;
    // quantise the scale (~4 % steps) so small per-frame changes (breathing, bob) reuse the cache
    const double s = std::exp2(std::round(std::log2(qMax(1e-3, qMax(sx, sy) * dpr)) * 16.0) / 16.0);
    const QSize px(qBound(8, int(std::ceil(target.width() * s)), 2048), qBound(8, int(std::ceil(target.height() * s)), 2048));

    static QCache<QString, QImage> scaled(160);
    const QString skey = QStringLiteral("%1@%2x%3%4").arg(key).arg(px.width()).arg(px.height()).arg(fx.grey ? "g" : "");
    QImage base;
    if (QImage *c = scaled.object(skey)) {
        base = *c;
    } else {
        base = img.scaled(px, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        if (fx.grey) base = greyOf(base);
        scaled.insert(skey, new QImage(base), 1);
    }
    QImage draw = base;
    if ((fx.sheen >= 0 && !fx.grey) || fx.darken > 0.01) {
        draw = base.copy();
        QPainter q(&draw);
        q.setCompositionMode(QPainter::CompositionMode_SourceAtop);   // stays inside the art's alpha
        if (fx.sheen >= 0 && !fx.grey) {
            const double w = draw.width(), h = draw.height();
            const double c = -0.6 + 2.2 * std::fmod(fx.sheen, 1.0);
            QLinearGradient g(QPointF((c - 0.25) * w, 0), QPointF((c + 0.05) * w, h));
            g.setColorAt(0.0, QColor(255, 255, 255, 0));
            g.setColorAt(0.5, QColor(255, 255, 255, int(255 * fx.sheenStrength)));
            g.setColorAt(1.0, QColor(255, 255, 255, 0));
            q.fillRect(draw.rect(), g);
        }
        if (fx.darken > 0.01) q.fillRect(draw.rect(), QColor(0, 0, 0, int(255 * qBound(0.0, fx.darken, 1.0))));
    }
    const bool smooth = p->testRenderHint(QPainter::SmoothPixmapTransform);
    p->setRenderHint(QPainter::SmoothPixmapTransform, true);
    p->drawImage(target, draw);
    p->setRenderHint(QPainter::SmoothPixmapTransform, smooth);
}

} // namespace mom::art
