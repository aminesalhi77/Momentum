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
    if (argc > 2 && QString::fromLocal8Bit(argv[2]) == QLatin1String("--backgrounds")) {
        // animation frames of every background: <out>_NN.png, a 4 × 3 grid per frame
        for (int f = 0; f < 24; ++f) {
            QImage img(4 * 220, 3 * 220, QImage::Format_ARGB32_Premultiplied);
            img.fill(QColor(0x0B0F19));
            QPainter p(&img);
            for (int b = 0; b < 12; ++b) {
                art::PortraitSpec s;
                s.look.species = (b * 5) % 16;
                s.look.hairStyle = 3;
                s.look.background = b;
                s.leagueIndex = 30;
                s.time = 2.0 + f / 8.0;
                art::paintPortrait(&p, QRectF((b % 4) * 220 + 10, (b / 4) * 220 + 10, 200, 200), s);
            }
            p.end();
            img.save(QString::fromLocal8Bit(argv[1]) + QStringLiteral("_%1.png").arg(f, 2, 10, QLatin1Char('0')));
        }
        return 0;
    }
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("portraits.png");
    const int cell = 220, cols = 8;
    QImage img(cols * cell, 6 * cell, QImage::Format_ARGB32_Premultiplied);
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
    for (int i = 0; i < 8; ++i) {   // row 5: face shaping on the same human
        art::PortraitSpec s;
        s.look.hairStyle = 2 + i % 6;
        s.look.eyeShape = i % 5;
        s.look.noseShape = (i + 2) % 5;
        s.look.cheekShape = i % 4;
        s.look.jawShape = (i + 1) % 5;
        s.look.browStyle = (i + 3) % 5;
        s.look.eyeColor = i;
        s.look.skinTone = (i * 3) % 10;
        s.look.hairColor = i;
        s.leagueIndex = 14;
        draw(32 + i, s);
    }
    for (int i = 0; i < 8; ++i) {   // row 6: the newer backgrounds
        art::PortraitSpec s;
        s.look.species = (i * 5) % 16;
        s.look.background = 6 + i % 6;
        s.leagueIndex = 54;
        draw(40 + i, s);
    }
    p.end();
    return img.save(out) ? 0 : 1;
}
