// src/app/mainwindow.h — shell: sidebar navigation, animated page stack, celebration overlays,
// tray reminders and the idle screensaver.
#pragma once

#include "appcontext.h"

#include <QElapsedTimer>
#include <QMainWindow>
#include <QSystemTrayIcon>
#include <QToolButton>

class QPushButton;
class QLabel;
class QFrame;
class QTranslator;

namespace mom {

class AnimatedStack;
class BackgroundField;
class EmblemWidget;
class XpBar;
class RankUpOverlay;
class TrophyUnlockOverlay;
class ScreensaverOverlay;
class Toast;
class LoginPage;
class DashboardPage;
class BuilderPage;
class LivePage;
class SummaryPage;
class LibraryPage;
class LadderPage;
class TrophyRoomPage;
class LeaderboardPage;
class ProfilePage;
class SettingsPage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    // Opens a profile without the login screen (app start, profile switcher).
    void openProfile(const mom::Profile &p) { onSignedIn(p); }
    // If the previous run crashed, asks whether to send the report (share sheet / saved file).
    void offerCrashReport();
    enum Page { Login = 0, Dashboard, Builder, Live, Summary, Library, Ladder, Trophies, Leaderboard, Profile, Settings, PageCount };
    explicit MainWindow(AppContext *ctx, QWidget *parent = nullptr);
    void go(Page p);
    Page current() const { return m_current; }
    void setLanguage(const QString &lang);
    QWidget *pageWidget(Page p) const;
    void showScreensaver();

protected:
    void resizeEvent(QResizeEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    bool eventFilter(QObject *o, QEvent *e) override;

private:
    void buildSidebar(QFrame *bar);
    void buildBottomBar(QFrame *bar);   // phone navigation (compact mode)
    void setCompactMode(bool on);
    void applySafeArea();
    void updateSidebar();
    void onSignedIn(const mom::Profile &p);
    void onSessionFinished(const SessionResult &r);
    void startWorkout(TrainingMode mode);
    void resumeWorkout();
    void setupTray();
    void checkReminder();
    void scheduleReminder();
    void goTab(int delta);

    AppContext *m_ctx;
    BackgroundField *m_bg = nullptr;
    QFrame *m_sidebar = nullptr;
    QFrame *m_bottomBar = nullptr;
    QVector<QToolButton *> m_tabs;
    bool m_compact = false;
    bool m_onboardChecked = false;
    bool m_swipeArmed = false;
    QString m_programPending;           // program whose day was loaded into the builder
    QPointF m_swipeFrom;
    QElapsedTimer m_swipeTimer;
    AnimatedStack *m_stack = nullptr;
    QVector<QWidget *> m_pages;
    QVector<QPushButton *> m_nav;
    EmblemWidget *m_miniEmblem = nullptr;
    QLabel *m_miniLeague = nullptr, *m_miniName = nullptr;
    XpBar *m_miniBar = nullptr;
    RankUpOverlay *m_rankUp = nullptr;
    TrophyUnlockOverlay *m_trophyOverlay = nullptr;
    ScreensaverOverlay *m_screensaver = nullptr;
    Toast *m_toast = nullptr;
    QSystemTrayIcon *m_tray = nullptr;
    QTranslator *m_translator = nullptr;
    QElapsedTimer m_idle;
    QDate m_remindedOn;
    Page m_current = Login;
    bool m_quitting = false;

    LoginPage *m_login = nullptr;
    DashboardPage *m_dashboard = nullptr;
    BuilderPage *m_builder = nullptr;
    LivePage *m_live = nullptr;
    SummaryPage *m_summary = nullptr;
    LibraryPage *m_library = nullptr;
    LadderPage *m_ladder = nullptr;
    TrophyRoomPage *m_trophies = nullptr;
    LeaderboardPage *m_leaderboard = nullptr;
    ProfilePage *m_profile = nullptr;
    SettingsPage *m_settings = nullptr;
};

// Frameless animated splash: embers ignite, the skull roars, the wordmark fades in.
class SplashWindow : public QWidget {
    Q_OBJECT
public:
    SplashWindow();
    void finishWhenReady(QWidget *next);
protected:
    void paintEvent(QPaintEvent *) override;
private:
    double m_t = 0;
    bool m_minDone = false;
    QWidget *m_next = nullptr;
};

} // namespace mom
