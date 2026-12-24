#include "groupswidget.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QVBoxLayout>
#include <memory>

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
    p.allClients = new QListWidget(w);

    auto* btnAddM = new QPushButton(tr("+ Mitglied"), w);
    auto* btnDelM = new QPushButton(tr("− Mitglied"), w);
    auto* btnNew = new QPushButton(tr("Neu"), w);
    auto* btnRen = new QPushButton(tr("Umbenennen"), w);
    auto* btnCopy = new QPushButton(tr("Kopieren"), w);
    auto* btnDel = new QPushButton(tr("Löschen"), w);

    auto* memberBox = new QVBoxLayout;
    memberBox->addWidget(new QLabel(tr("Mitglieder:"), w));
    memberBox->addWidget(p.members);
    memberBox->addWidget(btnDelM);

    // Spalte 3: Auswahl-Quelle (bei Channel-Gruppen + Channel-Wahl)
    p.channelLabel = new QLabel(tr("Channel:"), w);
    p.channel = new QComboBox(w);
    // Breite am laengsten Eintrag ausrichten — sonst gequetscht
    p.channel->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    p.channel->setMinimumWidth(200);
    p.channelLabel->setVisible(!server);
    p.channel->setVisible(!server);
    auto* pickBox = new QVBoxLayout;
    pickBox->addWidget(p.channelLabel);
    pickBox->addWidget(p.channel);
    pickBox->addWidget(new QLabel(tr("Alle Clients:"), w));
    pickBox->addWidget(p.allClients);
    pickBox->addWidget(btnAddM);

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
    lay->addLayout(pickBox, 1);   // Auswahl-Quelle mitte
    lay->addLayout(memberBox, 1); // Mitglieder rechts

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
        if (g.value(QStringLiteral("type")).toString() == QLatin1String("0")) {
            QMessageBox::information(
                this, tr("Mitglied"),
                tr("Template-Gruppen (t0) können keine Mitglieder "
                   "aufnehmen — verwende die reguläre Gruppe (t1)."));
            return;
        }
        auto* it = p.allClients->currentItem();
        if (!it) {
            QMessageBox::information(
                this, tr("Mitglied"),
                tr("Erst einen Client in der Liste rechts auswählen."));
            return;
        }
        const QString cldb = it->data(Qt::UserRole).toString();
        if (!server && p.channel->currentData().toString() ==
                           QLatin1String("ALL")) {
            // Für ALLE Channels setzen: je cid ein setclientchannelgroup
            const auto cids = m_channelNames.keys();
            if (cids.isEmpty()) {
                QMessageBox::warning(this, tr("Mitglied"),
                                     tr("Keine Channels geladen."));
                return;
            }
            auto remaining = std::make_shared<int>(cids.size());
            auto failed = std::make_shared<int>(0);
            for (const QString& c : cids)
                m_session->exec(
                    Command(QStringLiteral("setclientchannelgroup"), sid())
                        .param(QStringLiteral("cgid"), g[idKey].toString())
                        .param(QStringLiteral("cid"), c)
                        .param(QStringLiteral("cldbid"), cldb),
                    [this, &p, remaining, failed,
                     total = cids.size()](const QueryResult& r) {
                        if (!r.ok())
                            ++*failed;
                        if (--*remaining == 0) {
                            if (*failed)
                                QMessageBox::warning(
                                    this, tr("Mitglied"),
                                    tr("%1 von %2 Zuordnungen "
                                       "fehlgeschlagen.")
                                        .arg(*failed)
                                        .arg(total));
                            loadMembers(p);
                        }
                    });
            return;
        }
        Command c =
            server
                ? Command(QStringLiteral("servergroupaddclient"), sid())
                      .param(idKey, g[idKey].toString())
                      .param(QStringLiteral("cldbid"), cldb)
                : Command(QStringLiteral("setclientchannelgroup"), sid())
                      .param(QStringLiteral("cgid"), g[idKey].toString())
                      .param(QStringLiteral("cid"),
                             p.channel->currentData().toString())
                      .param(QStringLiteral("cldbid"), cldb);
        m_session->exec(c, [this, &p](const QueryResult& r) {
            if (r.ok())
                loadMembers(p);
            else
                QMessageBox::warning(this, tr("Mitglied"),
                                     tr("Fehler %1: %2")
                                         .arg(r.code).arg(r.message));
        });
    });
    connect(btnDelM, &QPushButton::clicked, this, [this, &p, server, idKey] {
        const auto g = currentGroup(p);
        if (g.isEmpty()) {
            QMessageBox::information(this, tr("Mitglied"),
                                     tr("Erst eine Gruppe in der Liste "
                                        "auswählen."));
            return;
        }
        QString cldb, cid;
        if (auto* it = p.members->currentItem()) {
            cldb = it->data(Qt::UserRole).toString();
            cid = it->data(Qt::UserRole + 1).toString();
        } else if (auto* at = p.allClients->currentItem()) {
            // Komfort: Client rechts markiert → dessen Mitgliedschaft suchen
            const QString want = at->data(Qt::UserRole).toString();
            for (int i = 0; i < p.members->count(); ++i) {
                auto* m = p.members->item(i);
                if (m->data(Qt::UserRole).toString() == want) {
                    cldb = want;
                    cid = m->data(Qt::UserRole + 1).toString();
                    break;
                }
            }
            if (cldb.isEmpty()) {
                QMessageBox::information(
                    this, tr("Mitglied"),
                    tr("%1 ist kein Mitglied dieser Gruppe.").arg(at->text()));
                return;
            }
        } else {
            QMessageBox::information(this, tr("Mitglied"),
                                     tr("Erst ein Mitglied in der "
                                        "Mitglieder-Liste (oder einen "
                                        "Client rechts) auswählen."));
            return;
        }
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
            // Channel-Gruppen-Entfernung = auf die Default-Gruppe setzen
            // (TS kennt kein direktes del). Vorschlag = die t1-Guest.
            int defCgid = 0;
            for (int i = 0; i < p.groups->count(); ++i) {
                const auto row =
                    p.groups->item(i)->data(Qt::UserRole).toMap();
                if (row.value(QStringLiteral("type")).toString() ==
                        QLatin1String("1") &&
                    row.value(QStringLiteral("name")).toString() ==
                        QLatin1String("Guest")) {
                    defCgid = row.value(idKey).toInt();
                    break;
                }
            }
            bool ok = false;
            const int cgid = QInputDialog::getInt(
                this, tr("Mitglied entfernen"),
                tr("Neue Channel-Gruppen-ID (Default-Gruppe):"), defCgid, 0,
                1000000, 1, &ok);
            if (!ok)
                return;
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
            if (!r.ok()) {
                p.groups->clear();
                auto* e = new QListWidgetItem(
                    tr("Fehler %1: %2").arg(r.code).arg(r.message),
                    p.groups);
                e->setFlags(Qt::NoItemFlags);
                return;
            }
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
        if (!r.ok()) {
            auto* e = new QListWidgetItem(
                tr("Fehler %1: %2").arg(r.code).arg(r.message), p.members);
            e->setFlags(Qt::NoItemFlags);
            return;
        }
        for (const auto& row : r.rows) {
            const QString cldb =
                row.value(QStringLiteral("cldbid")).toString();
            const QString cid = row.value(QStringLiteral("cid")).toString();
            const QString label =
                p.server
                    ? QStringLiteral("%1 (%2)")
                          .arg(row.value(QStringLiteral("client_nickname"))
                                   .toString(),
                               cldb)
                    : QStringLiteral("%1 in %2")
                          .arg(m_clientNames.value(
                                   cldb, QStringLiteral("cldbid ") + cldb),
                               m_channelNames.value(
                                   cid, QStringLiteral("cid ") + cid));
            auto* it = new QListWidgetItem(label, p.members);
            it->setData(Qt::UserRole,
                        row.value(QStringLiteral("cldbid")).toString());
            it->setData(Qt::UserRole + 1,
                        row.value(QStringLiteral("cid")).toString());
        }
    });
}

void GroupsWidget::loadClients() {
    m_session->exec(Command(QStringLiteral("clientdblist"), sid()),
                    [this](const QueryResult& r) {
                        if (!r.ok())
                            return;
                        m_clientNames.clear();
                        for (auto* p : {&m_sg, &m_cg}) {
                            p->allClients->clear();
                            p->allClients->setUpdatesEnabled(false);
                        }
                        for (const auto& row : r.rows) {
                            const QString cldb =
                                row.value(QStringLiteral("cldbid")).toString();
                            const QString nick =
                                row.value(QStringLiteral("client_nickname"))
                                    .toString();
                            m_clientNames.insert(cldb, nick);
                            const QString label =
                                QStringLiteral("%1 (%2)").arg(nick, cldb);
                            for (auto* p : {&m_sg, &m_cg}) {
                                auto* it = new QListWidgetItem(label,
                                                               p->allClients);
                                it->setData(Qt::UserRole, cldb);
                            }
                        }
                        for (auto* p : {&m_sg, &m_cg})
                            p->allClients->setUpdatesEnabled(true);
                        // Namen sind jetzt da → Mitglieder hübsch neu zeichnen
                        if (!currentGroup(m_sg).isEmpty())
                            loadMembers(m_sg);
                        if (!currentGroup(m_cg).isEmpty())
                            loadMembers(m_cg);
                    });
}

void GroupsWidget::loadChannels(GroupPane& p) {
    m_session->exec(Command(QStringLiteral("channellist"), sid()),
                    [this, &p](const QueryResult& r) {
                        if (!r.ok())
                            return;
                        m_channelNames.clear();
                        p.channel->clear();
                        p.channel->addItem(
                            tr("— Alle Channels —"),
                            QStringLiteral("ALL"));
                        for (const auto& row : r.rows) {
                            const QString cid =
                                row.value(QStringLiteral("cid")).toString();
                            const QString name =
                                row.value(QStringLiteral("channel_name"))
                                    .toString();
                            m_channelNames.insert(cid, name);
                            p.channel->addItem(
                                QStringLiteral("%1 (%2)").arg(name, cid),
                                cid);
                        }
                        if (p.channel->count() > 1)
                            p.channel->setCurrentIndex(1);
                        if (!currentGroup(p).isEmpty())
                            loadMembers(p);
                    });
}

void GroupsWidget::reload() {
    loadGroups(m_sg);
    loadGroups(m_cg);
    loadClients();
    loadChannels(m_cg);
}
