#pragma once

#include <QString>

// Protection of stored secrets (apiKey/sshPassword in the profile store).
// NEVER rewrite plaintext — backend matrix:
//   Windows: DPAPI CryptProtectData -> "dpapi:<b64>" per value
//   Linux:   secret-tool (freedesktop Secret Service: GNOME Keyring/KWallet)
//            holds 256-bit master key K -> values "k1:<b64>" (SHA256-CTR+HMAC)
//            fallback without daemon: K' = SHA256(machineId|user|salt) -> "k0:<b64>"
//   macOS:   security CLI -> login keychain holds K -> "k1:<b64>"
// unprotect() is backward compatible: strings without prefix = plaintext
// (old entries), migrated on next save().
namespace SecretProtect {
QString protect(const QString& plain);
QString unprotect(const QString& stored);
}
