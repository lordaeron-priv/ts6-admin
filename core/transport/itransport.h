#pragma once

#include "../query/command.h"
#include "../query/queryresult.h"
#include <QObject>

// Abstraction over WebQuery (HTTP) and SSH query (Spec-Query §6.1).
// UI and commands know only this interface.
class ITransport : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    virtual bool open() = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;

    // Synchronous base case. Non-blocking operation via
    // TransportWorker (own QThread), see transportworker.h.
    virtual QueryResult send(const Command& cmd) = 0;

signals:
    // Unsolicited server messages (SshTransport only: notify* events).
    void notifyLine(const QString& line);
    void linkError(const QString& msg);
};
