// Smoke test against a running dev server (dev\server, :10080 / :10022).
// Usage: smoketest <apikey> [sshpass] [serverquerydocs-dir]
//        Env: TS6_APIKEY / TS6_SSHPASS / TS6_DOCDIR / TS6_HOST /
//             TS6_WEBPORT / TS6_SSHPORT / TS6_SSH_KNOWN_HOSTS
#include "transport/webquerytransport.h"
#include "transport/sshtransport.h"
#include "transport/transportworker.h"
#include "transport/filetransfer.h"
#include "query/commandregistry.h"
#include "session/connectionprofile.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QFileInfo>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <cstdio>

static bool check(const char* what, const QueryResult& r) {
    std::printf("%-28s code=%d msg=%s rows=%d -> %s\n", what, r.code,
                qPrintable(r.message), int(r.rows.size()),
                r.ok() ? "OK" : "FAIL");
    return r.ok();
}

static void printTransfer(const char* what, bool ok, const QString& error) {
    if (error.isEmpty())
        std::printf("%-28s -> %s\n", what, ok ? "OK" : "FAIL");
    else
        std::printf("%-28s -> %s (%s)\n", what, ok ? "OK" : "FAIL",
                    qPrintable(error));
}

static QString transferHost(const QVariantMap& row, const QString& fallback) {
    const QString ip = row.value(QStringLiteral("ip")).toString();
    return ip.isEmpty() ? fallback : ip;
}

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const QString key = argc > 1 ? QString::fromLocal8Bit(argv[1])
                                 : qEnvironmentVariable("TS6_APIKEY");
    const QString sshpw = argc > 2 ? QString::fromLocal8Bit(argv[2])
                                   : qEnvironmentVariable("TS6_SSHPASS");
    const QString docdir = argc > 3 ? QString::fromLocal8Bit(argv[3])
                                    : qEnvironmentVariable(
                                          "TS6_DOCDIR",
                                          QStringLiteral("dev/server/serverquerydocs"));
    const QString host = qEnvironmentVariableIsSet("TS6_HOST")
                             ? qEnvironmentVariable("TS6_HOST")
                             : QStringLiteral("127.0.0.1");
    const auto portEnv = [](const char* name, quint16 fallback) {
        bool ok = false;
        const uint value = qEnvironmentVariable(name).toUInt(&ok);
        return ok && value > 0 && value <= 65535 ? quint16(value) : fallback;
    };
    const quint16 webPort = portEnv("TS6_WEBPORT", 10080);
    const quint16 sshPort = portEnv("TS6_SSHPORT", 10022);
    const QString knownHosts = qEnvironmentVariable("TS6_SSH_KNOWN_HOSTS");
    if (key.isEmpty()) {
        std::fprintf(stderr, "usage: smoketest <apikey> [sshpass] [docdir]\n");
        return 2;
    }

    bool ok = true;

    std::printf("== WebQuery %s:%u ==\n", qPrintable(host), webPort);
    {
        WebQueryTransport t(QUrl(QStringLiteral("http://%1:%2").arg(host).arg(webPort)), key);
        ok &= t.open();
        ok &= check("version (instance)", t.send(Command("version")));
        ok &= check("whoami sid=1", t.send(Command("whoami", 1)));
        ok &= check("channellist -topic", t.send(Command("channellist", 1).flag("topic")));
        ok &= check("permidgetbyname", t.send(Command("permidgetbyname", 1)
                                            .param("permsid", "b_virtualserver_info_view")));
        ok &= check("serverlist", t.send(Command("serverlist")));
    }

    if (sshpw.isEmpty()) {
        std::printf("== SSH %s:%u == SKIPPED (no password)\n", qPrintable(host), sshPort);
    } else {
        std::printf("== SSH %s:%u (guest) ==\n", qPrintable(host), sshPort);
        {
            SshTransport t(host, sshPort,
                           QStringLiteral("guest"), {}, knownHosts);
            QString openError;
            QObject::connect(&t, &ITransport::linkError,
                             [&openError](const QString& msg) { openError = msg; });
            const bool opened = t.open();
            if (!opened)
                std::printf("ssh open                     -> FAIL (%s)\n",
                            qPrintable(openError));
            ok &= opened;
            ok &= check("version", t.send(Command("version")));
            ok &= check("whoami", t.send(Command("whoami")));
            t.close();
        }
        std::printf("== SSH %s:%u (serveradmin) ==\n", qPrintable(host), sshPort);
        {
            SshTransport t(host, sshPort,
                           QStringLiteral("serveradmin"), sshpw, knownHosts);
            QString openError;
            QObject::connect(&t, &ITransport::linkError,
                             [&openError](const QString& msg) { openError = msg; });
            const bool opened = t.open();
            if (!opened)
                std::printf("ssh open                     -> FAIL (%s)\n",
                            qPrintable(openError));
            ok &= opened;
            ok &= check("whoami", t.send(Command("whoami")));
            ok &= check("use 1", t.send(Command("use").param("sid", "1")));
            const QueryResult channels = t.send(Command("channellist").flag("topic"));
            ok &= check("channellist", channels);
            ok &= check("serverinfo", t.send(Command("serverinfo")));
            ok &= check("permreset-free ssh bulk",
                        t.send(Command("permidgetbyname")
                                   .param("permsid", "b_virtualserver_info_view")));

            const QString cid = channels.ok() && !channels.rows.isEmpty()
                                    ? channels.rows.first()
                                          .value(QStringLiteral("cid")).toString()
                                    : QString();
            if (!cid.isEmpty()) {
                const QString remote = QStringLiteral("/ts6admin-smoketest-%1.bin")
                                           .arg(QUuid::createUuid().toString(
                                               QUuid::WithoutBraces));
                const QByteArray payload("ts6admin linux smoketest\n");
                const QueryResult upInit = t.send(
                    Command(QStringLiteral("ftinitupload"))
                        .param(QStringLiteral("clientftfid"), QStringLiteral("1"))
                        .param(QStringLiteral("name"), remote)
                        .param(QStringLiteral("cid"), cid)
                        .param(QStringLiteral("cpw"), {})
                        .param(QStringLiteral("size"), QString::number(payload.size()))
                        .param(QStringLiteral("overwrite"), QStringLiteral("1"))
                        .param(QStringLiteral("resume"), QStringLiteral("0")));
                const bool upInitOk = check("ftinitupload", upInit);
                ok &= upInitOk;
                bool uploadOk = false;
                if (upInitOk && !upInit.rows.isEmpty()) {
                    const QVariantMap row = upInit.rows.first();
                    const QString ftHost = transferHost(row, host);
                    const quint16 ftPort = row.value(QStringLiteral("port")).toString().toUShort();
                    const QString ftKey = row.value(QStringLiteral("ftkey")).toString();
                    bool finished = false, success = false;
                    QString error;
                    QEventLoop loop;
                    QTimer::singleShot(10000, &loop, &QEventLoop::quit);
                    FileTransfer::upload(ftHost, ftPort, ftKey, payload, &app,
                                         [&](bool transferOk, const QString& err) {
                                             finished = true;
                                             success = transferOk;
                                             error = err;
                                             loop.quit();
                                         });
                    loop.exec();
                    uploadOk = finished && success;
                    printTransfer("file upload", uploadOk, error);
                    ok &= uploadOk;
                }

                if (uploadOk) {
                    const QueryResult downInit = t.send(
                        Command(QStringLiteral("ftinitdownload"))
                            .param(QStringLiteral("clientftfid"), QStringLiteral("2"))
                            .param(QStringLiteral("name"), remote)
                            .param(QStringLiteral("cid"), cid)
                            .param(QStringLiteral("cpw"), {})
                            .param(QStringLiteral("seekpos"), QStringLiteral("0")));
                    const bool downInitOk = check("ftinitdownload", downInit);
                    ok &= downInitOk;
                    if (downInitOk && !downInit.rows.isEmpty()) {
                        const QVariantMap row = downInit.rows.first();
                        const QString ftHost = transferHost(row, host);
                        const quint16 ftPort = row.value(QStringLiteral("port")).toString().toUShort();
                        const QString ftKey = row.value(QStringLiteral("ftkey")).toString();
                        const qint64 size = row.value(QStringLiteral("size")).toString().toLongLong();
                        bool finished = false, success = false;
                        QByteArray received;
                        QString error;
                        QEventLoop loop;
                        QTimer::singleShot(10000, &loop, &QEventLoop::quit);
                        FileTransfer::download(ftHost, ftPort, ftKey, size, &app,
                                               [&](bool transferOk, const QByteArray& data,
                                                   const QString& err) {
                                                   finished = true;
                                                   success = transferOk;
                                                   received = data;
                                                   error = err;
                                                   loop.quit();
                                               });
                        loop.exec();
                        const bool downloadOk = finished && success && received == payload;
                        printTransfer("file download", downloadOk, error);
                        ok &= downloadOk;
                    }
                }

                if (upInitOk)
                    ok &= check("ftdeletefile",
                                t.send(Command(QStringLiteral("ftdeletefile"))
                                           .param(QStringLiteral("cid"), cid)
                                           .param(QStringLiteral("cpw"), {})
                                           .param(QStringLiteral("name"), remote)));
            } else {
                std::puts("file transfer setup         -> FAIL (no channel id)");
                ok = false;
            }
            t.close();
        }
    }

    std::puts("== CommandRegistry ==");
    {
        CommandRegistry reg;
        const int n = reg.loadFromDir(docdir);
        std::printf("loaded %d commands from %s\n", n, qPrintable(docdir));
        const CommandInfo* cl = reg.find(QStringLiteral("channellist"));
        const CommandInfo* ft = reg.find(QStringLiteral("ftgetfilelist"));
        const CommandInfo* help = reg.find(QStringLiteral("help"));
        const bool countOk = n >= 140;
        const bool permsOk = cl && !cl->permissions.isEmpty();
        const bool ftOk = ft && !ft->webquery; // ft* must be marked SSH-only
        const bool helpOk = help && !help->webquery;
        ok &= countOk && permsOk && ftOk && helpOk;
        std::printf("registry checks: count=%s permissions=%s ft-ssh-only=%s help-ssh-only=%s\n",
                    countOk ? "OK" : "FAIL", permsOk ? "OK" : "FAIL",
                    ftOk ? "OK" : "FAIL", helpOk ? "OK" : "FAIL");
    }

    std::puts("== ProfileStore roundtrip ==");
    {
        ProfileStore store;
        QList<ConnectionProfile> ps = store.load();
        ConnectionProfile p;
        p.name = QStringLiteral("smoketest-dev");
        p.host = host;
        p.sshPort = sshPort;
        p.apiKey = key; p.sshUser = QStringLiteral("serveradmin");
        p.sshPassword = sshpw; p.useSsh = true;
        ps.removeIf([](const ConnectionProfile& q){ return q.name == QStringLiteral("smoketest-dev"); });
        ps.append(p);
        const bool saved = store.save(ps);
        const auto back = store.load();
        const auto it = std::find_if(back.begin(), back.end(),
                                     [](const ConnectionProfile& q){
                                         return q.name == QStringLiteral("smoketest-dev"); });
        const bool found = it != back.end();
        const bool apiKeyOk = found && it->apiKey == key;
        const bool sshPasswordOk = found && it->sshPassword == sshpw;
        const bool sshPortOk = found && it->sshPort == sshPort;
        const bool roundtrip = apiKeyOk && sshPasswordOk && sshPortOk;
        bool fileModeOk = true;
#ifndef Q_OS_WIN
        const QFileDevice::Permissions perms = QFileInfo(store.path()).permissions();
        fileModeOk = !perms.testFlag(QFile::ReadGroup) &&
                     !perms.testFlag(QFile::WriteGroup) &&
                     !perms.testFlag(QFile::ExeGroup) &&
                     !perms.testFlag(QFile::ReadOther) &&
                     !perms.testFlag(QFile::WriteOther) &&
                     !perms.testFlag(QFile::ExeOther);
#endif
        QList<ConnectionProfile> cleaned = store.load();
        cleaned.removeIf([](const ConnectionProfile& q){
            return q.name == QStringLiteral("smoketest-dev"); });
        const bool cleanupOk = store.save(cleaned);
        ok &= saved && roundtrip && fileModeOk && cleanupOk;
        std::printf("profile store: save=%s roundtrip=%s found=%s apikey=%s sshpw=%s sshport=%s mode-owner-only=%s cleanup=%s (%d profiles)\n",
                    saved ? "OK" : "FAIL", roundtrip ? "OK" : "FAIL",
                    found ? "OK" : "FAIL", apiKeyOk ? "OK" : "FAIL",
                    sshPasswordOk ? "OK" : "FAIL", sshPortOk ? "OK" : "FAIL",
                    fileModeOk ? "OK" : "FAIL", cleanupOk ? "OK" : "FAIL",
                    int(back.size()));
    }

    std::puts("== TransportWorker (async) ==");
    {
        TransportWorker w([&] {
            return new WebQueryTransport(
                QUrl(QStringLiteral("http://%1:%2").arg(host).arg(webPort)), key);
        });
        int got = 0;
        bool opened = false;
        QObject::connect(&w, &TransportWorker::opened,
                         [&opened](bool ok) { opened = ok; });
        QObject::connect(&w, &TransportWorker::resultReady,
                         [&got](qint64, const QueryResult& r) {
                             if (r.ok()) ++got;
                         });
        w.start();
        const qint64 a = w.submit(Command("version"));
        const qint64 b = w.submit(Command("serverlist"));
        const qint64 c = w.submit(Command("whoami", 1));
        (void)a; (void)b; (void)c;
        QTimer::singleShot(10000, &app, &QCoreApplication::quit);
        QEventLoop loop;
        QTimer::singleShot(10000, &loop, &QEventLoop::quit);
        QObject::connect(&w, &TransportWorker::resultReady,
                         [&loop, &got](qint64, const QueryResult&) {
                             if (got >= 3) loop.quit();
                         });
        loop.exec();
        const bool asyncOk = opened && got >= 3;
        ok &= asyncOk;
        std::printf("async worker: opened=%d results=%d -> %s\n",
                    opened, got, asyncOk ? "OK" : "FAIL");
        w.stop();
    }

    std::printf("%s\n", ok ? "ALL PASS" : "FAILURES");
    return ok ? 0 : 1;
}
