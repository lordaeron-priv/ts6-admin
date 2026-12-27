#include "mainwindow.h"
#include "query/commandregistry.h"

#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QSettings>
#include <QTranslator>

// Locate the serverquerydocs dir (feeds the CommandRegistry).
static QString findDocsDir() {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList cands = {
        qEnvironmentVariable("TS6_DOCDIR"),
        appDir + QStringLiteral("/serverquerydocs"),
        appDir + QStringLiteral("/../../../dev/server/serverquerydocs"),
        appDir + QStringLiteral("/../../../../dev/server/serverquerydocs"),
        appDir + QStringLiteral("/../share/ts6admin/serverquerydocs"),
        QDir::currentPath() + QStringLiteral("/dev/server/serverquerydocs"),
        QDir::currentPath() + QStringLiteral("/resources/serverquerydocs"),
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
    app.setWindowIcon(QIcon(QStringLiteral(":/icons/app.png")));

    // Language: de = source strings (no catalog needed); en/fr via .qm.
    // Applies at startup — switching in the menu requires a restart.
    QSettings langCfg(QStringLiteral("TS6Admin"), QStringLiteral("TS6Admin"));
    QString lang = langCfg.value(QStringLiteral("language")).toString();
    if (lang.isEmpty()) {
        const QString sys = QLocale::system().name().left(2);
        lang = (sys == QStringLiteral("de") || sys == QStringLiteral("fr"))
                   ? sys
                   : QStringLiteral("en");
    }
    // qt_add_translations embeds the .qm under :/i18n
    QTranslator translator;
    if (lang != QStringLiteral("de") &&
        translator.load(QStringLiteral("ts6admin_%1").arg(lang),
                        QStringLiteral(":/i18n")))
        app.installTranslator(&translator);

    CommandRegistry registry;
    registry.loadFromDir(findDocsDir());

    MainWindow w(&registry);
    w.show();
    return app.exec();
}
