#pragma once

#include <QString>
#include <QList>

// Connection profile (favorite), persisted in %APPDATA%/TS6Admin/profiles.ini.
// Secrets (apiKey/sshPassword) were plaintext in phase 1;
// DPAPI (Win) / secret-store backends exist since phase 4.
struct ConnectionProfile {
    QString name;
    QString host;
    quint16 httpPort = 10080;
    quint16 httpsPort = 10443;
    quint16 sshPort = 10022;
    bool useWebQuery = true;
    bool useSsh = false;
    QString apiKey;      // WebQuery x-api-key
    QString sshUser;     // e.g. "serveradmin" or "guest"
    QString sshPassword; // encrypted at rest via SecretProtect
};

class ProfileStore {
public:
    ProfileStore(); // liest %APPDATA%/TS6Admin/profiles.ini (UserScope)

    QList<ConnectionProfile> load() const;
    bool save(const QList<ConnectionProfile>& profiles) const;
    QString path() const;
};
