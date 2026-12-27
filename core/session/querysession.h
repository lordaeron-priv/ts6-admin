#pragma once

#include "connectionprofile.h"
#include "../transport/transportworker.h"
#include "../query/commandregistry.h"

#include <QHash>
#include <QTimer>
#include <functional>

// Session facade for the UI: owns TransportWorker, runs the
// connect sequence and bundles the high-level load sequences.
// Runs entirely on the UI thread; the actual work is done by the
// worker thread (blocking send there, callbacks here).
class QuerySession : public QObject {
    Q_OBJECT
public:
    explicit QuerySession(QObject* parent = nullptr);
    ~QuerySession() override;

    void connectProfile(const ConnectionProfile& p);
    void disconnect();

    // Async exec; cb runs on the UI thread. Returns request id.
    qint64 exec(const Command& c,
                std::function<void(const QueryResult&)> cb = {});

    void loadServerList();   // → serversLoaded
    void selectServer(int sid);  // use (SSH) + reload + Events
    void reloadServerData();     // channellist/clientlist/serverinfo
    void registerEvents();       // servernotifyregister (SSH only)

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
    // Background command (reloadServerData & co.) failed —
    // UI shows it instead of silently swallowing it.
    void commandFailed(const QString& name, int code, const QString& msg);
    void linkError(const QString& msg);
    void closed();

private:
    void onResult(qint64 id, const QueryResult& r);

    TransportWorker* m_worker = nullptr;
    ConnectionProfile m_profile;
    QHash<qint64, std::function<void(const QueryResult&)>> m_pending;
    int m_sid = 0;
    bool m_isSsh = false;
    bool m_autoRebound = false; // 1024 -> one-time rebind, no loop
    QTimer* m_keepAlive = nullptr; // SSH: haelt NAT+Session offen
};
