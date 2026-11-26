// src/pages/onboarding.h — first run: four quick questions, then Momentum picks a plan.
//   1 name            2 goal            3 level + where you train         4 days per week
// Finishing writes the answers to the profile and starts the matching training program, so
// Home's Quick start begins a real plan on day one. Skippable at every step.
#pragma once

#include "appcontext.h"

#include <QDialog>

class QButtonGroup;
class QLabel;
class QLineEdit;
class QStackedWidget;
class QPushButton;
class QSpinBox;

namespace mom {

class OnboardingDialog : public QDialog {
    Q_OBJECT
public:
    explicit OnboardingDialog(AppContext *ctx, QWidget *parent = nullptr);
    // The program that fits the answers (key from Programs).
    static QString programFor(Goal goal, int level, int place, int days);
    // True once the profile has been through onboarding (or already has workouts).
    static bool done(AppContext *ctx);
private:
    void go(int step);
    void finish();
    AppContext *m_ctx;
    QStackedWidget *m_pages;
    QPushButton *m_back, *m_next;
    QLabel *m_step, *m_planPreview;
    QLineEdit *m_name;
    QButtonGroup *m_goal, *m_level, *m_place;
    QSpinBox *m_days;
};

} // namespace mom
