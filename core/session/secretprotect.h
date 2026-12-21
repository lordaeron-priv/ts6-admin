#pragma once

#include <QString>

// Schutz gespeicherter Geheimnisse (apiKey/sshPassword in profiles.ini).
// NIEMALS Klartext-Neuschreiben — Backend-Matrix:
//   Windows: DPAPI CryptProtectData → "dpapi:<b64>" je Wert
//   Linux:   secret-tool (freedesktop Secret Service: GNOME-Keyring/KWallet)
//            haelt 256-Bit-Master-Key K → Werte "k1:<b64>" (SHA256-CTR+HMAC)
//            Fallback ohne Daemon: K' = SHA256(machineId|user|salt) → "k0:<b64>"
//   macOS:   security-CLI → Login-Keychain haelt K → "k1:<b64>"
// unprotect() ist abwärtskompatibel: Strings ohne Prefix = Klartext
// (alte Einträge), werden beim nächsten save() migriert.
namespace SecretProtect {
QString protect(const QString& plain);
QString unprotect(const QString& stored);
}
