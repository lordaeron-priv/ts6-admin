#include "mainwindow.h"
#include "banstokenswidget.h"
#include "connectiondialog.h"
#include "groupswidget.h"
#include "maintenancewidget.h"
#include "permissionswidget.h"
#include "queryconsole.h"
#include "serversettingsdialog.h"

#include <QComboBox>
#include <QHeaderView>
#include <QLabel>
#include <QSplitter>
#include <QStandardItemModel>
#include <QStatusBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QToolBar>
#include <QTreeView>

MainWindow::MainWindow(const CommandRegistry* reg, QWidget* parent)
    : QMainWindow(parent), m_registry(reg) {
    setWindowTitle(QStringLiteral("TS6-Admin"));
    resize(1100, 720);

    m_session = new QuerySession(this);

    // --- Toolbar ---
    auto* tb = addToolBar(tr("Hauptleiste"));
    tb->setMovable(false);
    auto* actConnect = tb->addAction(tr("Verbinden…"));
    m_serverBox = new QComboBox(this);
    m_serverBox->setMinimumWidth(220);
    m_serverBox->setEnabled(false);
    tb->addWidget(m_serverBox);
    m_reloadAct = tb->addAction(tr("Neu laden"));
    m_reloadAct->setEnabled(false);
    m_settingsAct = tb->addAction(tr("Server-Einstellungen"));
    m_settingsAct->setEnabled(false);
    m_status = new QLabel(tr("nicht verbunden"), this);
    tb->addSeparator();
    tb->addWidget(m_status);

    // --- Channel-Tree ---
    m_model = new QStandardItemModel(this);
    m_model->setHorizontalHeaderLabels({tr("Name"), tr("ID")});
    m_tree = new QTreeView(this);
    m_tree->setModel(m_model);
    m_tree->setUniformRowHeights(true);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);

    // --- Detail-Grid ---
    m_detail = new QTableWidget(this);
    m_detail->setColumnCount(2);
    m_detail->setHorizontalHeaderLabels({tr("Eigenschaft"), tr("Wert")});
    m_detail->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_detail->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_detail->verticalHeader()->setVisible(false);
    m_detail->setEditTriggers(QAbstractItemView::NoEditTriggers);

    // --- Admin-Tabs (rechts): Details + Phase-3-Widgets ---
    m_tabs = new QTabWidget(this);
    m_tabs->addTab(m_detail, tr("Details"));
    m_perms = new PermissionsWidget(m_session, this);
    m_tabs->addTab(m_perms, tr("Berechtigungen"));
    m_groups = new GroupsWidget(m_session, this);
    m_tabs->addTab(m_groups, tr("Gruppen"));
    m_bansTokens = new BansTokensWidget(m_session, this);
    m_tabs->addTab(m_bansTokens, tr("Bans & Tokens"));
    m_maint = new MaintenanceWidget(m_session, this);
    m_tabs->addTab(m_maint, tr("Verwaltung"));

    // --- Konsole ---
    m_console = new QueryConsole(m_registry, this);

    auto* topSplit = new QSplitter(Qt::Horizontal, this);
    topSplit->addWidget(m_tree);
    topSplit->addWidget(m_tabs);
    topSplit->setStretchFactor(0, 1);
    topSplit->setStretchFactor(1, 2);

    auto* vSplit = new QSplitter(Qt::Vertical, this);
    vSplit->addWidget(topSplit);
    vSplit->addWidget(m_console);
    vSplit->setStretchFactor(0, 3);
    vSplit->setStretchFactor(1, 1);
    setCentralWidget(vSplit);

    // --- Reload-Coalescing für Events ---
    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(400);
    connect(&m_reloadTimer, &QTimer::timeout, this,
            [this] { m_session->reloadServerData(); });

    // --- Signale ---
    connect(actConnect, &QAction::triggered, this, &MainWindow::connectDialog);
    connect(m_reloadAct, &QAction::triggered, this,
            [this] { m_session->reloadServerData(); });
    connect(m_settingsAct, &QAction::triggered, this, [this] {
        ServerSettingsDialog dlg(m_session, m_session->currentSid(), this);
        dlg.exec();
    });
    connect(m_serverBox, &QComboBox::activated, this, [this](int idx) {
        m_session->selectServer(m_serverBox->itemData(idx).toInt());
    });
    connect(m_tree->selectionModel(), &QItemSelectionModel::currentChanged,
            this, [this](const QModelIndex& cur, const QModelIndex&) {
                if (!cur.isValid())
                    return;
                const auto props =
                    m_model->itemFromIndex(cur.siblingAtColumn(0))
                        ->data(Qt::UserRole)
                        .toMap();
                showDetail(props);
            });

    connect(m_session, &QuerySession::opened, this, [this](bool ok) {
        m_status->setText(ok ? (m_session->isSsh() ? tr("SSH verbunden")
                                                  : tr("WebQuery verbunden"))
                             : tr("Verbindung fehlgeschlagen"));
        m_console->setWebQuery(!m_session->isSsh());
        m_console->appendLine(ok ? tr("== verbunden ==")
                                 : tr("== Verbindung fehlgeschlagen =="));
    });
    connect(m_session, &QuerySession::serversLoaded, this,
            [this](const QList<QVariantMap>& rows) {
                m_servers = rows;
                m_serverBox->clear();
                for (const auto& s : rows)
                    m_serverBox->addItem(
                        QStringLiteral("%1 — %2")
                            .arg(s.value(QStringLiteral("virtualserver_id"))
                                     .toString(),
                                 s.value(QStringLiteral("virtualserver_name"))
                                     .toString()),
                        s.value(QStringLiteral("virtualserver_id")).toInt());
                m_serverBox->setEnabled(!rows.isEmpty());
                m_reloadAct->setEnabled(!rows.isEmpty());
                m_settingsAct->setEnabled(!rows.isEmpty());
                if (!rows.isEmpty())
                    m_session->selectServer(
                        m_serverBox->itemData(0).toInt());
            });
    connect(m_session, &QuerySession::channelsLoaded, this,
            [this](int, const QList<QVariantMap>& rows) {
                m_channels = rows;
                rebuildTree();
            });
    connect(m_session, &QuerySession::clientsLoaded, this,
            [this](int, const QList<QVariantMap>& rows) {
                m_clients = rows;
                rebuildTree();
            });
    connect(m_session, &QuerySession::serverInfoLoaded, this,
            [this](int, const QVariantMap& row) {
                m_serverInfo = row;
                // Serverwechsel → Admin-Tabs aktualisieren
                m_perms->reload();
                m_groups->reload();
                m_bansTokens->reload();
                m_maint->reload();
            });
    connect(m_session, &QuerySession::notifyEvent, this, [this](const QString& l) {
        m_console->appendLine(QStringLiteral("< ") + l);
        if (l.startsWith(QStringLiteral("notifychannel")) ||
            l.startsWith(QStringLiteral("notifyclient")) ||
            l.startsWith(QStringLiteral("notifyserver")))
            scheduleReload();
    });
    connect(m_session, &QuerySession::linkError, this,
            [this](const QString& m) {
                m_console->appendLine(QStringLiteral("! ") + m);
            });
    connect(m_session, &QuerySession::closed, this, [this] {
        m_status->setText(tr("nicht verbunden"));
        m_serverBox->setEnabled(false);
        m_reloadAct->setEnabled(false);
        m_settingsAct->setEnabled(false);
        m_console->appendLine(tr("== Verbindung geschlossen =="));
    });
    connect(m_console, &QueryConsole::commandSubmitted, this,
            [this](const Command& c, const QString& raw) {
                Command cc = c;
                // sid automatisch setzen, wenn Server gewählt und Befehl
                // kein Instanz-Befehl ist (Heuristik: alles außer bekannten
                // Instance-Commands läuft im Server-Kontext).
                static const QSet<QString> instanceCmds = {
                    QStringLiteral("version"), QStringLiteral("hostinfo"),
                    QStringLiteral("instanceinfo"), QStringLiteral("serverlist"),
                    QStringLiteral("servercreate"), QStringLiteral("login"),
                    QStringLiteral("logout"), QStringLiteral("quit"),
                    QStringLiteral("use"), QStringLiteral("whoami"),
                    QStringLiteral("permfind"), QStringLiteral("bindinglist"),
                };
                if (cc.sid == 0 && m_session->currentSid() != 0 &&
                    !instanceCmds.contains(cc.name))
                    cc.sid = m_session->currentSid();
                m_session->exec(cc, [this, raw](const QueryResult& r) {
                    m_console->logResult(raw, r);
                });
            });
}

MainWindow::~MainWindow() = default;

void MainWindow::connectDialog() {
    ConnectionDialog dlg(&m_store, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    const ConnectionProfile p = dlg.selectedProfile();
    m_console->appendLine(
        tr("== verbinde %1 (%2:%3, %4) ==")
            .arg(p.name.isEmpty() ? p.host : p.name)
            .arg(p.host)
            .arg(p.useSsh ? p.sshPort : p.httpPort)
            .arg(p.useSsh ? QStringLiteral("SSH")
                          : QStringLiteral("WebQuery")));
    m_status->setText(tr("verbinde…"));
    m_session->connectProfile(p);
}

void MainWindow::scheduleReload() {
    m_reloadTimer.start();
}

// Echte Sibling-Reihenfolge: channel_order enthält die cid des
// vorherigen Geschwisters (0 = erstes). Kette auflösen.
QList<QStandardItem*> MainWindow::orderSiblings(
    const QList<QVariantMap>& chans, const QString& pid) {
    QList<QVariantMap> sibs;
    for (const auto& c : chans)
        if (c.value(QStringLiteral("pid")).toString() == pid)
            sibs.append(c);

    QList<QVariantMap> ordered;
    QString prev = QStringLiteral("0");
    while (ordered.size() < sibs.size()) {
        bool found = false;
        for (const auto& c : sibs) {
            if (c.value(QStringLiteral("channel_order")).toString() == prev &&
                !ordered.contains(c)) {
                ordered.append(c);
                prev = c.value(QStringLiteral("cid")).toString();
                found = true;
                break;
            }
        }
        if (!found) { // Rest anhängen (Kette unvollständig)
            for (const auto& c : sibs)
                if (!ordered.contains(c))
                    ordered.append(c);
            break;
        }
    }

    QList<QStandardItem*> items;
    for (const auto& c : ordered) {
        auto* name = new QStandardItem(
            c.value(QStringLiteral("channel_name")).toString());
        auto* id = new QStandardItem(c.value(QStringLiteral("cid")).toString());
        name->setData(c, Qt::UserRole);
        name->setData(QStringLiteral("channel"), Qt::UserRole + 1);
        id->setFlags(id->flags() & ~Qt::ItemIsEditable);
        items.append(name);
        (void)id; // ID-Spalte wird beim Einfügen befüllt (s. rebuildTree)
    }
    return items;
}

void MainWindow::rebuildTree() {
    m_model->removeRows(0, m_model->rowCount());
    if (m_channels.isEmpty() && m_clients.isEmpty())
        return;

    auto* root = new QStandardItem(
        m_serverInfo.value(QStringLiteral("virtualserver_name"))
            .toString());
    root->setData(m_serverInfo, Qt::UserRole);
    root->setData(QStringLiteral("server"), Qt::UserRole + 1);
    m_model->appendRow(root);
    auto* rootId = new QStandardItem(
        m_serverInfo.value(QStringLiteral("virtualserver_id")).toString());
    m_model->setItem(0, 1, rootId);

    // Kanal-Items rekursiv (pid-Kette); Clients als Blätter darunter.
    QHash<QString, QStandardItem*> byCid;
    std::function<void(QStandardItem*, const QString&)> build =
        [&](QStandardItem* parent, const QString& pid) {
            for (auto* item : orderSiblings(m_channels, pid)) {
                const auto props = item->data(Qt::UserRole).toMap();
                const QString cid =
                    props.value(QStringLiteral("cid")).toString();
                auto* idItem = new QStandardItem(cid);
                parent->appendRow({item, idItem});
                byCid.insert(cid, item);
                build(item, cid);
            }
        };
    build(root, QStringLiteral("0"));

    for (const auto& cl : m_clients) {
        const QString cid = cl.value(QStringLiteral("cid")).toString();
        auto* parent = byCid.value(cid, root);
        auto* name = new QStandardItem(
            cl.value(QStringLiteral("client_nickname")).toString());
        name->setData(cl, Qt::UserRole);
        name->setData(QStringLiteral("client"), Qt::UserRole + 1);
        auto* id = new QStandardItem(
            cl.value(QStringLiteral("clid")).toString());
        parent->appendRow({name, id});
    }

    m_tree->expandAll();
}

void MainWindow::showDetail(const QVariantMap& props) {
    QStringList keys = props.keys();
    keys.sort();
    m_detail->setRowCount(keys.size());
    for (int i = 0; i < keys.size(); ++i) {
        m_detail->setItem(i, 0, new QTableWidgetItem(keys[i]));
        m_detail->setItem(
            i, 1, new QTableWidgetItem(props.value(keys[i]).toString()));
    }
}
