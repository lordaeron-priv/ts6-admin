#pragma once

#include <QString>
#include <QList>

// Verbindungsprofil (Favorit), persistiert in %APPDATA%/TS6Admin/profiles.ini.
// Geheimnisse (apiKey/sshPassword) Phase 1 Klartext im User-Scope;
// TODO: DPAPI (Win) / Secret-Store (Linux)
struct ConnectionProfile {
    QString name;
    QString host;
    quint16 httpPort = 10080;
    quint16 httpsPort = 10443;
    quint16 sshPort = 10022;
    bool useWebQuery = true;
    bool useSsh = false;
    QString apiKey;      // WebQuery x-api-key
    QString sshUser;     // z.B. "serveradmin" oder "guest"
    QString sshPassword; // Klartext Phase 1 (TODO DPAPI)
};

class ProfileStore {
public:
    ProfileStore(); // liest %APPDATA%/TS6Admin/profiles.ini (UserScope)

    QList<ConnectionProfile> load() const;
    bool save(const QList<ConnectionProfile>& profiles) const;
    QString path() const;
};
