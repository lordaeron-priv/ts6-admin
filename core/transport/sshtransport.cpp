#include "sshtransport.h"

SshTransport::SshTransport(QString host, quint16 port, QString user,
                           QString password, QObject* parent)
    : ITransport(parent), m_host(std::move(host)), m_port(port),
      m_user(std::move(user)), m_password(std::move(password)) {}

bool SshTransport::open() {
    // TODO Phase 1b: libssh session + channel öffnen, Banner ("TS3") lesen.
    return false;
}

void SshTransport::close() { m_open = false; }
bool SshTransport::isOpen() const { return m_open; }

QueryResult SshTransport::send(const Command&) {
    QueryResult r;
    r.code = -4;
    r.message = QStringLiteral("ssh transport not implemented yet");
    return r;
}
