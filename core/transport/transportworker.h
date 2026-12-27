#pragma once

#include "itransport.h"
#include <QThread>
#include <atomic>
#include <functional>

// Runs an ITransport synchronously in its own QThread —
// UI stays non-blocking: submit() queues, results arrive as signals.
// Transport object is created IN the worker thread (factory), so
// QProcess/QNAM thread affinity is honored.
class TransportWorker : public QObject {
    Q_OBJECT
public:
    explicit TransportWorker(std::function<ITransport*()> factory,
                             QObject* parent = nullptr);
    ~TransportWorker() override;

    void start();   // Thread hochfahren + Transport open() → opened(ok)
    void stop();    // close() + Thread beenden

    // Queue command async; result via resultReady(id, …).
    qint64 submit(const Command& cmd);
    bool isOpen() const { return m_open; }

signals:
    void opened(bool ok);
    void resultReady(qint64 id, const QueryResult& result);
    void notifyLine(const QString& line);
    void linkError(const QString& msg);
    void closed();

private:
    class Runner;
    QThread m_thread;
    Runner* m_runner = nullptr;
    std::function<ITransport*()> m_factory;
    std::atomic<qint64> m_next{1};
    std::atomic<bool> m_open{false};
};
