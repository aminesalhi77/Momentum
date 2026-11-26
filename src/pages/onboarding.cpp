// src/pages/onboarding.cpp — see onboarding.h
#include "onboarding.h"

#include "appsettings.h"
#include "fx.h"
#include "theme.h"
#include "training.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

namespace mom {

namespace {
QLabel *text(const QString &t, const char *role, QWidget *p)
{
    auto *l = new QLabel(t, p);
    l->setProperty("role", role);
    l->setWordWrap(true);
    return l;
}

// a tall choice card: title + one line, checkable
QPushButton *choice(const QString &title, const QString &line, QWidget *p)
{
    auto *b = new RippleButton(title + QStringLiteral("\n") + line, p);
    b->setCheckable(true);
    b->setMinimumHeight(64);
    b->setProperty("kind", "chip");
    b->setStyleSheet(QStringLiteral("text-align: left; padding: 10px 16px;"));
    b->setAccessibleName(title);
    return b;
}
} // namespace

QString OnboardingDialog::programFor(Goal goal, int level, int place, int days)
{
    // place: 0 gym, 1 home, 2 both · level: 0 new, 1 some experience, 2 experienced
    if (place == 1) return QStringLiteral("home_bodyweight");
    if (level == 0) return QStringLiteral("starter_full_body");
    if (goal == Goal::Strength) return QStringLiteral("strength_5x5");
    if (days >= 4 && (goal == Goal::Muscle || level == 2)) return QStringLiteral("push_pull_legs");
    if (goal == Goal::FatLoss || goal == Goal::Endurance) return place == 2 ? QStringLiteral("home_bodyweight") : QStringLiteral("starter_full_body");
    return level == 2 ? QStringLiteral("push_pull_legs") : QStringLiteral("starter_full_body");
}

bool OnboardingDialog::done(AppContext *ctx)
{
    const RankSnapshot &s = ctx->snapshot();
    if (!s.valid) return true;
    if (!s.sessions.isEmpty()) return true;
    return ctx->settings().value(QStringLiteral("onboarded/%1").arg(s.profile.id)).toBool();
}

OnboardingDialog::OnboardingDialog(AppContext *ctx, QWidget *parent) : QDialog(parent), m_ctx(ctx)
{
    setWindowTitle(tr("Welcome to Momentum"));
    setMinimumSize(360, 520);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(24, 24, 24, 20);
    root->setSpacing(14);
    m_step = text(QString(), "eyebrow", this);
    root->addWidget(m_step);
    m_pages = new QStackedWidget(this);
    root->addWidget(m_pages, 1);

    // 1 · name
    {
        auto *w = new QWidget(m_pages);
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(text(tr("What should we call you?"), "h1", w));
        l->addWidget(text(tr("Shown on your rank card and the leaderboard. You can change it any time in Profile."), "muted", w));
        m_name = new QLineEdit(w);
        m_name->setPlaceholderText(tr("Your name"));
        m_name->setMaxLength(32);
        m_name->setAccessibleName(tr("Your name"));
        m_name->setText(ctx->snapshot().profile.displayName);
        l->addWidget(m_name);
        l->addStretch(1);
        m_pages->addWidget(w);
    }
    // 2 · goal
    {
        auto *w = new QWidget(m_pages);
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(text(tr("What's your main goal?"), "h1", w));
        m_goal = new QButtonGroup(this);
        const QVector<std::tuple<Goal, QString, QString>> goals{
            {Goal::Strength, tr("Get stronger"), tr("Lift heavier on the big lifts")},
            {Goal::Muscle, tr("Build muscle"), tr("More size, more definition")},
            {Goal::FatLoss, tr("Lose fat"), tr("Burn more, keep your muscle")},
            {Goal::Endurance, tr("Endurance"), tr("Last longer, recover faster")},
            {Goal::General, tr("Stay fit"), tr("Feel good, keep the habit")}};
        for (const auto &[g, t, d] : goals) {
            auto *b = choice(t, d, w);
            m_goal->addButton(b, int(g));
            l->addWidget(b);
        }
        if (auto *b = m_goal->button(int(ctx->snapshot().profile.goal))) b->setChecked(true);
        l->addStretch(1);
        m_pages->addWidget(w);
    }
    // 3 · level + place
    {
        auto *w = new QWidget(m_pages);
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(text(tr("How experienced are you?"), "h1", w));
        m_level = new QButtonGroup(this);
        int i = 0;
        for (const auto &[t, d] : {std::pair{tr("New to training"), tr("Learn the moves with lighter sessions")},
                                   std::pair{tr("Some experience"), tr("I've trained on and off")},
                                   std::pair{tr("Experienced"), tr("I train regularly and know the lifts")}}) {
            auto *b = choice(t, d, w);
            m_level->addButton(b, i++);
            l->addWidget(b);
        }
        m_level->button(0)->setChecked(true);
        l->addWidget(text(tr("Where do you train?"), "title", w));
        auto *row = new QHBoxLayout();
        m_place = new QButtonGroup(this);
        i = 0;
        for (const QString &t : {tr("Gym"), tr("Home, no equipment"), tr("Both")}) {
            auto *b = new RippleButton(t, w);
            b->setCheckable(true);
            b->setProperty("kind", "chip");
            m_place->addButton(b, i++);
            row->addWidget(b);
        }
        m_place->button(0)->setChecked(true);
        l->addLayout(row);
        l->addStretch(1);
        m_pages->addWidget(w);
    }
    // 4 · days per week → the plan
    {
        auto *w = new QWidget(m_pages);
        auto *l = new QVBoxLayout(w);
        l->setContentsMargins(0, 0, 0, 0);
        l->addWidget(text(tr("How many days a week?"), "h1", w));
        l->addWidget(text(tr("Pick what you can keep up. A streak beats a perfect week."), "muted", w));
        m_days = new QSpinBox(w);
        m_days->setRange(2, 6);
        m_days->setSuffix(tr(" days / week"));
        m_days->setValue(qBound(2, ctx->snapshot().profile.weeklyTargetDays, 6));
        m_days->setAccessibleName(tr("Days per week"));
        l->addWidget(m_days);
        m_planPreview = text(QString(), "muted", w);
        m_planPreview->setTextFormat(Qt::RichText);
        l->addWidget(m_planPreview);
        l->addStretch(1);
        m_pages->addWidget(w);
        auto refresh = [this] {
            const QString key = programFor(Goal(qMax(0, m_goal->checkedId())), qMax(0, m_level->checkedId()),
                                           qMax(0, m_place->checkedId()), m_days->value());
            if (const Program *p = Programs::find(key))
                m_planPreview->setText(tr("Your plan: <b>%1</b><br>%2").arg(p->name.toHtmlEscaped(), p->description.toHtmlEscaped()));
        };
        connect(m_days, &QSpinBox::valueChanged, this, refresh);
        connect(m_goal, &QButtonGroup::idClicked, this, refresh);
        connect(m_level, &QButtonGroup::idClicked, this, refresh);
        connect(m_place, &QButtonGroup::idClicked, this, refresh);
        refresh();
    }

    auto *nav = new QHBoxLayout();
    auto *skip = new RippleButton(tr("Skip"), this);
    skip->setProperty("kind", "ghost");
    m_back = new RippleButton(tr("Back"), this);
    m_back->setProperty("kind", "ghost");
    m_next = new RippleButton(tr("Next"), this);
    m_next->setProperty("kind", "primary");
    nav->addWidget(skip);
    nav->addStretch(1);
    nav->addWidget(m_back);
    nav->addWidget(m_next);
    root->addLayout(nav);
    connect(skip, &QPushButton::clicked, this, [this] {
        m_ctx->settings().setValue(QStringLiteral("onboarded/%1").arg(m_ctx->profileId()), true);
        reject();
    });
    connect(m_back, &QPushButton::clicked, this, [this] { go(m_pages->currentIndex() - 1); });
    connect(m_next, &QPushButton::clicked, this, [this] {
        if (m_pages->currentIndex() == m_pages->count() - 1) finish();
        else go(m_pages->currentIndex() + 1);
    });
    go(0);
}

void OnboardingDialog::go(int step)
{
    step = qBound(0, step, m_pages->count() - 1);
    m_pages->setCurrentIndex(step);
    m_step->setText(tr("STEP %1 OF %2").arg(step + 1).arg(m_pages->count()));
    m_back->setVisible(step > 0);
    m_next->setText(step == m_pages->count() - 1 ? tr("Start my plan") : tr("Next"));
}

void OnboardingDialog::finish()
{
    if (!m_ctx->snapshot().valid) { accept(); return; }
    Profile p = m_ctx->snapshot().profile;
    const QString name = m_name->text().trimmed();
    if (!name.isEmpty()) p.displayName = name;
    p.goal = Goal(qMax(0, m_goal->checkedId()));
    p.weeklyTargetDays = m_days->value();
    m_ctx->saveProfile(p);
    const QString key = programFor(p.goal, qMax(0, m_level->checkedId()), qMax(0, m_place->checkedId()), m_days->value());
    m_ctx->settings().setProgram(p.id, key);
    m_ctx->settings().setValue(QStringLiteral("onboarded/%1").arg(p.id), true);
    accept();
}

} // namespace mom
