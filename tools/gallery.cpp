// tools/gallery.cpp — renders every procedural asset to PNG sheets for review / README.
#include "avatar.h"
#include "emblem.h"
#include "exercisecatalog.h"
#include "leagues.h"
#include "logo.h"
#include "poselibrary.h"
#include "rigrenderer.h"
#include "trophy.h"

#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>

using namespace mom;
using namespace mom::art;

static void label(QPainter &p, const QRectF &r, const QString &t)
{
    p.setPen(QColor(0xCBD5E1));
    QFont f; f.setPixelSize(12); f.setBold(true); p.setFont(f);
    p.drawText(r, Qt::AlignHCenter | Qt::AlignBottom, t);
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QString out = argc > 1 ? argv[1] : QStringLiteral("gallery");
    QDir().mkpath(out);

    { // logo sheet
        QImage img(1400, 760, QImage::Format_ARGB32_Premultiplied);
        img.fill(QColor(0x030712));
        QPainter p(&img);
        LogoOptions lo; lo.wordmark = true;
        paintLogo(&p, QRectF(30, 10, 880, 560), lo);
        paintLogoIcon(&p, QRectF(950, 40, 400, 400));
        for (int s : {64, 32, 16}) paintLogoIcon(&p, QRectF(950 + (64 - s) + (s == 32 ? 80 : s == 16 ? 130 : 0), 470, s, s));
        SkullStyle sk; sk.jawOpen = 1.0; sk.eyeGlow = 1.6;
        paintSkull(&p, QPointF(150, 640), 190, sk);
        p.fillRect(QRect(950, 560, 420, 190), QColor(0xF8FAFC));
        LogoOptions mono; mono.monochrome = true; mono.monoColor = QColor(0x0B0F19); mono.monoCutout = QColor(0xF8FAFC);
        paintLogo(&p, QRectF(970, 570, 380, 170), mono);
        paintLogo(&p, QRectF(300, 600, 600, 150), LogoOptions{});
        img.save(out + "/logo.png");
    }
    { // emblems 11 x 5
        const int cell = 150;
        QImage img(11 * cell, 5 * (cell + 20), QImage::Format_ARGB32_Premultiplied);
        img.fill(QColor(0x030712));
        QPainter p(&img);
        for (int i = 0; i < Leagues::kCount; ++i) {
            const QRectF r((i % 11) * cell, (i / 11) * (cell + 20), cell, cell + 20);
            EmblemOptions o; o.phase = 0.6;
            paintEmblem(&p, r.adjusted(14, 6, -14, -26), i, o);
            label(p, r.adjusted(0, 0, 0, -4), Leagues::at(i).name());
        }
        img.save(out + "/emblems.png");
    }
    { // trophies
        QStringList keys;
        for (int i : {0, 6, 7, 13, 14, 21, 28, 33, 38, 39, 40, 41, 42, 43, 48, 54}) keys << "league:" + Leagues::at(i).key();
        for (const auto &a : Achievements::all()) keys << "ach:" + a.key;
        const int cols = 10, cell = 150;
        QImage img(cols * cell, ((keys.size() + cols - 1) / cols) * (cell + 18), QImage::Format_ARGB32_Premultiplied);
        img.fill(QColor(0x030712));
        QPainter p(&img);
        for (int i = 0; i < keys.size(); ++i) {
            const QRectF r((i % cols) * cell, (i / cols) * (cell + 18), cell, cell + 18);
            TrophyOptions o; o.phase = 0.6; o.locked = (i == 5 || i == 20);
            paintTrophyByKey(&p, r.adjusted(10, 4, -10, -22), keys[i], o);
            label(p, r, keys[i].section(':', 1));
        }
        img.save(out + "/trophies.png");
    }
    { // avatars across the ladder (rank evolution)
        const QVector<int> leagues{0, 8, 15, 23, 30, 35, 40, 45, 52};
        const int cw = 220, ch = 380;
        QImage img(leagues.size() * cw, ch, QImage::Format_ARGB32_Premultiplied);
        img.fill(QColor(0x030712));
        QPainter p(&img);
        for (int k = 0; k < leagues.size(); ++k) {
            AvatarLook look; look.skinTone = (k * 3) % 10; look.hairStyle = k % 8; look.hairColor = k % 10;
            look.eyeColor = k % 8; look.beard = k % 6; look.glasses = (k % 3 == 1) ? k % 5 : 0;
            look.outfitColor = k % 6; look.outfitId = qMin(k, outfitCount() - 1); look.poseId = 5;
            look = evolveLook(look, leagues[k]);
            AvatarSpec s; s.look = look; s.leagueIndex = leagues[k]; s.phase = 0.3; s.time = 1.0;
            paintAvatar(&p, QRectF(k * cw, 0, cw, ch - 20), s);
            label(p, QRectF(k * cw, 0, cw, ch - 2), Leagues::at(leagues[k]).name());
        }
        img.save(out + "/avatars.png");
    }
    { // customization close-ups: same rank, different faces / builds
        const int cw = 260, ch = 420;
        struct C { int skin, eye, hs, hc, beard, glasses; double h, w; const char *name; };
        const QVector<C> cs{{1, 3, 4, 4, 0, 1, 168, 60, "168cm 60kg"}, {6, 0, 3, 0, 2, 0, 182, 84, "182cm 84kg"},
                            {9, 1, 5, 1, 3, 3, 176, 96, "176cm 96kg"}, {3, 2, 6, 6, 0, 4, 172, 66, "172cm 66kg"},
                            {4, 5, 0, 2, 4, 2, 195, 102, "195cm 102kg"}, {2, 6, 7, 9, 5, 0, 188, 120, "188cm 120kg"}};
        QImage img(cs.size() * cw, ch, QImage::Format_ARGB32_Premultiplied);
        img.fill(QColor(0x0B1120));
        QPainter p(&img);
        for (int k = 0; k < cs.size(); ++k) {
            AvatarLook look; look.skinTone = cs[k].skin; look.eyeColor = cs[k].eye; look.hairStyle = cs[k].hs;
            look.hairColor = cs[k].hc; look.beard = cs[k].beard; look.glasses = cs[k].glasses;
            look.heightCm = cs[k].h; look.weightKg = cs[k].w; look.outfitId = 2; look.outfitColor = k % 6; look.poseId = k % 5;
            look = evolveLook(look, 30);
            AvatarSpec s; s.look = look; s.leagueIndex = 30; s.phase = 0.2; s.time = 1.0;
            paintAvatar(&p, QRectF(k * cw, 0, cw, ch - 20), s);
            label(p, QRectF(k * cw, 0, cw, ch - 2), cs[k].name);
        }
        img.save(out + "/avatar_custom.png");
        // face close-up
        QImage face(900, 420, QImage::Format_ARGB32_Premultiplied);
        face.fill(QColor(0x0B1120));
        QPainter fp(&face);
        for (int k = 0; k < 3; ++k) {
            AvatarLook look; look.skinTone = cs[k * 2].skin; look.eyeColor = cs[k * 2].eye; look.hairStyle = cs[k * 2].hs;
            look.hairColor = cs[k * 2].hc; look.beard = cs[k * 2 + 1].beard; look.glasses = cs[k].glasses;
            look = evolveLook(look, 20);
            AvatarSpec s; s.look = look; s.leagueIndex = 20; s.phase = 0.0; s.time = 1.0; s.platform = false;
            paintAvatar(&fp, QRectF(k * 300 - 150, -40, 600, 1500), s);
        }
        face.save(out + "/faces.png");
    }
    { // rigs: every exercise, 4 phases, preferred view (+ the other view for one phase)
        const auto &rigs = PoseLibrary::all();
        const int cw = 200, ch = 200, cols = 5;
        QImage img(cols * cw, rigs.size() * (ch + 4), QImage::Format_ARGB32_Premultiplied);
        img.fill(QColor(0x0B1120));
        QPainter p(&img);
        for (int i = 0; i < rigs.size(); ++i) {
            const Exercise *ex = ExerciseCatalog::builtin(rigs[i].poseId);
            RigRenderer rr;
            rr.setExercise(&rigs[i], ex ? ex->primary : 0, ex ? ex->secondary : 0);
            for (int k = 0; k < cols; ++k) {
                RigRenderOptions o;
                o.view = (k == 4) ? 1 - rigs[i].preferredView : rigs[i].preferredView;
                o.skeleton = false;
                const float ph = (k == 4) ? 0.45f : k * 0.25f;
                const QRectF r(k * cw, i * (ch + 4), cw, ch);
                { QRadialGradient bg(r.center(), r.width() * 0.75); bg.setColorAt(0, QColor(0x1E293B)); bg.setColorAt(1, QColor(0x0B1120)); p.fillRect(r.adjusted(1, 1, -1, -1), bg); }
                rr.paint(&p, r, ph, o);
            }
            label(p, QRectF(0, i * (ch + 4), cw, 18).translated(0, -2), rigs[i].poseId);
        }
        img.save(out + "/rigs.png");
    }
    return 0;
}
