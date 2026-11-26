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
// Opens the Android share sheet for a file in the app's cache (export, rank card, crash report).
void shareFile(const QString &path, const QString &mimeType, const QString &title);
// While a coach cue plays, music from other apps is lowered instead of paused (audio focus "duck").
void duckOtherAudio(bool on);
// The phone's text size setting (1.0 = default). Desktop: 1.0.
double systemFontScale();
// True when a screen reader (TalkBack) is running.
bool screenReaderOn();
// Home-screen widget text: streak days, today's workout, a short status line.
void updateWidget(int streak, const QString &title, const QString &sub, bool trainedToday);

} // namespace mom::platform
