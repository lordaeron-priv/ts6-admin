#include "groupswidget.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>

GroupsWidget::GroupsWidget(QuerySession* session, QWidget* parent)
    : QWidget(parent), m_session(session) {
    m_tabs = new QTabWidget(this);
    m_sg.server = true;
    m_cg.server = false;
    m_tabs->addTab(buildPane(m_sg, true), tr("Server-Gruppen"));
    m_tabs->addTab(buildPane(m_cg, false), tr("Channel-Gruppen"));

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addWidget(m_tabs);
}

QVariantMap GroupsWidget::currentGroup(GroupPane& p) const {
    auto* it = p.groups->currentItem();
    return it ? it->data(Qt::UserRole).toMap() : QVariantMap();
}

QWidget* GroupsWidget::buildPane(GroupPane& p, bool server) {
    auto* w = new QWidget(this);
    p.groups = new QListWidget(w);
    p.members = new QListWidget(w);

    auto* btnAddM = new QPushButton(tr("+ Mitglied (cldbid)"), w);
    auto* btnDelM = new QPushButton(tr("− Mitglied"), w);
    auto* btnNew = new QPushButton(tr("Neu"), w);
    auto* btnRen = new QPushButton(tr("Umbenennen"), w);
    auto* btnCopy = new QPushButton(tr("Kopieren"), w);
    auto* btnDel = new QPushButton(tr("Löschen"), w);

    auto* memberBox = new QVBoxLayout;
    memberBox->addWidget(new QLabel(tr("Mitglieder:"), w));
    memberBox->addWidget(p.members);
    memberBox->addWidget(btnAddM);
    memberBox->addWidget(btnDelM);

    auto* grpBox = new QVBoxLayout;
    grpBox->addWidget(new QLabel(tr("Gruppen:"), w));
    grpBox->addWidget(p.groups);
    auto* grpBtns = new QHBoxLayout;
    grpBtns->addWidget(btnNew);
    grpBtns->addWidget(btnRen);
    grpBtns->addWidget(btnCopy);
    grpBtns->addWidget(btnDel);
    grpBox->addLayout(grpBtns);

    auto* lay = new QHBoxLayout(w);
    lay->addLayout(grpBox, 1);
    lay->addLayout(memberBox, 1);

    const QString idKey = server ? QStringLiteral("sgid") : QStringLiteral("cgid");

    connect(p.groups, &QListWidget::itemSelectionChanged, this,
            [this, &p] { loadMembers(p); });

    connect(btnNew, &QPushButton::clicked, this, [this, &p, server] {
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, tr("Neue Gruppe"), tr("Name:"), QLineEdit::Normal, {}, &ok);
        if (!ok || name.isEmpty())
            return;
        m_session->exec(
            Command(server ? QStringLiteral("servergroupadd")
                           : QStringLiteral("channelgroupadd"),
                    sid())
                .param(QStringLiteral("name"), name),
            [this, &p](const QueryResult& r) {
                if (r.ok())
                    loadGroups(p);
                else
                    QMessageBox::warning(this, tr("Gruppe"),
                                         tr("Fehler %1: %2")
                                             .arg(r.code).arg(r.message));
            });
    });
    connect(btnRen, &QPushButton::clicked, this, [this, &p, server, idKey] {
        const auto g = currentGroup(p);
        if (g.isEmpty())
            return;
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, tr("Umbenennen"), tr("Neuer Name:"), QLineEdit::Normal,
            g[QStringLiteral("name")].toString(), &ok);
        if (!ok || name.isEmpty())
            return;
        m_session->exec(
            Command(server ? QStringLiteral("servergrouprename")
                           : QStringLiteral("channelgrouprename"),
                    sid())
                .param(idKey, g[idKey].toString())
                .param(QStringLiteral("name"), name),
            [this, &p](const QueryResult& r) {
                if (r.ok())
                    loadGroups(p);
            });
    });
    connect(btnCopy, &QPushButton::clicked, this, [this, &p, server, idKey] {
        const auto g = currentGroup(p);
        if (g.isEmpty())
            return;
        bool ok = false;
        const QString name = QInputDialog::getText(
            this, tr("Gruppe kopieren"), tr("Name der Kopie:"),
            QLineEdit::Normal, g[QStringLiteral("name")].toString() + QStringLiteral(" (Kopie)"),
            &ok);
        if (!ok || name.isEmpty())
            return;
        Command c(server ? QStringLiteral("servergroupcopy")
                         : QStringLiteral("channelgroupcopy"),
                  sid());
        c.param(server ? QStringLiteral("ssgid") : QStringLiteral("scgid"),
                g[idKey].toString())
            .param(server ? QStringLiteral("tsgid") : QStringLiteral("tcgid"),
                   QStringLiteral("0"))
            .param(QStringLiteral("name"), name)
            .param(QStringLiteral("type"),
                   g[QStringLiteral("type")].toString());
        m_session->exec(c, [this, &p](const QueryResult& r) {
            if (r.ok())
                loadGroups(p);
            else
                QMessageBox::warning(this, tr("Kopieren"),
                                     tr("Fehler %1: %2")
                                         .arg(r.code).arg(r.message));
        });
    });
    connect(btnDel, &QPushButton::clicked, this, [this, &p, server, idKey] {
        const auto g = currentGroup(p);
        if (g.isEmpty())
            return;
        if (QMessageBox::question(
                this, tr("Löschen"),
                tr("Gruppe „%1“ wirklich löschen (force=1)?")
                    .arg(g[QStringLiteral("name")].toString())) !=
            QMessageBox::Yes)
            return;
        m_session->exec(
            Command(server ? QStringLiteral("servergroupdel")
                           : QStringLiteral("channelgroupdel"),
                    sid())
                .param(idKey, g[idKey].toString())
                .param(QStringLiteral("force"), QStringLiteral("1")),
            [this, &p](const QueryResult& r) {
                if (r.ok())
                    loadGroups(p);
                else
                    QMessageBox::warning(this, tr("Löschen"),
                                         tr("Fehler %1: %2")
                                             .arg(r.code).arg(r.message));
            });
    });

    connect(btnAddM, &QPushButton::clicked, this, [this, &p, server, idKey] {
        const auto g = currentGroup(p);
        if (g.isEmpty()) {
            QMessageBox::information(this, tr("Mitglied"),
                                     tr("Erst eine Gruppe in der Liste "
                                        "auswählen."));
            return;
        }
        if (server) {
            bool ok = false;
            const int cldb =
                QInputDialog::getInt(this, tr("Mitglied hinzufügen"),
                                     tr("Client-DB-ID (cldbid):"), 0, 0,
                                     1000000, 1, &ok);
            if (!ok)
                return;
            m_session->exec(
                Command(QStringLiteral("servergroupaddclient"), sid())
                    .param(idKey, g[idKey].toString())
                    .param(QStringLiteral("cldbid"), QString::number(cldb)),
                [this, &p](const QueryResult& r) {
                    if (r.ok())
                        loadMembers(p);
                    else
                        QMessageBox::warning(this, tr("Mitglied"),
                                             tr("Fehler %1: %2")
                                                 .arg(r.code).arg(r.message));
                });
        } else {
            // setclientchannelgroup braucht cgid + cid + cldbid
            bool ok1 = false, ok2 = false;
            const int cldb = QInputDialog::getInt(
                this, tr("Mitglied zuweisen"), tr("Client-DB-ID (cldbid):"), 0,
                0, 1000000, 1, &ok1);
            if (!ok1)
                return;
            const int cid = QInputDialog::getInt(
                this, tr("Mitglied zuweisen"), tr("Channel-ID (cid):"), 0, 0,
                1000000, 1, &ok2);
            if (!ok2)
                return;
            m_session->exec(
                Command(QStringLiteral("setclientchannelgroup"), sid())
                    .param(QStringLiteral("cgid"), g[idKey].toString())
                    .param(QStringLiteral("cid"), QString::number(cid))
                    .param(QStringLiteral("cldbid"), QString::number(cldb)),
                [this, &p](const QueryResult& r) {
                    if (r.ok())
                        loadMembers(p);
                    else
                        QMessageBox::warning(this, tr("Mitglied"),
                                             tr("Fehler %1: %2")
                                                 .arg(r.code).arg(r.message));
                });
        }
    });
    connect(btnDelM, &QPushButton::clicked, this, [this, &p, server, idKey] {
        const auto g = currentGroup(p);
        auto* it = p.members->currentItem();
        if (g.isEmpty() || !it) {
            QMessageBox::information(this, tr("Mitglied"),
                                     tr("Erst Gruppe und Mitglied "
                                        "auswählen."));
            return;
        }
        const QString cldb = it->data(Qt::UserRole).toString();
        if (server) {
            m_session->exec(
                Command(QStringLiteral("servergroupdelclient"), sid())
                    .param(idKey, g[idKey].toString())
                    .param(QStringLiteral("cldbid"), cldb),
                [this, &p](const QueryResult& r) {
                    if (r.ok())
                        loadMembers(p);
                    else
                        QMessageBox::warning(this, tr("Mitglied"),
                                             tr("Fehler %1: %2")
                                                 .arg(r.code).arg(r.message));
                });
        } else {
            // Channel-Gruppen-Entfernung = auf "Default" zurücksetzen?
            // TS kennt kein direktes del → setclientchannelgroup auf cgid
            // der Default-Gruppe. Wir fragen die Ziel-cgid ab.
            bool ok = false;
            const int cgid = QInputDialog::getInt(
                this, tr("Mitglied entfernen"),
                tr("Neue Channel-Gruppen-ID (Default-Gruppe):"), 1, 0, 1000000,
                1, &ok);
            if (!ok)
                return;
            const QString cid =
                it->data(Qt::UserRole + 1).toString(); // cid gemerkt
            m_session->exec(
                Command(QStringLiteral("setclientchannelgroup"), sid())
                    .param(QStringLiteral("cgid"), QString::number(cgid))
                    .param(QStringLiteral("cid"), cid)
                    .param(QStringLiteral("cldbid"), cldb),
                [this, &p](const QueryResult& r) {
                    if (r.ok())
                        loadMembers(p);
                    else
                        QMessageBox::warning(this, tr("Mitglied"),
                                             tr("Fehler %1: %2")
                                                 .arg(r.code).arg(r.message));
                });
        }
    });
    return w;
}

void GroupsWidget::loadGroups(GroupPane& p) {
    const QString idKey = p.server ? QStringLiteral("sgid")
                                   : QStringLiteral("cgid");
    m_session->exec(
        Command(p.server ? QStringLiteral("servergrouplist")
                         : QStringLiteral("channelgrouplist"),
                sid()),
        [this, &p, idKey](const QueryResult& r) {
            if (!r.ok())
                return;
            p.groups->clear();
            for (const auto& row : r.rows) {
                const QString type = row.value(QStringLiteral("type")).toString();
                auto* it = new QListWidgetItem(
                    QStringLiteral("%1 (%2, t%3)")
                        .arg(row.value(QStringLiteral("name")).toString(),
                             row.value(idKey).toString(), type),
                    p.groups);
                it->setData(Qt::UserRole, row);
            }
        });
}

void GroupsWidget::loadMembers(GroupPane& p) {
    p.members->clear();
    const auto g = currentGroup(p);
    if (g.isEmpty())
        return;
    const QString idKey = p.server ? QStringLiteral("sgid")
                                   : QStringLiteral("cgid");
    Command c = p.server
                    ? Command(QStringLiteral("servergroupclientlist"), sid())
                          .param(idKey, g[idKey].toString())
                          .flag(QStringLiteral("-names"))
                    : Command(QStringLiteral("channelgroupclientlist"), sid())
                          .param(QStringLiteral("cgid"), g[idKey].toString());
    m_session->exec(c, [this, &p](const QueryResult& r) {
        if (!r.ok())
            return;
        for (const auto& row : r.rows) {
            const QString label =
                p.server
                    ? QStringLiteral("%1 (%2)")
                          .arg(row.value(QStringLiteral("client_nickname"))
                                   .toString(),
                               row.value(QStringLiteral("cldbid")).toString())
                    : QStringLiteral("cldbid %1 in cid %2 → cgid %3")
                          .arg(row.value(QStringLiteral("cldbid")).toString(),
                               row.value(QStringLiteral("cid")).toString(),
                               row.value(QStringLiteral("cgid")).toString());
            auto* it = new QListWidgetItem(label, p.members);
            it->setData(Qt::UserRole,
                        row.value(QStringLiteral("cldbid")).toString());
            it->setData(Qt::UserRole + 1,
                        row.value(QStringLiteral("cid")).toString());
        }
    });
}

void GroupsWidget::reload() {
    loadGroups(m_sg);
    loadGroups(m_cg);
}
