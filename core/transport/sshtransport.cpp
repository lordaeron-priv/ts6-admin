#include "sshtransport.h"

#include <QDir>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryFile>

// Frame end in the ServerQuery protocol: "error id=<n> msg=<text> [...]"
static const QRegularExpression kErrorLine(
    QStringLiteral("^error id=(\\d+) msg=([^\\s]+)(?:\\s+(.*))?$"));

static QString defaultKnownHostsFile() {
    QString base = QStandardPaths::writableLocation(
        QStandardPaths::GenericConfigLocation);
    if (base.isEmpty())
        base = QDir::home().filePath(QStringLiteral(".config"));
    const QString dir = QDir(base).filePath(QStringLiteral("ts6admin"));
    QDir().mkpath(dir);
    return QDir(dir).filePath(QStringLiteral("ssh_known_hosts"));
}

SshTransport::SshTransport(QString host, quint16 port, QString user,
                           QString password, QString knownHostsFile,
                           QObject* parent)
    : ITransport(parent), m_host(std::move(host)), m_port(port),
      m_user(std::move(user)), m_password(std::move(password)) {
    m_proc.setProgram(QStringLiteral("ssh"));
    QStringList args{
        QStringLiteral("-o"), QStringLiteral("StrictHostKeyChecking=accept-new"),
        // no LogLevel=ERROR: "Permission denied"/"retry in …s" would
        // never reach stderr — exactly what we need for the error picture.
        QStringLiteral("-o"), QStringLiteral("NumberOfPasswordPrompts=1"),
        QStringLiteral("-o"), QStringLiteral("BatchMode=no"),
    };

    const QString effectiveKnownHosts = knownHostsFile.isEmpty()
                                            ? defaultKnownHostsFile()
                                            : knownHostsFile;
    if (!effectiveKnownHosts.isEmpty())
        args << QStringLiteral("-o")
             << QStringLiteral("UserKnownHostsFile=%1").arg(effectiveKnownHosts);

    args << QStringLiteral("-p") << QString::number(m_port)
         << m_user + QLatin1Char('@') + m_host;
    m_proc.setArguments(args);

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (!m_password.isEmpty()) {
        env.insert(QStringLiteral("SSH_ASKPASS_REQUIRE"), QStringLiteral("force"));
        env.insert(QStringLiteral("DISPLAY"), QStringLiteral(":0"));
    }
    m_proc.setProcessEnvironment(env);

    // Unexpected process death (idle timeout, server kick, net down):
    // otherwise nobody notices until the next send() (-5).
    QObject::connect(&m_proc, &QProcess::finished, this, [this] {
        if (m_open) {
            m_open = false;
            emit linkError(QStringLiteral(
                "connection lost (ssh process exited) — reconnect"));
        }
    });
}

SshTransport::~SshTransport() {
    // No close()/send("quit") here: if the dtor runs on the GUI thread
    // (after thread terminate), send() would block up to 15 s in
    // waitForReadyRead -> window "not responding".
    if (m_proc.state() != QProcess::NotRunning) {
        m_proc.kill();
        m_proc.waitForFinished(500); // short enough for GUI context
    }
}

QString SshTransport::writeAskpass(const QString& password) {
    // Minimal helper that writes the password to stdout. Deleted right
    // after open() (content = plaintext password -> keep it short-lived).
#ifdef Q_OS_WIN
    const QString suffix = QStringLiteral(".cmd");
    // cmd.exe escaping: first ^ (own escapes would otherwise be doubled),
    // then %, then metachars — otherwise the echo breaks or & appends
    // a second command.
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
    const QString suffix = QStringLiteral(".sh");
    QString esc = password;
    esc.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    const QString body =
        QStringLiteral("#!/bin/sh\nprintf '%s\\n' '%1'\n").arg(esc);
#endif
    const QString dir =
        QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    if (dir.isEmpty())
        return {};

    QString path;
    {
        QTemporaryFile file;
        file.setFileTemplate(
            QDir(dir).filePath(QStringLiteral("ts6admin-askpass-XXXXXX") + suffix));
        if (!file.open())
            return {};
        path = file.fileName();
        const QByteArray bytes = body.toUtf8();
        if (file.write(bytes) != bytes.size())
            return {};
        file.flush();
        if (!file.setPermissions(QFile::ReadOwner | QFile::WriteOwner |
                                 QFile::ExeOwner))
            return {};
        file.setAutoRemove(false);
    }
    return path;
}

bool SshTransport::open() {
    if (m_open)
        return true;

    QString askpassPath;
    if (!m_password.isEmpty()) {
        askpassPath = writeAskpass(m_password);
        if (askpassPath.isEmpty()) {
            emit linkError(QStringLiteral("askpass helper could not be created"));
            return false;
        }
        QProcessEnvironment env = m_proc.processEnvironment();
        env.insert(QStringLiteral("SSH_ASKPASS"), askpassPath);
        m_proc.setProcessEnvironment(env);
    }
    const auto removeAskpass = [&askpassPath] {
        if (!askpassPath.isEmpty())
            QFile::remove(askpassPath);
    };

    m_proc.start();
    if (!m_proc.waitForStarted(10000)) {
        removeAskpass();
        emit linkError(QStringLiteral("ssh process failed to start"));
        return false;
    }

    // Banner + handshake: "version" as first frame — proves that
    // auth+channel stand (password already consumed via askpass).
    QueryResult r = send(Command("version"));
    m_open = r.ok();
    removeAskpass();
    if (!m_open)
        emit linkError(QStringLiteral("ssh handshake failed: %1").arg(r.message));

    return m_open;
}

void SshTransport::close() {
    const bool wasOpen = m_open;
    m_open = false; // before kill: else finished() reports a connection loss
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

// ServerQuery escaping (Spec-Query §3)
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
            else out += c; // \\, \/ and unknowns -> literal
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
            // Positional argument (e.g. serversnapshotdeploy <data>)
            line += escape(item.second);
            continue;
        }
        line += item.first; // options come with a leading '-'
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
        m_open = false; // link dead -> close() skips the "quit"
        r.code = -5;
        r.message = QStringLiteral("connection lost — reconnect");
        return r;
    }

    const QString line = serialize(cmd);
    m_proc.write(line.toUtf8() + '\n');

    // Read reply until "error id="; "notify*" lines = server events,
    // passed through as signals instead of rows.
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
            m_open = false; // 15 s no reply -> mark link dead
            // Append diagnostics from stderr (permission denied / ban /
            // process exit) — otherwise only an uninformative timeout remains.
            QString err =
                QString::fromUtf8(m_proc.readAllStandardError()).trimmed();
            err.replace(QLatin1Char('\n'), QStringLiteral(" | "));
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
