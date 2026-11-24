// src/services/platform.h — phone integration (Android); harmless no-ops on desktop.
#pragma once

#include <QString>
#include <QTime>

namespace mom::platform {

bool isMobile();
// Short haptic tick (rep counted ~15 ms, set logged ~35 ms, celebration ~80 ms).
void vibrate(int milliseconds);
// Keeps the display awake while a workout is running.
void keepScreenOn(bool on);
// Daily system notification at `at` unless a workout was logged that day (Android AlarmManager).
void scheduleDailyReminder(bool enabled, const QTime &at, const QString &title, const QString &text);
// Tells the reminder that today is done.
void markTrainedToday();
// Android 13+: asks for the notification permission once.
void requestNotificationPermission();

} // namespace mom::platform
