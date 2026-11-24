// src/pages/dashboardpage.h — today at a glance (dashboard.ui): league + XP bar, streak ring,
// live avatar, quests, quick actions, calendar heatmap, recent sessions.
#pragma once

#include "appcontext.h"

#include <QWidget>
#include <memory>

namespace Ui { class DashboardPage; }

namespace mom {

class DashboardPage : public QWidget {
    Q_OBJECT
public:
    explicit DashboardPage(AppContext *ctx, QWidget *parent = nullptr);
    ~DashboardPage() override;
    void refresh();
signals:
    void startWorkout(mom::TrainingMode mode);
    void resumeWorkout();
    void openLadder();
    void openAvatarEditor();
    void logMeasurement();
    void exportRankCard();
    void startProgramDay(const QString &programKey, int dayIndex);
    void chooseProgram();
protected:
    void changeEvent(QEvent *e) override;
    void showEvent(QShowEvent *e) override;
    void resizeEvent(QResizeEvent *e) override;
private:
    void refreshProgram(const struct RankSnapshot &s);
    AppContext *m_ctx;
    std::unique_ptr<Ui::DashboardPage> ui;
    int m_shownLeague = -1;
    qint64 m_shownXp = -1;
};

} // namespace mom
