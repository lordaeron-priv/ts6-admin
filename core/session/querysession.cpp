#include "querysession.h"

#include "../transport/sshtransport.h"
#include "../transport/webquerytransport.h"

QuerySession::QuerySession(QObject* parent) : QObject(parent) {}

QuerySession::~QuerySession() { disconnect(); }

void QuerySession::connectProfile(const ConnectionProfile& p) {
    disconnect();
    m_profile = p;
    m_isSsh = p.useSsh;
    m_sid = 0;

    m_worker = new TransportWorker(
        [p]() -> ITransport* {
            if (p.useSsh)
                return new SshTransport(p.host, p.sshPort, p.sshUser,
                                        p.sshPassword);
            const QUrl url(QStringLiteral("http://%1:%2")
                               .arg(p.host)
                               .arg(p.httpPort));
            return new WebQueryTransport(url, p.apiKey);
        },
        this);

    connect(m_worker, &TransportWorker::resultReady, this,
            &QuerySession::onResult);
    connect(m_worker, &TransportWorker::notifyLine, this,
            &QuerySession::notifyEvent);
    connect(m_worker, &TransportWorker::linkError, this,
            &QuerySession::linkError);
    connect(m_worker, &TransportWorker::opened, this, [this](bool ok) {
        emit opened(ok);
        if (ok) {
            loadServerList();
            // Keepalive: TS kickt idle Query-Clients, NATs verlieren
            // die Route — ein billiges „version" alle 60 s haelt die
            // SSH-Session offen und erkennt den Tod frueh.
            if (m_isSsh && !m_keepAlive) {
                m_keepAlive = new QTimer(this);
                m_keepAlive->setInterval(60000);
                connect(m_keepAlive, &QTimer::timeout, this, [this] {
                    exec(Command(QStringLiteral("version")),
                         [this](const QueryResult& r) {
                             if (!r.ok() && (r.code == -5 || r.code == -6))
                                 emit linkError(
                                     QStringLiteral(
                                         "connection lost — reconnect"));
                         });
                });
                m_keepAlive->start();
            }
        }
    });
    m_worker->start();
}

void QuerySession::disconnect() {
    if (m_keepAlive) {
        m_keepAlive->stop();
        m_keepAlive->deleteLater();
        m_keepAlive = nullptr;
    }
    if (!m_worker)
        return;
    m_worker->stop();
    m_worker->deleteLater();
    m_worker = nullptr;
    // Pending-Callbacks nicht still verwerfen: Fehler-Result je offenem
    // Request, sonst kleben „remaining"-Zaehler in Widgets — z.B. war
    // der Perms-Tab nach Reconnect mitten im Load dauerhaft tot.
    const auto pending = m_pending;
    m_pending.clear();
    QueryResult dead;
    dead.code = -9;
    dead.message = QStringLiteral("connection closed");
    for (const auto& cb : pending)
        if (cb)
            cb(dead);
    m_sid = 0;
    emit closed();
}

qint64 QuerySession::exec(const Command& c,
                          std::function<void(const QueryResult&)> cb) {
    if (!m_worker) {
        QueryResult r;
        r.code = -10;
        r.message = QStringLiteral("not connected");
        if (cb)
            cb(r);
        return -1;
    }
    const qint64 id = m_worker->submit(c);
    if (id < 0) { // Worker im Stop → Callback sofort mit Fehler bedienen
        QueryResult r;
        r.code = -10;
        r.message = QStringLiteral("not connected");
        if (cb)
            cb(r);
        return -1;
    }
    if (cb)
        m_pending.insert(id, std::move(cb));
    return id;
}

void QuerySession::onResult(qint64 id, const QueryResult& r) {
    const auto cb = m_pending.take(id);
    if (cb)
        cb(r);
    emit resultReady(id, r);
    // error 1024 invalid serverID → vServer-Bindung weg (Snapshot-Deploy,
    // Neustart). Einmalig neu binden; Sperre via m_autoRebound, die erst
    // bei wieder fließenden Daten zurückgesetzt wird → kein Rebind-Loop.
    if (r.code == 1024 && m_isSsh && m_sid > 0 && !m_autoRebound) {
        m_autoRebound = true;
        selectServer(m_sid);
    }
}

void QuerySession::loadServerList() {
    exec(Command(QStringLiteral("serverlist")),
         [this](const QueryResult& r) {
             if (r.ok())
                 emit serversLoaded(r.rows);
         });
}

void QuerySession::selectServer(int sid) {
    m_sid = sid;
    if (m_isSsh) {
        exec(Command(QStringLiteral("use"))
                 .param(QStringLiteral("sid"), QString::number(sid)),
             [this](const QueryResult& r) {
                 if (r.ok()) {
                     registerEvents();
                     reloadServerData();
                 }
             });
    } else {
        reloadServerData();
    }
}

void QuerySession::reloadServerData() {
    if (!m_sid)
        return;
    const int sid = m_sid;
    exec(Command(QStringLiteral("channellist"), sid)
             .flag(QStringLiteral("-topic"))
             .flag(QStringLiteral("-flags"))
             .flag(QStringLiteral("-voice"))
             .flag(QStringLiteral("-limits"))
             .flag(QStringLiteral("-icon")),
         [this, sid](const QueryResult& r) {
             if (r.ok()) {
                 m_autoRebound = false; // Bindung lebt wieder
                 emit channelsLoaded(sid, r.rows);
             } else {
                 emit commandFailed(QStringLiteral("channellist"), r.code,
                                    r.message);
             }
         });
    exec(Command(QStringLiteral("clientlist"), sid)
             .flag(QStringLiteral("-uid"))
             .flag(QStringLiteral("-away"))
             .flag(QStringLiteral("-voice"))
             .flag(QStringLiteral("-groups"))
             .flag(QStringLiteral("-icon"))
             .flag(QStringLiteral("-country")),
         [this, sid](const QueryResult& r) {
             if (r.ok())
                 emit clientsLoaded(sid, r.rows);
             else
                 emit commandFailed(QStringLiteral("clientlist"), r.code,
                                    r.message);
         });
    exec(Command(QStringLiteral("serverinfo"), sid),
         [this, sid](const QueryResult& r) {
             if (r.ok() && !r.rows.isEmpty())
                 emit serverInfoLoaded(sid, r.rows.first());
             else if (!r.ok())
                 emit commandFailed(QStringLiteral("serverinfo"), r.code,
                                    r.message);
         });
}

void QuerySession::registerEvents() {
    if (!m_isSsh)
        return;
    for (const char* ev : {"channel", "server", "textchannel"})
        exec(Command(QStringLiteral("servernotifyregister"))
                 .param(QStringLiteral("event"),
                        QString::fromLatin1(ev)));
}

bool QuerySession::isOpen() const { return m_worker && m_worker->isOpen(); }
