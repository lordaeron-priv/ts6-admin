// Smoke-Test gegen laufenden Dev-Server (dev\server, :10080).
// Aufruf: smoketest <apikey>   oder   Env TS6_APIKEY
#include "transport/webquerytransport.h"

#include <QCoreApplication>
#include <QUrl>
#include <cstdio>

static bool check(const char* what, const QueryResult& r) {
    std::printf("%-24s code=%d msg=%s rows=%d -> %s\n", what, r.code,
                qPrintable(r.message), int(r.rows.size()),
                r.ok() ? "OK" : "FAIL");
    return r.ok();
}

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    QString key = argc > 1 ? QString::fromLocal8Bit(argv[1])
                           : qEnvironmentVariable("TS6_APIKEY");
    if (key.isEmpty()) {
        std::fprintf(stderr, "usage: smoketest <apikey>  (or TS6_APIKEY)\n");
        return 2;
    }

    WebQueryTransport t(QUrl(QStringLiteral("http://127.0.0.1:10080")), key);
    if (!t.open()) {
        std::fprintf(stderr, "transport open failed\n");
        return 2;
    }

    bool ok = true;
    ok &= check("version (instance)", t.send(Command("version")));
    ok &= check("whoami sid=1", t.send(Command("whoami", 1)));
    ok &= check("channellist -topic", t.send(Command("channellist", 1).flag("topic")));
    ok &= check("permidgetbyname", t.send(Command("permidgetbyname", 1)
                                        .param("permsid", "b_virtualserver_info_view")));
    ok &= check("serverlist", t.send(Command("serverlist")));

    std::printf("%s\n", ok ? "ALL PASS" : "FAILURES");
    return ok ? 0 : 1;
}
