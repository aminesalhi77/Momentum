// src/pages/dashboardpage.cpp
#include "dashboardpage.h"
#include "appsettings.h"
#include "training.h"
#include "fx.h"
#include "ui_dashboard.h"
#include "avatar.h"
#include "portrait.h"
#include "leagues.h"
#include "theme.h"
#include "ranking.h"
#include "seasons.h"
#include "gauges.h"
#include <QDialog>

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPushButton>
#include <QFrame>
#include <QLabel>
#include <QLocale>
#include <QProgressBar>
#include <QShortcut>

namespace mom {

namespace {
void clearLayout(QLayout *l)
{
    // recursive: buttons inside nested rows used to survive and float over the new content
    while (QLayoutItem *it = l->takeAt(0)) {
        if (QWidget *w = it->widget()) { w->hide(); w->deleteLater(); }
        if (QLayout *child = it->layout()) clearLayout(child);
        delete it;
    }
}
} // namespace

DashboardPage::DashboardPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx), ui(new Ui::DashboardPage)
{
    ui->setupUi(this);
    adaptive::stackOnPhone(ui->headerLayout);
    // Quick start: the one big button. What it starts is spelled out under it.
    auto *quick = new RippleButton(tr("Quick start"), this);
    m_quick = quick;
    quick->setProperty("kind", "primary");
    quick->setMinimumHeight(48);
    quick->setAccessibleName(tr("Quick start workout"));
    m_quickHint = new QLabel(this);
    m_quickHint->setProperty("role", "faint");
    auto *quickCol = new QVBoxLayout();
    quickCol->setSpacing(4);
    quickCol->addWidget(quick);
    quickCol->addWidget(m_quickHint);
    ui->headerLayout->insertLayout(ui->headerLayout->indexOf(ui->startHomeButton), quickCol);
    ui->startGymButton->setProperty("kind", "ghost");
    connect(quick, &QPushButton::clicked, this, &DashboardPage::quickStart);
    // Rest day card: a 6-minute mobility routine counts as a training day for the streak
    {
        auto *card = new QFrame(this);
        card->setProperty("card", "soft");
        auto *h = new QHBoxLayout(card);
        h->setContentsMargins(16, 12, 16, 12);
        auto *txt = new QLabel(tr("<b>Rest day?</b> A 6-minute recovery stretch keeps your streak alive."), card);
        txt->setWordWrap(true);
        h->addWidget(txt, 1);
        auto *go = new RippleButton(tr("Stretch"), card);
        go->setAccessibleName(tr("Start the recovery routine"));
        connect(go, &QPushButton::clicked, this, &DashboardPage::startRecovery);
        h->addWidget(go);
        ui->contentLayout->insertWidget(ui->contentLayout->indexOf(ui->headerLayout) + 1, card);
        m_restCard = card;
    }
    {   // season: 8 weeks, four tiers on season XP, exclusive portrait rewards
        auto *card = new QFrame(this);
        card->setProperty("card", "soft");
        auto *v = new QVBoxLayout(card);
        v->setContentsMargins(16, 12, 16, 12);
        v->setSpacing(6);
        m_seasonHead = new QLabel(card);
        m_seasonHead->setProperty("role", "eyebrow");
        v->addWidget(m_seasonHead);
        auto *row = new QHBoxLayout();
        m_seasonTier = new QLabel(card);
        m_seasonTier->setProperty("role", "title");
        m_seasonTier->setWordWrap(true);
        row->addWidget(m_seasonTier, 1);
        v->addLayout(row);
        m_seasonBar = new QProgressBar(card);
        m_seasonBar->setTextVisible(false);
        m_seasonBar->setMaximumHeight(10);
        v->addWidget(m_seasonBar);
        m_seasonHint = new QLabel(card);
        m_seasonHint->setProperty("role", "faint");
        m_seasonHint->setWordWrap(true);
        v->addWidget(m_seasonHint);
        ui->contentLayout->insertWidget(ui->contentLayout->indexOf(m_restCard) + 1, card);
    }
    {   // streak calendar: trained days and the days a freeze token saved
        auto *cal = new RippleButton(tr("Calendar"), ui->streakCard);
        cal->setProperty("kind", "chip");
        cal->setAccessibleName(tr("Open the streak calendar"));
        ui->streakLayout->addWidget(cal, 0, Qt::AlignHCenter);
        connect(cal, &QPushButton::clicked, this, [this] {
            const RankSnapshot &s = m_ctx->snapshot();
            QSet<QDate> trained;
            QVector<QDate> days;
            for (const WorkoutSession &w : s.sessions) { trained.insert(w.startedAt.date()); days << w.startedAt.date(); }
            const QVector<QDate> fz = frozenDays(days, QDate::currentDate());
            QDialog dlg(this);
            dlg.setWindowTitle(tr("Streak calendar"));
            auto *l = new QVBoxLayout(&dlg);
            auto *head = new QLabel(tr("<b>%1-day streak</b> · best %2 · %n freeze token(s) left", nullptr, s.streak.freezeTokens)
                                        .arg(s.streak.current).arg(s.streak.best), &dlg);
            head->setAlignment(Qt::AlignCenter);
            l->addWidget(head);
            auto *view = new StreakCalendar(&dlg);
            view->setDays(trained, QSet<QDate>(fz.begin(), fz.end()));
            l->addWidget(view, 1);
            auto *hint = new QLabel(tr("A freeze token covers a missed day automatically. You earn one every 7 days in a row (max 3)."), &dlg);
            hint->setWordWrap(true);
            hint->setProperty("role", "faint");
            l->addWidget(hint);
            if (adaptive::compact()) dlg.setWindowState(Qt::WindowMaximized);
            else dlg.resize(420, 520);
            dlg.exec();
        });
    }
    connect(ui->startGymButton, &QPushButton::clicked, this, [this] { emit startWorkout(TrainingMode::Gym); });
    connect(ui->startHomeButton, &QPushButton::clicked, this, [this] { emit startWorkout(TrainingMode::Home); });
    connect(ui->resumeButton, &QPushButton::clicked, this, &DashboardPage::resumeWorkout);
    connect(ui->ladderButton, &QPushButton::clicked, this, &DashboardPage::openLadder);
    connect(ui->editAvatarButton, &QPushButton::clicked, this, &DashboardPage::openAvatarEditor);
    connect(ui->measureButton, &QPushButton::clicked, this, &DashboardPage::logMeasurement);
    connect(ui->rankCardButton, &QPushButton::clicked, this, &DashboardPage::exportRankCard);
    new QShortcut(QKeySequence(QStringLiteral("Ctrl+N")), this, [this] { emit startWorkout(TrainingMode::Gym); });
    new QShortcut(QKeySequence(QStringLiteral("Ctrl+H")), this, [this] { emit startWorkout(TrainingMode::Home); });
    connect(m_ctx, &AppContext::snapshotChanged, this, &DashboardPage::refresh);
    refresh();
}

DashboardPage::~DashboardPage() = default;

void DashboardPage::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange) {
        ui->retranslateUi(this);
        refresh();
    }
    QWidget::changeEvent(e);
}

void DashboardPage::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    // phone: the banner keeps emblem + league side by side, the avatar lives on the Profile tab
    const bool narrow = width() < 640;
    // phone: the banner keeps emblem + league; the portrait lives on Profile
    ui->avatar->setVisible(!narrow);
    ui->avatar->setMinimumSize(150, 150);
    ui->avatar->setMaximumSize(230, 230);
    ui->editAvatarButton->setVisible(!narrow);
    const int em = narrow ? 96 : 190;
    ui->emblem->setMinimumSize(em, em);
    ui->emblem->setMaximumSize(narrow ? 110 : 230, narrow ? 110 : 230);
    ui->leagueLayout->setHorizontalSpacing(narrow ? 14 : 28);
}

void DashboardPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    ui->grid->relayout();
}

void DashboardPage::refreshProgram(const RankSnapshot &s)
{
    clearLayout(ui->programLayout);
    const AppSettings &st = m_ctx->settings();
    const Program *prog = Programs::find(st.programKey(s.profile.id));
    auto *body = ui->programBody;
    if (!prog) {
        auto *t = new QLabel(tr("Follow a plan: Momentum lines up each day's workout — Starter Full Body, Strength 5×5, "
                                "Push / Pull / Legs or Home Bodyweight."), body);
        t->setProperty("role", "muted");
        t->setWordWrap(true);
        ui->programLayout->addWidget(t);
        auto *pick = new RippleButton(tr("Choose a program"), body);
        pick->setProperty("kind", "primary");
        connect(pick, &QPushButton::clicked, this, &DashboardPage::chooseProgram);
        auto *row = new QHBoxLayout();
        row->addWidget(pick);
        row->addStretch();
        ui->programLayout->addLayout(row);
        return;
    }
    const int dayIdx = qBound(0, st.programDay(s.profile.id), int(prog->days.size()) - 1);
    const ProgramDay &day = prog->days[dayIdx];
    const int done = st.programSessions(s.profile.id);
    auto *title = new QLabel(QStringLiteral("%1 · %2").arg(prog->name, day.name), body);
    title->setProperty("role", "h2");
    title->setWordWrap(true);
    ui->programLayout->addWidget(title);
    auto *meta = new QLabel(tr("Next up: day %1 of %2 · %3 sessions done · %4 days a week")
                                .arg(dayIdx + 1).arg(prog->days.size()).arg(done).arg(prog->daysPerWeek), body);
    meta->setProperty("role", "faint");
    meta->setWordWrap(true);
    ui->programLayout->addWidget(meta);
    QStringList items;
    for (const ProgramItem &it : day.items) {
        const Exercise *e = nullptr;
        for (const Exercise &x : s.exercises)
            if (x.slug == it.slug) { e = &x; break; }
        const QString name = e ? e->name : it.slug;
        items << ((e && e->timed) ? tr("%1 %2×%3 s").arg(name).arg(it.sets).arg(it.reps)
                                  : tr("%1 %2×%3").arg(name).arg(it.sets).arg(it.reps));
    }
    auto *list = new QLabel(items.join(QStringLiteral("  ·  ")), body);
    list->setWordWrap(true);
    ui->programLayout->addWidget(list);
    auto *row = new QHBoxLayout();
    auto *go = new RippleButton(tr("Start today's workout ▶"), body);
    go->setProperty("kind", "primary");
    connect(go, &QPushButton::clicked, this, [this, key = prog->key, dayIdx] { emit startProgramDay(key, dayIdx); });
    auto *change = new RippleButton(tr("Change program"), body);
    change->setProperty("kind", "ghost");
    connect(change, &QPushButton::clicked, this, &DashboardPage::chooseProgram);
    row->addWidget(go);
    row->addWidget(change);
    row->addStretch();
    ui->programLayout->addLayout(row);
}

void DashboardPage::refresh()
{
    const RankSnapshot &s = m_ctx->snapshot();
    const QLocale loc;
    const int hour = QTime::currentTime().hour();
    const QString name = s.profile.displayName.isEmpty() ? s.profile.username : s.profile.displayName;
    ui->greeting->setText((hour < 12 ? tr("Good morning, %1") : hour < 18 ? tr("Good afternoon, %1") : tr("Good evening, %1")).arg(name));
    ui->dateLabel->setText(loc.toString(QDate::currentDate(), QLocale::LongFormat));
    if (!s.valid) return;

    // quick start: say exactly what one tap will start
    {
        auto *quick = static_cast<QPushButton *>(m_quick);
        const Program *prog = Programs::find(m_ctx->settings().programKey(s.profile.id));
        if (m_ctx->workouts().active()) {
            quick->setText(tr("Resume workout"));
            m_quickHint->setText(tr("%n set(s) logged so far", nullptr, int(m_ctx->workouts().current().done.size())));
        } else if (prog && !prog->days.isEmpty()) {
            const ProgramDay &d = prog->days[m_ctx->settings().programDay(s.profile.id) % prog->days.size()];
            quick->setText(tr("Quick start"));
            m_quickHint->setText(tr("Today: %1 · %n exercise(s)", nullptr, int(d.items.size())).arg(d.name));
        } else if (!s.sessions.isEmpty()) {
            quick->setText(tr("Quick start"));
            m_quickHint->setText(tr("Repeat your last workout"));
        } else {
            quick->setText(tr("Quick start"));
            m_quickHint->setText(tr("A 20-minute full-body starter"));
        }
        // the rest-day card shows when there is a streak to protect and nothing logged today
        m_restCard->setVisible(!s.streak.activeToday && s.streak.current > 0 && !m_ctx->workouts().active());
        const SeasonInfo si = Seasons::current(s.sessions);
        m_seasonHead->setText((si.daysLeft == 1 ? tr("SEASON %1 · LAST DAY").arg(si.number) : tr("SEASON %1 · %2 DAYS LEFT").arg(si.number).arg(si.daysLeft)));
        m_seasonTier->setText(tr("%1 · %2 season XP").arg(Seasons::tierName(si.tier), loc.toString(si.xp)));
        m_seasonBar->setMaximum(1000);
        m_seasonBar->setValue(si.nextTierAt ? int(1000.0 * (si.xp - si.tierFloor) / qMax<qint64>(1, si.nextTierAt - si.tierFloor)) : 1000);
        m_seasonHint->setText(si.tier < 2 ? tr("%1 XP to %2. Reach Challenger this season for the Season crown.").arg(loc.toString(si.nextTierAt - si.xp), Seasons::tierName(si.tier + 1))
                              : si.tier < 3 ? tr("%1 XP to Champion for the Champion's hall background.").arg(loc.toString(si.nextTierAt - si.xp))
                                            : tr("Champion! Both season rewards are yours. Your league never resets."));
    }

    const League &L = Leagues::at(s.leagueIndex);
    if (Theme::instance().mode() != Theme::Mode::HighContrast) {
        // banner glows in the league's colour, fading into the card surface
        const bool dark = Theme::instance().mode() == Theme::Mode::Dark;
        QColor g = L.palette.glow;
        const QColor base = dark ? QColor(0x0F1626) : QColor(0xFFFFFF);
        const double k = dark ? 0.24 : 0.14;
        const QColor tint = QColor::fromRgbF(g.redF() * k + base.redF() * (1 - k), g.greenF() * k + base.greenF() * (1 - k),
                                             g.blueF() * k + base.blueF() * (1 - k));
        ui->leagueCard->setStyleSheet(QStringLiteral(
            "QFrame#leagueCard { background: qlineargradient(x1:0, y1:0, x2:1, y2:0.9, stop:0 %1, stop:0.62 %2, stop:1 %3); }")
            .arg(tint.name(), dark ? QStringLiteral("rgba(15,22,38,0.94)") : QStringLiteral("#FFFFFF"),
                 dark ? QStringLiteral("rgba(11,24,38,0.94)") : QStringLiteral("#F7F9FC")));
    } else {
        ui->leagueCard->setStyleSheet(QString());
    }
    ui->emblem->setLeague(s.leagueIndex);
    ui->leagueName->setText(L.name());
    ui->xpBar->setLeague(s.leagueIndex);
    const QString next = s.leagueIndex < Leagues::kCount - 1 ? Leagues::at(s.leagueIndex + 1).name() : tr("the top");
    ui->xpBar->setCaption(tr("%1 XP").arg(loc.toString(s.rankXp)),
                          s.leagueIndex < Leagues::kCount - 1 ? tr("%1 to %2").arg(loc.toString(s.xpToNext), next) : tr("MAX"));
    // animate the bar when XP changed since the last time we were shown
    if (m_shownXp < 0 || Theme::instance().reduceMotion()) ui->xpBar->setValueImmediate(s.progress);
    else if (s.rankXp != m_shownXp) ui->xpBar->animateTo(s.progress, qMax(0, s.leagueIndex - m_shownLeague));
    if (m_shownLeague >= 0 && s.leagueIndex > m_shownLeague) ui->emblem->playRankUp();
    m_shownXp = s.rankXp;
    m_shownLeague = s.leagueIndex;
    ui->xpLabel->setText(tr("League threshold %1 XP · next at %2 XP")
                             .arg(loc.toString(L.threshold))
                             .arg(s.leagueIndex < Leagues::kCount - 1 ? loc.toString(Leagues::thresholdFor(s.leagueIndex + 1)) : QStringLiteral("—")));
    if (s.daysInactive >= 11 && s.daysInactive <= 14)
        ui->decayLabel->setText(tr("⚠ %1 days without training. Rank decay starts after 14 days.").arg(s.daysInactive));
    else if (s.daysInactive > 14)
        ui->decayLabel->setText(tr("⚠ Your rank is decaying (0.5%/day). One workout stops it."));
    else
        ui->decayLabel->clear();

    ui->streakRing->setStreak(s.streak.current, s.streak.best, s.streak.freezeTokens, s.streak.activeToday);
    ui->streakInfo->setText(s.streak.activeToday ? tr("Trained today ✓ · best %1 days").arg(s.streak.best)
                                                 : tr("Train today to keep it alive · %1 to the next freeze token").arg(s.streak.daysToNextToken));

    ui->avatar->setLook(s.profile.look, s.leagueIndex);
    {   // the portrait's face follows how you're doing
        const int idle = s.streak.lastActive.isValid() ? int(s.streak.lastActive.daysTo(QDate::currentDate())) : 0;
        ui->avatar->setMood(int(art::moodFor(s.streak.current, s.streak.activeToday, s.decayLost > 0 || idle > 14)));
    }

    // quests
    clearLayout(ui->questsLayout);
    for (const QuestStatus &q : s.quests) {
        auto *row = new QWidget(ui->questsList);
        auto *h = new QHBoxLayout(row);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(12);
        auto *tag = new QLabel(q.def.weekly ? tr("WEEKLY") : tr("DAILY"), row);
        tag->setProperty("role", "eyebrow");
        tag->setMinimumWidth(adaptive::compact() ? 0 : 64);
        if (adaptive::compact()) tag->hide();
        auto *title = new QLabel(q.def.title, row);
        title->setWordWrap(true);
        title->setMinimumWidth(80);
        if (q.completed) title->setProperty("role", "muted");
        auto *bar = new QProgressBar(row);
        bar->setRange(0, 1000);
        bar->setValue(int(q.fraction() * 1000));
        bar->setMinimumWidth(48);
        bar->setMaximumWidth(160);
        bar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        bar->setToolTip(tr("%1 / %2").arg(q.progress, 0, 'f', 0).arg(q.def.target, 0, 'f', 0));
        auto *reward = new QLabel(q.completed ? tr("✓ +%1 XP").arg(q.def.xpReward) : tr("+%1 XP").arg(q.def.xpReward), row);
        reward->setProperty("role", q.completed ? "muted" : "accent");
        reward->setMinimumWidth(adaptive::compact() ? 56 : 80);
        reward->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        h->addWidget(tag);
        h->addWidget(title, 1);
        h->addWidget(bar);
        h->addWidget(reward);
        ui->questsLayout->addWidget(row);
    }

    ui->resumeButton->setEnabled(s.hasDraft || m_ctx->workouts().active());
    {
        // stat strip: bright figures, muted labels
        const QString num = tok().text.name(), lab = tok().textMuted.name();
        auto stat = [&](const QString &value, const QString &label) {
            // each figure + label stays on one line; only the gaps between stats may wrap
            const auto keep = [](QString t) { return t.toHtmlEscaped().replace(QLatin1Char(' '), QStringLiteral("&nbsp;")); };
            return QStringLiteral("<span style='white-space:nowrap'><span style='color:%1; font-weight:700; font-size:%3px'>%4</span>"
                                  "<span style='color:%2'>&nbsp;%5</span></span>")
                .arg(num, lab).arg(Theme::instance().px(15)).arg(keep(value), keep(label));
        };
        const QString gap = QStringLiteral("&nbsp;&nbsp;<span style='color:%1'>·</span>&nbsp; ").arg(tok().textFaint.name());
        ui->statsLabel->setTextFormat(Qt::RichText);
        ui->statsLabel->setText(QStringList{stat(QString::number(s.sessions.size()), tr("workouts")),
                                            stat(loc.toString(qRound64(s.totalVolumeKg)) + QStringLiteral(" kg"), tr("moved")),
                                            stat(QString::number(s.trophies.size()), tr("trophies")),
                                            stat(QString::number(s.activeDays28), tr("active days / 4 wk"))}
                                    .join(gap));
    }
    ui->heatmap->setData(s.heat);
    refreshProgram(s);

    clearLayout(ui->recentLayout);
    if (s.sessions.isEmpty()) {
        auto *empty = new QLabel(tr("No workouts yet. Start one and watch your avatar grow."), ui->recentList);
        empty->setProperty("role", "muted");
        ui->recentLayout->addWidget(empty);
    }
    for (int i = int(s.sessions.size()) - 1, n = 0; i >= 0 && n < 6; --i, ++n) {
        const WorkoutSession &w = s.sessions[i];
        QStringList names;
        for (const SetEntry &e : w.sets) {
            const QString nm = s.exById.value(e.exerciseId).name;
            if (!names.contains(nm)) names << nm;
        }
        auto *row = new QWidget(ui->recentList);
        auto *h = new QHBoxLayout(row);
        h->setContentsMargins(0, 6, 0, 6);
        auto *date = new QLabel(loc.toString(w.startedAt.date(), QStringLiteral("ddd d MMM")), row);
        date->setMinimumWidth(110);
        date->setProperty("role", "title");
        auto *mode = new QLabel(modeName(w.mode).toUpper(), row);
        mode->setProperty("role", "eyebrow");
        mode->setMinimumWidth(60);
        auto *what = new QLabel(names.join(QStringLiteral(" · ")), row);
        what->setProperty("role", "muted");
        what->setMinimumWidth(100);
        auto *xp = new QLabel(tr("+%1 XP").arg(w.xp), row);
        xp->setProperty("role", "accent");
        h->addWidget(date);
        h->addWidget(mode);
        h->addWidget(what, 1);
        h->addWidget(xp);
        ui->recentLayout->addWidget(row);
    }
    ui->grid->relayout();
}

} // namespace mom
