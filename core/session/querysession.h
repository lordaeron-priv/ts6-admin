#pragma once

#include "connectionprofile.h"
#include "../transport/transportworker.h"
#include "../query/commandregistry.h"

#include <QHash>
#include <QTimer>
#include <functional>

// Session-Fassade für die UI: besitzt TransportWorker, führt den
// Connect-Ablauf aus und bündelt die High-Level-Lade-Sequenzen.
// Läuft komplett im UI-Thread; die eigentliche Arbeit macht der
// Worker-Thread (blocking send dort, Callbacks hier).
class QuerySession : public QObject {
    Q_OBJECT
public:
    explicit QuerySession(QObject* parent = nullptr);
    ~QuerySession() override;

    void connectProfile(const ConnectionProfile& p);
    void disconnect();

    // Async-Exec; cb läuft im UI-Thread. Rückgabe = Request-Id.
    qint64 exec(const Command& c,
                std::function<void(const QueryResult&)> cb = {});

    void loadServerList();   // → serversLoaded
    void selectServer(int sid);  // use (SSH) + reload + Events
    void reloadServerData();     // channellist/clientlist/serverinfo
    void registerEvents();       // servernotifyregister (nur SSH)

    int currentSid() const { return m_sid; }
    bool isSsh() const { return m_isSsh; }
    QString host() const { return m_profile.host; }
    bool isOpen() const;

signals:
    void opened(bool ok);
    void serversLoaded(const QList<QVariantMap>& rows);
    void channelsLoaded(int sid, const QList<QVariantMap>& rows);
    void clientsLoaded(int sid, const QList<QVariantMap>& rows);
    void serverInfoLoaded(int sid, const QVariantMap& row);
    void notifyEvent(const QString& line);
    void resultReady(qint64 id, const QueryResult& r); // Konsole
    // Hintergrund-Befehl (reloadServerData & Co.) schlug fehl —
    // UI zeigt ihn statt ihn still zu verschlucken.
    void commandFailed(const QString& name, int code, const QString& msg);
    void linkError(const QString& msg);
    void closed();
    // Ergebnis-Callback dauerte >100 ms im UI-Thread (Diagnose:
    // „keine Rückmeldung" durch teure Widget-Fills)
    void slowCallback(const QString& name, qint64 ms);

private:
    void onResult(qint64 id, const QueryResult& r);

    TransportWorker* m_worker = nullptr;
    ConnectionProfile m_profile;
    QHash<qint64, std::function<void(const QueryResult&)>> m_pending;
    QHash<qint64, QString> m_pendingName; // id → Befehlsname (Diag)
    int m_sid = 0;
    bool m_isSsh = false;
    bool m_autoRebound = false; // 1024 → einmaliger Rebind, kein Loop
    QTimer* m_keepAlive = nullptr; // SSH: haelt NAT+Session offen
};
