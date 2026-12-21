#include "secretprotect.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincrypt.h>
#endif

static const QString kPrefix = QStringLiteral("dpapi:");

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
        const QString enc = kPrefix + QString::fromLatin1(
                                          QByteArray(
                                              reinterpret_cast<const char*>(
                                                  out.pbData),
                                              int(out.cbData))
                                              .toBase64());
        LocalFree(out.pbData);
        return enc;
    }
    return plain; // Fallback: Klartext statt Datenverlust
#else
    return plain; // TODO: libsecret (Linux) / Keychain (macOS)
#endif
}

QString SecretProtect::unprotect(const QString& stored) {
    if (!stored.startsWith(kPrefix))
        return stored; // Klartext (ältere Einträge) passt durch
#ifdef Q_OS_WIN
    DATA_BLOB in{}, out{};
    const QByteArray blob =
        QByteArray::fromBase64(stored.mid(kPrefix.size()).toLatin1());
    in.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(blob.constData()));
    in.cbData = DWORD(blob.size());
    if (CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, 0,
                           &out)) {
        const QString plain = QString::fromUtf8(
            reinterpret_cast<const char*>(out.pbData), int(out.cbData));
        LocalFree(out.pbData);
        return plain;
    }
#endif
    return {};
}
