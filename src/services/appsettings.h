// src/services/appsettings.h — typed QSettings wrapper (machine-wide preferences).
#pragma once

#include <QObject>
#include <QSettings>
#include <QTime>

namespace mom {

class AppSettings : public QObject {
    Q_OBJECT
public:
    explicit AppSettings(QObject *parent = nullptr);

    QString theme() const;                 // "dark" | "light" | "contrast"
    void setTheme(const QString &t);
    double fontScale() const;              // 0.85 .. 1.5
    void setFontScale(double s);
    bool reduceMotion() const;
    void setReduceMotion(bool on);
    QString language() const;              // "en" | "ro"
    void setLanguage(const QString &l);
    bool sound() const;
    void setSound(bool on);
    bool coachVoice() const;               // spoken cues ("three more", "rest", "next: squats")
    void setCoachVoice(bool on);
    bool duckMusic() const;                // lower other apps' music during cues instead of pausing it
    void setDuckMusic(bool on);
    QString appVersionSeen() const;        // last version that ran (automatic backup on upgrade)
    void setAppVersionSeen(const QString &v);
    double volume() const;
    void setVolume(double v);
    bool reminders() const;
    void setReminders(bool on);
    QTime reminderTime() const;
    void setReminderTime(const QTime &t);
    int idleMinutes() const;               // 0 = screensaver off
    void setIdleMinutes(int m);
    QString syncFolder() const;
    void setSyncFolder(const QString &f);
    QString lastUser() const;
    void setLastUser(const QString &u);
    bool previewUsesAvatar() const;
    void setPreviewUsesAvatar(bool on);
    int restSeconds() const;
    void setRestSeconds(int s);
    // training program per profile: key ("" = none) and the next day in its rotation
    QString programKey(int profileId) const;
    int programDay(int profileId) const;
    int programSessions(int profileId) const;
    void setProgram(int profileId, const QString &key);
    void advanceProgram(int profileId, int dayCount);

    // generic per-feature flags and small values (onboarding, seasons, widget …)
    QVariant value(const QString &key, const QVariant &def = {}) const { return m_s.value(key, def); }
    void setValue(const QString &key, const QVariant &v) { put(key, v); }

signals:
    void changed(const QString &key);

private:
    void put(const QString &key, const QVariant &v);
    mutable QSettings m_s;
};

} // namespace mom
