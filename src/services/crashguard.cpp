// src/services/crashguard.cpp
#include "crashguard.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMutex>
#include <QStandardPaths>
#include <QSysInfo>

#include <csignal>
#include <cstring>
#include <exception>

#if defined(Q_OS_UNIX)
#include <fcntl.h>
#include <unistd.h>
#endif

namespace mom::crash {

namespace {
constexpr int kBuf = 24 * 1024;
char g_snapshot[kBuf];            // what a crash writes: header + recent lines (kept up to date)
int g_len = 0;
char g_path[1024];
QMutex g_mutex;
QStringList g_lines;
QString g_header;
QtMessageHandler g_prevHandler = nullptr;
QString g_dir;

#if defined(Q_OS_UNIX)
struct sigaction g_prev[32];
#endif

void rebuildSnapshot()
{
    // called with g_mutex held; produces the text the signal handler will dump verbatim
    QByteArray b = g_header.toUtf8();
    b += "\n--- recent activity (newest last) ---\n";
    for (const QString &l : std::as_const(g_lines)) b += l.toUtf8() + '\n';
    if (b.size() > kBuf - 1) b = b.right(kBuf - 1);
    std::memcpy(g_snapshot, b.constData(), size_t(b.size()));
    g_len = int(b.size());
}

void push(const QString &line)
{
    QMutexLocker lock(&g_mutex);
    g_lines << QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz ")) + line;
    while (g_lines.size() > 120) g_lines.removeFirst();
    rebuildSnapshot();
}

void dump(const char *reason)
{
#if defined(Q_OS_UNIX)
    // async-signal-safe: open / write / close only
    const int fd = ::open(g_path, O_CREAT | O_WRONLY | O_TRUNC, 0600);
    if (fd < 0) return;
    const char head[] = "MOMENTUM CRASH REPORT\nreason: ";
    (void)!::write(fd, head, sizeof(head) - 1);
    (void)!::write(fd, reason, std::strlen(reason));
    (void)!::write(fd, "\n", 1);
    (void)!::write(fd, g_snapshot, size_t(g_len));
    ::close(fd);
#else
    Q_UNUSED(reason);
    QFile f(QString::fromLocal8Bit(g_path));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(QByteArray("MOMENTUM CRASH REPORT\n") + QByteArray(g_snapshot, g_len));
#endif
}

#if defined(Q_OS_UNIX)
void onSignal(int sig, siginfo_t *info, void *ctx)
{
    const char *name = sig == SIGSEGV ? "SIGSEGV (bad memory access)" : sig == SIGABRT ? "SIGABRT (abort)"
                     : sig == SIGFPE  ? "SIGFPE (arithmetic)" : sig == SIGILL ? "SIGILL (illegal instruction)"
                     : sig == SIGBUS  ? "SIGBUS (bus error)" : "signal";
    dump(name);
    // hand over to the previous handler (Android's debuggerd keeps producing its tombstone)
    struct sigaction &prev = g_prev[sig];
    sigaction(sig, &prev, nullptr);
    if (prev.sa_flags & SA_SIGINFO) {
        if (prev.sa_sigaction) prev.sa_sigaction(sig, info, ctx);
    } else if (prev.sa_handler != SIG_IGN && prev.sa_handler != SIG_DFL && prev.sa_handler) {
        prev.sa_handler(sig);
    }
    raise(sig);
}
#endif

void messageHandler(QtMsgType type, const QMessageLogContext &ctx, const QString &msg)
{
    static const char *kinds[] = {"debug", "warning", "critical", "fatal", "info"};
    push(QStringLiteral("[%1] %2").arg(QLatin1String(kinds[qBound(0, int(type), 4)]), msg.left(300)));
    if (type == QtFatalMsg) dump("qFatal");
    if (g_prevHandler) g_prevHandler(type, ctx, msg);
}
} // namespace

void install(const QString &dataDir)
{
    g_dir = dataDir;
    QDir().mkpath(dataDir);
    const QByteArray p = QFile::encodeName(dataDir + QStringLiteral("/crash.txt"));
    std::memset(g_path, 0, sizeof(g_path));
    std::memcpy(g_path, p.constData(), size_t(qMin<qsizetype>(p.size(), sizeof(g_path) - 1)));
    {
        QMutexLocker lock(&g_mutex);
        g_header = QStringLiteral("app: Momentum %1\nqt: %2\ndevice: %3 (%4, %5)\nstarted: %6")
                       .arg(QCoreApplication::applicationVersion(), QString::fromLatin1(qVersion()),
                            QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture(), QSysInfo::kernelVersion(),
                            QDateTime::currentDateTime().toString(Qt::ISODate));
        rebuildSnapshot();
    }
    g_prevHandler = qInstallMessageHandler(messageHandler);
    std::set_terminate([] {
        dump("std::terminate (uncaught exception)");
        std::abort();
    });
#if defined(Q_OS_UNIX)
    for (int sig : {SIGSEGV, SIGABRT, SIGFPE, SIGILL, SIGBUS}) {
        struct sigaction sa;
        std::memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = onSignal;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
        sigemptyset(&sa.sa_mask);
        sigaction(sig, &sa, &g_prev[sig]);
    }
#endif
}

void breadcrumb(const QString &what) { push(QStringLiteral("> ") + what); }

QString pendingReport()
{
    QFile f(g_dir + QStringLiteral("/crash.txt"));
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QString::fromUtf8(f.readAll());
}

QString takeReport()
{
    const QString r = pendingReport();
    if (!r.isEmpty()) {
        const QString dir = g_dir + QStringLiteral("/crashes");
        QDir().mkpath(dir);
        QFile::rename(g_dir + QStringLiteral("/crash.txt"),
                      dir + QStringLiteral("/crash-%1.txt").arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))));
    }
    return r;
}

QString writeShareable(const QString &report)
{
    const QString d = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/share");
    QDir().mkpath(d);
    const QString path = d + QStringLiteral("/momentum-crash-report.txt");
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(report.toUtf8());
    return path;
}

} // namespace mom::crash
