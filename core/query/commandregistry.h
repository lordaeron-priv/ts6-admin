#pragma once

#include <QHash>
#include <QList>
#include <QString>

// Maschinenlesbare Metadaten eines ServerQuery-Kommandos — geparst aus
// serverquerydocs/*.txt (im TS6-Release mitgeliefert, 148 Einträge).
// Treibt Autocomplete + Parameter-Hilfe in der Query-Konsole und
// das Feature-Mapping (Spec-Features §3.3).
struct CommandInfo {
    QString name;
    QString usage;                 // "Usage:"-Zeile(n), roh
    QStringList permissions;       // benötigte Rechte (kann leer sein)
    QString description;
    QStringList parameters;        // Parameterzeilen, roh
    QString example;
    // Ableitung (heuristisch, nicht garantiert):
    bool webquery = true;          // false für ft*, help, login, quit,
                                   // servernotify*, use, client*servergroup
};

class CommandRegistry {
public:
    // Lädt ein Verzeichnis serverquerydocs/*.txt. Gibt Anzahl geladener
    // Kommandos zurück (-1 bei unlesbarem Pfad).
    int loadFromDir(const QString& dirPath);

    const CommandInfo* find(const QString& name) const;
    QStringList names() const { return m_cmds.keys(); }
    int count() const { return m_cmds.size(); }

    // WebQuery-Verbotliste (Spec-Query §2) — statisch, weil die Doku
    // es nicht auszeichnet.
    static const QSet<QString>& webqueryBlocked();

private:
    QHash<QString, CommandInfo> m_cmds;
};
