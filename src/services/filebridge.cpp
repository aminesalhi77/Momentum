// src/services/filebridge.cpp
#include "filebridge.h"
#include "platform.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>

namespace mom::files {

namespace {
QString shareDir()
{
    const QString d = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/share");
    QDir().mkpath(d);
    return d;
}
} // namespace

QString saveTarget(QWidget *parent, const QString &title, const QString &suggestedName, const QString &filter)
{
    if (platform::isMobile()) return shareDir() + QLatin1Char('/') + QFileInfo(suggestedName).fileName();
    QString start = suggestedName;
    if (QFileInfo(start).isRelative())
        start = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QLatin1Char('/') + suggestedName;
    return QFileDialog::getSaveFileName(parent, title, start, filter);
}

void deliver(const QString &path, const QString &mimeType, const QString &title)
{
    if (platform::isMobile() && QFile::exists(path)) platform::shareFile(path, mimeType, title);
}

QString openSource(QWidget *parent, const QString &title, const QString &filter)
{
    if (!platform::isMobile()) return QFileDialog::getOpenFileName(parent, title, QString(), filter);
    // Android: the system picker returns a content:// URI; Qt can read it through QFile.
    const QUrl url = QFileDialog::getOpenFileUrl(parent, title, QUrl(), filter);
    if (url.isEmpty()) return {};
    const QString src = url.isLocalFile() ? url.toLocalFile() : url.toString();
    QFile in(src);
    if (!in.open(QIODevice::ReadOnly)) return {};
    QString name = QFileInfo(url.path()).fileName();
    if (name.isEmpty() || name.contains(QLatin1Char(':'))) name = QStringLiteral("import.dat");
    const QString dst = shareDir() + QStringLiteral("/in_") + name;
    QFile out(dst);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) return {};
    out.write(in.readAll());
    return dst;
}

QString exportedMessage(const QString &path)
{
    if (platform::isMobile()) return QCoreApplication::translate("files", "Ready to share");
    return QCoreApplication::translate("files", "Saved to %1").arg(QDir::toNativeSeparators(path));
}

} // namespace mom::files
