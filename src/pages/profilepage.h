// src/pages/profilepage.h — avatar editor, body stats + measurement chart, history, data export;
// and the settings page (settings.ui).
#pragma once

#include "appcontext.h"

#include <QWidget>
#include <memory>

class QTabWidget;
class QTableWidget;
class QLabel;
class QPushButton;
class QCheckBox;
class QDoubleSpinBox;
class QComboBox;
class QDateEdit;
class QSpinBox;
class QLineEdit;

namespace Ui { class SettingsPage; }

namespace mom {

class AvatarEditor;
class LineChart;

class ProfilePage : public QWidget {
    Q_OBJECT
public:
    explicit ProfilePage(AppContext *ctx, QWidget *parent = nullptr);
    void openTab(int index);
    void logMeasurementDialog();
    void exportRankCard();
signals:
    void signOutRequested();
private:
    void refresh();
    void saveLook();
    void saveBody();
    QWidget *buildAvatarTab();
    QWidget *buildBodyTab();
    QWidget *buildHistoryTab();
    QWidget *buildDataTab();
    QWidget *buildAccountTab();
    class ProgressPhotos *m_photos = nullptr;
    void refreshAccount();
    void refreshCloud();
    void emailSignInDialog();
    QWidget *m_cloudOut = nullptr, *m_cloudIn = nullptr;
    QLabel *m_cloudWho = nullptr;
    QLabel *m_pwStatus = nullptr;
    QPushButton *m_pwSet = nullptr, *m_pwRemove = nullptr;
    QLineEdit *m_nameEdit = nullptr;
    AppContext *m_ctx;
    QTabWidget *m_tabs;
    AvatarEditor *m_editor;
    QLabel *m_lookStatus;
    QLineEdit *m_display;
    QDoubleSpinBox *m_height, *m_weight;
    QComboBox *m_goal;
    QSpinBox *m_days;
    QDateEdit *m_birth;
    QTableWidget *m_measureTable, *m_history;
    QWidget *m_chartHost;
    LineChart *m_fallbackChart = nullptr;
    QLabel *m_historySummary;
    AvatarLook m_pendingLook;
    bool m_lookDirty = false;
};

class SettingsPage : public QWidget {
    Q_OBJECT
public:
    explicit SettingsPage(AppContext *ctx, QWidget *parent = nullptr);
    ~SettingsPage() override;
signals:
    void languageChanged(const QString &lang);
protected:
    void changeEvent(QEvent *e) override;
private:
    void load();
    AppContext *m_ctx;
    std::unique_ptr<Ui::SettingsPage> ui;
    bool m_loading = false;
    QCheckBox *m_voiceCheck = nullptr, *m_duckCheck = nullptr;
};

} // namespace mom
