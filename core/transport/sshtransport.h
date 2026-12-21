#pragma once

#include "itransport.h"
#include <QProcess>

// SSH-Query-Transport via OpenSSH-Client (ssh.exe / ssh).
// Persistenter Prozess = echte Session: login, use, servernotifyregister,
// ft*, batched Befehle (| -Listen) — alles, was WebQuery nicht kann.
// Passwort-Auth via SSH_ASKPASS_REQUIRE=force + temporaerem Askpass-Helfer.
// Spaeter austauschbar gegen libssh-Impl (ITransport bleibt gleich).
class SshTransport : public ITransport {
    Q_OBJECT
public:
    SshTransport(QString host, quint16 port, QString user, QString password,
                 QObject* parent = nullptr);
    ~SshTransport() override;

    bool open() override;
    void close() override;
    bool isOpen() const override;
    QueryResult send(const Command& cmd) override;

    // Session-State
    bool login(const QString& user, const QString& password);
    bool use(int sid);
    int currentSid() const { return m_sid; }

private:
    static QString escape(const QString& raw);
    static QString unescape(const QString& esc);
    static QVariantMap parseRow(const QString& rowLine);
    QString serialize(const Command& cmd) const;
    QString askpassPath(const QString& password);

    QString m_host, m_user, m_password;
    quint16 m_port;
    bool m_open = false;
    int m_sid = 0;

    QProcess m_proc;
    QString m_buf;              // Lese-Puffer bis Frame-Ende
    QString m_askpassFile;      // temp Askpass-Datei (wird nach open() geloescht)
};
