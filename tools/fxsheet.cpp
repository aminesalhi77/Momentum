// tools/fxsheet.cpp — review sheet of the trophy effects (one row per family, four moments).
//   momentum_fxsheet out.png
#include "achievements.h"
#include "leagues.h"
#include "trophy.h"
#include "trophyfx.h"

#include <QGuiApplication>
#include <QImage>
#include <QPainter>

using namespace mom;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("fx.png");
    QStringList keys;
    for (int f = 0; f < int(LeagueFamily::Count); ++f)
        keys << Achievements::leagueTrophyKey(Leagues::familyFirstIndex(LeagueFamily(f)) + 0);
    const int cell = 200, cols = 5;
    QImage img(cols * cell, int(keys.size()) * cell, QImage::Format_ARGB32_Premultiplied);
    img.fill(QColor(0x0B0F19));
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    for (int r = 0; r < keys.size(); ++r) {
        const art::TrophyFxStyle fx = art::trophyFxStyle(keys[r]);
        for (int c = 0; c < cols; ++c) {
            const QRectF tile(c * cell + 6, r * cell + 6, cell - 12, cell - 12);
            p.setPen(QColor(0x1E2537));
            p.setBrush(QColor(0x111827));
            p.drawRoundedRect(tile, 16, 16);
            const QRectF sq = tile.adjusted(20, 14, -20, -26);
            art::TrophyOptions o;
            o.still = true;
            o.locked = c == cols - 1;
            if (!o.locked) art::paintTrophyFxBack(&p, sq, fx, 1.0 + c * 0.9, c == 3 ? 1.0 : 0.0);
            if (c == 2) art::paintTrophyUnlockBurst(&p, sq.center(), sq.width() / 2, fx, 0.45);
            art::paintTrophyByKey(&p, sq, keys[r], o);
            if (!o.locked) art::paintTrophyFxFront(&p, sq, fx, 1.0 + c * 0.9, c == 3 ? 1.0 : 0.0);
            else art::paintTrophyProgressRing(&p, sq.adjusted(14, 14, -14, -14), 0.62, QColor(0xF0303F));
        }
    }
    p.end();
    return img.save(out) ? 0 : 1;
}
