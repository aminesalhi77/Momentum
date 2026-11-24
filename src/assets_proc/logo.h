// src/assets_proc/logo.h — the Momentum mark: a dumbbell whose plates are skulls.
// Pure QPainter; used for the splash, sidebar, window/tray icon, rank card and exports.
#pragma once

#include <QColor>
#include <QIcon>
#include <QPainter>
#include <QPixmap>

namespace mom::art {

struct SkullStyle {
    QColor bone = QColor(0xEDE5D0);
    QColor boneShade = QColor(0xB9AD8E);
    QColor ink = QColor(0x0B0F19);       // outline + sockets
    QColor eye = QColor(0xF59E0B);       // socket glow
    double eyeGlow = 1.0;                // 0 = dead sockets, 1 = lit, >1 = flare
    double jawOpen = 0.0;                // 0..1, for the splash "roar"
    bool outline = true;
    bool crack = true;
};

struct LogoOptions {
    double eyeGlow = 1.0;
    double tilt = 6.0;                   // degrees each skull leans outward
    double jawOpen = 0.0;
    bool wordmark = false;               // "MOMENTUM" under the mark
    bool horizontal = false;             // wordmark beside the badge (sidebar, rank card)
    bool monochrome = false;             // single-colour (high-contrast mode)
    QColor monoColor = Qt::white;
    QColor monoCutout = QColor(0x030712);   // features are punched out in this colour
    QColor eyeColor = QColor(0xF59E0B);
    QColor wordmarkColor = QColor(0xF1F5F9);   // follow the theme's text colour on light backgrounds
};

// Draws one front-facing skull, `size` = skull width in px, centred on `c`.
void paintSkull(QPainter *p, const QPointF &c, double size, const SkullStyle &s);

// Horizontal mark fitted into `r` (aspect ≈ 2.05 : 1, ≈ 1.55 : 1 with wordmark).
void paintLogo(QPainter *p, const QRectF &r, const LogoOptions &o = {});
QSizeF logoAspect(bool wordmark, bool horizontal = false);
bool hasBrandLogo();                     // official badge bundled at :/brand/logo.png

// Square app icon: diagonal mark on a dark rounded tile with an amber rim.
void paintLogoIcon(QPainter *p, const QRectF &r, const LogoOptions &o = {});

QPixmap logoPixmap(const QSize &size, const LogoOptions &o = {}, qreal dpr = 1.0);
QIcon appIcon();

} // namespace mom::art
