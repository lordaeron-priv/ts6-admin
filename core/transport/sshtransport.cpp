#include "sshtransport.h"

#include <QDir>
#include <QRegularExpression>
#include <QStandardPaths>

// Frame-Ende im ServerQuery-Protokoll: "error id=<n> msg=<text> [...]"
static const QRegularExpression kErrorLine(
    QStringLiteral("^error id=(\\d+) msg=([^\\s]+)(?:\\s+(.*))?$"));

SshTransport::SshTransport(QString host, quint16 port, QString user,
                           QString password, QObject* parent)
    : ITransport(parent), m_host(std::move(host)), m_port(port),
      m_user(std::move(user)), m_password(std::move(password)) {
    m_proc.setProgram(QStringLiteral("ssh"));
    m_proc.setArguments({
        QStringLiteral("-o"), QStringLiteral("StrictHostKeyChecking=accept-new"),
        // kein LogLevel=ERROR: „Permission denied"/„retry in …s" landen
        // sonst nie auf stderr — genau die brauchen wir fürs Fehlerbild.
        QStringLiteral("-o"), QStringLiteral("NumberOfPasswordPrompts=1"),
        QStringLiteral("-o"), QStringLiteral("BatchMode=no"),
        QStringLiteral("-p"), QString::number(m_port),
        m_user + QLatin1Char('@') + m_host
    });

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (!m_password.isEmpty()) {
        env.insert(QStringLiteral("SSH_ASKPASS_REQUIRE"), QStringLiteral("force"));
        env.insert(QStringLiteral("DISPLAY"), QStringLiteral(":0"));
    }
    m_proc.setProcessEnvironment(env);

    // Unerwarteter Prozess-Tod (Idle-Timeout, Server-Kick, Netz weg):
    // sonst merkt es keiner bis zum naechsten send() (-5).
    QObject::connect(&m_proc, &QProcess::finished, this, [this] {
        if (m_open) {
            m_open = false;
            emit linkError(QStringLiteral(
                "connection lost (ssh process exited) — reconnect"));
        }
    });
}

SshTransport::~SshTransport() {
    // Kein close()/send("quit") hier: laeuft der Dtor im GUI-Thread
    // (nach Thread-Terminate), wuerde send() bis zu 15 s in
    // waitForReadyRead blockieren → Fenster „keine Rueckmeldung".
    if (m_proc.state() != QProcess::NotRunning) {
        m_proc.kill();
        m_proc.waitForFinished(500); // kurz genug fuer GUI-Kontext
    }
}

QString SshTransport::askpassPath(const QString& password) {
    // Minimal-Helfer, der das Passwort auf stdout schreibt. Wird nach open()
    // sofort wieder geloescht (Inhalt = Klartext-Passwort -> kurzlebig halten).
#ifdef Q_OS_WIN
    const QString name = QStringLiteral("ts6admin_askpass.cmd");
    // cmd.exe-Escaping: erst ^ (eigene Escapes wuerden sonst verdoppelt),
    // dann %, dann Metazeichen — sonst zerbricht das echo oder & haengt
    // gar ein zweites Kommando an.
    QString esc = password;
    esc.replace(QLatin1Char('^'), QStringLiteral("^^"))
        .replace(QLatin1Char('%'), QStringLiteral("%%"))
        .replace(QLatin1Char('&'), QStringLiteral("^&"))
        .replace(QLatin1Char('|'), QStringLiteral("^|"))
        .replace(QLatin1Char('<'), QStringLiteral("^<"))
        .replace(QLatin1Char('>'), QStringLiteral("^>"))
        .replace(QLatin1Char('('), QStringLiteral("^("))
        .replace(QLatin1Char(')'), QStringLiteral("^)"))
        .replace(QLatin1Char('"'), QStringLiteral("^\""));
    const QString body = QStringLiteral("@echo(%1\r\n").arg(esc);
#else
    const QString name = QStringLiteral("ts6admin_askpass.sh");
    QString esc = password;
    esc.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    const QString body =
        QStringLiteral("#!/bin/sh\necho '%1'\n").arg(esc);
#endif
    const QString dir =
        QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString path = QDir(dir).filePath(name);
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        f.write(body.toUtf8());
        f.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        return path;
    }
    return {};
}

bool SshTransport::open() {
    if (m_open)
        return true;

    if (!m_password.isEmpty()) {
        m_askpassFile = askpassPath(m_password);
        if (m_askpassFile.isEmpty()) {
            emit linkError(QStringLiteral("askpass helper could not be created"));
            return false;
        }
        QProcessEnvironment env = m_proc.processEnvironment();
        env.insert(QStringLiteral("SSH_ASKPASS"), m_askpassFile);
        m_proc.setProcessEnvironment(env);
    }

    m_proc.start();
    if (!m_proc.waitForStarted(10000)) {
        emit linkError(QStringLiteral("ssh process failed to start"));
        if (!m_askpassFile.isEmpty()) { // Klartext-Pw nicht liegen lassen
            QFile::remove(m_askpassFile);
            m_askpassFile.clear();
        }
        return false;
    }

    // Banner + Handshake: "version" als erster Frame — beweist, dass
    // Auth+Channel stehen (Passwort via askpass schon verbraucht).
    QueryResult r = send(Command("version"));
    m_open = r.ok();
    if (!m_open)
        emit linkError(QStringLiteral("ssh handshake failed: %1").arg(r.message));

    if (!m_askpassFile.isEmpty()) {
        QFile::remove(m_askpassFile);
        m_askpassFile.clear();
    }
    return m_open;
}

void SshTransport::close() {
    const bool wasOpen = m_open;
    m_open = false; // vor Kill: sonst meldet finished() einen Verbindungsverlust
    if (m_proc.state() != QProcess::NotRunning) {
        if (wasOpen)
            send(Command("quit"));
        m_proc.kill();
        m_proc.waitForFinished(3000);
    }
}

bool SshTransport::isOpen() const {
    return m_open && m_proc.state() == QProcess::Running;
}

// ServerQuery-Escaping (Spec-Query §3)
QString SshTransport::escape(const QString& raw) {
    QString s = raw;
    s.replace('\\', "\\\\").replace('/', "\\/").replace(' ', "\\s")
        .replace('|', "\\p").replace('\n', "\\n").replace('\r', "\\r")
        .replace('\t', "\\t").replace(QChar(11), "\\v")
        .replace(QChar(7), "\\a").replace(QChar(8), "\\b")
        .replace(QChar(12), "\\f");
    return s;
}

QString SshTransport::unescape(const QString& esc) {
    QString out;
    out.reserve(esc.size());
    for (int i = 0; i < esc.size(); ++i) {
        if (esc[i] == '\\' && i + 1 < esc.size()) {
            const QChar c = esc[++i];
            if (c == 's') out += ' ';
            else if (c == 'p') out += '|';
            else if (c == 'n') out += '\n';
            else if (c == 'r') out += '\r';
            else if (c == 't') out += '\t';
            else if (c == 'v') out += QChar(11);
            else if (c == 'a') out += QChar(7);
            else if (c == 'b') out += QChar(8);
            else if (c == 'f') out += QChar(12);
            else out += c; // \\, \/ und unbekannte -> wörtlich
        } else {
            out += esc[i];
        }
    }
    return out;
}

QString SshTransport::serialize(const Command& cmd) const {
    QString line = cmd.name;
    for (const auto& item : cmd.params.queryItems()) {
        line += QLatin1Char(' ');
        if (item.first.isEmpty()) {
            // Positions-Argument (z.B. serversnapshotdeploy <data>)
            line += escape(item.second);
            continue;
        }
        line += item.first; // Optionen kommen mit führendem '-'
        if (!item.second.isEmpty())
            line += QLatin1Char('=') + escape(item.second);
    }
    for (const QString& t : cmd.rawArgs)
        line += QLatin1Char(' ') + t; // schon server-formatiert
    return line;
}

QVariantMap SshTransport::parseRow(const QString& rowLine) {
    QVariantMap row;
    for (const QString& token : rowLine.split(' ', Qt::SkipEmptyParts)) {
        const int eq = token.indexOf('=');
        if (eq < 0)
            row.insert(token, QVariant{});
        else
            row.insert(unescape(token.left(eq)), unescape(token.mid(eq + 1)));
    }
    return row;
}

QueryResult SshTransport::send(const Command& cmd) {
    QueryResult r;
    if (m_proc.state() != QProcess::Running) {
        m_open = false; // Link tot → close() skippt das „quit"
        r.code = -5;
        r.message = QStringLiteral("connection lost — reconnect");
        return r;
    }

    const QString line = serialize(cmd);
    m_proc.write(line.toUtf8() + '\n');

    // Antwort einlesen bis "error id="; "notify*"-Zeilen = Server-Events,
    // werden als Signal durchgereicht statt als Rows.
    while (true) {
        if (m_buf.contains(QLatin1Char('\n'))) {
            int nl = m_buf.indexOf(QLatin1Char('\n'));
            const QString l = m_buf.left(nl).trimmed();
            m_buf.remove(0, nl + 1);
            if (l.isEmpty())
                continue;
            if (l.startsWith(QStringLiteral("notify"))) {
                emit notifyLine(l);
                continue;
            }
            const auto m = kErrorLine.match(l);
            if (m.hasMatch()) {
                r.code = m.captured(1).toInt();
                r.message = unescape(m.captured(2));
                if (!m.captured(3).isEmpty())
                    r.extraMessage = unescape(m.captured(3));
                break;
            }
            for (const QString& rowLine : l.split('|'))
                r.rows.append(parseRow(rowLine));
            continue;
        }
        if (!m_proc.waitForReadyRead(15000)) {
            r.code = -6;
            m_open = false; // 15 s keine Antwort → Link als tot markieren
            // Diagnose aus stderr anhängen (Permission denied / Ban /
            // Prozess-Exit) — sonst bleibt nur ein nichtssagender Timeout.
            QString err =
                QString::fromUtf8(m_proc.readAllStandardError()).trimmed();
            if (const int nl = err.lastIndexOf(QLatin1Char('\n')); nl >= 0)
                err = err.mid(nl + 1);
            r.message = m_proc.state() == QProcess::Running
                            ? QStringLiteral("ssh read timeout on: %1")
                                  .arg(line)
                            : QStringLiteral("ssh exited on: %1").arg(line);
            if (!err.isEmpty())
                r.message += QStringLiteral(" — %1").arg(err);
            return r;
        }
        m_buf += QString::fromUtf8(m_proc.readAllStandardOutput());
    }
    return r;
}

bool SshTransport::login(const QString& user, const QString& password) {
    QueryResult r = send(Command("login")
                             .param("client_login_name", user)
                             .param("client_login_password", password));
    return r.ok();
}

bool SshTransport::use(int sid) {
    QueryResult r = send(Command("use").param("sid", QString::number(sid)));
    if (r.ok())
        m_sid = sid;
    return r.ok();
}
