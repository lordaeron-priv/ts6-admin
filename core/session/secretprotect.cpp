#include "secretprotect.h"

#include <QCryptographicHash>
#include <QProcess>
#include <QRandomGenerator>
#include <QSysInfo>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QSettings>

#include <cstring>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif

static const QString kDpapiPrefix = QStringLiteral("dpapi:"); // Win, per-Wert
static const QString kK1Prefix = QStringLiteral("k1:");       // Keyring-Master-Key
static const QString kK0Prefix = QStringLiteral("k0:");       // maschinengebundener Key

// ---------------- Cipher: SHA256-CTR + HMAC-SHA256 (EtM) ----------------
// Qt has no AES in QtCore; SHA256 in CTR mode + HMAC is an
// auditable EtM construction for at-rest protection with a
// platform-bound key. Format: b64(nonce16 || ct || mac32).
static QByteArray streamXor(const QByteArray& key, const QByteArray& nonce,
                            const QByteArray& in) {
    QByteArray out = in;
    for (int i = 0, ctr = 0; i < in.size(); i += 32, ++ctr) {
        const QByteArray ks = QCryptographicHash::hash(
            key + nonce + QByteArray::number(ctr, 16),
            QCryptographicHash::Sha256);
        const int n = qMin(32, in.size() - i);
        for (int j = 0; j < n; ++j)
            out[i + j] = in[i + j] ^ ks[j];
    }
    return out;
}

static QByteArray hmacSha256(const QByteArray& key, const QByteArray& msg) {
    QByteArray k = key.size() > 64
                       ? QCryptographicHash::hash(key, QCryptographicHash::Sha256)
                       : key;
    k = k.leftJustified(64, '\0');
    QByteArray i(64, '\x36'), o(64, '\x5c');
    for (int j = 0; j < 64; ++j) { i[j] ^= k[j]; o[j] ^= k[j]; }
    return QCryptographicHash::hash(
        o + QCryptographicHash::hash(i + msg, QCryptographicHash::Sha256),
        QCryptographicHash::Sha256);
}

static void fillRandomBytes(QByteArray& data) {
    for (qsizetype pos = 0; pos < data.size();) {
        const quint32 value = QRandomGenerator::system()->generate();
        const qsizetype n = qMin<qsizetype>(sizeof(value), data.size() - pos);
        std::memcpy(data.data() + pos, &value, size_t(n));
        pos += n;
    }
}

static QString seal(const QByteArray& key, const QString& plain,
                    const QString& prefix) {
    QByteArray nonce(16, 0);
    fillRandomBytes(nonce);
    const QByteArray ke = QCryptographicHash::hash(key + "|enc",
                                                   QCryptographicHash::Sha256);
    const QByteArray km = QCryptographicHash::hash(key + "|mac",
                                                   QCryptographicHash::Sha256);
    const QByteArray ct = streamXor(ke, nonce, plain.toUtf8());
    const QByteArray mac = hmacSha256(km, nonce + ct);
    return prefix + QString::fromLatin1((nonce + ct + mac).toBase64());
}

static QString open(const QByteArray& key, const QByteArray& blob) {
    if (blob.size() < 48)
        return {};
    const QByteArray nonce = blob.left(16);
    const QByteArray ct = blob.mid(16, blob.size() - 48);
    const QByteArray mac = blob.right(32);
    const QByteArray km = QCryptographicHash::hash(key + "|mac",
                                                   QCryptographicHash::Sha256);
    if (hmacSha256(km, nonce + ct) != mac)
        return {};
    const QByteArray ke = QCryptographicHash::hash(key + "|enc",
                                                   QCryptographicHash::Sha256);
    return QString::fromUtf8(streamXor(ke, nonce, ct));
}

// ---------------- Master key acquisition ----------------
#ifndef Q_OS_WIN

// CLI helper (ssh.exe pattern): spawn keyring tools, no link deps.
struct CliResult {
    bool started = false;
    bool finished = false;
    int exitCode = -1;
    QByteArray out;
    QByteArray err;

    bool success() const { return finished && exitCode == 0; }
};

static CliResult runCli(const QString& prog, const QStringList& args,
                        const QByteArray& stdinData) {
    CliResult result;
    QProcess p;
    p.start(prog, args);
    result.started = p.waitForStarted(3000);
    if (!result.started)
        return result;
    if (!stdinData.isEmpty()) {
        p.write(stdinData);
        p.closeWriteChannel();
    }
    result.finished = p.waitForFinished(8000);
    if (!result.finished) {
        p.kill();
        p.waitForFinished(1000);
        return result;
    }
    result.exitCode = p.exitCode();
    result.out = p.readAllStandardOutput().trimmed();
    result.err = p.readAllStandardError().trimmed();
    return result;
}

static bool transientKeyringError(const QByteArray& err) {
    const QByteArray lower = err.toLower();
    return lower.contains("client public key size is invalid") ||
           lower.contains("invalid or unencryptable secret");
}

enum class KeyringLookup { Found, NotFound, Error };

static KeyringLookup keyringGet(QByteArray* key) {
#ifdef Q_OS_MACOS
    const QStringList args{QStringLiteral("find-generic-password"),
                           QStringLiteral("-a"), QStringLiteral("ts6admin"),
                           QStringLiteral("-s"),
                           QStringLiteral("ts6admin-masterkey"),
                           QStringLiteral("-w")};
    const QString prog = QStringLiteral("security");
#else
    const QStringList args{QStringLiteral("lookup"), QStringLiteral("service"),
                           QStringLiteral("ts6admin"), QStringLiteral("item"),
                           QStringLiteral("masterkey")};
    const QString prog = QStringLiteral("secret-tool");
#endif
    for (int attempt = 0; attempt < 3; ++attempt) {
        const CliResult result = runCli(prog, args, {});
        if (result.success()) {
            const QByteArray decoded = QByteArray::fromBase64(result.out);
            if (decoded.size() == 32) {
                *key = decoded;
                return KeyringLookup::Found;
            }
            return KeyringLookup::Error;
        }
        if (!result.started || !result.finished)
            return KeyringLookup::Error;
        const QByteArray lowerErr = result.err.toLower();
#ifdef Q_OS_MACOS
        if (result.exitCode == 44 || lowerErr.contains("could not be found"))
            return KeyringLookup::NotFound;
#else
        if (result.out.isEmpty() && result.err.isEmpty())
            return KeyringLookup::NotFound;
#endif
        if (!transientKeyringError(result.err) || attempt == 2)
            return KeyringLookup::Error;
    }
    return KeyringLookup::Error;
}

static bool keyringPut(const QByteArray& k64) {
#ifdef Q_OS_MACOS
    const QString prog = QStringLiteral("security");
    const QStringList args{QStringLiteral("add-generic-password"),
                           QStringLiteral("-a"), QStringLiteral("ts6admin"),
                           QStringLiteral("-s"), QStringLiteral("ts6admin-masterkey"),
                           QStringLiteral("-w"), QString::fromLatin1(k64),
                           QStringLiteral("-U")};
#else
    const QString prog = QStringLiteral("secret-tool");
    const QStringList args{QStringLiteral("store"),
                           QStringLiteral("--label=TS6-Admin master key"),
                           QStringLiteral("service"), QStringLiteral("ts6admin"),
                           QStringLiteral("item"), QStringLiteral("masterkey")};
#endif
#ifdef Q_OS_MACOS
    const QByteArray stdinData;
#else
    const QByteArray stdinData = k64;
#endif
    for (int attempt = 0; attempt < 3; ++attempt) {
        const CliResult result = runCli(prog, args, stdinData);
        if (result.success())
            return true;
        if (!transientKeyringError(result.err) || attempt == 2)
            return false;
    }
    return false;
}

// K' = SHA256(machineId | user | "ts6admin") — weaker than keyring
// (file alone decryptable only on this machine), but no
// plaintext in the file. DPAPI-like level against file exfiltration.
static QByteArray machineKey() {
    const QByteArray mid = QSysInfo::machineUniqueId();
    const QByteArray user = qgetenv("USER") + qgetenv("USERNAME");
    return QCryptographicHash::hash(mid + '|' + user + "|ts6admin",
                                    QCryptographicHash::Sha256);
}

// Returns {key, prefix} — resolved/cached once per process.
struct KeyInfo { QByteArray key; QString prefix; };
static KeyInfo currentKey() {
    static KeyInfo cached = [] {
        KeyInfo ki;
        QByteArray k;
        const KeyringLookup lookup = keyringGet(&k);
        if (lookup == KeyringLookup::Found) {
            ki = {k, kK1Prefix};
        } else if (lookup == KeyringLookup::NotFound) {
            QByteArray fresh(32, 0);
            fillRandomBytes(fresh);
            if (keyringPut(fresh.toBase64()))
                ki = {fresh, kK1Prefix};
            else
                ki = {machineKey(), kK0Prefix};
        } else {
            ki = {machineKey(), kK0Prefix};
        }
        return ki;
    }();
    return cached;
}
#endif

// ---------------- Windows: DPAPI per value (existing) ----------------
QString SecretProtect::protect(const QString& plain) {
    if (plain.isEmpty())
        return plain;
#ifdef Q_OS_WIN
    DATA_BLOB in{}, out{};
    const QByteArray utf8 = plain.toUtf8();
    in.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(utf8.constData()));
    in.cbData = DWORD(utf8.size());
    if (CryptProtectData(&in, L"TS6Admin", nullptr, nullptr, nullptr, 0,
                         &out)) {
        const QString enc = kDpapiPrefix + QString::fromLatin1(
                                               QByteArray(
                                                   reinterpret_cast<const char*>(
                                                       out.pbData),
                                                   int(out.cbData))
                                                   .toBase64());
        LocalFree(out.pbData);
        return enc;
    }
    return plain;
#else
    const KeyInfo ki = currentKey();
    return seal(ki.key, plain, ki.prefix);
#endif
}

QString SecretProtect::unprotect(const QString& stored) {
#ifdef Q_OS_WIN
    if (!stored.startsWith(kDpapiPrefix))
        return stored; // plaintext (older entries) passes through
    DATA_BLOB in{}, out{};
    const QByteArray blob =
        QByteArray::fromBase64(stored.mid(kDpapiPrefix.size()).toLatin1());
    in.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(blob.constData()));
    in.cbData = DWORD(blob.size());
    if (CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, 0,
                           &out)) {
        const QString plain = QString::fromUtf8(
            reinterpret_cast<const char*>(out.pbData), int(out.cbData));
        LocalFree(out.pbData);
        return plain;
    }
    return {};
#else
    if (stored.startsWith(kK1Prefix)) {
        const KeyInfo ki = currentKey();
        if (ki.prefix == kK1Prefix)
            return open(ki.key, QByteArray::fromBase64(
                                    stored.mid(kK1Prefix.size()).toLatin1()));
        QByteArray k;
        if (keyringGet(&k) != KeyringLookup::Found)
            return {};
        return open(k, QByteArray::fromBase64(
                           stored.mid(kK1Prefix.size()).toLatin1()));
    }
    if (stored.startsWith(kK0Prefix))
        return open(machineKey(),
                    QByteArray::fromBase64(
                        stored.mid(kK0Prefix.size()).toLatin1()));
    return stored; // legacy plaintext passes through (migrated on save)
#endif
}
