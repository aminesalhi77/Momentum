// tests/tst_cloud.cpp — CloudService / SupabaseSyncBackend against a fake Supabase on 127.0.0.1.
#include "appsettings.h"
#include "cloudservice.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>
#include <QUrlQuery>

using namespace mom;

// Minimal HTTP/1.1 server: one request per connection, routes on method + path.
class FakeSupabase : public QTcpServer {
public:
    QList<QByteArray> requests;          // "METHOD path\nbody"
    QJsonArray cards, friendships, backups;
    FakeSupabase() { listen(QHostAddress::LocalHost, 0); connect(this, &QTcpServer::newConnection, this, &FakeSupabase::onConn); }
    QString url() const { return QStringLiteral("http://127.0.0.1:%1").arg(serverPort()); }

private:
    void onConn()
    {
        QTcpSocket *s = nextPendingConnection();
        auto *buf = new QByteArray;
        connect(s, &QTcpSocket::readyRead, s, [this, s, buf] {
            buf->append(s->readAll());
            const int end = buf->indexOf("\r\n\r\n");
            if (end < 0) return;
            const QByteArray head = buf->left(end);
            int len = 0;
            for (const QByteArray &l : head.split('\n'))
                if (l.toLower().startsWith("content-length:")) len = l.mid(15).trimmed().toInt();
            if (buf->size() < end + 4 + len) return;
            const QByteArray body = buf->mid(end + 4, len);
            const QList<QByteArray> first = head.left(head.indexOf('\r')).split(' ');
            requests << first[0] + ' ' + first[1] + '\n' + body;
            const QByteArray out = route(first[0], QString::fromUtf8(first[1]), body);
            s->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                     + QByteArray::number(out.size()) + "\r\n\r\n" + out);
            s->disconnectFromHost();
            delete buf;
        });
    }
    QByteArray route(const QByteArray &verb, const QString &path, const QByteArray &body)
    {
        const QJsonObject in = QJsonDocument::fromJson(body).object();
        if (path.startsWith("/auth/v1/token?grant_type=password"))
            return QJsonDocument(QJsonObject{{"access_token", "AT"}, {"refresh_token", "RT"}, {"expires_in", 3600},
                                             {"user", QJsonObject{{"id", "abcd1234-0000-4000-8000-000000000001"}, {"email", in.value("email")}}}})
                .toJson();
        if (verb == "POST" && path == "/rest/v1/rank_cards") { cards.append(in); return "[]"; }
        if (verb == "POST" && path == "/rest/v1/backups") { backups.append(in); return "[]"; }
        if (verb == "GET" && path.startsWith("/rest/v1/friendships"))
            return QJsonDocument(QJsonArray{QJsonObject{{"friend_id", "ffff0000-0000-4000-8000-000000000002"}}}).toJson();
        if (verb == "GET" && path.startsWith("/rest/v1/rank_cards"))
            return QJsonDocument(QJsonArray{QJsonObject{{"user_id", "ffff0000-0000-4000-8000-000000000002"}, {"display_name", "Ana"},
                                                        {"league", 7}, {"rank_xp", 12345}, {"streak", 4}, {"best_streak", 9},
                                                        {"trophies", 3}, {"look", QJsonObject{}}, {"updated_at", "2026-11-20T10:00:00Z"}}})
                .toJson();
        return "{}";
    }
};

class TestCloud : public QObject {
    Q_OBJECT
private slots:
    void emailSignInBackupAndFriends()
    {
        QCoreApplication::setOrganizationName("MomentumTest");
        QCoreApplication::setApplicationName("tst_cloud");
        FakeSupabase server;
        AppSettings settings;
        settings.setValue("cloud/url", server.url() + "/");
        settings.setValue("cloud/key", "anon");
        CloudService cloud(&settings);
        cloud.signOut();
        QVERIFY(cloud.configured());
        QVERIFY(!cloud.signedIn());

        QSignalSpy in(&cloud, &CloudService::signedInChanged);
        cloud.signInWithEmail("me@example.com", "secret1", false);
        QVERIFY(in.wait(5000));
        QVERIFY(cloud.signedIn());
        QCOMPARE(cloud.email(), QStringLiteral("me@example.com"));
        QCOMPARE(cloud.friendCode(), QStringLiteral("ABCD1234"));

        QSignalSpy msg(&cloud, &CloudService::message);
        cloud.backup(R"({"profile":{"displayName":"Me"}})");
        QVERIFY(msg.wait(5000));
        QCOMPARE(server.backups.size(), 1);
        QCOMPARE(server.backups[0].toObject().value("payload").toObject().value("profile").toObject().value("displayName").toString(), QStringLiteral("Me"));

        auto backend = cloud.syncBackend();
        QVERIFY(backend);
        RankCardData me;
        me.displayName = "Me";
        me.leagueIndex = 5;
        me.rankXp = 999;
        QString err;
        QVERIFY2(backend->publish(me, &err), qPrintable(err));
        QCOMPARE(server.cards.size(), 1);
        QCOMPARE(server.cards[0].toObject().value("friend_code").toString(), QStringLiteral("ABCD1234"));
        const QVector<RankCardData> friends = backend->fetchAll(&err);
        QVERIFY2(err.isEmpty(), qPrintable(err));
        QCOMPARE(friends.size(), 1);
        QCOMPARE(friends[0].displayName, QStringLiteral("Ana"));
        QCOMPARE(friends[0].leagueIndex, 7);
        QCOMPARE(friends[0].rankXp, qint64(12345));

        cloud.signOut();
        QVERIFY(!cloud.signedIn());
    }
};

QTEST_MAIN(TestCloud)
#include "tst_cloud.moc"
