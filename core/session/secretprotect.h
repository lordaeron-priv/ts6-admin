#pragma once

#include <QString>

// Schutz gespeicherter Geheimnisse (apiKey/sshPassword in profiles.ini).
// Windows: DPAPI CryptProtectData (CurrentUser-Scope) → "dpapi:<base64>".
// Linux/macOS: vorerst Klartext-Passthrough (TODO: libsecret/Keychain).
// unprotect() ist abwärtskompatibel: Strings ohne Prefix = Klartext.
namespace SecretProtect {
QString protect(const QString& plain);
QString unprotect(const QString& stored);
}
