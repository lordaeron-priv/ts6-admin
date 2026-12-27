#pragma once

#include <QHash>
#include <QList>
#include <QString>

// Machine-readable metadata of a ServerQuery command — parsed from
// serverquerydocs/*.txt (shipped with the TS6 release, 148 entries).
// Drives autocomplete + parameter help in the query console and
// the feature mapping (Spec-Features §3.3).
struct CommandInfo {
    QString name;
    QString usage;                 // "Usage:"-Zeile(n), roh
    QStringList permissions;       // required permissions (may be empty)
    QString description;
    QStringList parameters;        // Parameterzeilen, roh
    QString example;
    // Derivation (heuristic, not guaranteed):
    bool webquery = true;          // false for ft*, help, login, quit,
                                   // servernotify*, use, client*servergroup
};

class CommandRegistry {
public:
    // Loads a serverquerydocs/*.txt directory. Returns the number of
    // commands loaded (-1 on unreadable path).
    int loadFromDir(const QString& dirPath);

    const CommandInfo* find(const QString& name) const;
    QStringList names() const { return m_cmds.keys(); }
    int count() const { return m_cmds.size(); }

    // WebQuery denylist (Spec-Query §2) — static, because the docs
    // don't mark it.
    static const QSet<QString>& webqueryBlocked();

private:
    QHash<QString, CommandInfo> m_cmds;
};
