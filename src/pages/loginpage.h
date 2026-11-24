// src/pages/loginpage.h — profile picker / sign-in (login.ui) and the onboarding wizard.
#pragma once

#include "appcontext.h"

#include <QWizard>
#include <memory>

class QLineEdit;
class QDoubleSpinBox;
class QDateEdit;
class QComboBox;
class QSpinBox;
class QCheckBox;

namespace Ui { class LoginPage; }

namespace mom {

class AvatarEditor;

class LoginPage : public QWidget {
    Q_OBJECT
public:
    explicit LoginPage(AppContext *ctx, QWidget *parent = nullptr);
    ~LoginPage() override;
    void reload();
signals:
    void signedIn(const mom::Profile &p);
protected:
    void changeEvent(QEvent *e) override;
private:
    void trySignIn();
    void startOnboarding();
    void importProfile();
    AppContext *m_ctx;
    std::unique_ptr<Ui::LoginPage> ui;
    bool m_busy = false;
};

class OnboardingWizard : public QWizard {
    Q_OBJECT
public:
    explicit OnboardingWizard(AppContext *ctx, QWidget *parent = nullptr);
    Profile profile() const;
    QString password() const;
    bool remindersWanted() const;
private:
    AppContext *m_ctx;
    QLineEdit *m_user, *m_display, *m_pass, *m_pass2;
    QDoubleSpinBox *m_height, *m_weight;
    QDateEdit *m_birth;
    QComboBox *m_goal;
    QSpinBox *m_days;
    QCheckBox *m_remind;
    AvatarEditor *m_editor;
};

} // namespace mom
