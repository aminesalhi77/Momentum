// src/services/passwordhasher.cpp
#include "passwordhasher.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QStringList>

#ifdef MOMENTUM_HAVE_SODIUM
#include <sodium.h>
#endif

namespace mom {

namespace {
constexpr int kPbkdf2Iterations = 600000;

QString pbkdf2(const QString &password, const QByteArray &salt, int iterations)
{
    const QByteArray key = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(),
                                                              salt, iterations, 32);
    return QStringLiteral("pbkdf2-sha256$%1$%2$%3")
        .arg(iterations)
        .arg(QString::fromLatin1(salt.toBase64()), QString::fromLatin1(key.toBase64()));
}

bool constantTimeEquals(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (int i = 0; i < a.size(); ++i) diff |= static_cast<unsigned char>(a[i] ^ b[i]);
    return diff == 0;
}
} // namespace

bool PasswordHasher::init()
{
#ifdef MOMENTUM_HAVE_SODIUM
    return sodium_init() >= 0;
#else
    return true;
#endif
}

QString PasswordHasher::backendName()
{
#ifdef MOMENTUM_HAVE_SODIUM
    return QStringLiteral("Argon2id (libsodium %1)").arg(QString::fromLatin1(sodium_version_string()));
#else
    return QStringLiteral("PBKDF2-HMAC-SHA256 (%1 rounds)").arg(kPbkdf2Iterations);
#endif
}

QString PasswordHasher::hash(const QString &password)
{
#ifdef MOMENTUM_HAVE_SODIUM
    char out[crypto_pwhash_STRBYTES];
    const QByteArray pw = password.toUtf8();
    if (crypto_pwhash_str(out, pw.constData(), quint64(pw.size()), crypto_pwhash_OPSLIMIT_INTERACTIVE,
                          crypto_pwhash_MEMLIMIT_INTERACTIVE) == 0)
        return QString::fromLatin1(out);
#endif
    QByteArray salt(16, Qt::Uninitialized);
    QRandomGenerator::system()->fillRange(reinterpret_cast<quint32 *>(salt.data()), 4);
    return pbkdf2(password, salt, kPbkdf2Iterations);
}

bool PasswordHasher::verify(const QString &password, const QString &stored)
{
    if (stored.startsWith(QLatin1String("$argon2"))) {
#ifdef MOMENTUM_HAVE_SODIUM
        const QByteArray pw = password.toUtf8();
        const QByteArray h = stored.toLatin1();
        return crypto_pwhash_str_verify(h.constData(), pw.constData(), quint64(pw.size())) == 0;
#else
        return false;   // profile created by a libsodium build; rebuild with libsodium to log in
#endif
    }
    const QStringList parts = stored.split('$');
    if (parts.size() != 4 || parts[0] != QLatin1String("pbkdf2-sha256")) return false;
    const int iterations = parts[1].toInt();
    const QByteArray salt = QByteArray::fromBase64(parts[2].toLatin1());
    const QString recomputed = pbkdf2(password, salt, iterations);
    return constantTimeEquals(recomputed.toLatin1(), stored.toLatin1());
}

} // namespace mom
