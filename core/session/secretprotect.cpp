#include "secretprotect.h"

#include <QCryptographicHash>
#include <QProcess>
#include <QRandomGenerator>
#include <QSysInfo>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QSettings>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif

static const QString kDpapiPrefix = QStringLiteral("dpapi:"); // Win, per-Wert
static const QString kK1Prefix = QStringLiteral("k1:");       // Keyring-Master-Key
static const QString kK0Prefix = QStringLiteral("k0:");       // maschinengebundener Key

// ---------------- Cipher: SHA256-CTR + HMAC-SHA256 (EtM) ----------------
// Qt hat kein AES in QtCore; SHA256 im CTR-Modus + HMAC ist ein
// auditierbarer EtM-Aufbau fuer At-Rest-Protection mit plattform-
// gebundenem Schluessel. Format: b64(nonce16 || ct || mac32).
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
    k.resize(64);
    QByteArray i(64, '\x36'), o(64, '\x5c');
    for (int j = 0; j < 64; ++j) { i[j] ^= k[j]; o[j] ^= k[j]; }
    return QCryptographicHash::hash(
        o + QCryptographicHash::hash(i + msg, QCryptographicHash::Sha256),
        QCryptographicHash::Sha256);
}

static QString seal(const QByteArray& key, const QString& plain,
                    const QString& prefix) {
    QByteArray nonce(16, 0);
    QRandomGenerator::system()->fillRange(
        reinterpret_cast<quint32*>(nonce.data()), 4);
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

// ---------------- Master-Key-Beschaffung ----------------
#ifndef Q_OS_WIN

// CLI-Helper (ssh.exe-Pattern): Keyring-Tools spawnen, keine Link-Deps.
static bool runCli(const QString& prog, const QStringList& args,
                   const QByteArray& stdinData, QByteArray* out) {
    QProcess p;
    p.start(prog, args);
    if (!p.waitForStarted(3000))
        return false;
    if (!stdinData.isEmpty()) {
        p.write(stdinData);
        p.closeWriteChannel();
    }
    if (!p.waitForFinished(8000) || p.exitCode() != 0)
        return false;
    if (out)
        *out = p.readAllStandardOutput().trimmed();
    return true;
}

static QByteArray keyringGet() {
    QByteArray out;
#ifdef Q_OS_MACOS
    if (runCli(QStringLiteral("security"),
               {QStringLiteral("find-generic-password"), QStringLiteral("-a"),
                QStringLiteral("ts6admin"), QStringLiteral("-s"),
                QStringLiteral("ts6admin-masterkey"), QStringLiteral("-w")},
               {}, &out))
        return QByteArray::fromBase64(out);
#else
    if (runCli(QStringLiteral("secret-tool"),
               {QStringLiteral("lookup"), QStringLiteral("service"),
                QStringLiteral("ts6admin"), QStringLiteral("item"),
                QStringLiteral("masterkey")},
               {}, &out))
        return QByteArray::fromBase64(out);
#endif
    return {};
}

static bool keyringPut(const QByteArray& k64) {
#ifdef Q_OS_MACOS
    return runCli(QStringLiteral("security"),
                  {QStringLiteral("add-generic-password"),
                   QStringLiteral("-a"), QStringLiteral("ts6admin"),
                   QStringLiteral("-s"), QStringLiteral("ts6admin-masterkey"),
                   QStringLiteral("-w"), QString::fromLatin1(k64),
                   QStringLiteral("-U")},
                  {}, nullptr);
#else
    return runCli(QStringLiteral("secret-tool"),
                  {QStringLiteral("store"),
                   QStringLiteral("--label=TS6-Admin master key"),
                   QStringLiteral("service"), QStringLiteral("ts6admin"),
                   QStringLiteral("item"), QStringLiteral("masterkey")},
                  k64, nullptr);
#endif
}

// K' = SHA256(machineId | user | "ts6admin") — schwaecher als Keyring
// (Datei allein entschluesselbar nur mit dieser Maschine), aber kein
// Klartext im File. DPAPI-aehnliches Niveau gegen Datei-Exfiltration.
static QByteArray machineKey() {
    const QByteArray mid = QSysInfo::machineUniqueId();
    const QByteArray user = qgetenv("USER") + qgetenv("USERNAME");
    return QCryptographicHash::hash(mid + '|' + user + "|ts6admin",
                                    QCryptographicHash::Sha256);
}

// Liefert {key, prefix} — einmal pro Prozess aufgeloest/gecacht.
struct KeyInfo { QByteArray key; QString prefix; };
static KeyInfo currentKey() {
    static KeyInfo cached = [] {
        KeyInfo ki;
        QByteArray k = keyringGet();
        if (k.size() == 32) {
            ki = {k, kK1Prefix};
        } else {
            QByteArray fresh(32, 0);
            QRandomGenerator::system()->fillRange(
                reinterpret_cast<quint32*>(fresh.data()), 8);
            if (keyringPut(fresh.toBase64()))
                ki = {fresh, kK1Prefix};
            else
                ki = {machineKey(), kK0Prefix};
        }
        return ki;
    }();
    return cached;
}
#endif

// ---------------- Windows: DPAPI je Wert (Bestand) ----------------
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
        return stored; // Klartext (ältere Einträge) passt durch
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
        const QByteArray k = keyringGet();
        if (k.size() != 32)
            return {};
        return open(k, QByteArray::fromBase64(
                           stored.mid(kK1Prefix.size()).toLatin1()));
    }
    if (stored.startsWith(kK0Prefix))
        return open(machineKey(),
                    QByteArray::fromBase64(
                        stored.mid(kK0Prefix.size()).toLatin1()));
    return stored; // Klartext-Legacy passt durch (Migration beim save)
#endif
}
