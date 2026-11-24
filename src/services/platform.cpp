// src/services/platform.cpp
#include "platform.h"

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace mom::platform {

#ifdef Q_OS_ANDROID
namespace {
const char *kHelper = "app/momentum/fitness/MomentumPlatform";
QJniObject context() { return QJniObject(QNativeInterface::QAndroidApplication::context()); }
} // namespace

bool isMobile() { return true; }

void vibrate(int ms)
{
    QJniObject::callStaticMethod<void>(kHelper, "vibrate", "(Landroid/content/Context;I)V", context().object(), jint(ms));
}

void keepScreenOn(bool on)
{
    QJniObject::callStaticMethod<void>(kHelper, "keepScreenOn", "(Landroid/content/Context;Z)V", context().object(), jboolean(on));
}

void scheduleDailyReminder(bool enabled, const QTime &at, const QString &title, const QString &text)
{
    QJniObject::callStaticMethod<void>(kHelper, "scheduleReminder",
                                       "(Landroid/content/Context;ZIILjava/lang/String;Ljava/lang/String;)V",
                                       context().object(), jboolean(enabled), jint(at.hour()), jint(at.minute()),
                                       QJniObject::fromString(title).object<jstring>(),
                                       QJniObject::fromString(text).object<jstring>());
}

void markTrainedToday()
{
    QJniObject::callStaticMethod<void>(kHelper, "markTrainedToday", "(Landroid/content/Context;)V", context().object());
}

void requestNotificationPermission()
{
    QJniObject::callStaticMethod<void>(kHelper, "requestNotificationPermission", "(Landroid/content/Context;)V",
                                       context().object());
}
#else
bool isMobile() { return false; }
void vibrate(int) {}
void keepScreenOn(bool) {}
void scheduleDailyReminder(bool, const QTime &, const QString &, const QString &) {}
void markTrainedToday() {}
void requestNotificationPermission() {}
#endif

} // namespace mom::platform
