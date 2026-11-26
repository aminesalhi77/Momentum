// src/app/mainwindow.cpp
#include "mainwindow.h"
#include "platform.h"
#include "onboarding.h"
#include "seasons.h"
#include "filebridge.h"
#include "crashguard.h"
#include <QToolButton>
#include "trainingwidgets.h"
#include <QMouseEvent>
#include <QTabBar>
#include <QAbstractItemView>
#include <QLineEdit>
#include <QAbstractSlider>
#include <QAbstractScrollArea>
#include <QScroller>
#include <QSet>
#include <QDir>
#include <QGuiApplication>
#include <QClipboard>
#include <QWindow>
#include <QKeyEvent>
#include <QScrollArea>
#include <QHash>
#include <QMenu>
#include <tuple>
#include "appsettings.h"
#include "artwidgets.h"
#include "dashboardpage.h"
#include "exporter.h"
#include "gauges.h"
#include "leagues.h"
#include "loginpage.h"
#include "logo.h"
#include "overlays.h"
#include "profilepage.h"
#include "rankpages.h"
#include "soundservice.h"
#include "theme.h"
#include "trophy.h"
#include "workoutpages.h"

#include <QApplication>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QScreen>
#include <QShortcut>
#include <QTimer>
#include <QTranslator>
#include <QVBoxLayout>
#include <QtMath>

namespace mom {

namespace {

// Sidebar icons are drawn, not loaded: same glyph language as the trophies.
QIcon navIcon(int kind, bool tab = false)
{
    QIcon icon;
    using MS = std::tuple<QIcon::Mode, QIcon::State, QColor>;
    QVector<MS> modes{{QIcon::Normal, QIcon::Off, tok().textMuted}, {QIcon::Active, QIcon::Off, tok().text},
                      {QIcon::Selected, QIcon::Off, tok().accent}};
    if (tab) modes << MS{QIcon::Normal, QIcon::On, tok().accent} << MS{QIcon::Active, QIcon::On, tok().accent};
    for (const auto &[mode, state, color] : modes) {
        QPixmap pm(48, 48);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        const QPointF c(24, 24);
        switch (kind) {
        case 0: art::paintAchievementGlyph(&p, c, 40, AchievementIcon::House, color); break;
        case 1: art::paintAchievementGlyph(&p, c, 40, AchievementIcon::Dumbbell, color); break;
        case 2: art::paintAchievementGlyph(&p, c, 40, AchievementIcon::Scroll, color); break;
        case 3: art::paintAchievementGlyph(&p, c, 40, AchievementIcon::Crown, color); break;
        case 4: art::paintAchievementGlyph(&p, c, 40, AchievementIcon::Star, color); break;
        case 5: art::paintAchievementGlyph(&p, c, 40, AchievementIcon::Shield, color); break;
        case 6: {
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawEllipse(QPointF(24, 15), 8, 8);
            QPainterPath body;
            body.moveTo(9, 41);
            body.cubicTo(9, 27, 39, 27, 39, 41);
            body.closeSubpath();
            p.drawPath(body);
            break;
        }
        case 8:   // "more": three dots
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            for (int i = -1; i <= 1; ++i) p.drawEllipse(QPointF(24 + i * 13, 24), 4.2, 4.2);
            break;
        default: {
            p.setPen(QPen(color, 4.5, Qt::SolidLine, Qt::RoundCap));
            for (int i = 0; i < 8; ++i) {
                const double a = i * M_PI / 4;
                p.drawLine(c + QPointF(std::cos(a), std::sin(a)) * 12, c + QPointF(std::cos(a), std::sin(a)) * 17);
            }
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(color, 4));
            p.drawEllipse(c, 10, 10);
        }
        }
        p.end();
        if (tab) {
            icon.addPixmap(pm, mode, state);
        } else {
            icon.addPixmap(pm, mode, QIcon::Off);
            icon.addPixmap(pm, mode == QIcon::Normal ? QIcon::Selected : mode, QIcon::On);
        }
    }
    // checked state uses the accent colour
    QPixmap on(48, 48);
    on.fill(Qt::transparent);
    return icon;
}

} // namespace

MainWindow::MainWindow(AppContext *ctx, QWidget *parent) : QMainWindow(parent), m_ctx(ctx)
{
    setWindowTitle(QStringLiteral("Momentum"));
    setWindowIcon(art::appIcon());
    setMinimumSize(360, 560);   // below 820 px wide the UI switches to the phone layout

    m_bg = new BackgroundField(this);
    m_bg->setObjectName(QStringLiteral("AppRoot"));
    setCentralWidget(m_bg);
    auto *outer = new QVBoxLayout(m_bg);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto *row = new QHBoxLayout();
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    outer->addLayout(row, 1);
    m_sidebar = new QFrame(m_bg);
    m_sidebar->setProperty("sidebar", "true");
    m_sidebar->setFixedWidth(236);
    buildSidebar(m_sidebar);
    row->addWidget(m_sidebar);
    m_stack = new AnimatedStack(m_bg);
    row->addWidget(m_stack, 1);
    m_bottomBar = new QFrame(m_bg);
    m_bottomBar->setProperty("bottombar", "true");
    buildBottomBar(m_bottomBar);
    m_bottomBar->hide();
    outer->addWidget(m_bottomBar);

    m_login = new LoginPage(ctx);
    m_dashboard = new DashboardPage(ctx);
    m_builder = new BuilderPage(ctx);
    m_live = new LivePage(ctx);
    m_summary = new SummaryPage(ctx);
    m_library = new LibraryPage(ctx);
    m_ladder = new LadderPage(ctx);
    m_trophies = new TrophyRoomPage(ctx);
    m_leaderboard = new LeaderboardPage(ctx);
    m_profile = new ProfilePage(ctx);
    m_settings = new SettingsPage(ctx);
    m_pages = {m_login, m_dashboard, m_builder, m_live, m_summary, m_library, m_ladder, m_trophies, m_leaderboard, m_profile, m_settings};
    // Pages without their own scrolling are hosted in a scroll area: on desktop it simply fits,
    // on a phone their stacked columns take exactly the height their content needs (no fixed
    // page heights: those left big gaps or clipped content depending on the phone).
    const QSet<QWidget *> scrolled{m_builder, m_live, m_summary, m_leaderboard, m_profile};
    for (QWidget *w : m_pages) {
        w->setAttribute(Qt::WA_StyledBackground, false);
        if (scrolled.contains(w)) {
            auto *sa = new QScrollArea(m_stack);
            sa->setWidgetResizable(true);
            sa->setFrameShape(QFrame::NoFrame);
            sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            sa->setWidget(w);
            sa->viewport()->setAutoFillBackground(false);
            m_stack->addWidget(sa);
        } else {
            m_stack->addWidget(w);
        }
    }

    if (platform::isMobile()) {
        // touch: drag anywhere in a list or page to scroll, with kinetic flick
        for (QWidget *pg : m_pages)
            for (QAbstractScrollArea *sa : pg->findChildren<QAbstractScrollArea *>())
                QScroller::grabGesture(sa->viewport(), QScroller::LeftMouseButtonGesture);
        for (int i = 0; i < m_stack->count(); ++i)
            if (auto *sa = qobject_cast<QAbstractScrollArea *>(m_stack->widget(i)))
                QScroller::grabGesture(sa->viewport(), QScroller::LeftMouseButtonGesture);
    }

    m_rankUp = new RankUpOverlay(m_bg);
    m_trophyOverlay = new TrophyUnlockOverlay(m_bg);
    m_screensaver = new ScreensaverOverlay(m_bg);
    m_toast = new Toast(m_bg);

    // ---- wiring ---------------------------------------------------------------------
    connect(m_login, &LoginPage::signedIn, this, &MainWindow::onSignedIn);
    connect(m_dashboard, &DashboardPage::startWorkout, this, &MainWindow::startWorkout);
    connect(m_dashboard, &DashboardPage::resumeWorkout, this, &MainWindow::resumeWorkout);
    connect(m_dashboard, &DashboardPage::openLadder, this, [this] { go(Ladder); });
    connect(m_dashboard, &DashboardPage::openAvatarEditor, this, [this] { m_profile->openTab(0); go(Profile); });
    connect(m_dashboard, &DashboardPage::logMeasurement, m_profile, &ProfilePage::logMeasurementDialog);
    connect(m_dashboard, &DashboardPage::exportRankCard, m_profile, &ProfilePage::exportRankCard);
    connect(m_dashboard, &DashboardPage::chooseProgram, this, [this] {
        const int pid = m_ctx->snapshot().profile.id;
        ProgramPickerDialog dlg(m_ctx->settings().programKey(pid), this);
        if (m_compact) dlg.setWindowState(Qt::WindowMaximized);
        if (dlg.exec() != QDialog::Accepted) return;
        m_ctx->settings().setProgram(pid, dlg.selectedKey());
        m_dashboard->refresh();
        if (!dlg.selectedKey().isEmpty()) m_toast->showMessage(tr("Program started: %1").arg(Programs::find(dlg.selectedKey())->name));
    });
    connect(m_dashboard, &DashboardPage::startProgramDay, this, [this](const QString &key, int dayIdx) {
        if (m_ctx->workouts().active()) { go(Live); return; }
        const Program *p = Programs::find(key);
        if (!p || dayIdx < 0 || dayIdx >= p->days.size()) return;
        m_builder->prepare(p->days[dayIdx].mode);
        m_builder->applyProgramDay(p->days[dayIdx]);
        m_programPending = key;          // finishing this session advances the rotation
        go(Builder);
    });
    connect(m_dashboard, &DashboardPage::quickStart, this, [this] {
        if (m_ctx->workouts().active()) { go(Live); return; }
        const RankSnapshot &s = m_ctx->snapshot();
        const int pid = m_ctx->profileId();
        ProgramDay day;
        if (const Program *p = Programs::find(m_ctx->settings().programKey(pid)); p && !p->days.isEmpty()) {
            day = p->days[m_ctx->settings().programDay(pid) % p->days.size()];
            m_programPending = p->key;
        } else if (!s.sessions.isEmpty()) {
            // repeat the last workout: same exercises, same set count, the reps of its first set
            const WorkoutSession &last = s.sessions.last();
            day.mode = last.mode;
            for (const SetEntry &e : last.sets) {
                const QString slug = s.exById.value(e.exerciseId).slug;
                auto it = std::find_if(day.items.begin(), day.items.end(), [&](const ProgramItem &x) { return x.slug == slug; });
                if (it == day.items.end()) day.items.push_back({slug, 1, e.reps});
                else ++it->sets;
            }
        } else {
            day.mode = TrainingMode::Home;
            day.items = {{QStringLiteral("bodyweight_squat"), 3, 12}, {QStringLiteral("push_up"), 3, 10},
                         {QStringLiteral("lunge"), 3, 10}, {QStringLiteral("plank"), 3, 30}, {QStringLiteral("jumping_jack"), 2, 30}};
        }
        m_builder->prepare(day.mode);
        m_builder->applyProgramDay(day);
        m_builder->startNow();
    });
    connect(m_dashboard, &DashboardPage::startRecovery, this, [this] {
        if (m_ctx->workouts().active()) { go(Live); return; }
        ProgramDay day;
        day.name = tr("Recovery");
        day.mode = TrainingMode::Home;
        day.items = {{QStringLiteral("cat_cow"), 2, 8}, {QStringLiteral("arm_circles"), 2, 20},
                     {QStringLiteral("toe_touch"), 2, 30}, {QStringLiteral("glute_bridge"), 2, 12}};
        m_builder->prepare(day.mode);
        m_builder->applyProgramDay(day);
        m_builder->startNow();
        m_toast->showMessage(tr("Recovery day: easy stretching. It counts for your streak."));
    });
    connect(m_library, &LibraryPage::addToWorkout, this, [this](const Exercise &e) {
        if (m_current != Builder) m_builder->prepare(e.mode == TrainingMode::Home ? TrainingMode::Home : TrainingMode::Gym);
        m_builder->addExercise(e);
        go(Builder);
    });
    connect(m_builder, &BuilderPage::startRequested, this, [this](const ActiveWorkout &w) {
        m_ctx->workouts().start(m_ctx->profileId(), w);
        m_live->begin();
        go(Live);
    });
    connect(m_live, &LivePage::finished, this, &MainWindow::onSessionFinished);
    // home-screen widget (Android): streak and today's workout
    connect(m_ctx, &AppContext::snapshotChanged, this, [this] {
        const RankSnapshot &s = m_ctx->snapshot();
        if (!s.valid || !platform::isMobile()) return;
        QString title = tr("Quick workout");
        if (const Program *pr = Programs::find(m_ctx->settings().programKey(s.profile.id)); pr && !pr->days.isEmpty())
            title = pr->days[m_ctx->settings().programDay(s.profile.id) % pr->days.size()].name;
        platform::updateWidget(s.streak.current, title,
                               s.streak.activeToday ? tr("Trained today ✓") : tr("Tap to start · keep the streak"), s.streak.activeToday);
    });
    // season rewards: reaching Challenger / Champion in any season unlocks portrait items for good
    connect(m_ctx, &AppContext::snapshotChanged, this, [this] {
        const RankSnapshot &s = m_ctx->snapshot();
        if (!s.valid) return;
        const int bits = Seasons::rewardBitsFor(Seasons::current(s.sessions).tier);
        if ((s.profile.look.seasonRewards | bits) == s.profile.look.seasonRewards) return;
        mom::Profile p = s.profile;
        const int fresh = bits & ~p.look.seasonRewards;
        p.look.seasonRewards |= bits;
        m_ctx->saveProfile(p);
        m_toast->showMessage(fresh & 2 ? tr("Season Champion! The Champion's hall background is yours.")
                                       : tr("Season Challenger! The Season crown is now in your portrait items."));
    });
    // first run: four questions, then a plan (OnboardingDialog), once per profile
    connect(m_ctx, &AppContext::snapshotChanged, this, [this] {
        if (m_onboardChecked || !m_ctx->snapshot().valid) return;
        m_onboardChecked = true;
        if (OnboardingDialog::done(m_ctx)) return;
        QTimer::singleShot(350, this, [this] {
            OnboardingDialog dlg(m_ctx, this);
            if (m_compact) dlg.setWindowState(Qt::WindowMaximized);
            if (dlg.exec() == QDialog::Accepted) {
                m_dashboard->refresh();
                m_toast->showMessage(tr("Your plan is ready. Tap Quick start for day 1."));
            }
        });
    });
    connect(m_summary, &SummaryPage::done, this, [this] { go(Dashboard); });
    connect(m_summary, &SummaryPage::exportRankCard, m_profile, &ProfilePage::exportRankCard);
    connect(m_summary, &SummaryPage::shareStory, this, [this](const QImage &card) {
        const QString path = files::saveTarget(this, tr("Share story"), QStringLiteral("momentum-story.png"), tr("PNG image (*.png)"));
        if (path.isEmpty()) return;
        if (!card.save(path)) { m_toast->showMessage(tr("Could not save the story card.")); return; }
        m_toast->showMessage(files::exportedMessage(path));
        files::deliver(path, QStringLiteral("image/png"), tr("My Momentum workout"));
    });
    connect(m_profile, &ProfilePage::signOutRequested, this, [this] {
        m_ctx->signOut();
        m_login->reload();
        go(Login);
    });
    connect(m_settings, &SettingsPage::languageChanged, this, &MainWindow::setLanguage);
    connect(&m_ctx->settings(), &AppSettings::changed, this, [this](const QString &key) {
        if (key.startsWith(QLatin1String("tray/"))) scheduleReminder();
    });
    connect(m_ctx, &AppContext::snapshotChanged, this, &MainWindow::updateSidebar);
    connect(m_ctx, &AppContext::toast, m_toast, [this](const QString &msg) { m_toast->showMessage(msg); });
    connect(&Theme::instance(), &Theme::changed, this, [this] {
        const QVector<int> kinds{0, 1, 2, 3, 4, 5, 6, 7};
        for (int i = 0; i < m_nav.size(); ++i) m_nav[i]->setIcon(navIcon(kinds[i]));
        for (QToolButton *t : m_tabs) t->setIcon(navIcon(t->property("iconKind").toInt(), true));
        m_bg->setTint(tok().accent);
        update();
    });
    connect(m_screensaver, &ScreensaverOverlay::dismissed, this, [this] { m_idle.restart(); });

    // keyboard navigation: Ctrl+1 … Ctrl+8
    const QVector<Page> order{Dashboard, Builder, Library, Ladder, Trophies, Leaderboard, Profile, Settings};
    for (int i = 0; i < order.size(); ++i)
        new QShortcut(QKeySequence(Qt::CTRL | Qt::Key(Qt::Key_1 + i)), this, [this, p = order[i]] { if (m_ctx->signedIn()) go(p == Builder ? Builder : p); });

    setupTray();
    m_idle.start();
    qApp->installEventFilter(this);
    auto *idleTimer = new QTimer(this);
    idleTimer->setInterval(5000);
    connect(idleTimer, &QTimer::timeout, this, [this] {
        const int mins = m_ctx->settings().idleMinutes();
        // the idle screensaver is a desktop feature; phones have their own lock screen
        if (mins > 0 && !platform::isMobile() && m_ctx->signedIn() && !m_screensaver->isVisible() && m_current != Live && isActiveWindow()
            && m_idle.elapsed() > qint64(mins) * 60000)
            showScreensaver();
        checkReminder();
    });
    idleTimer->start();

    go(Login);
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    winId();   // creates the native window so its safe-area signal can be followed
    if (QWindow *wh = windowHandle()) connect(wh, &QWindow::safeAreaMarginsChanged, this, &MainWindow::applySafeArea);
#endif
}

QWidget *MainWindow::pageWidget(Page p) const { return m_pages.value(int(p)); }

void MainWindow::buildSidebar(QFrame *bar)
{
    auto *l = new QVBoxLayout(bar);
    l->setContentsMargins(14, 18, 14, 16);
    l->setSpacing(4);
    auto *logo = new LogoWidget(bar);
    logo->setWordmark(true);
    logo->setHorizontal(true);
    logo->setFixedSize(204, 60);
    l->addWidget(logo, 0, Qt::AlignLeft);
    l->addSpacing(18);
    struct Nav { Page page; QString text; QString tip; int icon; };
    const QVector<Nav> items{
        {Dashboard, tr("Dashboard"), tr("Today at a glance (Ctrl+1)"), 0},
        {Builder, tr("Workout"), tr("Build and start a workout (Ctrl+2)"), 1},
        {Library, tr("Exercises"), tr("Animated exercise library (Ctrl+3)"), 2},
        {Ladder, tr("Rank Ladder"), tr("All 55 leagues (Ctrl+4)"), 3},
        {Trophies, tr("Trophy Room"), tr("League and achievement trophies (Ctrl+5)"), 4},
        {Leaderboard, tr("Leaderboard"), tr("Friends and local profiles (Ctrl+6)"), 5},
        {Profile, tr("Profile"), tr("Avatar, body stats, history, export (Ctrl+7)"), 6},
        {Settings, tr("Settings"), tr("Theme, accessibility, sound, sync (Ctrl+8)"), 7},
    };
    for (const Nav &n : items) {
        auto *b = new RippleButton(n.text, bar);
        b->setProperty("nav", true);
        b->setCheckable(true);
        b->setIcon(navIcon(n.icon));
        b->setIconSize(QSize(20, 20));
        b->setToolTip(n.tip);
        b->setAccessibleName(n.text);
        b->setProperty("page", int(n.page));
        connect(b, &QPushButton::clicked, this, [this, p = n.page] {
            if (p == Builder && m_ctx->workouts().active()) { go(Live); return; }
            if (p == Builder) m_builder->prepare(TrainingMode::Gym);
            go(p);
        });
        l->addWidget(b);
        m_nav << b;
    }
    l->addStretch();
    // mini rank card
    auto *mini = new QFrame(bar);
    mini->setProperty("card", "soft");
    auto *ml = new QGridLayout(mini);
    ml->setContentsMargins(10, 10, 10, 10);
    ml->setHorizontalSpacing(8);
    m_miniEmblem = new EmblemWidget(mini);
    m_miniEmblem->setFixedSize(52, 52);
    m_miniEmblem->setShowNumeral(false);
    m_miniName = new QLabel(mini);
    m_miniName->setProperty("role", "title");
    m_miniLeague = new QLabel(mini);
    m_miniLeague->setProperty("role", "muted");
    m_miniBar = new XpBar(mini);
    m_miniBar->setFixedHeight(16);
    ml->addWidget(m_miniEmblem, 0, 0, 2, 1);
    ml->addWidget(m_miniName, 0, 1);
    ml->addWidget(m_miniLeague, 1, 1);
    ml->addWidget(m_miniBar, 2, 0, 1, 2);
    l->addWidget(mini);
}

void MainWindow::buildBottomBar(QFrame *bar)
{
    auto *l = new QHBoxLayout(bar);
    l->setContentsMargins(6, 6, 6, 8);
    l->setSpacing(2);
    auto mk = [&](const QString &text, int iconKind, const QVariantList &pages) {
        auto *t = new QToolButton(bar);
        t->setProperty("tab", true);
        t->setProperty("iconKind", iconKind);
        t->setProperty("pages", pages);
        t->setText(text);
        t->setAccessibleName(text);
        t->setIcon(navIcon(iconKind, true));
        t->setIconSize(QSize(22, 22));
        t->setCheckable(true);
        t->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        t->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        t->setMinimumHeight(54);
        l->addWidget(t);
        m_tabs << t;
        return t;
    };
    auto goTo = [this](Page p) {
        if (p == Builder && m_ctx->workouts().active()) { go(Live); return; }
        if (p == Builder) m_builder->prepare(TrainingMode::Gym);
        go(p);
    };
    connect(mk(tr("Home"), 0, {int(Dashboard)}), &QToolButton::clicked, this, [=] { goTo(Dashboard); });
    connect(mk(tr("Train"), 1, {int(Builder), int(Live), int(Summary)}), &QToolButton::clicked, this, [=] { goTo(Builder); });
    connect(mk(tr("Exercises"), 2, {int(Library)}), &QToolButton::clicked, this, [=] { goTo(Library); });
    connect(mk(tr("Ranks"), 3, {int(Ladder)}), &QToolButton::clicked, this, [=] { goTo(Ladder); });
    QToolButton *more = mk(tr("More"), 8, {int(Trophies), int(Leaderboard), int(Profile), int(Settings)});
    auto *menu = new QMenu(more);
    for (const auto &[page, text, icon] : {std::tuple<Page, QString, int>{Trophies, tr("Trophy Room"), 4},
                                           {Leaderboard, tr("Leaderboard"), 5},
                                           {Profile, tr("Profile"), 6},
                                           {Settings, tr("Settings"), 7}})
        menu->addAction(navIcon(icon), text, this, [=] { goTo(page); });
    connect(more, &QToolButton::clicked, this, [this, more, menu] {
        more->setChecked(more->property("pages").toList().contains(int(m_current)));
        menu->popup(more->mapToGlobal(QPoint(more->width() - menu->sizeHint().width(), -menu->sizeHint().height() - 6)));
    });
}

void MainWindow::setCompactMode(bool on)
{
    if (on == m_compact) return;
    m_compact = on;
    adaptive::setCompact(on);
    m_bg->setProperty("compact", on);
    Theme::instance().apply();                      // re-polish: compact type sizes live in the style sheet
    for (QWidget *w : m_pages) {
        adaptive::apply(w, on);
    }
    go(m_current);
}

void MainWindow::updateSidebar()
{
    const RankSnapshot &s = m_ctx->snapshot();
    if (!s.valid) return;
    const int old = m_miniEmblem->league();
    m_miniEmblem->setLeague(s.leagueIndex);
    if (s.leagueIndex > old && isVisible()) m_miniEmblem->playRankUp();
    m_miniName->setText(s.profile.displayName);
    m_miniLeague->setText(Leagues::at(s.leagueIndex).name());
    m_miniBar->setLeague(s.leagueIndex);
    m_miniBar->setValueImmediate(s.progress);
    m_bg->setTint(Leagues::at(s.leagueIndex).palette.glow);
    if (m_tray) m_tray->setToolTip(tr("Momentum — %1, %2 XP").arg(Leagues::at(s.leagueIndex).name()).arg(s.rankXp));
}

void MainWindow::offerCrashReport()
{
    const QString report = crash::pendingReport();
    if (report.isEmpty()) return;
    QMessageBox box(this);
    box.setWindowTitle(tr("Momentum closed unexpectedly"));
    box.setText(tr("Momentum stopped last time. Send the crash report so it can be fixed?"));
    box.setInformativeText(tr("It contains the app version, your phone model and the last screens you used, no workouts or personal data."));
    box.setDetailedText(report.left(4000));
    auto *send = box.addButton(tr("Send report"), QMessageBox::AcceptRole);
    box.addButton(tr("Not now"), QMessageBox::RejectRole);
    if (m_compact) box.setWindowState(Qt::WindowMaximized);
    box.exec();
    const QString taken = crash::takeReport();
    if (box.clickedButton() != send) return;
    const QString path = crash::writeShareable(taken);
    if (platform::isMobile()) {
        platform::shareFile(path, QStringLiteral("text/plain"), tr("Momentum crash report"));
    } else {
        QGuiApplication::clipboard()->setText(taken);
        m_toast->showMessage(tr("Report copied to the clipboard and saved to %1").arg(QDir::toNativeSeparators(path)));
    }
}

void MainWindow::go(Page p)
{
    if (p != Login && !m_ctx->signedIn()) p = Login;
    crash::breadcrumb(QStringLiteral("page %1").arg(int(p)));
    m_current = p;
    platform::keepScreenOn(p == Live);   // phones stay awake during a workout
    m_sidebar->setVisible(p != Login && !m_compact);
    m_bottomBar->setVisible(p != Login && m_compact);
    for (QPushButton *b : m_nav) {
        const Page bp = Page(b->property("page").toInt());
        b->setChecked(bp == p || (bp == Builder && (p == Live || p == Summary)));
    }
    for (QToolButton *t : m_tabs) {
        const QVariantList pages = t->property("pages").toList();
        bool on = false;
        for (const QVariant &v : pages) on = on || Page(v.toInt()) == p;
        t->setChecked(on);
    }
    m_stack->slideTo(int(p));
    m_idle.restart();
    // Focus follows the page: a clicked nav item should not keep a focus ring after the page changes.
    // Focus lands on the page container, so the next Tab moves into the new page's controls.
    QWidget *f = QApplication::focusWidget();
    QWidget *target = m_stack->widget(int(p));
    if (!f || !target || !target->isAncestorOf(f))
        m_stack->setFocus(Qt::OtherFocusReason);
}

void MainWindow::onSignedIn(const mom::Profile &p)
{
    m_onboardChecked = false;
    m_ctx->signIn(p);
    go(Dashboard);
    platform::requestNotificationPermission();
    scheduleReminder();
    // crash-safe autosave: offer to resume an interrupted workout
    m_ctx->workouts().loadDraft(p.id).then(this, [this](const ActiveWorkout &w) {
        if (!w.isValid()) return;
        const auto ans = QMessageBox::question(this, tr("Resume workout?"),
                                               tr("You have an unfinished workout from %1 with %2 set(s) logged. Resume it?")
                                                   .arg(QLocale().toString(w.startedAt, QLocale::ShortFormat)).arg(w.done.size()),
                                               QMessageBox::Yes | QMessageBox::Discard, QMessageBox::Yes);
        if (ans == QMessageBox::Yes) {
            m_ctx->workouts().resume(m_ctx->profileId(), w);
            m_live->begin();
            go(Live);
        } else {
            m_ctx->workouts().resume(m_ctx->profileId(), w);
            m_ctx->workouts().discard();
        }
    });
    QTimer::singleShot(1500, this, [this] { m_ctx->publishCard(); });
}

void MainWindow::startWorkout(TrainingMode mode)
{
    if (m_ctx->workouts().active()) { go(Live); return; }
    m_builder->prepare(mode);
    go(Builder);
}

void MainWindow::resumeWorkout()
{
    if (m_ctx->workouts().active()) { go(Live); return; }
    m_ctx->workouts().loadDraft(m_ctx->profileId()).then(this, [this](const ActiveWorkout &w) {
        if (!w.isValid()) { m_toast->showMessage(tr("No unfinished workout.")); return; }
        m_ctx->workouts().resume(m_ctx->profileId(), w);
        m_live->begin();
        go(Live);
    });
}

void MainWindow::onSessionFinished(const SessionResult &r)
{
    platform::markTrainedToday();   // today's phone reminder stays quiet
    if (!m_programPending.isEmpty()) {
        const int pid = m_ctx->snapshot().profile.id;
        if (const Program *p = Programs::find(m_ctx->settings().programKey(pid)); p && p->key == m_programPending)
            m_ctx->settings().advanceProgram(pid, int(p->days.size()));
        m_programPending.clear();
    }
    m_summary->present(r);
    go(Summary);
    m_ctx->refresh();
    m_ctx->sound().play(QStringLiteral("go"));
    QStringList trophies = r.newTrophies;
    auto showTrophies = [this, trophies] {
        if (trophies.isEmpty()) return;
        m_ctx->sound().play(QStringLiteral("trophy"));
        m_trophyOverlay->showTrophies(trophies);
        platform::vibrate(60);
        m_ctx->markTrophiesSeen();
    };
    if (r.newLeague > r.oldLeague) {
        QTimer::singleShot(Theme::instance().animMs(1400) + 10, this, [this, r, showTrophies] {
            m_ctx->sound().play(QStringLiteral("levelup"));
            m_rankUp->play(r.oldLeague, r.newLeague, m_ctx->snapshot().profile.look);
            platform::vibrate(90);
            QObject *guard = new QObject(this);
            connect(m_rankUp, &RankUpOverlay::closed, guard, [showTrophies, guard] { showTrophies(); guard->deleteLater(); });
        });
    } else {
        QTimer::singleShot(Theme::instance().animMs(1800) + 10, this, showTrophies);
    }
    QTimer::singleShot(2500, this, [this] { m_ctx->publishCard(); });
}

void MainWindow::showScreensaver()
{
    m_screensaver->showCard(Exporter::renderRankCard(m_ctx->card()));
}

void MainWindow::setLanguage(const QString &lang)
{
    if (!m_translator) m_translator = new QTranslator(qApp);
    qApp->removeTranslator(m_translator);
    if (lang != QLatin1String("en") && m_translator->load(QStringLiteral(":/i18n/momentum_%1.qm").arg(lang)))
        qApp->installTranslator(m_translator);
    m_toast->showMessage(tr("Language updated. Restart Momentum to translate every screen."));
}

void MainWindow::applySafeArea()
{
    // Android 15/16 draw apps edge-to-edge: keep content clear of the status bar, the camera
    // cut-out and the gesture/navigation bar (the background still fills the whole screen).
    QMargins m;
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    if (windowHandle()) m = windowHandle()->safeAreaMargins();
#endif
    if (auto *lay = m_bg->layout()) lay->setContentsMargins(m);
}

void MainWindow::resizeEvent(QResizeEvent *e)
{
    QMainWindow::resizeEvent(e);
    applySafeArea();
    // phones stay in the phone layout even in landscape; tablets and desktops go by width
    const bool phone = platform::isMobile() && qMin(width(), height()) < 600;
    setCompactMode(phone || width() < adaptive::kCompactWidth);
    for (QWidget *w : std::initializer_list<QWidget *>{m_rankUp, m_trophyOverlay, m_screensaver})
        if (w->isVisible()) w->setGeometry(m_bg->rect());
}

void MainWindow::goTab(int delta)
{
    // horizontal swipe in the phone layout steps through the main tabs
    const QVector<Page> tabs{Dashboard, Builder, Library, Ladder};
    Page cur = m_current == Live || m_current == Summary ? Builder : m_current;
    const int i = tabs.indexOf(cur);
    if (i < 0) return;
    const int j = i + delta;
    if (j < 0 || j >= tabs.size()) return;
    const Page p = tabs[j];
    if (p == Builder && m_ctx->workouts().active()) { go(Live); return; }
    if (p == Builder) m_builder->prepare(TrainingMode::Gym);
    go(p);
}

bool MainWindow::eventFilter(QObject *o, QEvent *e)
{
    if (m_compact && m_current != Login && (e->type() == QEvent::MouseButtonPress || e->type() == QEvent::MouseButtonRelease)) {
        auto *me = static_cast<QMouseEvent *>(e);
        auto *w = qobject_cast<QWidget *>(o);
        if (e->type() == QEvent::MouseButtonPress && w && m_stack->isAncestorOf(w)) {
            // sliders, text fields and drag lists keep their own horizontal gestures
            bool excluded = false;
            for (QWidget *x = w; x && !excluded; x = x->parentWidget())
                excluded = qobject_cast<QAbstractSlider *>(x) || qobject_cast<QLineEdit *>(x)
                           || qobject_cast<QAbstractItemView *>(x) || qobject_cast<QTabBar *>(x);
            m_swipeArmed = !excluded;
            m_swipeFrom = me->globalPosition();
            m_swipeTimer.start();
        } else if (e->type() == QEvent::MouseButtonRelease && m_swipeArmed) {
            m_swipeArmed = false;
            const QPointF d = me->globalPosition() - m_swipeFrom;
            if (std::abs(d.x()) > 110 && std::abs(d.y()) < std::abs(d.x()) * 0.45 && m_swipeTimer.elapsed() < 550) {
                goTab(d.x() < 0 ? 1 : -1);
                return true;
            }
        }
    }
    if (e->type() == QEvent::Show) {           // dialogs and pages: name unlabeled buttons for TalkBack
        if (auto *w = qobject_cast<QWidget *>(o); w && w->isWindow()) adaptive::labelForScreenReaders(w);
    }
    switch (e->type()) {
    case QEvent::KeyPress:
        // Android system Back: step back to Home instead of closing the app. Only key events may be
        // read as QKeyEvent: touches used to fall into this branch and read a random "key", which
        // could throw the user back to Home in the middle of a tap.
        if (static_cast<QKeyEvent *>(e)->key() == Qt::Key_Back && m_current != Login && m_current != Dashboard
            && m_current != Live) {
            go(Dashboard);
            return true;
        }
        m_idle.restart();
        break;
    case QEvent::MouseMove:
    case QEvent::MouseButtonPress:
    case QEvent::TouchBegin:
        m_idle.restart();
        break;
    case QEvent::Wheel:
        m_idle.restart();
        break;
    default:
        break;
    }
    return QMainWindow::eventFilter(o, e);
}

void MainWindow::setupTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
    m_tray = new QSystemTrayIcon(art::appIcon(), this);
    auto *menu = new QMenu(this);
    menu->addAction(tr("Open Momentum"), this, [this] { showNormal(); raise(); activateWindow(); });
    menu->addAction(tr("Start a workout"), this, [this] { showNormal(); raise(); if (m_ctx->signedIn()) startWorkout(TrainingMode::Gym); });
    menu->addSeparator();
    menu->addAction(tr("Quit"), this, [this] { m_quitting = true; qApp->quit(); });
    m_tray->setContextMenu(menu);
    m_tray->setToolTip(QStringLiteral("Momentum"));
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger) { showNormal(); raise(); activateWindow(); }
    });
    m_tray->show();
}

void MainWindow::scheduleReminder()
{
    // phones: a system notification that fires even when the app is closed
    const AppSettings &s = m_ctx->settings();
    platform::scheduleDailyReminder(s.reminders() && m_ctx->signedIn(), s.reminderTime(), tr("Time to train"),
                                    tr("A quick session keeps your streak alive — even 10 minutes at home counts."));
}

void MainWindow::checkReminder()
{
    if (!m_tray || !m_ctx->signedIn() || !m_ctx->settings().reminders()) return;
    const QDate today = QDate::currentDate();
    if (m_remindedOn == today || QTime::currentTime() < m_ctx->settings().reminderTime()) return;
    const RankSnapshot &s = m_ctx->snapshot();
    if (!s.valid || s.streak.activeToday) return;
    m_remindedOn = today;
    m_tray->showMessage(tr("Time to train"),
                        s.streak.current > 0 ? tr("Your %1-day streak ends at midnight. Even a 10-minute home workout counts.").arg(s.streak.current)
                                             : tr("A quick session today starts a new streak."),
                        art::appIcon(), 8000);
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    if (m_ctx->workouts().active()) m_ctx->workouts().autosave();
    if (m_tray && m_tray->isVisible() && !m_quitting && m_ctx->settings().reminders()) {
        hide();
        m_tray->showMessage(QStringLiteral("Momentum"), tr("Still running in the tray to remind you to train."), art::appIcon(), 3000);
        e->ignore();
        return;
    }
    e->accept();
}

// ================================================================ SplashWindow

SplashWindow::SplashWindow()
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::SplashScreen | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    resize(560, 400);
    if (QScreen *s = QGuiApplication::primaryScreen()) move(s->geometry().center() - rect().center());
    auto *a = new QVariantAnimation(this);
    a->setDuration(Theme::instance().animMs(1700) + 1);
    a->setStartValue(0.0);
    a->setEndValue(1.0);
    connect(a, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) { m_t = v.toDouble(); update(); });
    connect(a, &QVariantAnimation::finished, this, [this] {
        m_minDone = true;
        if (m_next) finishWhenReady(m_next);
    });
    a->start(QAbstractAnimation::DeleteWhenStopped);
}

void SplashWindow::finishWhenReady(QWidget *next)
{
    m_next = next;
    if (!m_minDone) return;
    m_next->show();
    close();
    deleteLater();
}

void SplashWindow::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(6, 6, -6, -6);
    p.setPen(QPen(QColor(245, 158, 11, 120), 1.5));
    QLinearGradient bg(r.topLeft(), r.bottomRight());
    bg.setColorAt(0, QColor(0x111827));
    bg.setColorAt(1, QColor(0x030712));
    p.setBrush(bg);
    p.drawRoundedRect(r, 28, 28);
    // embers ignite, the skull roars at ~60 %, then the wordmark settles
    const double scale = 0.86 + 0.14 * QEasingCurve(QEasingCurve::OutBack).valueForProgress(qMin(1.0, m_t * 1.6));
    art::LogoOptions o;
    o.wordmark = true;
    o.eyeGlow = qBound(0.0, (m_t - 0.15) * 2.4, 1.0) + 1.2 * std::exp(-std::pow((m_t - 0.62) * 9, 2));
    o.jawOpen = std::exp(-std::pow((m_t - 0.62) * 7, 2));
    const QSizeF s(r.width() * 0.82 * scale, r.height() * 0.78 * scale);
    p.setOpacity(qMin(1.0, m_t * 4));
    art::paintLogo(&p, QRectF(r.center() - QPointF(s.width() / 2, s.height() / 2 + 14), s), o);
    p.setOpacity(1.0);
    const QRectF bar(r.left() + 80, r.bottom() - 34, r.width() - 160, 4);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 30));
    p.drawRoundedRect(bar, 2, 2);
    p.setBrush(tok().accent);
    p.drawRoundedRect(QRectF(bar.topLeft(), QSizeF(bar.width() * m_t, bar.height())), 2, 2);
}

} // namespace mom
