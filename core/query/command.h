#pragma once

#include <QString>
#include <QUrlQuery>

// A ServerQuery command: name + optional virtual-server id + parameters.
// Parameters are serialized transport-side — WebQuery URL-encoded
// (Spec-Query §2: JSON body broken on beta15.1), SSH escaped (§3).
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
    // Positional argument without key= (e.g. serversnapshotdeploy <data>) —
    // only sensible via SSH; WebQuery cannot express positionals.
    Command& arg(const QString& value) {
        params.addQueryItem(QString(), value);
        return *this;
    }
    // Raw token(s) are appended unescaped — for already
    // server-formatted payloads like "version=3 data=…" (snapshot).
    QStringList rawArgs;
    Command& raw(const QString& token) {
        rawArgs << token;
        return *this;
    }
};
