#pragma once

#include <QString>
#include <QList>

// Connection profile (favorite), persisted through QSettings in the user
// config location (~/.config/TS6Admin/profiles.conf on Linux).
// Secrets are encrypted at rest through SecretProtect; legacy plaintext
// entries are migrated on the next save.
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
    ProfileStore(); // uses the QSettings UserScope profile file

    QList<ConnectionProfile> load() const;
    bool save(const QList<ConnectionProfile>& profiles) const;
    QString path() const;
};
