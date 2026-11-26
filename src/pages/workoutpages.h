// src/pages/workoutpages.h — exercise library, workout builder, live workout, session summary.
#pragma once

#include "training.h"

#include "appcontext.h"
#include "progression.h"
#include "rigrenderer.h"

#include <QDialog>
#include <QListWidget>
#include <QPixmap>
#include <QWidget>
#include <memory>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QSpinBox;
class QVBoxLayout;
class QGridLayout;

namespace mom {

class RigPlayer;
class RigView;
class RestTimerRing;
class StarRating;
class XpBar;
class EmblemWidget;
class AvatarWidget;
class RippleButton;

QPixmap exerciseThumb(const Exercise &e, const QSize &size, qreal dpr);

// ---------------------------------------------------------------- library

class ExerciseCard : public QWidget {
    Q_OBJECT
public:
    ExerciseCard(const Exercise &e, QWidget *parent = nullptr);
    const Exercise &exercise() const { return m_ex; }
    QSize sizeHint() const override { return {230, 250}; }
signals:
    void clicked(const mom::Exercise &e);
protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
private:
    Exercise m_ex;
    QPixmap m_thumb;
    bool m_hover = false;
    double m_phase = 0.45;
    std::unique_ptr<art::RigRenderer> m_live;
    QMetaObject::Connection m_tick;
};

class ExerciseDialog : public QDialog {
    Q_OBJECT
public:
    ExerciseDialog(AppContext *ctx, const Exercise &e, QWidget *parent = nullptr);
signals:
    void addToWorkout(const mom::Exercise &e);
};

class LibraryPage : public QWidget {
    Q_OBJECT
public:
    explicit LibraryPage(AppContext *ctx, QWidget *parent = nullptr);
signals:
    void addToWorkout(const mom::Exercise &e);
private:
    void rebuild();
    AppContext *m_ctx;
    QLineEdit *m_search;
    quint32 m_muscleFilter = 0;          // 0 = every muscle group
    QString m_mode = QStringLiteral("all");
    QGridLayout *m_grid;
    QWidget *m_container;
    int m_cols = 0;
    int m_lastCount = -1;
protected:
    void resizeEvent(QResizeEvent *) override;
};

// ---------------------------------------------------------------- builder

class PlanList : public QListWidget {
    Q_OBJECT
public:
    explicit PlanList(QWidget *parent = nullptr);
signals:
    void exerciseDropped(int exerciseId, int row);
    void reordered();
protected:
    void dropEvent(QDropEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dragMoveEvent(QDragMoveEvent *e) override;
};

class BuilderPage : public QWidget {
    Q_OBJECT
public:
    explicit BuilderPage(AppContext *ctx, QWidget *parent = nullptr);
    void prepare(TrainingMode mode);
    void addExercise(const Exercise &e);
    void applyProgramDay(const ProgramDay &day);     // fills the plan with a program day's sets/reps
    void startNow();                                 // starts the current plan (quick start)
signals:
    void startRequested(const mom::ActiveWorkout &w);
private:
    void rebuildLibrary();
    void rebuildPlan();
    void selectPlanRow(int row);
    void applyTemplate(const QStringList &slugs);
    void updateWarmup();
    AppContext *m_ctx;
    TrainingMode m_mode = TrainingMode::Gym;
    QVector<PlanItem> m_plan;
    QListWidget *m_library;
    PlanList *m_planList;
    QLineEdit *m_search;
    QList<RippleButton *> m_modeButtons;
    QSpinBox *m_sets, *m_reps;
    QDoubleSpinBox *m_weight;
    QLabel *m_editTitle, *m_suggestion, *m_warmup, *m_summary;
    RippleButton *m_apply, *m_remove, *m_start;
    QWidget *m_editor;
    OverloadSuggestion m_lastSuggestion;
    bool m_syncing = false;
};

// ---------------------------------------------------------------- live workout

class LivePage : public QWidget {
    Q_OBJECT
public:
    explicit LivePage(AppContext *ctx, QWidget *parent = nullptr);
    void begin();                        // call after WorkoutService::start/resume
signals:
    void finished(const mom::SessionResult &r);
    void abandoned();
protected:
    void keyPressEvent(QKeyEvent *e) override;
private:
    void loadCurrent();
    void completeSet();
    void finishWorkout();
    void setReps(int r);
    int setsDoneFor(int planIndex) const;
    AppContext *m_ctx;
    RigPlayer *m_player;
    QLabel *m_progress, *m_name, *m_target, *m_timer, *m_reps, *m_repsUnit, *m_hint, *m_doneList;
    RippleButton *m_minus, *m_plus, *m_complete, *m_prev, *m_next, *m_finish, *m_autoCount, *m_holdButton;
    RippleButton *m_skipRest, *m_addRest, *m_undo;
    QDoubleSpinBox *m_weight;
    QPushButton *m_plates = nullptr;
    StarRating *m_form;
    RestTimerRing *m_rest;
    RigView *m_nextPreview = nullptr;
    QLabel *m_nextTitle = nullptr;
    void showRest();
    void endRest();
    QWidget *m_restPanel, *m_setPanel;
    int m_repCount = 0;
    bool m_holding = false;
    double m_holdStart = 0;
    bool m_finishing = false;
};

// ---------------------------------------------------------------- summary

// XP breakdown as chips that pop in one after another: "2,160 pts", "Streak ×1.16" …
class XpChipRow : public QWidget {
    Q_OBJECT
public:
    struct Chip { QString text; bool accent; };
    explicit XpChipRow(QWidget *parent = nullptr);
    void setChips(const QVector<Chip> &chips);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;
    QSize sizeHint() const override { return {360, heightForWidth(360)}; }
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QVector<QRectF> layoutChips(double width) const;
    QVector<Chip> m_chips;
    double m_t = 1.0;
};

class SummaryPage : public QWidget {
    Q_OBJECT
public:
    explicit SummaryPage(AppContext *ctx, QWidget *parent = nullptr);
    void present(const SessionResult &r);
signals:
    void done();
    void exportRankCard();
    void shareStory(const QImage &card);
private:
    AppContext *m_ctx;
    QLabel *m_xp, *m_stats, *m_cooldown, *m_leagueLabel;
    XpChipRow *m_breakdown;
    SessionResult m_last;
    QWidget *m_questBox;
    QVBoxLayout *m_questLayout;
    XpBar *m_bar;
    EmblemWidget *m_emblem;
    AvatarWidget *m_avatar;
};

} // namespace mom
