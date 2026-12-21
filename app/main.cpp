#include "mainwindow.h"
#include "query/commandregistry.h"

#include <QApplication>
#include <QDir>

// serverquerydocs-Verzeichnis suchen (liefert die CommandRegistry).
static QString findDocsDir() {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList cands = {
        qEnvironmentVariable("TS6_DOCDIR"),
        appDir + QStringLiteral("/serverquerydocs"),
        appDir + QStringLiteral("/../../../dev/server/serverquerydocs"),
        appDir + QStringLiteral("/../../../../dev/server/serverquerydocs"),
        QDir::currentPath() + QStringLiteral("/dev/server/serverquerydocs"),
        QDir::currentPath() + QStringLiteral("/serverquerydocs"),
    };
    for (const QString& c : cands)
        if (!c.isEmpty() && QDir(c).exists())
            return c;
    return {};
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("TS6Admin"));
    QCoreApplication::setApplicationName(QStringLiteral("TS6Admin"));

    CommandRegistry registry;
    registry.loadFromDir(findDocsDir());

    MainWindow w(&registry);
    w.show();
    return app.exec();
}
