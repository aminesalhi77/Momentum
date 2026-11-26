// tests/tst_ui.cpp — UI smoke test.
// Drives the real MainWindow with mouse events delivered through the QWindow, so Qt's own
// hit-testing decides which widget receives each click (catches overlays/attributes that would
// swallow input). Uses the seeded demo profile alex / momentum123 in a throwaway data folder.
#include "coach2d.h"
#include "exporter.h"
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
    void storyCard();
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
    int navigated = 0;
    for (MainWindow::Page p : {MainWindow::Trophies, MainWindow::Ladder, MainWindow::Leaderboard, MainWindow::Library,
                               MainWindow::Profile, MainWindow::Settings, MainWindow::Builder, MainWindow::Dashboard}) {
        // looked up fresh each time: pages rebuild their own buttons when the snapshot refreshes
        const QList<QPushButton *> buttons = w.findChildren<QPushButton *>();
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
    // the 2D coach must draw every built-in exercise in both views (no assets needed)
    for (const ExerciseRig &r : PoseLibrary::all()) {
        for (int view = 0; view < 2; ++view) {
            QImage img(160, 160, QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::white);
            QPainter p(&img);
            art::CoachScene sc;
            sc.view = view;
            sc.background = false;
            art::paintCoach(&p, QRectF(0, 0, 160, 160), r, 0.3f, sc);
            p.end();
            int ink = 0;
            for (int y = 0; y < 160; y += 2)
                for (int x = 0; x < 160; x += 2) ink += img.pixel(x, y) != qRgb(255, 255, 255);
            QVERIFY2(ink > 300, qPrintable(QStringLiteral("%1 v%2").arg(r.poseId).arg(view)));
        }
    }
    if (!art::hasRenderedAvatar()) QSKIP("rendered badge/trophy art is not bundled in this checkout");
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
}

// The story share card renders a full 1080 × 1920 picture (saved when MOMENTUM_SHOT_DIR is set).
void TstUi::storyCard()
{
    SessionResult r;
    r.ok = true;
    r.session.startedAt = QDateTime(QDate(2026, 11, 26), QTime(18, 0));
    r.session.endedAt = r.session.startedAt.addSecs(47 * 60);
    r.session.totalVolumeKg = 6420;
    for (int i = 0; i < 14; ++i) r.session.sets << SetEntry();
    r.sessionXp = 412;
    r.bonusXp = 60;
    r.newLeague = 24;
    r.streak = 12;
    RankCardData c;
    c.displayName = QStringLiteral("Alex");
    c.look.species = 1;
    c.look.background = 3;
    const QImage img = Exporter::renderStoryCard(r, c, {QStringLiteral("Barbell Squat — 4 sets, 32 reps"),
                                                       QStringLiteral("Bench Press — 4 sets, 30 reps"),
                                                       QStringLiteral("Barbell Row — 3 sets, 30 reps")});
    QCOMPARE(img.size(), QSize(1080, 1920));
    QVERIFY(img.pixelColor(540, 400) != img.pixelColor(10, 400));
    if (qEnvironmentVariableIsSet("MOMENTUM_SHOT_DIR")) img.save(qEnvironmentVariable("MOMENTUM_SHOT_DIR") + QStringLiteral("/story.png"));
}

QTEST_MAIN(TstUi)
#include "tst_ui.moc"
