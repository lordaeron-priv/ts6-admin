#include "commandregistry.h"

#include <QDir>
#include <QFile>
#include <QSet>
#include <QTextStream>

const QSet<QString>& CommandRegistry::webqueryBlocked() {
    static const QSet<QString> blocked = {
        QStringLiteral("help"), QStringLiteral("login"), QStringLiteral("logout"),
        QStringLiteral("quit"), QStringLiteral("use"),
        QStringLiteral("servernotifyregister"), QStringLiteral("servernotifyunregister"),
        QStringLiteral("clientaddservergroup"), QStringLiteral("clientdelservergroup"),
        QStringLiteral("ftcreatedir"), QStringLiteral("ftdeletefile"),
        QStringLiteral("ftgetfileinfo"), QStringLiteral("ftgetfilelist"),
        QStringLiteral("ftinitdownload"), QStringLiteral("ftinitupload"),
        QStringLiteral("ftlist"), QStringLiteral("ftrenamefile"),
        QStringLiteral("ftstop"),
    };
    return blocked;
}

int CommandRegistry::loadFromDir(const QString& dirPath) {
    QDir dir(dirPath, QStringLiteral("*.txt"));
    if (!dir.exists())
        return -1;

    for (const QFileInfo& fi : dir.entryInfoList(QDir::Files)) {
        QFile f(fi.absoluteFilePath());
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;

        CommandInfo info;
        info.name = fi.completeBaseName();
        info.webquery = !webqueryBlocked().contains(info.name);

        enum class Section { None, Usage, Perms, Desc, Params, Example };
        Section sec = Section::None;
        QTextStream in(&f);
        while (!in.atEnd()) {
            const QString line = in.readLine();
            const QString t = line.trimmed();
            if (t.startsWith(QStringLiteral("Usage:"))) {
                sec = Section::Usage;
                info.usage = t.mid(6).trimmed();
                continue;
            }
            if (t.startsWith(QStringLiteral("Permissions:"))) {
                sec = Section::Perms; continue;
            }
            if (t.startsWith(QStringLiteral("Description:"))) {
                sec = Section::Desc; continue;
            }
            if (t.startsWith(QStringLiteral("Parameters:"))) {
                sec = Section::Params; continue;
            }
            if (t.startsWith(QStringLiteral("Example:"))) {
                sec = Section::Example; continue;
            }
            if (t.isEmpty()) {
                if (sec == Section::Desc || sec == Section::Perms ||
                    sec == Section::Params)
                    sec = Section::None;
                continue;
            }
            switch (sec) {
            case Section::Usage:
                info.usage += QLatin1Char('\n') + t; break;
            case Section::Perms:
                // "b_foo" oder "b_foo when using..." -> nur den Namen
                info.permissions.append(t.split(' ').first());
                break;
            case Section::Desc:
                info.description += (info.description.isEmpty() ? QString() : QStringLiteral(" ")) + t;
                break;
            case Section::Params:
                info.parameters.append(t); break;
            case Section::Example:
                info.example += (info.example.isEmpty() ? QString() : QStringLiteral("\n")) + t;
                break;
            case Section::None: break;
            }
        }
        m_cmds.insert(info.name, std::move(info));
    }
    return m_cmds.size();
}

const CommandInfo* CommandRegistry::find(const QString& name) const {
    auto it = m_cmds.constFind(name);
    return it == m_cmds.constEnd() ? nullptr : &it.value();
}
