#include "connectionprofile.h"
#include "secretprotect.h"

#include <QFile>
#include <QSettings>

ProfileStore::ProfileStore() {
    QSettings::setDefaultFormat(QSettings::IniFormat);
}

QString ProfileStore::path() const {
    QSettings s(QStringLiteral("TS6Admin"), QStringLiteral("profiles"));
    return s.fileName();
}

QList<ConnectionProfile> ProfileStore::load() const {
    QList<ConnectionProfile> out;
    QSettings s(QStringLiteral("TS6Admin"), QStringLiteral("profiles"));
    const int n = s.beginReadArray(QStringLiteral("profiles"));
    for (int i = 0; i < n; ++i) {
        s.setArrayIndex(i);
        ConnectionProfile p;
        p.name = s.value(QStringLiteral("name")).toString();
        p.host = s.value(QStringLiteral("host")).toString();
        p.httpPort = s.value(QStringLiteral("httpPort"), 10080).toUInt();
        p.httpsPort = s.value(QStringLiteral("httpsPort"), 10443).toUInt();
        p.sshPort = s.value(QStringLiteral("sshPort"), 10022).toUInt();
        p.useWebQuery = s.value(QStringLiteral("useWebQuery"), true).toBool();
        p.useSsh = s.value(QStringLiteral("useSsh"), false).toBool();
        p.apiKey = SecretProtect::unprotect(
            s.value(QStringLiteral("apiKey")).toString());
        p.sshUser = s.value(QStringLiteral("sshUser")).toString();
        p.sshPassword = SecretProtect::unprotect(
            s.value(QStringLiteral("sshPassword")).toString());
        out.append(p);
    }
    s.endArray();
    return out;
}

bool ProfileStore::save(const QList<ConnectionProfile>& profiles) const {
    QSettings s(QStringLiteral("TS6Admin"), QStringLiteral("profiles"));
    s.remove(QStringLiteral("profiles"));
    s.beginWriteArray(QStringLiteral("profiles"));
    for (int i = 0; i < profiles.size(); ++i) {
        const ConnectionProfile& p = profiles[i];
        s.setArrayIndex(i);
        s.setValue(QStringLiteral("name"), p.name);
        s.setValue(QStringLiteral("host"), p.host);
        s.setValue(QStringLiteral("httpPort"), p.httpPort);
        s.setValue(QStringLiteral("httpsPort"), p.httpsPort);
        s.setValue(QStringLiteral("sshPort"), p.sshPort);
        s.setValue(QStringLiteral("useWebQuery"), p.useWebQuery);
        s.setValue(QStringLiteral("useSsh"), p.useSsh);
        s.setValue(QStringLiteral("apiKey"),
                   SecretProtect::protect(p.apiKey));
        s.setValue(QStringLiteral("sshUser"), p.sshUser);
        s.setValue(QStringLiteral("sshPassword"),
                   SecretProtect::protect(p.sshPassword));
    }
    s.endArray();
    s.sync();
    bool ok = s.status() == QSettings::NoError;
#ifndef Q_OS_WIN
    ok = ok && QFile::setPermissions(s.fileName(),
                                     QFile::ReadOwner | QFile::WriteOwner);
#endif
    return ok;
}
