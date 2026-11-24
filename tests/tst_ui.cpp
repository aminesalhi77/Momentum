// tests/tst_ui.cpp — UI smoke test.
// Drives the real MainWindow with mouse events delivered through the QWindow, so Qt's own
// hit-testing decides which widget receives each click (catches overlays/attributes that would
// swallow input). Uses the seeded demo profile alex / momentum123 in a throwaway data folder.
#include "appcontext.h"
#include "demo.h"
#include "mainwindow.h"
#include "loginpage.h"
#include "passwordhasher.h"
#include "theme.h"
#include "poselibrary.h"
#include "exercisecatalog.h"
#include "leagues.h"
#include "achievements.h"
#include "rendered.h"
#include "rigclips.h"

#include <QApplication>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

using namespace mom;

class TstUi : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void signInAndNavigate();
    void renderedAssets();
private:
    static void click(QWidget *top, QWidget *target)
    {
        QVERIFY(target && target->isVisible());
        const QPoint pos = target->mapTo(top, target->rect().center());
        QTest::mouseClick(top->windowHandle(), Qt::LeftButton, Qt::NoModifier, pos);
    }
    QTemporaryDir m_tmp;
};

void TstUi::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    QVERIFY(m_tmp.isValid());
    PasswordHasher::init();
    Theme::instance().configure(Theme::Mode::Dark, 1.0, /*reduceMotion*/ true);
}

void TstUi::signInAndNavigate()
{
    AppContext ctx;
    auto opened = ctx.open(m_tmp.filePath(QStringLiteral("ui.db")));
    QTRY_VERIFY_WITH_TIMEOUT(opened.isFinished(), 10000);
    QVERIFY(opened.result());
    auto seeded = ctx.db().run([](Database &db) { return seedDemoProfile(db); });
    QTRY_VERIFY_WITH_TIMEOUT(seeded.isFinished(), 20000);

    MainWindow w(&ctx);
    w.resize(1440, 900);
    static_cast<LoginPage *>(w.pageWidget(MainWindow::Login))->reload();
    w.show();
    QVERIFY(QTest::qWaitForWindowExposed(&w));
    QCOMPARE(w.current(), MainWindow::Login);

    // 1. clicks reach the login form (focus moves into the field that was clicked)
    auto *user = w.findChild<QLineEdit *>(QStringLiteral("usernameEdit"));
    auto *pass = w.findChild<QLineEdit *>(QStringLiteral("passwordEdit"));
    QVERIFY(user && pass);
    click(&w, user);
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(user));
    user->clear();
    QTest::keyClicks(user, QStringLiteral("alex"));
    click(&w, pass);
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget *>(pass));
    QTest::keyClicks(pass, QStringLiteral("momentum123"));

    // 2. sign in with the mouse (Argon2id/PBKDF2 runs off the UI thread)
    click(&w, w.findChild<QPushButton *>(QStringLiteral("signInButton")));
    QTRY_VERIFY_WITH_TIMEOUT(ctx.signedIn(), 30000);
    QTRY_COMPARE(w.current(), MainWindow::Dashboard);
    QTRY_VERIFY_WITH_TIMEOUT(ctx.snapshot().valid, 10000);

    // 3. every sidebar entry is clickable and opens its page
    const QList<QPushButton *> buttons = w.findChildren<QPushButton *>();
    int navigated = 0;
    for (MainWindow::Page p : {MainWindow::Trophies, MainWindow::Ladder, MainWindow::Leaderboard, MainWindow::Library,
                               MainWindow::Profile, MainWindow::Settings, MainWindow::Builder, MainWindow::Dashboard}) {
        QPushButton *nav = nullptr;
        for (QPushButton *b : buttons)
            if (b->property("nav").toBool() && b->property("page").toInt() == int(p)) nav = b;
        QVERIFY2(nav, "sidebar button missing");
        QTest::qWait(50);
        click(&w, nav);
        QTRY_COMPARE(w.current(), p);
        QVERIFY(nav->isChecked());
        ++navigated;
    }
    QCOMPARE(navigated, 8);

    // 4. keyboard navigation: Ctrl+2 opens the workout builder
    QTest::keyClick(&w, Qt::Key_2, Qt::ControlModifier);
    QTRY_COMPARE(w.current(), MainWindow::Builder);
}

// The 3D asset pack (tools/render) must cover every league, family, medal tier and built-in pose,
// and each clip's frames, masks and joints must line up.
void TstUi::renderedAssets()
{
    for (int i = 0; i < Leagues::kCount; ++i) {
        QVERIFY2(!art::renderedEmblem(i, true).isNull(), qPrintable(Leagues::at(i).key()));
        QVERIFY2(!art::renderedEmblem(i, false).isNull(), qPrintable(Leagues::at(i).key()));
        QVERIFY2(!art::renderedTrophy(Leagues::at(i).family).isNull(), qPrintable(Leagues::at(i).key()));
        QVERIFY(art::trophyPlaqueRect(Leagues::at(i).family).isValid());
    }
    for (int t = 0; t < 4; ++t) QVERIFY(!art::renderedMedal(t).isNull());
    for (const AchievementDef &a : Achievements::all())   // tests run untranslated: engraved medals apply
        QVERIFY2(!art::renderedAchievementMedal(a.key).isNull(), qPrintable(a.key));
    QVERIFY(art::hasRenderedAvatar());
    for (int p = 0; p < 6; ++p) {
        art::AvatarTint tint;
        tint.skin = QColor(0xC68642);
        tint.top = QColor(0xEF4444);
        QVERIFY(!art::renderedAvatar(p, tint).isNull());
    }
    art::RigClips &clips = art::RigClips::instance();
    for (const ExerciseRig &r : PoseLibrary::all()) {
        QVERIFY2(clips.has(r.poseId), qPrintable(r.poseId));
        const int n = clips.frameCount(r.poseId);
        QVERIFY(n >= 8);
        for (int view = 0; view < 2; ++view) {
            for (int f : {0, n / 2, n - 1}) {
                const QImage img = clips.frame(r.poseId, view, f);
                QVERIFY2(!img.isNull(), qPrintable(QStringLiteral("%1 v%2 f%3").arg(r.poseId).arg(view).arg(f)));
                QCOMPARE(clips.joints(r.poseId, view, f).size(), int(RJ_COUNT));
            }
            QVERIFY(clips.subjectBounds(r.poseId, view).isValid());
        }
        // the worked muscles must show up in the mask somewhere in the loop
        const Exercise *e = nullptr;
        for (const Exercise &x : ExerciseCatalog::builtins())
            if (x.poseId == r.poseId) { e = &x; break; }
        const MuscleMask body = e ? (e->primary | e->secondary) & 0xFFFFu : 0;   // cardio has no region
        if (body) {
            bool any = false;
            for (int f = 0; f < n && !any; f += qMax(1, n / 6))
                any = !clips.muscleOverlay(r.poseId, r.preferredView, f, body, 0, Qt::red, Qt::yellow).isNull();
            QVERIFY2(any, qPrintable(r.poseId));
        }
    }
}

QTEST_MAIN(TstUi)
#include "tst_ui.moc"
