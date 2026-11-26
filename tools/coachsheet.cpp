// tools/coachsheet.cpp — contact sheet of the 2D coach for review.
//
//   momentum_coachsheet out.png [ids=all] [cell=260] [--muscles]
// One row per exercise: four phases of the three-quarter view and one front view.
#include "coach2d.h"
#include "exercisecatalog.h"
#include "poselibrary.h"

#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>

using namespace mom;

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    const QString out = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("coach.png");
    const QStringList want = argc > 2 && QString::fromLocal8Bit(argv[2]) != QLatin1String("all")
                                 ? QString::fromLocal8Bit(argv[2]).split(',') : QStringList();
    const int cell = argc > 3 ? QString::fromLocal8Bit(argv[3]).toInt() : 260;
    bool muscles = false;
    for (int i = 1; i < argc; ++i) muscles |= QString::fromLocal8Bit(argv[i]) == QLatin1String("--muscles");

    QVector<const ExerciseRig *> rigs;
    for (const ExerciseRig &r : PoseLibrary::all())
        if (want.isEmpty() || want.contains(r.poseId)) rigs << &r;
    const int cols = 5;
    QImage img(cols * cell, rigs.size() * cell, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::white);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    for (int row = 0; row < rigs.size(); ++row) {
        const ExerciseRig &r = *rigs[row];
        art::CoachScene sc;
        if (muscles) {
            for (const Exercise &e : ExerciseCatalog::builtins())
                if (e.poseId == r.poseId) { sc.primary = e.primary; sc.secondary = e.secondary; }
        }
        for (int c = 0; c < cols; ++c) {
            sc.view = c == cols - 1 ? RIG_VIEW_FRONT : RIG_VIEW_SIDE;
            const float phase = c == cols - 1 ? 0.25f : c / 4.0f;
            const QRectF rc(c * cell + 2, row * cell + 2, cell - 4, cell - 4);
            art::paintCoach(&p, rc, r, phase, sc);
        }
        QFont f;
        f.setPixelSize(13);
        f.setBold(true);
        p.setFont(f);
        p.setPen(QColor(0x6B7280));
        p.drawText(QRectF(8, row * cell + 6, cell * 2, 18), r.poseId);
    }
    p.end();
    return img.save(out) ? 0 : 1;
}
