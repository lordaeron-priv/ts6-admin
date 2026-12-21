// Smoke-Test gegen laufenden Dev-Server (dev\server, :10080 / :10022).
// Aufruf: smoketest <apikey> [sshpass] [serverquerydocs-dir]
//         Env: TS6_APIKEY / TS6_SSHPASS / TS6_DOCDIR
#include "transport/webquerytransport.h"
#include "transport/sshtransport.h"
#include "transport/transportworker.h"
#include "query/commandregistry.h"
#include "session/connectionprofile.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <QUrl>
#include <cstdio>

static bool check(const char* what, const QueryResult& r) {
    std::printf("%-28s code=%d msg=%s rows=%d -> %s\n", what, r.code,
                qPrintable(r.message), int(r.rows.size()),
                r.ok() ? "OK" : "FAIL");
    return r.ok();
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
    if (key.isEmpty()) {
        std::fprintf(stderr, "usage: smoketest <apikey> [sshpass] [docdir]\n");
        return 2;
    }

    bool ok = true;

    std::puts("== WebQuery :10080 ==");
    {
        WebQueryTransport t(QUrl(QStringLiteral("http://127.0.0.1:10080")), key);
        ok &= t.open();
        ok &= check("version (instance)", t.send(Command("version")));
        ok &= check("whoami sid=1", t.send(Command("whoami", 1)));
        ok &= check("channellist -topic", t.send(Command("channellist", 1).flag("topic")));
        ok &= check("permidgetbyname", t.send(Command("permidgetbyname", 1)
                                            .param("permsid", "b_virtualserver_info_view")));
        ok &= check("serverlist", t.send(Command("serverlist")));
    }

    if (sshpw.isEmpty()) {
        std::puts("== SSH :10022 == SKIPPED (no password)");
    } else {
        std::puts("== SSH :10022 (guest) ==");
        {
            SshTransport t(QStringLiteral("127.0.0.1"), 10022,
                           QStringLiteral("guest"), {});
            ok &= t.open();
            ok &= check("version", t.send(Command("version")));
            ok &= check("whoami", t.send(Command("whoami")));
            t.close();
        }
        std::puts("== SSH :10022 (serveradmin) ==");
        {
            SshTransport t(QStringLiteral("127.0.0.1"), 10022,
                           QStringLiteral("serveradmin"), sshpw);
            ok &= t.open();
            ok &= check("whoami", t.send(Command("whoami")));
            ok &= check("use 1", t.send(Command("use").param("sid", "1")));
            ok &= check("channellist", t.send(Command("channellist").flag("topic")));
            ok &= check("serverinfo", t.send(Command("serverinfo")));
            ok &= check("permreset-free ssh bulk",
                        t.send(Command("permidgetbyname")
                                   .param("permsid", "b_virtualserver_info_view")));
            t.close();
        }
    }

    std::puts("== CommandRegistry ==");
    {
        CommandRegistry reg;
        const int n = reg.loadFromDir(docdir);
        std::printf("loaded %d commands from %s\n", n, qPrintable(docdir));
        ok &= (n >= 140);
        const CommandInfo* cl = reg.find(QStringLiteral("channellist"));
        ok &= (cl && !cl->permissions.isEmpty());
        const CommandInfo* ft = reg.find(QStringLiteral("ftgetfilelist"));
        ok &= (ft && !ft->webquery);           // ft* muss SSH-only markiert sein
        ok &= (reg.find(QStringLiteral("help"))->webquery == false);
    }

    std::puts("== ProfileStore roundtrip ==");
    {
        ProfileStore store;
        QList<ConnectionProfile> ps = store.load();
        ConnectionProfile p;
        p.name = QStringLiteral("smoketest-dev");
        p.host = QStringLiteral("127.0.0.1");
        p.apiKey = key; p.sshUser = QStringLiteral("serveradmin");
        p.sshPassword = sshpw; p.useSsh = true;
        ps.removeIf([](const ConnectionProfile& q){ return q.name == QStringLiteral("smoketest-dev"); });
        ps.append(p);
        ok &= store.save(ps);
        const auto back = store.load();
        const auto it = std::find_if(back.begin(), back.end(),
                                     [](const ConnectionProfile& q){
                                         return q.name == QStringLiteral("smoketest-dev"); });
        ok &= (it != back.end() && it->apiKey == key && it->sshPort == 10022);
        std::printf("profile store: %s (%d profiles)\n",
                    it != back.end() ? "OK" : "FAIL", int(back.size()));
    }

    std::puts("== TransportWorker (async) ==");
    {
        TransportWorker w([&key] {
            return new WebQueryTransport(
                QUrl(QStringLiteral("http://127.0.0.1:10080")), key);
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
        ok &= opened && (got >= 3);
        std::printf("async worker: opened=%d results=%d -> %s\n",
                    opened, got, ok ? "OK" : "FAIL");
        w.stop();
    }

    std::printf("%s\n", ok ? "ALL PASS" : "FAILURES");
    return ok ? 0 : 1;
}
