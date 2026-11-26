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

void shareFile(const QString &path, const QString &mimeType, const QString &title)
{
    QJniObject::callStaticMethod<void>(kHelper, "shareFile", "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
                                       context().object(), QJniObject::fromString(path).object<jstring>(),
                                       QJniObject::fromString(mimeType).object<jstring>(),
                                       QJniObject::fromString(title).object<jstring>());
}

void duckOtherAudio(bool on)
{
    QJniObject::callStaticMethod<void>(kHelper, "duckOtherAudio", "(Landroid/content/Context;Z)V", context().object(), jboolean(on));
}

double systemFontScale()
{
    return QJniObject::callStaticMethod<jfloat>(kHelper, "fontScale", "(Landroid/content/Context;)F", context().object());
}

void updateWidget(int streak, const QString &title, const QString &sub, bool trainedToday)
{
    QJniObject::callStaticMethod<void>(kHelper, "updateWidget", "(Landroid/content/Context;ILjava/lang/String;Ljava/lang/String;Z)V",
                                       context().object(), jint(streak), QJniObject::fromString(title).object<jstring>(),
                                       QJniObject::fromString(sub).object<jstring>(), jboolean(trainedToday));
}

bool screenReaderOn()
{
    return QJniObject::callStaticMethod<jboolean>(kHelper, "screenReaderOn", "(Landroid/content/Context;)Z", context().object());
}
#else
// MOMENTUM_PHONE_PREVIEW=1 makes the desktop build behave like the phone (wording, layout) for QA and store shots
bool isMobile() { static const bool phone = qEnvironmentVariableIntValue("MOMENTUM_PHONE_PREVIEW") == 1; return phone; }
void vibrate(int) {}
void keepScreenOn(bool) {}
void scheduleDailyReminder(bool, const QTime &, const QString &, const QString &) {}
void markTrainedToday() {}
void requestNotificationPermission() {}
void shareFile(const QString &, const QString &, const QString &) {}
void duckOtherAudio(bool) {}
double systemFontScale() { return 1.0; }
bool screenReaderOn() { return false; }
void updateWidget(int, const QString &, const QString &, bool) {}
#endif

} // namespace mom::platform
