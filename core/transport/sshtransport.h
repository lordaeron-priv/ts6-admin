#pragma once

#include "itransport.h"

// SSH-Query-Transport (libssh): persistente Session, klassisches
// Text-Protokoll mit Escaping (Spec-Query §3). Einziger Weg für
// Live-Events (servernotifyregister), ft* und Batched Ops.
// TODO Phase 1b: libssh-Anbindung, Escaping, Event-Reader-Thread.
class SshTransport : public ITransport {
    Q_OBJECT
public:
    SshTransport(QString host, quint16 port, QString user, QString password,
                 QObject* parent = nullptr);

    bool open() override;
    void close() override;
    bool isOpen() const override;
    QueryResult send(const Command& cmd) override;

private:
    QString m_host, m_user, m_password;
    quint16 m_port;
    bool m_open = false;
};
