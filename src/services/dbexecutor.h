// src/services/dbexecutor.h — owns the Database on a dedicated worker thread.
// Every query runs there; callers get a QFuture and continue on their own thread with
// future.then(this, ...), so the UI thread never touches SQLite.
#pragma once

#include "database.h"

#include <QFuture>
#include <QMetaObject>
#include <QObject>
#include <QPromise>
#include <QThread>
#include <memory>
#include <type_traits>

namespace mom {

class DbExecutor : public QObject {
    Q_OBJECT
public:
    explicit DbExecutor(QObject *parent = nullptr);
    ~DbExecutor() override;

    QFuture<bool> open(const QString &path);
    QString lastError() const { return m_error; }

    template <class F>
    auto run(F &&f) -> QFuture<std::invoke_result_t<F, Database &>>
    {
        using R = std::invoke_result_t<F, Database &>;
        static_assert(!std::is_void_v<R>, "DbExecutor::run jobs must return a value (use bool)");
        auto promise = std::make_shared<QPromise<R>>();
        QFuture<R> future = promise->future();
        promise->start();
        QMetaObject::invokeMethod(m_worker, [this, promise, fn = std::forward<F>(f)]() mutable {
            promise->addResult(fn(*m_db));
            promise->finish();
        }, Qt::QueuedConnection);
        return future;
    }

    // Blocks until the queue is drained (used on shutdown and in tests).
    void flush();

private:
    QThread m_thread;
    QObject *m_worker = nullptr;
    Database *m_db = nullptr;
    QString m_error;
};

} // namespace mom
