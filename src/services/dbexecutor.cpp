// src/services/dbexecutor.cpp
#include "dbexecutor.h"
#include "exercisecatalog.h"

namespace mom {

DbExecutor::DbExecutor(QObject *parent) : QObject(parent)
{
    m_thread.setObjectName(QStringLiteral("momentum-db"));
    m_worker = new QObject;
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_thread.start();
    // The Database (and its QSqlDatabase connection) must be created on the worker thread.
    QMetaObject::invokeMethod(m_worker, [this] { m_db = new Database(QStringLiteral("momentum-main")); },
                              Qt::BlockingQueuedConnection);
}

DbExecutor::~DbExecutor()
{
    QMetaObject::invokeMethod(m_worker, [this] { delete m_db; m_db = nullptr; }, Qt::BlockingQueuedConnection);
    m_thread.quit();
    m_thread.wait();
}

QFuture<bool> DbExecutor::open(const QString &path)
{
    return run([this, path](Database &db) {
        QString err;
        const bool ok = db.open(path, &err) && db.syncCatalog(ExerciseCatalog::builtins());
        if (!ok) m_error = err.isEmpty() ? db.lastError() : err;
        return ok;
    });
}

void DbExecutor::flush()
{
    QMetaObject::invokeMethod(m_worker, [] {}, Qt::BlockingQueuedConnection);
}

} // namespace mom
