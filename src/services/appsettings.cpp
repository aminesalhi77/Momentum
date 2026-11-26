// src/services/appsettings.cpp
#include "appsettings.h"

#include <QDir>
#include <QStandardPaths>

namespace mom {

AppSettings::AppSettings(QObject *parent) : QObject(parent) {}

void AppSettings::put(const QString &key, const QVariant &v)
{
    if (m_s.value(key) == v) return;
    m_s.setValue(key, v);
    emit changed(key);
}

QString AppSettings::theme() const { return m_s.value("ui/theme", "dark").toString(); }
void AppSettings::setTheme(const QString &t) { put("ui/theme", t); }
double AppSettings::fontScale() const { return qBound(0.85, m_s.value("ui/fontScale", 1.0).toDouble(), 1.5); }
void AppSettings::setFontScale(double s) { put("ui/fontScale", qBound(0.85, s, 1.5)); }
bool AppSettings::reduceMotion() const { return m_s.value("ui/reduceMotion", false).toBool(); }
void AppSettings::setReduceMotion(bool on) { put("ui/reduceMotion", on); }
QString AppSettings::language() const { return m_s.value("ui/language", "en").toString(); }
void AppSettings::setLanguage(const QString &l) { put("ui/language", l); }
bool AppSettings::sound() const { return m_s.value("sound/on", true).toBool(); }
void AppSettings::setSound(bool on) { put("sound/on", on); }
double AppSettings::volume() const { return qBound(0.0, m_s.value("sound/volume", 0.7).toDouble(), 1.0); }
void AppSettings::setVolume(double v) { put("sound/volume", qBound(0.0, v, 1.0)); }
bool AppSettings::reminders() const { return m_s.value("tray/reminders", true).toBool(); }
void AppSettings::setReminders(bool on) { put("tray/reminders", on); }
QTime AppSettings::reminderTime() const { return QTime::fromString(m_s.value("tray/time", "18:00").toString(), "HH:mm"); }
void AppSettings::setReminderTime(const QTime &t) { put("tray/time", t.toString("HH:mm")); }
int AppSettings::idleMinutes() const { return qBound(0, m_s.value("ui/idleMinutes", 5).toInt(), 120); }
void AppSettings::setIdleMinutes(int m) { put("ui/idleMinutes", qBound(0, m, 120)); }
QString AppSettings::syncFolder() const
{
    const QString def = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/Momentum/sync");
    return m_s.value("sync/folder", def).toString();
}
void AppSettings::setSyncFolder(const QString &f) { put("sync/folder", QDir::cleanPath(f)); }
bool AppSettings::coachVoice() const { return m_s.value("audio/coachVoice", true).toBool(); }
void AppSettings::setCoachVoice(bool on) { put("audio/coachVoice", on); }
bool AppSettings::duckMusic() const { return m_s.value("audio/duckMusic", true).toBool(); }
void AppSettings::setDuckMusic(bool on) { put("audio/duckMusic", on); }
QString AppSettings::appVersionSeen() const { return m_s.value("app/versionSeen").toString(); }
void AppSettings::setAppVersionSeen(const QString &v) { put("app/versionSeen", v); }

QString AppSettings::lastUser() const { return m_s.value("account/lastUser").toString(); }
void AppSettings::setLastUser(const QString &u) { put("account/lastUser", u); }
bool AppSettings::previewUsesAvatar() const { return m_s.value("ui/previewAvatar", false).toBool(); }
void AppSettings::setPreviewUsesAvatar(bool on) { put("ui/previewAvatar", on); }
int AppSettings::restSeconds() const { return qBound(15, m_s.value("workout/rest", 90).toInt(), 600); }
void AppSettings::setRestSeconds(int s) { put("workout/rest", qBound(15, s, 600)); }


QString AppSettings::programKey(int id) const { return m_s.value(QStringLiteral("program/%1/key").arg(id)).toString(); }
int AppSettings::programDay(int id) const { return m_s.value(QStringLiteral("program/%1/day").arg(id), 0).toInt(); }
int AppSettings::programSessions(int id) const { return m_s.value(QStringLiteral("program/%1/done").arg(id), 0).toInt(); }
void AppSettings::setProgram(int id, const QString &key)
{
    put(QStringLiteral("program/%1/day").arg(id), 0);
    put(QStringLiteral("program/%1/done").arg(id), 0);
    put(QStringLiteral("program/%1/key").arg(id), key);
}
void AppSettings::advanceProgram(int id, int dayCount)
{
    if (dayCount <= 0) return;
    put(QStringLiteral("program/%1/day").arg(id), (programDay(id) + 1) % dayCount);
    put(QStringLiteral("program/%1/done").arg(id), programSessions(id) + 1);
}

} // namespace mom
