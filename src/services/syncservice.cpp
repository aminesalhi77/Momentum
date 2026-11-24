// src/services/syncservice.cpp
#include "syncservice.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QtConcurrent>

namespace mom {

LocalFileSyncBackend::LocalFileSyncBackend(const QString &folder) : m_folder(folder) {}

bool LocalFileSyncBackend::writeCard(const QString &path, const RankCardData &card, QString *error)
{
    QSaveFile f(path);   // atomic: friends never read a half-written card
    if (!f.open(QIODevice::WriteOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(card.toJson()).toJson());
    if (!f.commit()) {
        if (error) *error = f.errorString();
        return false;
    }
    return true;
}

bool LocalFileSyncBackend::readCard(const QString &path, RankCardData *card, QString *error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    if (f.size() > 64 * 1024) {
        if (error) *error = QStringLiteral("card too large");
        return false;
    }
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (pe.error != QJsonParseError::NoError || !doc.object().contains("momentumCard")) {
        if (error) *error = QStringLiteral("not a Momentum rank card");
        return false;
    }
    *card = RankCardData::fromJson(doc.object());
    return !card->syncId.isEmpty();
}

bool LocalFileSyncBackend::publish(const RankCardData &card, QString *error)
{
    if (!QDir().mkpath(m_folder)) {
        if (error) *error = QStringLiteral("cannot create %1").arg(m_folder);
        return false;
    }
    return writeCard(QDir(m_folder).filePath(card.syncId + QStringLiteral(".momentum-card.json")), card, error);
}

QVector<RankCardData> LocalFileSyncBackend::fetchAll(QString *error)
{
    QVector<RankCardData> out;
    QDir dir(m_folder);
    if (!dir.exists()) return out;
    for (const QFileInfo &fi : dir.entryInfoList({QStringLiteral("*.momentum-card.json")}, QDir::Files)) {
        RankCardData c;
        QString e;
        if (readCard(fi.absoluteFilePath(), &c, &e)) out.push_back(c);
        else if (error) *error = e;
    }
    return out;
}

SyncService::SyncService(QObject *parent) : QObject(parent) {}

void SyncService::setBackend(std::shared_ptr<ISyncBackend> backend) { m_backend = std::move(backend); }

QFuture<bool> SyncService::publish(const RankCardData &card)
{
    auto b = m_backend;
    return QtConcurrent::run([b, card]() {
        QString err;
        return b ? b->publish(card, &err) : false;
    });
}

QFuture<QVector<RankCardData>> SyncService::fetchAll()
{
    auto b = m_backend;
    return QtConcurrent::run([b]() {
        QString err;
        return b ? b->fetchAll(&err) : QVector<RankCardData>{};
    });
}

} // namespace mom
