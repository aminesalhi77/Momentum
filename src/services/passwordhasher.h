// src/services/passwordhasher.h — Argon2id via libsodium (>= 1.0.18) when available,
// otherwise PBKDF2-HMAC-SHA256 with 600k iterations. Hashes are self-describing strings:
//   "$argon2id$v=19$..."                       (libsodium crypto_pwhash_str)
//   "pbkdf2-sha256$600000$<salt b64>$<hash b64>"
#pragma once

#include <QString>

namespace mom {

class PasswordHasher {
public:
    static bool init();                                   // sodium_init(); safe to call twice
    static QString hash(const QString &password);         // slow on purpose — call off the UI thread
    static bool verify(const QString &password, const QString &stored);
    static QString backendName();
};

} // namespace mom
