// src/pages/loginpage.cpp
#include "loginpage.h"
#include "filebridge.h"
#include "fx.h"
#include "ui_login.h"
#include "appsettings.h"
#include "avatar.h"
#include "avatareditor.h"
#include "artwidgets.h"
#include "passwordhasher.h"
#include "theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWizardPage>

namespace mom {

LoginPage::LoginPage(AppContext *ctx, QWidget *parent) : QWidget(parent), m_ctx(ctx), ui(new Ui::LoginPage)
{
    ui->setupUi(this);
    ui->logo->setWordmark(true);
    adaptive::stackOnPhone(ui->rootLayout);
    adaptive::desktopOnly(ui->tagline);
    adaptive::desktopOnly(ui->subtitle);
    ui->securityLabel->setText(tr("Passwords are hashed with %1 and never leave this computer.").arg(PasswordHasher::backendName()));
    connect(ui->signInButton, &QPushButton::clicked, this, &LoginPage::trySignIn);
    connect(ui->passwordEdit, &QLineEdit::returnPressed, this, &LoginPage::trySignIn);
    connect(ui->createButton, &QPushButton::clicked, this, &LoginPage::startOnboarding);
    connect(ui->importButton, &QPushButton::clicked, this, &LoginPage::importProfile);
    connect(ui->profileList, &QListWidget::itemClicked, this, [this](QListWidgetItem *it) {
        ui->usernameEdit->setText(it->data(Qt::UserRole).toString());
        ui->passwordEdit->setFocus();
    });
}

LoginPage::~LoginPage() = default;

void LoginPage::changeEvent(QEvent *e)
{
    if (e->type() == QEvent::LanguageChange) ui->retranslateUi(this);
    QWidget::changeEvent(e);
}

void LoginPage::reload()
{
    m_ctx->accounts().profiles().then(this, [this](const QVector<Profile> &list) {
        ui->profileList->clear();
        for (const Profile &p : list) {
            art::AvatarSpec s;
            s.look = p.look;
            s.leagueIndex = 0;
            s.aura = false;
            s.platform = false;
            auto *it = new QListWidgetItem(QIcon(art::avatarPixmap(s, QSize(72, 110), devicePixelRatioF())), p.displayName);
            it->setData(Qt::UserRole, p.username);
            it->setToolTip(tr("@%1").arg(p.username));
            ui->profileList->addItem(it);
        }
        ui->profilesEyebrow->setVisible(!list.isEmpty());
        ui->profileList->setVisible(!list.isEmpty());
        ui->title->setText(list.isEmpty() ? tr("Create your profile") : tr("Welcome back"));
        if (ui->usernameEdit->text().isEmpty()) ui->usernameEdit->setText(m_ctx->settings().lastUser());
        if (list.isEmpty()) ui->createButton->setFocus();
        else if (!ui->usernameEdit->text().isEmpty()) ui->passwordEdit->setFocus();
    });
}

void LoginPage::trySignIn()
{
    if (m_busy) return;
    const QString user = ui->usernameEdit->text().trimmed();
    if (user.isEmpty()) { ui->errorLabel->setText(tr("Pick a profile or type a username.")); return; }
    m_busy = true;
    ui->signInButton->setEnabled(false);
    ui->signInButton->setText(tr("Checking…"));
    m_ctx->accounts().login(user, ui->passwordEdit->text()).then(this, [this](const std::optional<Profile> &p) {
        m_busy = false;
        ui->signInButton->setEnabled(true);
        ui->signInButton->setText(tr("Sign in"));
        if (!p) {
            ui->errorLabel->setText(tr("Wrong username or password."));
            ui->passwordEdit->selectAll();
            ui->logo->roar();
            return;
        }
        ui->errorLabel->clear();
        ui->passwordEdit->clear();
        emit signedIn(*p);
    });
}

void LoginPage::startOnboarding()
{
    OnboardingWizard wiz(m_ctx, window());
    if (wiz.exec() != QDialog::Accepted) return;
    const Profile p = wiz.profile();
    const QString pw = wiz.password();
    m_ctx->settings().setReminders(wiz.remindersWanted());
    m_ctx->accounts().create(p, pw).then(this, [this, p, pw](const QPair<int, QString> &r) {
        if (r.first < 0) {
            QMessageBox::warning(this, tr("Could not create profile"), r.second);
            return;
        }
        ui->usernameEdit->setText(p.username);
        m_ctx->accounts().login(p.username, pw).then(this, [this](const std::optional<Profile> &prof) {
            reload();
            if (prof) emit signedIn(*prof);
        });
    });
}

void LoginPage::importProfile()
{
    const QString path = files::openSource(this, tr("Import profile"), tr("Momentum profile (*.fitprofile)"));
    if (path.isEmpty()) return;
    bool ok = false;
    const QString pw = QInputDialog::getText(this, tr("Optional password"),
                                             tr("Password for the imported profile (8+ characters), or leave empty for none:"),
                                             QLineEdit::Password, QString(), &ok);
    if (!ok) return;
    m_ctx->accounts().importProfile(path, pw).then(this, [this](const QPair<int, QString> &r) {
        if (r.first < 0) QMessageBox::warning(this, tr("Import failed"), r.second);
        else ui->errorLabel->setText(tr("Profile imported. Pick it from the list."));
        reload();
    });
}

// ================================================================ OnboardingWizard

namespace {
// Wizard page that refuses to advance until `check` returns an empty string.
class ValidatedPage : public QWizardPage {
public:
    using QWizardPage::QWizardPage;
    std::function<QString()> check;
    QLabel *error = nullptr;
    void field(const QString &name, QWidget *w) { registerField(name, w); }
    bool validatePage() override
    {
        const QString e = check ? check() : QString();
        if (error) error->setText(e);
        return e.isEmpty();
    }
};
} // namespace

OnboardingWizard::OnboardingWizard(AppContext *ctx, QWidget *parent) : QWizard(parent), m_ctx(ctx)
{
    setWindowTitle(tr("Create your Momentum profile"));
    setWizardStyle(QWizard::ModernStyle);
    if (!adaptive::compact()) setMinimumSize(900, 640);
    setOption(QWizard::NoBackButtonOnStartPage);

    // 1 — welcome
    auto *welcome = new QWizardPage(this);
    welcome->setTitle(tr("Welcome to Momentum"));
    welcome->setSubTitle(tr("Train, earn XP, climb 55 leagues. Let's set you up in under a minute."));
    auto *wl = new QVBoxLayout(welcome);
    auto *logo = new LogoWidget(welcome);
    logo->setWordmark(true);
    logo->setMinimumHeight(300);
    wl->addWidget(logo);
    addPage(welcome);

    // 2 — account
    auto *account = new ValidatedPage(this);
    account->setTitle(tr("Your account"));
    account->setSubTitle(tr("Profiles are local to this computer. Passwords are hashed with %1.").arg(PasswordHasher::backendName()));
    auto *af = new QFormLayout(account);
    m_user = new QLineEdit(account);
    m_user->setPlaceholderText(tr("3–24 letters, digits, . _ -"));
    m_display = new QLineEdit(account);
    m_display->setPlaceholderText(tr("Shown on your rank card"));
    m_pass = new QLineEdit(account);
    m_pass->setEchoMode(QLineEdit::Password);
    m_pass2 = new QLineEdit(account);
    m_pass2->setEchoMode(QLineEdit::Password);
    auto *err = new QLabel(account);
    err->setProperty("role", "danger");
    af->addRow(tr("Username"), m_user);
    af->addRow(tr("Display name"), m_display);
    af->addRow(tr("Password"), m_pass);
    af->addRow(tr("Repeat password"), m_pass2);
    af->addRow(QString(), err);
    account->field(QStringLiteral("user*"), m_user);
    account->field(QStringLiteral("pass*"), m_pass);
    addPage(account);

    // 3 — body & goal
    auto *body = new QWizardPage(this);
    body->setTitle(tr("About you"));
    body->setSubTitle(tr("Bodyweight is used to score bodyweight exercises fairly."));
    auto *bf = new QFormLayout(body);
    m_height = new QDoubleSpinBox(body);
    m_height->setRange(120, 230);
    m_height->setValue(178);
    m_height->setSuffix(tr(" cm"));
    m_weight = new QDoubleSpinBox(body);
    m_weight->setRange(35, 250);
    m_weight->setValue(78);
    m_weight->setSuffix(tr(" kg"));
    m_birth = new QDateEdit(QDate::currentDate().addYears(-25), body);
    m_birth->setCalendarPopup(true);
    m_birth->setDisplayFormat("yyyy-MM-dd");
    m_goal = new QComboBox(body);
    for (int g = 0; g <= 4; ++g) m_goal->addItem(goalName(Goal(g)));
    m_goal->setCurrentIndex(int(Goal::General));
    m_days = new QSpinBox(body);
    m_days->setRange(1, 7);
    m_days->setValue(4);
    m_days->setSuffix(tr(" days / week"));
    bf->addRow(tr("Height"), m_height);
    bf->addRow(tr("Weight"), m_weight);
    bf->addRow(tr("Birth date"), m_birth);
    bf->addRow(tr("Main goal"), m_goal);
    bf->addRow(tr("Weekly target"), m_days);
    addPage(body);

    // 4 — avatar
    auto *avatar = new QWizardPage(this);
    avatar->setTitle(tr("Create your avatar"));
    avatar->setSubTitle(tr("It gains muscle definition, poses, outfits and an aura as you climb the ranks."));
    auto *al = new QVBoxLayout(avatar);
    m_editor = new AvatarEditor(avatar);
    AvatarLook start;
    m_editor->setLook(start, 0);
    al->addWidget(m_editor);
    addPage(avatar);
    connect(m_height, &QDoubleSpinBox::valueChanged, this, [this](double v) { AvatarLook l = m_editor->look(); l.heightCm = v; m_editor->setLook(l, 0); });
    connect(m_weight, &QDoubleSpinBox::valueChanged, this, [this](double v) { AvatarLook l = m_editor->look(); l.weightKg = v; m_editor->setLook(l, 0); });

    // 5 — reminders
    auto *finish = new QWizardPage(this);
    finish->setTitle(tr("Stay on track"));
    finish->setSubTitle(tr("You start in Wood I with one streak-freeze token. Daily and weekly quests give bonus XP."));
    auto *fl = new QVBoxLayout(finish);
    m_remind = new QCheckBox(tr("Remind me from the system tray if I haven't trained by the evening"), finish);
    m_remind->setChecked(true);
    fl->addWidget(m_remind);
    fl->addStretch();
    addPage(finish);

    account->error = err;
    account->check = [this]() {
        QString e = AccountService::validateUsername(m_user->text());
        if (e.isEmpty()) e = AccountService::validatePassword(m_pass->text());
        if (e.isEmpty() && m_pass->text() != m_pass2->text()) e = tr("Passwords don't match.");
        return e;
    };
}

Profile OnboardingWizard::profile() const
{
    Profile p;
    p.username = m_user->text().trimmed();
    p.displayName = m_display->text().trimmed().isEmpty() ? p.username : m_display->text().trimmed();
    p.heightCm = m_height->value();
    p.weightKg = m_weight->value();
    p.birthDate = m_birth->date();
    p.goal = Goal(m_goal->currentIndex());
    p.weeklyTargetDays = m_days->value();
    p.look = m_editor->look();
    p.language = m_ctx->settings().language();
    return p;
}

QString OnboardingWizard::password() const { return m_pass->text(); }
bool OnboardingWizard::remindersWanted() const { return m_remind->isChecked(); }

} // namespace mom
