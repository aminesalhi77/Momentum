// src/main.cpp — Momentum entry point.
//   momentum                         normal start
//   momentum --demo                  adds the demo profile "alex" / "momentum123" if missing
//   momentum --export-assets <dir>   writes logo (PNG/ICO/SVG), all emblems, trophies, a rank card
//   momentum --screenshots <dir>     scripted tour that saves a PNG of every screen (used for docs/QA)
#include "appcontext.h"
#include "appsettings.h"
#include "demo.h"
#include "leagues.h"
#include "loginpage.h"
#include "workoutpages.h"
#include "logo.h"
#include "mainwindow.h"
#include "platform.h"
#include "crashguard.h"
#include "fx.h"
#include "trainingwidgets.h"
#include "overlays.h"
#include "passwordhasher.h"
#include "theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QLibraryInfo>
#include <QMessageBox>
#include <QTimer>
#include <QTranslator>

using namespace mom;

namespace {

void runScreenshotTour(MainWindow *w, AppContext *ctx, const QString &dir)
{
    QDir().mkpath(dir);
    auto shot = [w, dir](const QString &name) { w->grab().save(dir + '/' + name + ".png"); };
    QTimer::singleShot(400, w, [=] {
        shot("01-login");
        ctx->accounts().login(QStringLiteral("alex"), QStringLiteral("momentum123")).then(w, [=](const std::optional<Profile> &p) {
            if (!p) { qWarning("demo profile missing"); qApp->exit(2); return; }
            ctx->signIn(*p);
            ctx->settings().setProgram(p->id, QStringLiteral("push_pull_legs"));   // show a running program
            w->go(MainWindow::Dashboard);
            const QVector<QPair<MainWindow::Page, QString>> tour{
                {MainWindow::Dashboard, "02-dashboard"}, {MainWindow::Library, "03-library"}, {MainWindow::Builder, "04-builder"},
                {MainWindow::Ladder, "05-ladder"}, {MainWindow::Trophies, "06-trophies"}, {MainWindow::Leaderboard, "07-leaderboard"},
                {MainWindow::Profile, "08-profile"}, {MainWindow::Settings, "09-settings"}};
            int t = 1600;
            for (const auto &[page, name] : tour) {
                QTimer::singleShot(t, w, [=] {
                    if (page == MainWindow::Builder) {   // show a realistic plan in the builder shot
                        auto *b = static_cast<BuilderPage *>(w->pageWidget(MainWindow::Builder));
                        b->prepare(TrainingMode::Gym);
                        for (const char *slug : {"barbell_squat", "bench_press", "barbell_row", "plank"})
                            for (const Exercise &e : ctx->snapshot().exercises)
                                if (e.slug == QLatin1String(slug)) b->addExercise(e);
                    }
                    w->go(page);
                });
                QTimer::singleShot(t + 1300, w, [=] { shot(name); });
                t += 1700;
            }
            QTimer::singleShot(t, w, [=] {
                ActiveWorkout aw;
                aw.mode = TrainingMode::Gym;
                for (const Exercise &e : ctx->snapshot().exercises)
                    if (e.slug == "barbell_squat" || e.slug == "bench_press") aw.plan << PlanItem{e.id, e.slug, 3, 5, 80};
                ctx->workouts().start(ctx->profileId(), aw);
                static_cast<LivePage *>(w->pageWidget(MainWindow::Live))->begin();
                w->go(MainWindow::Live);
            });
            QTimer::singleShot(t + 1500, w, [=] { shot("10-live-workout"); });
            QTimer::singleShot(t + 1700, w, [=] {
                SetEntry s;
                const PlanItem pi = ctx->workouts().current().plan.first();
                s.exerciseId = pi.exerciseId; s.exerciseSlug = pi.slug; s.reps = 5; s.weightKg = 80; s.formScore = 5;
                s.completedAt = QDateTime::currentDateTime();
                for (int i = 0; i < 3; ++i) { s.setIndex = i; ctx->workouts().logSet(s); }
                ctx->workouts().finish().then(w, [=](SessionResult r) {
                    r.oldLeague = qMax(0, r.newLeague - 1);   // force the celebration for the tour
                    if (r.newTrophies.isEmpty()) r.newTrophies << QStringLiteral("ach:perfect_form");
                    static_cast<SummaryPage *>(w->pageWidget(MainWindow::Summary))->present(r);
                    w->go(MainWindow::Summary);
                    QTimer::singleShot(2300, w, [=] { shot("11-summary"); });
                    QTimer::singleShot(2500, w, [=] {
                        auto *ov = w->findChild<RankUpOverlay *>();
                        ov->play(r.oldLeague, r.newLeague, ctx->snapshot().profile.look);
                    });
                    QTimer::singleShot(4400, w, [=] { shot("12-rank-up"); });
                    QTimer::singleShot(6600, w, [=] {
                        w->findChild<RankUpOverlay *>()->hide();
                        w->findChild<TrophyUnlockOverlay *>()->showTrophies({QStringLiteral("league:") + Leagues::at(r.newLeague).key()});
                    });
                    QTimer::singleShot(7700, w, [=] { shot("13-trophy-unlock"); });
                    QTimer::singleShot(8000, w, [=] { w->findChild<TrophyUnlockOverlay *>()->hide(); w->showScreensaver(); });
                    QTimer::singleShot(9600, w, [=] { shot("14-screensaver"); });
                    // the training tools, captured as dialogs
                    QTimer::singleShot(10200, w, [=] {
                        w->findChild<ScreensaverOverlay *>()->hide();
                        const Exercise *bench = nullptr;
                        for (const Exercise &e : ctx->snapshot().exercises)
                            if (e.slug == QLatin1String("bench_press")) bench = &e;
                        auto *ex = new ExerciseDialog(ctx, *bench, w);
                        ex->resize(w->width() < 820 ? w->size() : QSize(1080, 700));
                        if (w->width() < 820) adaptive::apply(ex, true);
                        ex->show();
                        QTimer::singleShot(1400, w, [=] { ex->grab().save(dir + "/17-exercise-progress.png"); ex->close(); });
                        auto *pl = new PlateCalculatorDialog(102.5, w);
                        pl->show();
                        QTimer::singleShot(1600, w, [=] { pl->grab().save(dir + "/18-plate-calculator.png"); pl->close(); });
                        auto *pg = new ProgramPickerDialog(QStringLiteral("push_pull_legs"), w);
                        pg->show();
                        QTimer::singleShot(1800, w, [=] { pg->grab().save(dir + "/19-programs.png"); pg->close(); qApp->quit(); });
                    });
                });
            });
        });
    });
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Momentum"));
    QApplication::setOrganizationName(QStringLiteral("Momentum"));
    QApplication::setApplicationVersion(QStringLiteral(MOMENTUM_VERSION));
    QApplication::setWindowIcon(art::appIcon());
    PasswordHasher::init();

    QCommandLineParser cli;
    cli.setApplicationDescription(QStringLiteral("Momentum — ranked fitness tracker"));
    cli.addHelpOption();
    cli.addVersionOption();
    QCommandLineOption demo(QStringLiteral("demo"), QStringLiteral("Create the demo profile alex / momentum123."));
    QCommandLineOption assets(QStringLiteral("export-assets"), QStringLiteral("Render all procedural assets to <dir>."), QStringLiteral("dir"));
    QCommandLineOption sizeOpt(QStringLiteral("window-size"), QStringLiteral("Initial window size, e.g. 412x915 to preview the phone layout."), QStringLiteral("WxH"));
    cli.addOption(sizeOpt);
    QCommandLineOption shots(QStringLiteral("screenshots"), QStringLiteral("Save a screenshot of every screen to <dir>."), QStringLiteral("dir"));
    QCommandLineOption dbOpt(QStringLiteral("db"), QStringLiteral("Use this database file."), QStringLiteral("file"));
    cli.addOptions({demo, assets, shots, dbOpt});
    cli.process(app);

    if (cli.isSet(assets)) {
        QString err;
        const bool ok = exportAssets(cli.value(assets), &err);
        if (!ok) qWarning("%s", qPrintable(err));
        return ok ? 0 : 1;
    }

    AppContext ctx;
    crash::install(ctx.dataDir());          // crash reports from real phones (offered on next launch)
    // text size follows the phone's accessibility setting on top of Momentum's own slider
    Theme::instance().configure(Theme::modeFromKey(ctx.settings().theme()), ctx.settings().fontScale() * platform::systemFontScale(),
                                ctx.settings().reduceMotion());

    QTranslator qtBase, appTr;
    const QString lang = ctx.settings().language();
    if (lang != QLatin1String("en")) {
        if (qtBase.load(QStringLiteral("qtbase_") + lang, QLibraryInfo::path(QLibraryInfo::TranslationsPath))) app.installTranslator(&qtBase);
        if (appTr.load(QStringLiteral(":/i18n/momentum_%1.qm").arg(lang))) app.installTranslator(&appTr);
    }

    const QString dbPath = cli.isSet(dbOpt) ? cli.value(dbOpt) : ctx.dataDir() + QStringLiteral("/momentum.db");
    const bool tour = cli.isSet(shots);
#ifdef Q_OS_ANDROID
    SplashWindow *splash = nullptr;            // a second top-level window is awkward on Android
#else
    auto *splash = tour ? nullptr : new SplashWindow();
#endif
    if (splash) splash->show();
    auto *window = new MainWindow(&ctx);
    QSize startSize(1440, 900);
    if (cli.isSet(sizeOpt)) {
        const QStringList wh = cli.value(sizeOpt).split(QLatin1Char('x'));
        if (wh.size() == 2) startSize = QSize(qMax(360, wh[0].toInt()), qMax(560, wh[1].toInt()));
    }
    window->resize(startSize);

    ctx.open(dbPath).then(&app, [&, window, splash](bool ok) {
        if (!ok) {
            QMessageBox::critical(nullptr, QStringLiteral("Momentum"), QStringLiteral("Could not open the database:\n%1").arg(ctx.db().lastError()));
            app.exit(1);
            return;
        }
        auto proceed = [&, window, splash] {
            static_cast<LoginPage *>(window->pageWidget(MainWindow::Login))->reload();
            if (tour) {
                window->show();
                runScreenshotTour(window, &ctx, cli.value(shots));
            } else if (splash) {
                splash->finishWhenReady(window);
            } else {
                window->showMaximized();
            }
            if (!tour) QTimer::singleShot(1500, window, [window] { window->offerCrashReport(); });
        };
        if (cli.isSet(demo) || tour) {
            ctx.db().run([](Database &db) { return seedDemoProfile(db); }).then(&app, [proceed](int) { proceed(); });
        } else {
            // No login screen at launch: open the last profile (or create a local one on first run).
            // Accounts and passwords are optional and live in Profile → Account.
            ctx.accounts().startupProfile(ctx.settings().lastUser(), platform::isMobile())
                .then(&app, [proceed, window](const std::optional<Profile> &p) {
                    if (p) window->openProfile(*p);
                    proceed();
                });
        }
    });
    const int rc = app.exec();
    delete window;
    return rc;
}
