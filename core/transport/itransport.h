#pragma once

#include "../query/command.h"
#include "../query/queryresult.h"
#include <QObject>

// Abstraktion über WebQuery (HTTP) und SSH-Query (Spec-Query §6.1).
// UI und Commands kennen nur dieses Interface.
class ITransport : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;

    virtual bool open() = 0;
    virtual void close() = 0;
    virtual bool isOpen() const = 0;

    // Synchroner Basisfall. Non-blocking Bedienung erfolgt über
    // TransportWorker (eigener QThread), siehe transportworker.h.
    virtual QueryResult send(const Command& cmd) = 0;

signals:
    // Unaufgeforderte Server-Meldungen (nur SshTransport: notify*-Events).
    void notifyLine(const QString& line);
    void linkError(const QString& msg);
};
