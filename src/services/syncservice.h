// src/services/syncservice.h — friend sync behind a pluggable backend interface.
// LocalFileSyncBackend writes one JSON rank card per profile into a folder; point that folder
// at a LAN share / Dropbox / OneDrive and friends on other machines see each other.
// A real server only has to implement ISyncBackend.
#pragma once

#include "snapshot.h"

#include <QFuture>
#include <QObject>
#include <memory>

namespace mom {

class ISyncBackend {
public:
    virtual ~ISyncBackend() = default;
    virtual QString name() const = 0;
    virtual QString location() const = 0;
    virtual bool publish(const RankCardData &card, QString *error) = 0;
    virtual QVector<RankCardData> fetchAll(QString *error) = 0;
};

class LocalFileSyncBackend : public ISyncBackend {
public:
    explicit LocalFileSyncBackend(const QString &folder);
    QString name() const override { return QStringLiteral("Shared folder"); }
    QString location() const override { return m_folder; }
    bool publish(const RankCardData &card, QString *error) override;
    QVector<RankCardData> fetchAll(QString *error) override;
    static bool writeCard(const QString &path, const RankCardData &card, QString *error);
    static bool readCard(const QString &path, RankCardData *card, QString *error);

private:
    QString m_folder;
};

class SyncService : public QObject {
    Q_OBJECT
public:
    explicit SyncService(QObject *parent = nullptr);
    void setBackend(std::shared_ptr<ISyncBackend> backend);
    ISyncBackend *backend() const { return m_backend.get(); }
    QFuture<bool> publish(const RankCardData &card);              // runs on the thread pool
    QFuture<QVector<RankCardData>> fetchAll();

private:
    std::shared_ptr<ISyncBackend> m_backend;
};

} // namespace mom
