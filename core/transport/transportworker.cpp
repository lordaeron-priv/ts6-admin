#include "transportworker.h"

#include <QMetaObject>

// Lebt im Worker-Thread; besitzt den Transport.
class TransportWorker::Runner : public QObject {
    Q_OBJECT
public:
    ITransport* t = nullptr;
    ~Runner() override {
        // Fallback, wenn shutdown() nie lief (Thread terminier): nur
        // delete, kein close() — ~QProcess killt den Child-Prozess.
        delete t;
    }

signals:
    void innerResult(qint64 id, const QueryResult& r);
    void innerNotify(const QString& line);
    void innerError(const QString& msg);
    void innerOpened(bool ok);

public slots:
    void boot(const std::function<ITransport*()>& factory) {
        t = factory();
        QObject::connect(t, &ITransport::notifyLine, this, &Runner::innerNotify);
        QObject::connect(t, &ITransport::linkError, this, &Runner::innerError);
        emit innerOpened(t->open());
    }
    void run(qint64 id, const Command& c) {
        emit innerResult(id, t ? t->send(c) : QueryResult{});
    }
    void shutdown() {
        if (t) {
            t->close();
            delete t;
            t = nullptr;
        }
    }
};

TransportWorker::TransportWorker(std::function<ITransport*()> factory,
                                 QObject* parent)
    : QObject(parent), m_factory(std::move(factory)) {}

TransportWorker::~TransportWorker() { stop(); }

void TransportWorker::start() {
    if (m_runner)
        return;
    m_runner = new Runner;
    m_runner->moveToThread(&m_thread);
    QObject::connect(m_runner, &Runner::innerResult, this, &TransportWorker::resultReady);
    QObject::connect(m_runner, &Runner::innerNotify, this, &TransportWorker::notifyLine);
    QObject::connect(m_runner, &Runner::innerError, this, &TransportWorker::linkError);
    QObject::connect(m_runner, &Runner::innerOpened, this, [this](bool ok) {
        m_open = ok;
        emit opened(ok);
    });
    m_thread.start();
    QMetaObject::invokeMethod(m_runner, [this] { m_runner->boot(m_factory); },
                              Qt::QueuedConnection);
}

void TransportWorker::stop() {
    if (!m_runner)
        return;
    // Kein BlockingQueuedConnection: hängt der Worker in send()
    // (waitForReadyRead bis 15 s), fror die GUI ein. Stattdessen
    // queue'n + kurz warten — danach hart terminieren. Budget so
    // gewählt, dass der GUI-Thread insgesamt <5 s steht (sonst
    // meldet Windows „keine Rückmeldung").
    QMetaObject::invokeMethod(m_runner, "shutdown", Qt::QueuedConnection);
    m_thread.quit();
    if (!m_thread.wait(500)) {
        m_thread.terminate();
        m_thread.wait(1500);
    }
    delete m_runner; // ~Runner räumt den Transport ab
    m_runner = nullptr;
    m_open = false;
    emit closed();
}

qint64 TransportWorker::submit(const Command& cmd) {
    if (!m_runner)
        return -1; // Worker stoppt gerade → Anfrage geht sonst verloren
    const qint64 id = m_next++;
    QMetaObject::invokeMethod(m_runner,
                              [this, id, cmd] { m_runner->run(id, cmd); },
                              Qt::QueuedConnection);
    return id;
}

#include "transportworker.moc"
