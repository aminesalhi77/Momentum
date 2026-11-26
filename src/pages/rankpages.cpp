// src/pages/rankpages.cpp
#include "rankpages.h"
#include "cloudservice.h"
#include "filebridge.h"
#include "platform.h"
#include "fx.h"
#include "ui_leaderboard.h"
#include "ui_trophyroom.h"
#include "achievements.h"
#include "appsettings.h"
#include "artwidgets.h"
#include "avatar.h"
#include "emblem.h"
#include "leagues.h"
#include "rankingservice.h"
#include "syncservice.h"
#include "theme.h"

#include <QFileDialog>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QMouseEvent>
#include <QFontMetricsF>
#include <QPainter>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QToolTip>
#include <QVBoxLayout>

namespace mom {

// ================================================================ LadderView

namespace {
constexpr int kStep = 132;     // vertical distance between leagues
constexpr int kTop = 70;
}

LadderView::LadderView(QWidget *parent) : QWidget(parent)
{
    setMouseTracking(true);
    setMinimumHeight(sizeHint().height());
    AnimClock::instance().subscribe(this);
    connect(&AnimClock::instance(), &AnimClock::tick, this, [this](double t, double) {
        if (!isVisible() || Theme::instance().reduceMotion()) return;
        m_t = t;
        // only the region around the current node and the flowing path need repainting
        const QPointF c = nodeCenter(m_current);
        update(QRect(0, int(c.y() - kStep * 1.6), width(), int(kStep * 3.2)));
    });
}

QSize LadderView::sizeHint() const { return {720, kTop * 2 + kStep * (Leagues::kCount - 1) + 60}; }

QPointF LadderView::nodeCenter(int i) const
{
    // top of the widget = Black Crystal VII, bottom = Wood I; the path weaves left and right
    const double y = kTop + (Leagues::kCount - 1 - i) * kStep + 30;
    const double x = width() / 2.0 + std::sin(i * 0.62) * qMin(width() * 0.26, 240.0);
    return QPointF(x, y);
}

void LadderView::setState(int current, qint64 xp, const AvatarLook &look)
{
    m_current = current;
    m_xp = xp;
    m_look = look;
    art::AvatarSpec s;
    s.look = art::evolveLook(look, current);
    s.leagueIndex = current;
    s.aura = false;
    s.platform = false;
    m_avatar = art::avatarPixmap(s, QSize(60, 96), devicePixelRatioF());
    m_cache.clear();
    update();
}

QPixmap LadderView::emblem(int index, bool locked)
{
    const int key = index * 2 + (locked ? 1 : 0);
    if (!m_cache.contains(key)) {
        art::EmblemOptions o;
        o.locked = locked;
        o.phase = 0.6;
        o.particles = false;
        m_cache.insert(key, art::emblemPixmap(index, 96, o, devicePixelRatioF()));
    }
    return m_cache.value(key);
}

int LadderView::nodeAt(const QPointF &p) const
{
    for (int i = 0; i < Leagues::kCount; ++i)
        if (QLineF(p, nodeCenter(i)).length() < 50) return i;
    return -1;
}

void LadderView::mouseMoveEvent(QMouseEvent *e)
{
    const int n = nodeAt(e->position());
    if (n != m_hover) {
        m_hover = n;
        update();
    }
    if (n >= 0) {
        const League &l = Leagues::at(n);
        const QString state = n < m_current ? tr("Cleared") : n == m_current ? tr("You are here") : tr("%1 XP to go").arg(QLocale().toString(l.threshold - m_xp));
        QToolTip::showText(e->globalPosition().toPoint(), QStringLiteral("<b>%1</b><br>%2 XP<br>%3").arg(l.name(), QLocale().toString(l.threshold), state), this);
    }
}

void LadderView::paintEvent(QPaintEvent *ev)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const ThemeTokens &t = tok();
    const QRect clip = ev->rect().adjusted(-80, -80, 80, 80);

    // path: dim for locked, glowing + flowing dashes for cleared
    for (int i = 0; i < Leagues::kCount - 1; ++i) {
        const QPointF a = nodeCenter(i), b = nodeCenter(i + 1);
        if (qMax(a.y(), b.y()) < clip.top() || qMin(a.y(), b.y()) > clip.bottom()) continue;
        QPainterPath seg;
        seg.moveTo(a);
        seg.cubicTo(QPointF(a.x(), (a.y() + b.y()) / 2), QPointF(b.x(), (a.y() + b.y()) / 2), b);
        const bool done = i < m_current;
        if (done) {
            QColor g = Leagues::at(i).palette.glow;
            g.setAlphaF(0.30);
            p.setPen(QPen(g, 14, Qt::SolidLine, Qt::RoundCap));
            p.drawPath(seg);
            QPen dash(Leagues::at(i).palette.light, 3, Qt::CustomDashLine, Qt::RoundCap);
            dash.setDashPattern({2, 4});
            dash.setDashOffset(-m_t * 8);
            p.setPen(dash);
            p.drawPath(seg);
        } else {
            QPen pen(t.borderStrong, 3, Qt::CustomDashLine, Qt::RoundCap);
            pen.setDashPattern({1.5, 3});
            p.setPen(pen);
            p.drawPath(seg);
        }
    }
    QFont f = font();
    for (int i = 0; i < Leagues::kCount; ++i) {
        const QPointF c = nodeCenter(i);
        if (c.y() < clip.top() - 60 || c.y() > clip.bottom() + 60) continue;
        const League &l = Leagues::at(i);
        const bool locked = i > m_current;
        // family header at the first tier of each family
        if (l.numeral <= 1) {
            f.setPixelSize(Theme::instance().px(11));
            f.setBold(true);
            f.setLetterSpacing(QFont::AbsoluteSpacing, 2);
            p.setFont(f);
            // section divider halfway between this family's first tier and the previous family's last
            const double y = i > 0 ? (c.y() + nodeCenter(i - 1).y()) / 2 : c.y() + 62;
            const QString name = l.familyName().toUpper();
            const QColor col = locked ? t.textFaint : l.palette.light;
            p.setPen(col);
            p.drawText(QRectF(24, y - 10, 260, 20), Qt::AlignLeft | Qt::AlignVCenter, name);
            const double tx = 24 + QFontMetricsF(f).horizontalAdvance(name) + 14;
            QLinearGradient lg(tx, 0, width() - 24, 0);
            QColor a = col, b = col;
            a.setAlphaF(0.45);
            b.setAlphaF(0.0);
            lg.setColorAt(0, a);
            lg.setColorAt(1, b);
            p.setPen(QPen(QBrush(lg), 1));
            p.drawLine(QPointF(tx, y), QPointF(width() - 24, y));
            f.setLetterSpacing(QFont::AbsoluteSpacing, 0);
        }
        const double size = (i == m_current ? 112 : 84) * (i == m_hover ? 1.08 : 1.0);
        if (i == m_current) {
            const double pulse = 0.5 + 0.5 * std::sin(m_t * 3);
            QColor ring = l.palette.glow;
            ring.setAlphaF(0.35 + 0.35 * pulse);
            p.setPen(QPen(ring, 3));
            p.setBrush(Qt::NoBrush);
            p.drawEllipse(c, size * 0.62 + pulse * 6, size * 0.62 + pulse * 6);
            art::EmblemOptions o;
            o.phase = std::fmod(m_t / 3.0, 1.0);
            o.bob = 1.0;
            art::paintEmblem(&p, QRectF(c.x() - size / 2, c.y() - size / 2, size, size), i, o);
            p.drawPixmap(QPointF(c.x() + size * 0.55, c.y() - 60), m_avatar);
        } else {
            const QPixmap pm = emblem(i, locked);
            p.drawPixmap(QRectF(c.x() - size / 2, c.y() - size / 2, size, size), pm, QRectF(QPointF(0, 0), pm.size()));
        }
        f.setPixelSize(Theme::instance().px(i == m_current ? 16 : 13));
        f.setBold(true);
        p.setFont(f);
        p.setPen(locked ? t.textFaint : t.text);
        const bool right = c.x() < width() / 2.0;
        const QRectF tr2 = right ? QRectF(c.x() + size * 0.6, c.y() - 22, 240, 24) : QRectF(c.x() - size * 0.6 - 240, c.y() - 22, 240, 24);
        if (i != m_current) p.drawText(tr2, (right ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter, l.name());
        else p.drawText(tr2.translated(right ? 70 : 0, 0), (right ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter, l.name());
        f.setPixelSize(Theme::instance().px(11));
        f.setBold(false);
        p.setFont(f);
        p.setPen(t.textFaint);
        p.drawText(tr2.translated(i == m_current && right ? 70 : 0, 20), (right ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter,
                   tr("%1 XP").arg(QLocale().toString(l.threshold)));
    }
}

LadderPage::LadderPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    setProperty("page", true);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 28, 32, 0);
    auto *title = new QLabel(tr("Rank Ladder"), this);
    title->setProperty("role", "h1");
    root->addWidget(title);
    auto *sub = new QLabel(tr("55 leagues. Thresholds grow 12% per tier: T(i) = 500 × (1.12^i − 1) / 0.12."), this);
    sub->setProperty("role", "muted");
    root->addWidget(sub);
    m_scroll = new QScrollArea(this);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_view = new LadderView(m_scroll);
    m_scroll->setWidget(m_view);
    root->addWidget(m_scroll, 1);
    connect(m_ctx, &AppContext::snapshotChanged, this, [this] {
        const RankSnapshot &s = m_ctx->snapshot();
        m_view->setState(s.leagueIndex, s.rankXp, s.profile.look);
    });
}

void LadderPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    const RankSnapshot &s = m_ctx->snapshot();
    m_view->setState(s.leagueIndex, s.rankXp, s.profile.look);
    QTimer::singleShot(0, this, [this] {
        const QPointF c = m_view->nodeCenter(m_ctx->snapshot().leagueIndex);
        m_scroll->verticalScrollBar()->setValue(int(c.y() - m_scroll->viewport()->height() / 2));
    });
}

// ================================================================ TrophyRoomPage

TrophyRoomPage::TrophyRoomPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx), ui(new Ui::TrophyRoomPage)
{
    ui->setupUi(this);
    adaptive::stackOnPhone(ui->headerLayout);
    for (int i = 0; i < Leagues::kCount; ++i) m_tiles << new TrophyWidget(Achievements::leagueTrophyKey(i), ui->trophyContainer);
    for (const AchievementDef &a : Achievements::all()) m_tiles << new TrophyWidget(Achievements::achievementTrophyKey(a.key), ui->trophyContainer);
    auto filter = [this](const QString &f, QPushButton *b) {
        connect(b, &QPushButton::clicked, this, [this, f] {
            m_filter = f;
            ui->allButton->setChecked(f == QLatin1String("all"));
            ui->leaguesButton->setChecked(f == QLatin1String("league"));
            ui->achievementsButton->setChecked(f == QLatin1String("ach"));
            m_cols = 0;
            relayout();
        });
    };
    filter(QStringLiteral("all"), ui->allButton);
    filter(QStringLiteral("league"), ui->leaguesButton);
    filter(QStringLiteral("ach"), ui->achievementsButton);
    // every couple of seconds a random unlocked trophy catches the light
    m_shimmer = new QTimer(this);
    m_shimmer->setInterval(1800);
    connect(m_shimmer, &QTimer::timeout, this, [this] {
        QVector<TrophyWidget *> lit;
        for (TrophyWidget *t : m_tiles)
            if (t->isVisible() && m_ctx->snapshot().trophies.contains(t->key())) lit << t;
        if (!lit.isEmpty()) lit[QRandomGenerator::global()->bounded(int(lit.size()))]->shimmer();
    });
    connect(m_ctx, &AppContext::snapshotChanged, this, &TrophyRoomPage::refresh);
    refresh();
}

TrophyRoomPage::~TrophyRoomPage() = default;

void TrophyRoomPage::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange) ui->retranslateUi(this);
    QWidget::changeEvent(e);
}

void TrophyRoomPage::refresh()
{
    const RankSnapshot &s = m_ctx->snapshot();
    int unlocked = 0;
    for (TrophyWidget *t : m_tiles) {
        const bool on = s.trophies.contains(t->key());
        t->setUnlocked(on, s.trophies.value(t->key()));
        if (on) ++unlocked;
        // locked league trophies show how close you are (rank XP against the league's threshold)
        double prog = -1;
        if (!on && t->key().startsWith(QLatin1String("league:")))
            for (int i = 0; i < Leagues::kCount; ++i)
                if (Achievements::leagueTrophyKey(i) == t->key() && Leagues::at(i).threshold > 0)
                    prog = qBound(0.0, double(s.rankXp) / double(Leagues::at(i).threshold), 1.0);
        t->setProgress(prog);
    }
    ui->countLabel->setText(tr("%1 of %2 trophies unlocked").arg(unlocked).arg(m_tiles.size()));
    ui->progress->setMaximum(int(m_tiles.size()));
    ui->progress->setValue(unlocked);
}

void TrophyRoomPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    m_cols = 0;
    relayout();
    if (!Theme::instance().reduceMotion()) m_shimmer->start();
    // celebrate trophies the user hasn't seen yet
    const QStringList fresh = m_ctx->snapshot().unseenTrophies;
    int delay = 250;
    for (TrophyWidget *t : m_tiles)
        if (fresh.contains(t->key())) {
            QTimer::singleShot(delay, t, &TrophyWidget::playUnlock);
            delay += 180;
        }
    if (!fresh.isEmpty()) m_ctx->markTrophiesSeen();
}

void TrophyRoomPage::hideEvent(QHideEvent *e)
{
    m_shimmer->stop();
    QWidget::hideEvent(e);
}

void TrophyRoomPage::resizeEvent(QResizeEvent *e)
{
    QWidget::resizeEvent(e);
    relayout();
}

void TrophyRoomPage::relayout()
{
    const int cols = qMax(2, (ui->scroll->viewport()->width() - 8) / 164);
    if (cols == m_cols) return;
    m_cols = cols;
    QGridLayout *g = ui->trophyGrid;
    while (g->count()) g->takeAt(0);
    int i = 0;
    for (TrophyWidget *t : m_tiles) {
        const bool show = m_filter == QLatin1String("all") || t->key().startsWith(m_filter + QLatin1Char(':'));
        t->setVisible(show);
        if (!show) continue;
        g->addWidget(t, i / cols, i % cols);
        ++i;
    }
    g->setRowStretch(i / cols + 1, 1);
}

// ================================================================ LeaderboardPage

LeaderboardPage::LeaderboardPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx), ui(new Ui::LeaderboardPage)
{
    ui->setupUi(this);
    adaptive::stackOnPhone(ui->headerLayout);
    adaptive::stackOnPhone(ui->bodyLayout);
    ui->board->setColumnCount(6);
    ui->board->setHorizontalHeaderLabels({tr("#"), tr("League"), tr("Name"), tr("Rank XP"), tr("Streak"), tr("vs you")});
    ui->board->verticalHeader()->hide();
    ui->board->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    ui->board->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    ui->board->verticalHeader()->setDefaultSectionSize(48);
    ui->youAvatar->setInteractive(false);
    ui->themAvatar->setInteractive(false);
    connect(ui->syncButton, &QPushButton::clicked, this, &LeaderboardPage::sync);
    connect(ui->shareButton, &QPushButton::clicked, this, [this] {
        if (platform::isMobile()) {   // phones: send the card through the share sheet
            const QString path = files::saveTarget(this, tr("Rank card"), m_ctx->card().syncId + QStringLiteral(".momentum-card.json"), QString());
            QString err;
            if (LocalFileSyncBackend::writeCard(path, m_ctx->card(), &err)) files::deliver(path, QStringLiteral("application/json"), tr("My Momentum rank card"));
            else emit m_ctx->toast(err);
            return;
        }
        m_ctx->sync().publish(m_ctx->card()).then(this, [this](bool ok) {
            emit m_ctx->toast(ok ? tr("Rank card published to the sync folder.") : tr("Could not write to the sync folder."));
        });
    });
    if (platform::isMobile()) {
        // a shared folder means nothing on a phone: friends swap rank cards, or sync online
        // once signed in to a cloud account (Profile → Account)
        ui->syncButton->setText(tr("Refresh friends"));
        ui->shareButton->setText(tr("Send my rank card"));
        ui->addFileButton->setText(tr("Add a friend's card"));
    }
    connect(ui->addFileButton, &QPushButton::clicked, this, &LeaderboardPage::addFromFile);
    connect(ui->board, &QTableWidget::currentCellChanged, this, [this](int row) { showRow(row); });
    connect(ui->removeButton, &QPushButton::clicked, this, [this] {
        const int r = ui->board->currentRow();
        if (r < 0 || r >= m_rows.size() || !m_rows[r].friendRow) return;
        const int pid = m_ctx->profileId();
        const QString sid = m_rows[r].syncId;
        m_ctx->db().run([pid, sid](Database &db) { return db.removeFriend(pid, sid); }).then(this, [this](bool) { reload(); });
    });
    connect(m_ctx, &AppContext::snapshotChanged, this, [this] { if (isVisible()) reload(); });
}

LeaderboardPage::~LeaderboardPage() = default;

void LeaderboardPage::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange) ui->retranslateUi(this);
    QWidget::changeEvent(e);
}

void LeaderboardPage::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    const bool online = m_ctx->cloud().signedIn();
    if (platform::isMobile()) ui->syncButton->setVisible(online);
    if (online) {
        ui->syncFolderLabel->setText(tr("Online friends · your friend code is %1. Add friends in Profile → Account.").arg(m_ctx->cloud().friendCode()));
        m_ctx->refreshSyncBackend([this] { sync(); });
    } else if (platform::isMobile())
        ui->syncFolderLabel->setText(tr("Send your rank card to friends and add theirs, or sign in under Profile → Account to compete online."));
    else
        ui->syncFolderLabel->setText(tr("Sync folder: %1 — share it over LAN or a cloud drive to compete with friends.")
                                         .arg(m_ctx->sync().backend() ? m_ctx->sync().backend()->location() : tr("none")));
    reload();
}

void LeaderboardPage::reload()
{
    const int pid = m_ctx->profileId();
    const RankSnapshot snap = m_ctx->snapshot();
    m_ctx->db().run([pid](Database &db) {
        QVector<Row> rows;
        for (const Profile &p : db.profiles()) {
            if (p.id == pid) continue;
            Row r;
            r.syncId = p.syncId;
            r.name = p.displayName;
            r.xp = db.rankXp(p.id);
            r.league = Leagues::indexForXp(r.xp);
            r.streak = computeStreak(db.activeDays(p.id), QDate::currentDate()).current;
            r.look = art::evolveLook(p.look, r.league);
            r.local = true;
            rows << r;
        }
        for (const FriendEntry &f : db.friends(pid)) {
            Row r;
            r.syncId = f.syncId;
            r.name = f.displayName;
            r.xp = f.rankXp;
            r.league = f.leagueIndex;
            r.streak = f.streak;
            r.look = f.look;
            r.friendRow = true;
            rows << r;
        }
        return rows;
    }).then(this, [this, snap](QVector<Row> rows) {
        Row me;
        me.syncId = snap.profile.syncId;
        me.name = snap.profile.displayName;
        me.xp = snap.rankXp;
        me.league = snap.leagueIndex;
        me.streak = snap.streak.current;
        me.look = snap.profile.look;
        me.you = true;
        rows << me;
        // de-duplicate (a local profile may also have published a card)
        QHash<QString, int> seen;
        QVector<Row> unique;
        for (const Row &r : rows) {
            if (seen.contains(r.syncId)) continue;
            seen.insert(r.syncId, 1);
            unique << r;
        }
        std::sort(unique.begin(), unique.end(), [](const Row &a, const Row &b) { return a.xp > b.xp; });
        m_rows = unique;
        const QLocale loc;
        ui->board->setRowCount(int(m_rows.size()));
        int youRow = 0;
        for (int i = 0; i < m_rows.size(); ++i) {
            const Row &r = m_rows[i];
            if (r.you) youRow = i;
            auto *rank = new QTableWidgetItem(QString::number(i + 1));
            rank->setTextAlignment(Qt::AlignCenter);
            art::EmblemOptions eo;
            eo.particles = false;
            eo.showNumeral = false;
            auto *league = new QTableWidgetItem(QIcon(art::emblemPixmap(r.league, 36, eo, devicePixelRatioF())), Leagues::at(r.league).name());
            QString nameText = r.you ? tr("%1 (you)").arg(r.name) : r.local ? tr("%1 · this device").arg(r.name) : r.name;
            if (adaptive::compact())   // phone: one card-like row: name, then league and streak
                nameText += QLatin1Char('\n') + tr("%1 · %2 d streak").arg(Leagues::at(r.league).name()).arg(r.streak);
            auto *name = new QTableWidgetItem(nameText);
            if (r.you) { QFont f = name->font(); f.setBold(true); name->setFont(f); name->setForeground(tok().accent); }
            auto *xp = new QTableWidgetItem(loc.toString(r.xp));
            xp->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            auto *streak = new QTableWidgetItem(tr("%1 d").arg(r.streak));
            streak->setTextAlignment(Qt::AlignCenter);
            const qint64 diff = r.xp - snap.rankXp;
            auto *vs = new QTableWidgetItem(r.you ? QStringLiteral("—") : (diff > 0 ? QStringLiteral("+") : QString()) + loc.toString(diff));
            vs->setForeground(r.you ? tok().textFaint : diff > 0 ? tok().danger : tok().success);
            vs->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            ui->board->setItem(i, 0, rank);
            ui->board->setItem(i, 1, league);
            ui->board->setItem(i, 2, name);
            ui->board->setItem(i, 3, xp);
            ui->board->setItem(i, 4, streak);
            ui->board->setItem(i, 5, vs);
            if (adaptive::compact()) league->setText(QString());
        }
        const bool phone = adaptive::compact();
        ui->board->setColumnHidden(4, phone);
        ui->board->setColumnHidden(5, phone);
        ui->board->horizontalHeader()->setVisible(!phone);
        ui->board->setShowGrid(!phone);
        ui->board->verticalHeader()->setDefaultSectionSize(phone ? 64 : 48);
        ui->board->setWordWrap(true);
        auto *hh = ui->board->horizontalHeader();
        hh->setSectionResizeMode(0, phone ? QHeaderView::Fixed : QHeaderView::Interactive);
        if (phone) ui->board->setColumnWidth(0, 34);
        hh->setSectionResizeMode(3, phone ? QHeaderView::ResizeToContents : QHeaderView::Interactive);
        ui->board->resizeColumnToContents(1);
        ui->board->setCurrentCell(m_rows.size() > 1 ? (youRow == 0 ? 1 : youRow - 1) : youRow, 2);
        showRow(ui->board->currentRow());
    });
}

void LeaderboardPage::showRow(int row)
{
    const RankSnapshot &s = m_ctx->snapshot();
    ui->youAvatar->setLook(s.profile.look, s.leagueIndex);
    ui->removeButton->setVisible(false);
    if (row < 0 || row >= m_rows.size() || m_rows[row].you) {
        ui->themAvatar->setVisible(false);
        ui->versusLabel->setVisible(false);
        ui->compareText->setText(m_rows.size() <= 1 ? tr("No one to compare with yet. Create another profile, or press <b>Sync now</b> after friends share their cards to the same folder.")
                                                    : tr("Select a friend to compare ranks."));
        return;
    }
    const Row &r = m_rows[row];
    ui->themAvatar->setVisible(true);
    ui->versusLabel->setVisible(true);
    ui->themAvatar->setLook(r.look, r.league);
    ui->removeButton->setVisible(r.friendRow);
    const qint64 diff = r.xp - s.rankXp;
    const int leagues = r.league - s.leagueIndex;
    const QLocale loc;
    QString verdict;
    const auto leagueCount = [](int n) { return n == 1 ? tr("1 league") : tr("%1 leagues").arg(n); };
    if (diff > 0) verdict = tr("<b>%1</b> is <b>%2 XP</b> ahead (%3). At your current pace that's about <b>%4 workouts</b> to catch up.")
                                .arg(r.name.toHtmlEscaped(), loc.toString(diff), leagueCount(leagues))
                                .arg(qMax<qint64>(1, diff / qMax<qint64>(1, s.sessions.isEmpty() ? 400 : s.rankXp / qMax<qsizetype>(1, s.sessions.size()))));
    else if (diff < 0) verdict = tr("You lead <b>%1</b> by <b>%2 XP</b> (%3). Keep the streak going.")
                                     .arg(r.name.toHtmlEscaped(), loc.toString(-diff), leagueCount(-leagues));
    else verdict = tr("Dead even with <b>%1</b>.").arg(r.name.toHtmlEscaped());
    ui->compareText->setText(tr("%1<br><br>%2 · %3 XP · %4-day streak<br>You · %5 · %6 XP · %7-day streak")
                                 .arg(verdict, Leagues::at(r.league).name(), loc.toString(r.xp)).arg(r.streak)
                                 .arg(Leagues::at(s.leagueIndex).name(), loc.toString(s.rankXp)).arg(s.streak.current));
}

void LeaderboardPage::sync()
{
    ui->syncButton->setEnabled(false);
    const RankCardData mine = m_ctx->card();
    m_ctx->sync().publish(mine).then(this, [this, mine](bool) {
        m_ctx->sync().fetchAll().then(this, [this, mine](const QVector<RankCardData> &cards) {
            const int pid = m_ctx->profileId();
            m_ctx->db().run([pid, cards, mine](Database &db) {
                int n = 0;
                for (const RankCardData &c : cards) {
                    if (c.syncId == mine.syncId) continue;
                    FriendEntry f;
                    f.syncId = c.syncId;
                    f.displayName = c.displayName;
                    f.leagueIndex = c.leagueIndex;
                    f.rankXp = c.rankXp;
                    f.streak = c.streak;
                    f.look = c.look;
                    f.updatedAt = c.updatedAt;
                    if (db.upsertFriend(pid, f)) ++n;
                }
                return n;
            }).then(this, [this](int n) {
                ui->syncButton->setEnabled(true);
                emit m_ctx->toast(tr("Synced · %1 friend card(s) found.").arg(n));
                reload();
            });
        });
    });
}

void LeaderboardPage::addFromFile()
{
    const QString path = files::openSource(this, tr("Add friend"), tr("Momentum rank card (*.momentum-card.json *.json)"));
    if (path.isEmpty()) return;
    RankCardData c;
    QString err;
    if (!LocalFileSyncBackend::readCard(path, &c, &err)) {
        QMessageBox::warning(this, tr("Not a rank card"), err);
        return;
    }
    const int pid = m_ctx->profileId();
    m_ctx->db().run([pid, c](Database &db) {
        FriendEntry f;
        f.syncId = c.syncId;
        f.displayName = c.displayName;
        f.leagueIndex = c.leagueIndex;
        f.rankXp = c.rankXp;
        f.streak = c.streak;
        f.look = c.look;
        f.updatedAt = c.updatedAt;
        return db.upsertFriend(pid, f);
    }).then(this, [this, c](bool ok) {
        emit m_ctx->toast(ok ? tr("%1 added to your friends.").arg(c.displayName) : tr("Could not add friend."));
        reload();
    });
}

} // namespace mom
