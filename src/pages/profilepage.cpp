// src/pages/profilepage.cpp
#include "profilepage.h"
#include "cloudservice.h"
#include <QInputDialog>
#include <QMessageBox>
#include <QDir>
#include <QFile>
#include <QLocale>
#include "ui_settings.h"
#include "appsettings.h"
#include "avatareditor.h"
#include "artwidgets.h"
#include "exercisecatalog.h"
#include "exporter.h"
#include "filebridge.h"
#include "progressphotos.h"
#include "platform.h"
#include "syncservice.h"
#include "gauges.h"
#include "leagues.h"
#include "passwordhasher.h"
#include "soundservice.h"
#include "theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#ifdef MOMENTUM_HAVE_CHARTS
#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QDateTimeAxis>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#endif

namespace mom {

namespace {
QLabel *label(const QString &t, const char *role, QWidget *p)
{
    auto *l = new QLabel(t, p);
    if (role) l->setProperty("role", role);
    return l;
}
RippleButton *button(const QString &t, const QString &tip, QWidget *p, const char *kind = nullptr)
{
    auto *b = new RippleButton(t, p);
    b->setToolTip(tip);
    if (kind) b->setProperty("kind", kind);
    return b;
}
} // namespace

ProfilePage::ProfilePage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx)
{
    setProperty("page", true);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 28, 32, 20);
    auto *head = new QHBoxLayout();
    head->addWidget(label(tr("Profile"), "h1", this), 1);
    auto *signOut = button(tr("Switch profile"), tr("Open another profile on this device"), this, "ghost");
    connect(signOut, &QPushButton::clicked, this, &ProfilePage::signOutRequested);
    head->addWidget(signOut);
    root->addLayout(head);
    m_tabs = new QTabWidget(this);
    m_tabs->addTab(buildAvatarTab(), tr("Avatar"));
    m_tabs->addTab(buildBodyTab(), tr("Body && measurements"));
    m_tabs->addTab(buildHistoryTab(), tr("History"));
    m_photos = new ProgressPhotos(m_ctx, this);
    m_tabs->addTab(m_photos, tr("Photos"));
    connect(m_tabs, &QTabWidget::currentChanged, this, [this] { if (m_tabs->currentWidget() == m_photos) m_photos->refresh(); });
    m_tabs->addTab(buildDataTab(), tr("Data && sharing"));
    m_tabs->addTab(buildAccountTab(), tr("Account"));
    root->addWidget(m_tabs, 1);
    connect(m_ctx, &AppContext::snapshotChanged, this, &ProfilePage::refresh);
}

void ProfilePage::openTab(int index) { m_tabs->setCurrentIndex(index); }

// Account: Momentum opens straight into your local profile. A name, an optional password and
// (with online sync) a cloud account all live here instead of a login screen at launch.
QWidget *ProfilePage::buildAccountTab()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 16, 0, 0);
    l->setSpacing(14);

    auto *who = new QFrame(w);
    who->setProperty("card", true);
    auto *wl = new QVBoxLayout(who);
    wl->addWidget(label(tr("YOUR NAME"), "eyebrow", who));
    auto *nameRow = new QHBoxLayout();
    m_nameEdit = new QLineEdit(who);
    m_nameEdit->setMaxLength(32);
    m_nameEdit->setAccessibleName(tr("Display name"));
    nameRow->addWidget(m_nameEdit, 1);
    auto *saveName = button(tr("Save"), tr("Shown on the leaderboard and your rank card"), who);
    nameRow->addWidget(saveName);
    wl->addLayout(nameRow);
    connect(saveName, &QPushButton::clicked, this, [this] {
        const QString n = m_nameEdit->text().trimmed();
        if (n.isEmpty() || !m_ctx->snapshot().valid) return;
        Profile p = m_ctx->snapshot().profile;
        p.displayName = n;
        m_ctx->saveProfile(p);
        emit m_ctx->toast(tr("Name saved"));
    });
    l->addWidget(who);

    auto *lock = new QFrame(w);
    lock->setProperty("card", true);
    auto *ll = new QVBoxLayout(lock);
    ll->addWidget(label(tr("PASSWORD (OPTIONAL)"), "eyebrow", lock));
    m_pwStatus = label(QString(), "muted", lock);
    m_pwStatus->setWordWrap(true);
    ll->addWidget(m_pwStatus);
    auto *pwRow = new QHBoxLayout();
    m_pwSet = button(tr("Set a password"), tr("Ask for a password when switching to this profile"), lock);
    m_pwRemove = button(tr("Remove password"), QString(), lock, "ghost");
    pwRow->addWidget(m_pwSet);
    pwRow->addWidget(m_pwRemove);
    pwRow->addStretch(1);
    ll->addLayout(pwRow);
    connect(m_pwSet, &QPushButton::clicked, this, [this] {
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Profile password"));
        auto *f = new QFormLayout(&dlg);
        auto *a = new QLineEdit(&dlg), *b = new QLineEdit(&dlg);
        a->setEchoMode(QLineEdit::Password);
        b->setEchoMode(QLineEdit::Password);
        f->addRow(tr("New password"), a);
        f->addRow(tr("Repeat"), b);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        f->addRow(bb);
        connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        if (dlg.exec() != QDialog::Accepted) return;
        if (a->text() != b->text()) { emit m_ctx->toast(tr("The passwords don't match.")); return; }
        m_ctx->accounts().setPassword(m_ctx->profileId(), a->text()).then(this, [this](const QString &err) {
            emit m_ctx->toast(err.isEmpty() ? tr("Password set") : err);
            m_ctx->refresh();
        });
    });
    connect(m_pwRemove, &QPushButton::clicked, this, [this] {
        m_ctx->accounts().setPassword(m_ctx->profileId(), QString()).then(this, [this](const QString &err) {
            emit m_ctx->toast(err.isEmpty() ? tr("Password removed") : err);
            m_ctx->refresh();
        });
    });
    l->addWidget(lock);

    auto *cloud = new QFrame(w);
    cloud->setProperty("card", true);
    auto *cl = new QVBoxLayout(cloud);
    cl->addWidget(label(tr("CLOUD ACCOUNT"), "eyebrow", cloud));
    auto *cloudText = label(tr("Back up your progress and compete with friends on other phones. Your training stays on "
                               "this device until you connect."), "muted", cloud);
    cloudText->setWordWrap(true);
    cl->addWidget(cloudText);
    // signed out
    m_cloudOut = new QWidget(cloud);
    auto *ol = new QVBoxLayout(m_cloudOut);
    ol->setContentsMargins(0, 4, 0, 0);
    for (const auto &[text, key] : {std::pair{tr("Continue with Google"), "google"}, std::pair{tr("Continue with Discord"), "discord"},
                                    std::pair{tr("Momentum account (e-mail)"), "momentum"}}) {
        auto *b = button(text, QString(), m_cloudOut, key == QLatin1String("momentum") ? nullptr : "ghost");
        b->setAccessibleName(text);
        const QString k = QLatin1String(key);
        connect(b, &QPushButton::clicked, this, [this, k] {
            if (k == QLatin1String("momentum")) emailSignInDialog();
            else m_ctx->cloud().signInWithProvider(k);
        });
        ol->addWidget(b);
    }
    cl->addWidget(m_cloudOut);

    // signed in
    m_cloudIn = new QWidget(cloud);
    auto *il = new QVBoxLayout(m_cloudIn);
    il->setContentsMargins(0, 4, 0, 0);
    m_cloudWho = label(QString(), "body", m_cloudIn);
    m_cloudWho->setWordWrap(true);
    m_cloudWho->setTextInteractionFlags(Qt::TextSelectableByMouse);
    il->addWidget(m_cloudWho);
    auto *row1 = new QHBoxLayout();
    auto *backupBtn = button(tr("Back up now"), tr("Save this profile to your cloud account"), m_cloudIn);
    auto *restoreBtn = button(tr("Restore"), tr("Bring back your latest cloud backup"), m_cloudIn, "ghost");
    row1->addWidget(backupBtn);
    row1->addWidget(restoreBtn);
    il->addLayout(row1);
    auto *row2 = new QHBoxLayout();
    auto *friendBtn = button(tr("Add a friend"), tr("Enter a friend's 8-character code"), m_cloudIn, "ghost");
    auto *outBtn = button(tr("Sign out"), QString(), m_cloudIn, "ghost");
    row2->addWidget(friendBtn);
    row2->addWidget(outBtn);
    il->addLayout(row2);
    cl->addWidget(m_cloudIn);

    connect(backupBtn, &QPushButton::clicked, this, [this] {
        const QString tmp = QDir::temp().filePath(QStringLiteral("momentum-cloud-backup.fitprofile"));
        m_ctx->accounts().exportProfile(m_ctx->profileId(), tmp).then(this, [this, tmp](const QString &err) {
            if (!err.isEmpty()) { emit m_ctx->toast(err); return; }
            QFile f(tmp);
            if (!f.open(QIODevice::ReadOnly)) return;
            m_ctx->cloud().backup(f.readAll());
            f.close();
            f.remove();
        });
    });
    connect(restoreBtn, &QPushButton::clicked, this, [this] { m_ctx->cloud().restoreLatest(); });
    connect(&m_ctx->cloud(), &CloudService::restored, this, [this](const QByteArray &json, const QDateTime &when) {
        if (QMessageBox::question(this, tr("Restore backup"),
                                  tr("Restore the backup from %1? It's added as its own profile, so nothing here is overwritten.")
                                      .arg(QLocale().toString(when.toLocalTime(), QLocale::ShortFormat))) != QMessageBox::Yes)
            return;
        const QString tmp = QDir::temp().filePath(QStringLiteral("momentum-cloud-restore.fitprofile"));
        QFile f(tmp);
        if (!f.open(QIODevice::WriteOnly)) return;
        f.write(json);
        f.close();
        m_ctx->accounts().importProfile(tmp, QString()).then(this, [this, tmp](const QPair<int, QString> &r) {
            QFile::remove(tmp);
            emit m_ctx->toast(r.second.isEmpty() ? tr("Backup restored. Open it from \u201cSwitch profile\u201d.") : r.second);
        });
    });
    connect(friendBtn, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString code = QInputDialog::getText(this, tr("Add a friend"), tr("Friend code"), QLineEdit::Normal, QString(), &ok);
        if (ok) m_ctx->cloud().addFriend(code);
    });
    connect(&m_ctx->cloud(), &CloudService::friendAdded, this, [this](const QString &name) {
        emit m_ctx->toast(tr("%1 is now on your leaderboard").arg(name));
        m_ctx->refreshSyncBackend();
    });
    connect(outBtn, &QPushButton::clicked, this, [this] { m_ctx->cloud().signOut(); });
    connect(&m_ctx->cloud(), &CloudService::signedInChanged, this, &ProfilePage::refreshCloud);
    refreshCloud();
    l->addWidget(cloud);
    l->addStretch(1);
    connect(m_ctx, &AppContext::snapshotChanged, this, &ProfilePage::refreshAccount);
    return w;
}

void ProfilePage::refreshCloud()
{
    CloudService &c = m_ctx->cloud();
    const bool in = c.signedIn();
    m_cloudOut->setVisible(!in);
    m_cloudIn->setVisible(in);
    m_cloudOut->setEnabled(c.configured());
    m_cloudOut->setToolTip(c.configured() ? QString() : tr("Cloud accounts aren't set up in this build yet."));
    m_cloudWho->setText(tr("Signed in as <b>%1</b><br>Your friend code: <b>%2</b>").arg(c.email().toHtmlEscaped(), c.friendCode()));
}

void ProfilePage::emailSignInDialog()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Momentum account"));
    auto *f = new QFormLayout(&dlg);
    auto *mail = new QLineEdit(&dlg), *pw = new QLineEdit(&dlg);
    mail->setInputMethodHints(Qt::ImhEmailCharactersOnly | Qt::ImhNoAutoUppercase);
    pw->setEchoMode(QLineEdit::Password);
    f->addRow(tr("E-mail"), mail);
    f->addRow(tr("Password"), pw);
    auto *bb = new QDialogButtonBox(&dlg);
    auto *signIn = bb->addButton(tr("Sign in"), QDialogButtonBox::AcceptRole);
    auto *create = bb->addButton(tr("Create account"), QDialogButtonBox::ActionRole);
    bb->addButton(QDialogButtonBox::Cancel);
    f->addRow(bb);
    bool creating = false;
    connect(signIn, &QPushButton::clicked, &dlg, &QDialog::accept);
    connect(create, &QPushButton::clicked, &dlg, [&] { creating = true; dlg.accept(); });
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;
    if (!mail->text().contains(QLatin1Char('@')) || pw->text().size() < 6) {
        emit m_ctx->toast(tr("Enter an e-mail and a password of at least 6 characters."));
        return;
    }
    m_ctx->cloud().signInWithEmail(mail->text().trimmed(), pw->text(), creating);
}

void ProfilePage::refreshAccount()
{
    if (!m_pwStatus || !m_ctx->snapshot().valid) return;
    const Profile &p = m_ctx->snapshot().profile;
    if (!m_nameEdit->hasFocus()) m_nameEdit->setText(p.displayName);
    const bool has = !p.passwordHash.isEmpty();
    m_pwStatus->setText(has ? tr("This profile asks for its password when someone switches to it.")
                            : tr("No password. Momentum opens straight into this profile."));
    m_pwSet->setText(has ? tr("Change password") : tr("Set a password"));
    m_pwRemove->setVisible(has);
}

QWidget *ProfilePage::buildAvatarTab()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 16, 0, 0);
    m_editor = new AvatarEditor(w);
    l->addWidget(m_editor, 1);
    auto *row = new QHBoxLayout();
    m_lookStatus = label(tr("Changes save automatically."), "faint", w);
    row->addWidget(m_lookStatus, 1);
    auto *celebrate = button(tr("Strike a pose"), tr("Preview your rank-up celebration"), w);
    connect(celebrate, &QPushButton::clicked, m_editor->preview(), &AvatarWidget::playCelebrate);
    row->addWidget(celebrate);
    l->addLayout(row);
    // debounce saves so dragging the height slider doesn't hammer the DB
    auto *debounce = new QTimer(w);
    debounce->setSingleShot(true);
    debounce->setInterval(450);
    connect(debounce, &QTimer::timeout, this, &ProfilePage::saveLook);
    connect(m_editor, &AvatarEditor::lookChanged, this, [this, debounce](const AvatarLook &look) {
        m_pendingLook = look;
        m_lookDirty = true;
        m_lookStatus->setText(tr("Saving…"));
        debounce->start();
    });
    return w;
}

void ProfilePage::saveLook()
{
    if (!m_lookDirty || !m_ctx->snapshot().valid) return;
    m_lookDirty = false;
    Profile p = m_ctx->snapshot().profile;
    p.look = art::evolveLook(m_pendingLook, m_ctx->snapshot().leagueIndex);
    if (p.look.toJson() == m_ctx->snapshot().profile.look.toJson()) {
        m_lookStatus->setText(tr("Changes save automatically."));
        return;
    }
    m_ctx->saveProfile(p);
    m_lookStatus->setText(tr("Saved.  Muscle definition, aura and new outfits/poses unlock with your league."));
}

QWidget *ProfilePage::buildBodyTab()
{
    auto *w = new QWidget(this);
    auto *l = new QHBoxLayout(w);
    l->setContentsMargins(0, 16, 0, 0);
    l->setSpacing(20);
    auto *formCard = new QFrame(w);
    formCard->setProperty("card", "true");
    auto *form = new QFormLayout(formCard);
    form->setContentsMargins(20, 18, 20, 18);
    m_display = new QLineEdit(formCard);
    m_height = new QDoubleSpinBox(formCard);
    m_height->setRange(120, 230);
    m_height->setSuffix(tr(" cm"));
    m_weight = new QDoubleSpinBox(formCard);
    m_weight->setRange(35, 250);
    m_weight->setSuffix(tr(" kg"));
    m_weight->setToolTip(tr("Used to score bodyweight exercises"));
    m_birth = new QDateEdit(formCard);
    m_birth->setCalendarPopup(true);
    m_birth->setDisplayFormat("yyyy-MM-dd");
    m_goal = new QComboBox(formCard);
    for (int g = 0; g <= 4; ++g) m_goal->addItem(goalName(Goal(g)));
    m_days = new QSpinBox(formCard);
    m_days->setRange(1, 7);
    m_days->setSuffix(tr(" days / week"));
    form->addRow(label(tr("YOU"), "eyebrow", formCard));
    form->addRow(tr("Display name"), m_display);
    form->addRow(tr("Height"), m_height);
    form->addRow(tr("Bodyweight"), m_weight);
    form->addRow(tr("Birth date"), m_birth);
    form->addRow(tr("Goal"), m_goal);
    form->addRow(tr("Weekly target"), m_days);
    auto *save = button(tr("Save"), tr("Save body stats"), formCard, "primary");
    connect(save, &QPushButton::clicked, this, &ProfilePage::saveBody);
    form->addRow(save);
    auto *pw = button(tr("Change password…"), tr("Set a new password"), formCard, "ghost");
    connect(pw, &QPushButton::clicked, this, [this] {
        QDialog dlg(this);
        dlg.setWindowTitle(tr("Change password"));
        auto *f = new QFormLayout(&dlg);
        auto *a = new QLineEdit(&dlg), *b = new QLineEdit(&dlg);
        a->setEchoMode(QLineEdit::Password);
        b->setEchoMode(QLineEdit::Password);
        f->addRow(tr("New password"), a);
        f->addRow(tr("Repeat"), b);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        f->addRow(bb);
        connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        if (dlg.exec() != QDialog::Accepted) return;
        QString err = AccountService::validatePassword(a->text());
        if (err.isEmpty() && a->text() != b->text()) err = tr("Passwords don't match.");
        if (!err.isEmpty()) { QMessageBox::warning(this, tr("Password"), err); return; }
        const int id = m_ctx->profileId();
        const QString pwText = a->text();
        m_ctx->db().run([id, pwText](Database &db) {
            auto p = db.profile(id);
            if (!p) return false;
            p->passwordHash = PasswordHasher::hash(pwText);
            return db.updateProfile(*p);
        }).then(this, [this](bool ok) { emit m_ctx->toast(ok ? tr("Password changed.") : tr("Could not change password.")); });
    });
    form->addRow(pw);
    l->addWidget(formCard, 2);

    auto *right = new QVBoxLayout();
    auto *chartCard = new QFrame(w);
    chartCard->setProperty("card", "true");
    auto *cl = new QVBoxLayout(chartCard);
    cl->setContentsMargins(20, 18, 20, 18);
    auto *ch = new QHBoxLayout();
    ch->addWidget(label(tr("MEASUREMENTS"), "eyebrow", chartCard), 1);
    auto *add = button(tr("+ Log measurement"), tr("Record weight, waist, arms, chest"), chartCard, "primary");
    connect(add, &QPushButton::clicked, this, &ProfilePage::logMeasurementDialog);
    ch->addWidget(add);
    cl->addLayout(ch);
    m_chartHost = new QWidget(chartCard);
    auto *hl = new QVBoxLayout(m_chartHost);
    hl->setContentsMargins(0, 0, 0, 0);
    m_chartHost->setMinimumHeight(240);
    cl->addWidget(m_chartHost, 2);
    m_measureTable = new QTableWidget(chartCard);
    m_measureTable->setColumnCount(6);
    m_measureTable->setHorizontalHeaderLabels({tr("Date"), tr("Weight"), tr("Waist"), tr("Arm"), tr("Chest"), tr("Body fat")});
    m_measureTable->verticalHeader()->hide();
    m_measureTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_measureTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    cl->addWidget(m_measureTable, 1);
    right->addWidget(chartCard);
    l->addLayout(right, 3);
    return w;
}

void ProfilePage::saveBody()
{
    Profile p = m_ctx->snapshot().profile;
    p.displayName = m_display->text().trimmed().isEmpty() ? p.username : m_display->text().trimmed();
    p.heightCm = m_height->value();
    p.weightKg = m_weight->value();
    p.birthDate = m_birth->date();
    p.goal = Goal(m_goal->currentIndex());
    p.weeklyTargetDays = m_days->value();
    m_ctx->saveProfile(p);
    emit m_ctx->toast(tr("Profile saved."));
}

void ProfilePage::logMeasurementDialog()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Log measurement"));
    auto *f = new QFormLayout(&dlg);
    auto *date = new QDateEdit(QDate::currentDate(), &dlg);
    date->setCalendarPopup(true);
    auto spin = [&dlg](double lo, double hi, double v, const QString &suffix) {
        auto *s = new QDoubleSpinBox(&dlg);
        s->setRange(lo, hi);
        s->setDecimals(1);
        s->setValue(v);
        s->setSuffix(suffix);
        s->setSpecialValueText(tr("—"));
        return s;
    };
    const Measurement last = m_ctx->snapshot().measurements.isEmpty() ? Measurement() : m_ctx->snapshot().measurements.last();
    auto *weight = spin(0, 300, last.weightKg > 0 ? last.weightKg : m_ctx->snapshot().profile.weightKg, tr(" kg"));
    auto *waist = spin(0, 250, last.waistCm, tr(" cm"));
    auto *arm = spin(0, 80, last.armCm, tr(" cm"));
    auto *chest = spin(0, 200, last.chestCm, tr(" cm"));
    auto *fat = spin(0, 70, last.bodyFatPct, tr(" %"));
    f->addRow(tr("Date"), date);
    f->addRow(tr("Weight"), weight);
    f->addRow(tr("Waist"), waist);
    f->addRow(tr("Arm"), arm);
    f->addRow(tr("Chest"), chest);
    f->addRow(tr("Body fat"), fat);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dlg);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return;
    Measurement m;
    m.date = date->date();
    m.weightKg = weight->value();
    m.waistCm = waist->value();
    m.armCm = arm->value();
    m.chestCm = chest->value();
    m.bodyFatPct = fat->value();
    const int pid = m_ctx->profileId();
    m_ctx->db().run([pid, m](Database &db) {
        const bool ok = db.upsertMeasurement(pid, m);
        if (ok && m.weightKg > 0 && m.date == QDate::currentDate())
            if (auto p = db.profile(pid)) { p->weightKg = m.weightKg; db.updateProfile(*p); }
        return ok;
    }).then(this, [this](bool) { m_ctx->refresh(); });
}

QWidget *ProfilePage::buildHistoryTab()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 16, 0, 0);
    m_historySummary = label(QString(), "muted", w);
    l->addWidget(m_historySummary);
    m_history = new QTableWidget(w);
    m_history->setColumnCount(7);
    m_history->setHorizontalHeaderLabels({tr("Date"), tr("Mode"), tr("Exercises"), tr("Sets"), tr("Volume"), tr("XP"), QString()});
    m_history->verticalHeader()->hide();
    m_history->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_history->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_history->setSelectionBehavior(QAbstractItemView::SelectRows);
    l->addWidget(m_history, 1);
    return w;
}

QWidget *ProfilePage::buildDataTab()
{
    auto *w = new QWidget(this);
    auto *l = new QVBoxLayout(w);
    l->setContentsMargins(0, 16, 0, 0);
    l->setSpacing(12);
    auto *grid = new QGridLayout();
    grid->setSpacing(12);
    struct Action { QString title, desc; std::function<void()> fn; };
    const QVector<Action> actions{
        {tr("Export rank card (PNG)"), tr("A 1200×630 card with your avatar, league, XP and streak."), [this] { exportRankCard(); }},
        {tr("Export workouts (CSV)"), tr("Every set, ready for a spreadsheet."), [this] {
             const QString path = files::saveTarget(this, tr("Export CSV"), QStringLiteral("momentum-workouts.csv"), tr("CSV (*.csv)"));
             QString err;
             if (path.isEmpty()) return;
             const bool ok = Exporter::exportCsv(m_ctx->snapshot(), path, &err);
             emit m_ctx->toast(ok ? files::exportedMessage(path) : err);
             if (ok) files::deliver(path, QStringLiteral("text/csv"), tr("Momentum workouts"));
         }},
        {tr("Export workouts (JSON)"), tr("Machine-readable sessions and sets."), [this] {
             const QString path = files::saveTarget(this, tr("Export JSON"), QStringLiteral("momentum-workouts.json"), tr("JSON (*.json)"));
             QString err;
             if (path.isEmpty()) return;
             const bool ok = Exporter::exportJson(m_ctx->snapshot(), path, &err);
             emit m_ctx->toast(ok ? files::exportedMessage(path) : err);
             if (ok) files::deliver(path, QStringLiteral("application/json"), tr("Momentum workouts"));
         }},
        {tr("Export profile (.fitprofile)"), tr("Everything except your password: move to another phone or computer."), [this] {
             const QString path = files::saveTarget(this, tr("Export profile"), m_ctx->snapshot().profile.username + QStringLiteral(".fitprofile"),
                                                    tr("Momentum profile (*.fitprofile)"));
             if (path.isEmpty()) return;
             m_ctx->accounts().exportProfile(m_ctx->profileId(), path).then(this, [this, path](const QString &err) {
                 emit m_ctx->toast(err.isEmpty() ? files::exportedMessage(path) : err);
                 if (err.isEmpty()) files::deliver(path, QStringLiteral("application/octet-stream"), tr("Momentum profile"));
             });
         }},
        {tr("Send my rank card to a friend"), tr("They add it in Ranks → Leaderboard to compete with you."), [this] {
             const QString path = files::saveTarget(this, tr("Rank card"), m_ctx->card().syncId + QStringLiteral(".momentum-card.json"),
                                                    tr("Momentum rank card (*.momentum-card.json)"));
             if (path.isEmpty()) return;
             QString err;
             const bool ok = LocalFileSyncBackend::writeCard(path, m_ctx->card(), &err);
             emit m_ctx->toast(ok ? files::exportedMessage(path) : err);
             if (ok) files::deliver(path, QStringLiteral("application/json"), tr("My Momentum rank card"));
         }},
        {tr("Delete this profile…"), tr("Permanently removes your workouts and trophies from this device."), [this] {
             if (QMessageBox::warning(this, tr("Delete profile"), tr("Delete %1 and all their data? This can't be undone.").arg(m_ctx->snapshot().profile.displayName),
                                      QMessageBox::Yes | QMessageBox::Cancel) != QMessageBox::Yes) return;
             const int id = m_ctx->profileId();
             m_ctx->accounts().remove(id).then(this, [this](bool) { emit signOutRequested(); });
         }},
    };
    int i = 0;
    for (const Action &a : actions) {
        auto *c = new QFrame(w);
        c->setProperty("card", "soft");
        auto *cl = new QVBoxLayout(c);
        cl->setContentsMargins(18, 14, 18, 14);
        cl->addWidget(label(a.title, "title", c));
        auto *d = label(a.desc, "muted", c);
        d->setWordWrap(true);
        cl->addWidget(d);
        auto *b = button(i == 5 ? tr("Delete") : tr("Go"), a.title, c, i == 5 ? "danger" : nullptr);
        connect(b, &QPushButton::clicked, this, a.fn);
        cl->addWidget(b, 0, Qt::AlignLeft);
        grid->addWidget(c, i / 2, i % 2);
        ++i;
    }
    l->addLayout(grid);
    l->addStretch();
    return w;
}

void ProfilePage::exportRankCard()
{
    const QString path = files::saveTarget(this, tr("Export rank card"), QStringLiteral("momentum-rank-card.png"), tr("PNG image (*.png)"));
    if (path.isEmpty()) return;
    QString err;
    const bool ok = Exporter::saveRankCard(m_ctx->card(), path, &err);
    emit m_ctx->toast(ok ? files::exportedMessage(path) : err);
    if (ok) files::deliver(path, QStringLiteral("image/png"), tr("My Momentum rank"));
}

void ProfilePage::refresh()
{
    const RankSnapshot &s = m_ctx->snapshot();
    if (!s.valid) return;
    if (!m_lookDirty) m_editor->setLook(s.profile.look, s.leagueIndex);
    m_display->setText(s.profile.displayName);
    m_height->setValue(s.profile.heightCm);
    m_weight->setValue(s.profile.weightKg);
    m_birth->setDate(s.profile.birthDate.isValid() ? s.profile.birthDate : QDate::currentDate().addYears(-25));
    m_goal->setCurrentIndex(int(s.profile.goal));
    m_days->setValue(s.profile.weeklyTargetDays);

    const QLocale loc;
    m_measureTable->setRowCount(int(s.measurements.size()));
    for (int i = 0; i < s.measurements.size(); ++i) {
        const Measurement &m = s.measurements[s.measurements.size() - 1 - i];
        const QStringList cells{loc.toString(m.date, QLocale::ShortFormat), m.weightKg > 0 ? tr("%1 kg").arg(m.weightKg) : QStringLiteral("—"),
                                m.waistCm > 0 ? tr("%1 cm").arg(m.waistCm) : QStringLiteral("—"), m.armCm > 0 ? tr("%1 cm").arg(m.armCm) : QStringLiteral("—"),
                                m.chestCm > 0 ? tr("%1 cm").arg(m.chestCm) : QStringLiteral("—"), m.bodyFatPct > 0 ? tr("%1 %").arg(m.bodyFatPct) : QStringLiteral("—")};
        for (int c = 0; c < cells.size(); ++c) m_measureTable->setItem(i, c, new QTableWidgetItem(cells[c]));
    }
    // chart: Qt Charts when available, otherwise the built-in painter chart
    QLayout *hl = m_chartHost->layout();
    while (QLayoutItem *it = hl->takeAt(0)) { if (it->widget()) it->widget()->deleteLater(); delete it; }
#ifdef MOMENTUM_HAVE_CHARTS
    auto *chart = new QChart();
    chart->setBackgroundVisible(false);
    chart->legend()->setLabelColor(tok().textMuted);
    chart->setMargins(QMargins(0, 0, 0, 0));
    auto *axX = new QDateTimeAxis();
    axX->setFormat("d MMM");
    axX->setLabelsColor(tok().textFaint);
    axX->setGridLineColor(tok().border);
    chart->addAxis(axX, Qt::AlignBottom);
    struct S { QString name; QColor color; double Measurement::*field; };
    const QVector<S> series{{tr("Weight (kg)"), tok().accent, &Measurement::weightKg}, {tr("Waist (cm)"), QColor(0x60A5FA), &Measurement::waistCm},
                            {tr("Arm (cm)"), QColor(0x34D399), &Measurement::armCm}};
    bool any = false;
    for (const S &sr : series) {
        auto *ls = new QLineSeries();
        ls->setName(sr.name);
        QPen pen(sr.color, 2.5);
        ls->setPen(pen);
        ls->setPointsVisible(true);
        for (const Measurement &m : s.measurements)
            if (m.*sr.field > 0) ls->append(QDateTime(m.date, QTime(12, 0)).toMSecsSinceEpoch(), m.*sr.field);
        if (ls->count() == 0) { delete ls; continue; }
        any = true;
        chart->addSeries(ls);
        ls->attachAxis(axX);
        auto *ay = new QValueAxis();
        ay->setLabelsColor(sr.color);
        ay->setGridLineVisible(sr.field == &Measurement::weightKg);
        ay->setGridLineColor(tok().border);
        chart->addAxis(ay, sr.field == &Measurement::weightKg ? Qt::AlignLeft : Qt::AlignRight);
        ls->attachAxis(ay);
    }
    if (any) {
        auto *view = new QChartView(chart, m_chartHost);
        view->setRenderHint(QPainter::Antialiasing);
        view->setStyleSheet(QStringLiteral("background: transparent"));
        hl->addWidget(view);
    } else {
        delete chart;
        hl->addWidget(label(tr("Log a measurement to see your trend."), "muted", m_chartHost));
    }
#else
    auto *lc = new LineChart(m_chartHost);
    QVector<LineChart::Series> ser{{tr("Weight"), tok().accent, {}}, {tr("Waist"), QColor(0x60A5FA), {}}, {tr("Arm"), QColor(0x34D399), {}}};
    for (const Measurement &m : s.measurements) {
        if (m.weightKg > 0) ser[0].points << QPointF(m.date.toJulianDay(), m.weightKg);
        if (m.waistCm > 0) ser[1].points << QPointF(m.date.toJulianDay(), m.waistCm);
        if (m.armCm > 0) ser[2].points << QPointF(m.date.toJulianDay(), m.armCm);
    }
    lc->setSeries(ser);
    hl->addWidget(lc);
#endif

    m_history->setRowCount(int(s.sessions.size()));
    qint64 totalXp = 0;
    for (int i = 0; i < s.sessions.size(); ++i) {
        const WorkoutSession &w = s.sessions[s.sessions.size() - 1 - i];
        totalXp += w.xp;
        QStringList names;
        for (const SetEntry &e : w.sets) { const QString n = s.exById.value(e.exerciseId).name; if (!names.contains(n)) names << n; }
        const QStringList cells{loc.toString(w.startedAt, QLocale::ShortFormat), modeName(w.mode), names.join(QStringLiteral(", ")),
                                QString::number(w.sets.size()), tr("%1 kg").arg(loc.toString(qRound64(w.totalVolumeKg))), loc.toString(w.xp)};
        for (int c = 0; c < cells.size(); ++c) m_history->setItem(i, c, new QTableWidgetItem(cells[c]));
        auto *del = button(QStringLiteral("✕"), tr("Delete this session (its XP is removed too)"), m_history, "ghost");
        const int sid = w.id;
        connect(del, &QPushButton::clicked, this, [this, sid] {
            if (QMessageBox::question(this, tr("Delete session"), tr("Delete this workout and its XP?")) != QMessageBox::Yes) return;
            m_ctx->db().run([sid](Database &db) { return db.deleteSession(sid); }).then(this, [this](bool) { m_ctx->refresh(); });
        });
        m_history->setCellWidget(i, 6, del);
    }
    m_historySummary->setText(tr("%1 sessions · %2 session XP · %3 kg total volume")
                                  .arg(s.sessions.size()).arg(loc.toString(totalXp)).arg(loc.toString(qRound64(s.totalVolumeKg))));
}

// ================================================================ SettingsPage

SettingsPage::SettingsPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx), ui(new Ui::SettingsPage)
{
    ui->setupUi(this);
    ui->themeCombo->addItem(tr("Dark"), "dark");
    ui->themeCombo->addItem(tr("Light"), "light");
    ui->themeCombo->addItem(tr("High contrast"), "contrast");
    ui->languageCombo->addItem(QStringLiteral("English"), "en");
    ui->languageCombo->addItem(QStringLiteral("Română"), "ro");
    ui->dataPathLabel->setText(m_ctx->dataDir());
    ui->aboutLabel->setText(tr("Momentum %1 · Qt %2 · passwords: %3 · sound: %4\nThe coach and effects are drawn live; badges and trophies rendered in Blender.")
                                .arg(QCoreApplication::applicationVersion(), QString::fromLatin1(qVersion()), PasswordHasher::backendName(),
                                     SoundService::available() ? tr("Qt Multimedia") : tr("unavailable")));
    load();
    AppSettings &s = m_ctx->settings();
    auto applyTheme = [this] {
        AppSettings &st = m_ctx->settings();
        Theme::instance().configure(Theme::modeFromKey(st.theme()), st.fontScale() * platform::systemFontScale(), st.reduceMotion());
    };
    connect(ui->themeCombo, &QComboBox::currentIndexChanged, this, [this, applyTheme] {
        if (m_loading) return;
        m_ctx->settings().setTheme(ui->themeCombo->currentData().toString());
        applyTheme();
    });
    connect(ui->fontSlider, &QSlider::valueChanged, this, [this](int v) { ui->fontValue->setText(QStringLiteral("%1%").arg(v)); });
    connect(ui->fontSlider, &QSlider::sliderReleased, this, [this, applyTheme] {
        m_ctx->settings().setFontScale(ui->fontSlider->value() / 100.0);
        applyTheme();
    });
    connect(ui->reduceMotionCheck, &QCheckBox::toggled, this, [this, applyTheme](bool on) {
        if (m_loading) return;
        m_ctx->settings().setReduceMotion(on);
        applyTheme();
    });
    connect(ui->languageCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (m_loading) return;
        const QString lang = ui->languageCombo->currentData().toString();
        m_ctx->settings().setLanguage(lang);
        emit languageChanged(lang);
    });
    connect(ui->restSpin, &QSpinBox::valueChanged, &s, &AppSettings::setRestSeconds);
    connect(ui->previewAvatarCheck, &QCheckBox::toggled, &s, &AppSettings::setPreviewUsesAvatar);
    {
        // exercise previews always show the Momentum coach: the avatar option doesn't apply
        ui->previewLabel->hide();
        ui->previewAvatarCheck->hide();
        // drop the whole form row so wrapped (phone) layouts don't leave an overlapping gap
        for (QFormLayout *f : findChildren<QFormLayout *>())
            if (f->indexOf(ui->previewAvatarCheck) >= 0) f->setRowVisible(ui->previewAvatarCheck, false);
    }
    ui->content->setMaximumWidth(920);   // a readable form column instead of full-width fields
    connect(ui->soundCheck, &QCheckBox::toggled, &s, &AppSettings::setSound);
    {   // coach voice + music-friendly cues
        m_voiceCheck = new QCheckBox(tr("Spoken cues (\u201cthree more\u201d, \u201crest\u201d, next exercise)"), ui->workoutCard);
        m_duckCheck = new QCheckBox(tr("Lower my music during cues instead of pausing it"), ui->workoutCard);
        m_voiceCheck->setEnabled(SoundService::voiceAvailable());
        const int row = ui->workoutForm->rowCount();
        ui->workoutForm->insertRow(row, tr("Coach voice"), m_voiceCheck);
        ui->workoutForm->insertRow(row + 1, tr("Music"), m_duckCheck);
        connect(m_voiceCheck, &QCheckBox::toggled, &s, &AppSettings::setCoachVoice);
        connect(m_duckCheck, &QCheckBox::toggled, &s, &AppSettings::setDuckMusic);
        connect(m_voiceCheck, &QCheckBox::toggled, this, [this](bool on) {
            if (on && !m_loading) m_ctx->sound().say(tr("Let's go!"));
        });
    }
    if (platform::isMobile()) {
        // desktop-only settings: idle screensaver, LAN sync folder, opening the data folder
        ui->remindersForm->setRowVisible(ui->idleSpin, false);
        ui->dataForm->setRowVisible(ui->syncRow, false);
        ui->dataForm->setRowVisible(ui->folderRow, false);
    }
    connect(ui->volumeSlider, &QSlider::sliderReleased, this, [this] {
        m_ctx->settings().setVolume(ui->volumeSlider->value() / 100.0);
        m_ctx->sound().play(QStringLiteral("trophy"));
    });
    connect(ui->remindersCheck, &QCheckBox::toggled, &s, &AppSettings::setReminders);
    ui->reminderTime->setMinimumWidth(130);
    connect(ui->reminderTime, &QTimeEdit::timeChanged, &s, &AppSettings::setReminderTime);
    connect(ui->idleSpin, &QSpinBox::valueChanged, &s, &AppSettings::setIdleMinutes);
    connect(ui->syncFolderEdit, &QLineEdit::editingFinished, this, [this] { m_ctx->settings().setSyncFolder(ui->syncFolderEdit->text()); });
    connect(ui->browseSyncButton, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(this, tr("Sync folder"), ui->syncFolderEdit->text());
        if (dir.isEmpty()) return;
        ui->syncFolderEdit->setText(dir);
        m_ctx->settings().setSyncFolder(dir);
    });
    connect(ui->openDataButton, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(QUrl::fromLocalFile(m_ctx->dataDir())); });
    connect(ui->templateButton, &QPushButton::clicked, this, [this] {
        const QString path = files::saveTarget(this, tr("Save exercise pack template"), QStringLiteral("my-exercises.json"), tr("JSON (*.json)"));
        if (path.isEmpty()) return;
        Exercise e;
        e.slug = QStringLiteral("kettlebell_swing");
        e.name = QStringLiteral("Kettlebell Swing");
        e.category = ExerciseCategory::Compound;
        e.mode = TrainingMode::Both;
        e.primary = MGlutes | MHamstrings;
        e.secondary = MLowerBack | MForearms;
        e.weighted = true;
        e.defaultWeightKg = 16;
        e.defaultReps = 15;
        e.poseId = QStringLiteral("romanian_deadlift");
        e.description = QStringLiteral("Hinge and snap the hips; the bell floats to chest height.");
        QString err;
        const bool ok = ExerciseCatalog::savePluginFile(path, {e}, &err);
        emit m_ctx->toast(ok ? tr("Template saved — edit it and import it back.") : err);
        if (ok) files::deliver(path, QStringLiteral("application/json"), tr("Momentum exercise pack"));
    });
    connect(ui->importExercisesButton, &QPushButton::clicked, this, [this] {
        const QString path = files::openSource(this, tr("Import exercises"), tr("JSON (*.json)"));
        if (path.isEmpty()) return;
        QStringList errors;
        const QVector<Exercise> list = ExerciseCatalog::loadPluginFile(path, &errors);
        m_ctx->db().run([list](Database &db) {
            int n = 0;
            for (Exercise e : list) if (db.upsertCustomExercise(e)) ++n;
            return n;
        }).then(this, [this, errors](int n) {
            m_ctx->refresh();
            QMessageBox::information(this, tr("Exercise pack"), tr("Imported %1 exercise(s).%2").arg(n)
                                     .arg(errors.isEmpty() ? QString() : QStringLiteral("\n\n") + errors.join('\n')));
        });
    });
}

SettingsPage::~SettingsPage() = default;

void SettingsPage::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange) ui->retranslateUi(this);
    QWidget::changeEvent(e);
}

void SettingsPage::load()
{
    m_loading = true;
    const AppSettings &s = m_ctx->settings();
    ui->themeCombo->setCurrentIndex(qMax(0, ui->themeCombo->findData(s.theme())));
    ui->fontSlider->setValue(int(s.fontScale() * 100));
    ui->fontValue->setText(QStringLiteral("%1%").arg(int(s.fontScale() * 100)));
    ui->reduceMotionCheck->setChecked(s.reduceMotion());
    ui->languageCombo->setCurrentIndex(qMax(0, ui->languageCombo->findData(s.language())));
    ui->restSpin->setValue(s.restSeconds());
    ui->previewAvatarCheck->setChecked(s.previewUsesAvatar());
    ui->soundCheck->setChecked(s.sound());
    if (m_voiceCheck) m_voiceCheck->setChecked(s.coachVoice());
    if (m_duckCheck) m_duckCheck->setChecked(s.duckMusic());
    ui->soundCheck->setEnabled(SoundService::available());
    ui->volumeSlider->setValue(int(s.volume() * 100));
    ui->remindersCheck->setChecked(s.reminders());
    ui->reminderTime->setTime(s.reminderTime());
    ui->idleSpin->setValue(s.idleMinutes());
    ui->syncFolderEdit->setText(s.syncFolder());
    m_loading = false;
}

} // namespace mom
