// tools/portraitsheet.cpp — review sheet of the portrait system.
//   momentum_portraitsheet out.png
// Row 1–2: every species (default look). Row 3: items. Row 4: moods and frames.
#include "leagues.h"
#include "portrait.h"

#include <QGuiApplication>
#include <QImage>
#include <QPainter>

using namespace mom;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("portraits.png");
    const int cell = 220, cols = 8;
    QImage img(cols * cell, 4 * cell, QImage::Format_ARGB32_Premultiplied);
    img.fill(QColor(0x0B0F19));
    QPainter p(&img);
    auto draw = [&](int i, art::PortraitSpec s) {
        s.time = 1.0 + i * 0.37;
        art::paintPortrait(&p, QRectF((i % cols) * cell + 10, (i / cols) * cell + 10, cell - 20, cell - 20), s);
    };
    for (int sp = 0; sp < 16; ++sp) {
        art::PortraitSpec s;
        s.look.species = sp;
        s.look.hairStyle = 3;
        s.look.skinTone = sp % 4;
        s.look.outfitColor = sp % 6;
        s.leagueIndex = 21;
        draw(sp, s);
    }
    const int items[][6] = {{1, 0, 0, 0, 0, 2}, {2, 3, 1, 1, 1, 4}, {3, 0, 2, 2, 2, 5}, {6, 4, 3, 4, 3, 3},
                            {7, 5, 4, 5, 4, 0}, {8, 6, 5, 6, 5, 1}, {9, 7, 0, 3, 0, 7}, {10, 1, 1, 1, 1, 6}};
    for (int i = 0; i < 8; ++i) {
        art::PortraitSpec s;
        s.look.species = i == 0 ? 0 : (i * 3) % 16;
        s.look.headwear = items[i][0];
        s.look.glasses = items[i][1];
        s.look.facePaint = items[i][2];
        s.look.neckwear = items[i][3];
        s.look.background = items[i][4];
        s.look.hairStyle = items[i][5];
        s.look.beard = i % 6;
        s.look.skinTone = i;
        s.leagueIndex = 40;
        draw(16 + i, s);
    }
    for (int i = 0; i < 8; ++i) {
        art::PortraitSpec s;
        s.look.species = i % 2 ? 10 : 0;
        s.look.hairStyle = 2 + i % 5;
        s.mood = art::PortraitMood(i % 4);
        s.leagueIndex = i * 7;
        draw(24 + i, s);
    }
    p.end();
    return img.save(out) ? 0 : 1;
}
