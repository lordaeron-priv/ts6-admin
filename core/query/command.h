#pragma once

#include <QString>
#include <QUrlQuery>

// Ein ServerQuery-Befehl: Name + optionale Virtual-Server-Id + Parameter.
// Parameter werden transport-seitig serialisiert — WebQuery URL-encoded
// (Spec-Query §2: JSON-Body auf beta15.1 defekt), SSH escaped (§3).
struct Command {
    QString name;
    int sid = 0;                 // 0 = Instance-Scope
    QUrlQuery params;            // key=value; leere value = Flag-Option (-topic)

    Command(QString cmdName = {}, int serverId = 0)
        : name(std::move(cmdName)), sid(serverId) {}

    Command& param(const QString& key, const QString& value = {}) {
        params.addQueryItem(key, value);
        return *this;
    }
    Command& flag(const QString& opt) {
        params.addQueryItem(opt.startsWith('-') ? opt : QString('-' + opt), {});
        return *this;
    }
    // Positions-Argument ohne key= (z.B. serversnapshotdeploy <data>) —
    // nur SSH sinnvoll; WebQuery kann keine Positionals abbilden.
    Command& arg(const QString& value) {
        params.addQueryItem(QString(), value);
        return *this;
    }
    // Roh-Token(s) werden unescapet angehängt — für schon
    // server-formatierte Payloads wie „version=3 data=…" (Snapshot).
    QStringList rawArgs;
    Command& raw(const QString& token) {
        rawArgs << token;
        return *this;
    }
};
