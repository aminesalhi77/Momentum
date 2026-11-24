// src/assets_proc/artutil.h — small helpers shared by the procedural painters.
#pragma once

#include "leagues.h"

#include <QFont>
#include <QPainter>
#include <cmath>

namespace mom::art {

// Deterministic pseudo-random in [0, 1) so procedural details never flicker between frames.
inline double hash01(int n)
{
    quint32 h = quint32(n) * 0x9E3779B1u;
    h ^= h >> 16; h *= 0x85EBCA6Bu; h ^= h >> 13; h *= 0xC2B2AE35u; h ^= h >> 16;
    return double(h & 0xFFFFFF) / double(0x1000000);
}

inline QColor greyOf(const QColor &c, double dim = 0.55)
{
    const int g = int(qGray(c.rgb()) * dim + 40);
    return QColor(g, g, qMin(255, g + 8), c.alpha());
}

inline LeaguePalette greyPalette(const LeaguePalette &p)
{
    return {greyOf(p.base), greyOf(p.light), greyOf(p.dark), greyOf(p.glow), greyOf(p.accent)};
}

inline QFont displayFont(int pixelSize, QFont::Weight w = QFont::Bold)
{
    QFont f;
    f.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Inter"), QStringLiteral("Cantarell"),
                   QStringLiteral("DejaVu Sans"), QStringLiteral("Arial")});
    f.setPixelSize(qMax(1, pixelSize));
    f.setWeight(w);
    return f;
}

// Draws text inside a painter that is scaled to unit space (fonts need integer pixel sizes).
inline void drawUnitText(QPainter *p, const QRectF &unitRect, const QString &text, double unitSize,
                         const QColor &color, QFont::Weight w = QFont::Bold, int flags = Qt::AlignCenter)
{
    p->save();
    constexpr double k = 200.0;
    p->scale(1.0 / k, 1.0 / k);
    p->setFont(displayFont(int(unitSize * k), w));
    p->setPen(color);
    p->drawText(QRectF(unitRect.x() * k, unitRect.y() * k, unitRect.width() * k, unitRect.height() * k), flags, text);
    p->restore();
}

} // namespace mom::art
