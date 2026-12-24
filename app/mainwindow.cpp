#include "mainwindow.h"
#include "banstokenswidget.h"
#include "connectiondialog.h"
#include "fileswidget.h"
#include "groupswidget.h"
#include "maintenancewidget.h"
#include "miscwidget.h"
#include "statswidget.h"
#include "userdbwidget.h"
#include "permissionswidget.h"
#include "serverwidget.h"
#include "permoverviewdialog.h"
#include "helpdialog.h"
#include "queryconsole.h"
#include "serversettingsdialog.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDateTime>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QMessageBox>
#include <QMimeData>
#include <QProcess>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QSplitter>
#include <QVBoxLayout>
#include <QStandardItemModel>
#include <QStatusBar>
#include <QSysInfo>
#include <QTableWidget>
#include <QTabWidget>
#include <QToolBar>
#include <QTreeView>

// Zugriffsbrücke: dropIndicatorPosition() samt Enum ist protected.
class ChanTree : public QTreeView {
public:
    using QTreeView::QTreeView;
    enum class DropAt { On, Above, Below, Viewport };
    DropAt dropPos() const {
        switch (dropIndicatorPosition()) {
        case AboveItem:
            return DropAt::Above;
        case BelowItem:
            return DropAt::Below;
        case OnViewport:
            return DropAt::Viewport;
        default:
            return DropAt::On;
        }
    }
};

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
    m_newChanAct = tb->addAction(tr("Neuer Channel…"));
    m_newChanAct->setEnabled(false);
    connect(m_newChanAct, &QAction::triggered, this,
            [this] { channelCreateDialog(QStringLiteral("0")); });
    m_settingsAct = tb->addAction(tr("Server-Einstellungen"));
    m_settingsAct->setEnabled(false);
    m_status = new QLabel(tr("nicht verbunden"), this);
    tb->addSeparator();
    tb->addWidget(m_status);

    // --- Sprachmenü: Wahl persistiert + Auto-Relaunch auf Wunsch ---
    auto* langMenu = menuBar()->addMenu(tr("Sprache"));
    QSettings langCfgNow(QStringLiteral("TS6Admin"),
                         QStringLiteral("TS6Admin"));
    const QString curLang =
        langCfgNow.value(QStringLiteral("language"),
                         QLocale::system().name().left(2))
            .toString();
    const QPair<QString, QString> langs[] = {
        {QStringLiteral("de"), QStringLiteral("Deutsch")},
        {QStringLiteral("en"), QStringLiteral("English")},
        {QStringLiteral("fr"), QStringLiteral("Français")},
    };
    for (const auto& l : langs) {
        auto* a = langMenu->addAction(l.second, this, [this, l] {
            QSettings cfg(QStringLiteral("TS6Admin"),
                          QStringLiteral("TS6Admin"));
            cfg.setValue(QStringLiteral("language"), l.first);
            if (QMessageBox::question(
                    this, tr("Sprache"),
                    tr("Sprache auf „%1“ umstellen?\n"
                       "Die Anwendung startet dazu neu.")
                        .arg(l.second)) == QMessageBox::Yes) {
                QProcess::startDetached(
                    QCoreApplication::applicationFilePath(), {});
                QCoreApplication::quit();
            }
        });
        a->setCheckable(true);
        a->setChecked(l.first == curLang);
    }

    // --- Hilfe-Menü: Befehlsreferenz + Über-Dialog ---
    auto* helpMenu = menuBar()->addMenu(tr("Hilfe"));
    helpMenu->addAction(tr("Überblick & Bedienung…"), this, [this] {
        HelpDialog::overview(this);
    });
    helpMenu->addAction(tr("Befehlsreferenz…"), this, [this] {
        HelpDialog dlg(m_registry, this);
        dlg.exec();
    });
    helpMenu->addAction(tr("Über TS6-Admin…"), this, [this] {
        QMessageBox::about(
            this, tr("Über TS6-Admin"),
            tr("<h3>TS6-Admin %1</h3>"
               "<p>Nativer Admin-Client für TeamSpeak 6-Server<br/>"
               "(QueryConsole, Rechte-Editor, Gruppen, Bans, Dateien, "
               "User-DB — YaTQA-Parität).</p>"
               "<p>Qt %2 · %3 · Build %4<br/>"
               "Org: lordaeron-priv (privates Repo)</p>")
                .arg(QStringLiteral(APP_VERSION),
                     QString::fromLatin1(qVersion()),
                     QSysInfo::prettyProductName(),
                     QStringLiteral(__DATE__)));
    });

    // --- Channel-Tree ---
    m_model = new QStandardItemModel(this);
    m_model->setHorizontalHeaderLabels({tr("Name"), tr("ID")});
    m_tree = new ChanTree(this);
    m_tree->setModel(m_model);
    m_tree->setUniformRowHeights(true);
    m_tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeView::customContextMenuRequested, this,
            &MainWindow::onTreeMenu);
    // Drag&Drop: Client→Channel = clientmove, Channel→Channel = channelmove
    m_tree->setDragEnabled(true);
    m_tree->setDropIndicatorShown(true);
    m_tree->viewport()->setAcceptDrops(true);
    m_tree->viewport()->installEventFilter(this);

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
    m_stats = new StatsWidget(m_session, this);
    m_tabs->addTab(m_stats, tr("Statistik"));
    m_server = new ServerWidget(m_session, this);
    m_tabs->addTab(m_server, tr("Server"));
    m_tabs->addTab(m_detail, tr("Details"));
    m_perms = new PermissionsWidget(m_session, this);
    m_tabs->addTab(m_perms, tr("Berechtigungen"));
    m_groups = new GroupsWidget(m_session, this);
    m_tabs->addTab(m_groups, tr("Gruppen"));
    m_bansTokens = new BansTokensWidget(m_session, this);
    m_tabs->addTab(m_bansTokens, tr("Bans & Tokens"));
    m_maint = new MaintenanceWidget(m_session, this);
    m_tabs->addTab(m_maint, tr("Verwaltung"));
    m_files = new FilesWidget(m_session, this);
    m_tabs->addTab(m_files, tr("Dateien"));
    m_userDb = new UserDbWidget(m_session, this);
    m_tabs->addTab(m_userDb, tr("User-DB"));
    m_misc = new MiscWidget(m_session, this);
    m_tabs->addTab(m_misc, tr("Sonstiges"));

    // Lazy-Tab-Loading: Tabs laden ihre Daten erst beim ersten
    // Anzeigen (nach serverinfo markieren wir alle als „dirty" —
    // activateCurrentTab laedt nur den sichtbaren neu).
    m_tabLoaders = {
        {m_stats, [this] { m_stats->reload(); }},
        {m_server, [this] { m_server->reload(); }},
        {m_perms, [this] { m_perms->reload(); }},
        {m_groups, [this] { m_groups->reload(); }},
        {m_bansTokens, [this] { m_bansTokens->reload(); }},
        {m_maint, [this] { m_maint->reload(); }},
        {m_files, [this] { m_files->reload(); }},
        {m_userDb, [this] { m_userDb->reload(); }},
        {m_misc, [this] { m_misc->reload(); }},
    };
    connect(m_tabs, &QTabWidget::currentChanged, this,
            [this](int) { activateCurrentTab(); });

    // --- Konsole (mit sichtbarer Überschrift) ---
    m_console = new QueryConsole(m_registry, this);
    auto* consoleBox = new QWidget(this);
    auto* consoleLay = new QVBoxLayout(consoleBox);
    consoleLay->setContentsMargins(0, 0, 0, 0);
    auto* consoleTitle =
        new QLabel(tr("Konsole — ServerQuery (Eingabe ↓, "
                      "History ↑/↓)"), this);
    consoleTitle->setStyleSheet(
        QStringLiteral("font-weight:bold;padding:2px 4px;"));
    consoleLay->addWidget(consoleTitle);
    consoleLay->addWidget(m_console);

    auto* topSplit = new QSplitter(Qt::Horizontal, this);
    topSplit->addWidget(m_tree);
    topSplit->addWidget(m_tabs);
    topSplit->setStretchFactor(0, 1);
    topSplit->setStretchFactor(1, 2);

    auto* vSplit = new QSplitter(Qt::Vertical, this);
    vSplit->addWidget(topSplit);
    vSplit->addWidget(consoleBox);
    vSplit->setStretchFactor(0, 3);
    vSplit->setStretchFactor(1, 1);
    setCentralWidget(vSplit);
    m_topSplit = topSplit;
    m_vSplit = vSplit;

    // Fenster-Geometrie/Splitter wiederherstellen
    {
        QSettings ui(QStringLiteral("TS6Admin"), QStringLiteral("TS6Admin"));
        if (ui.contains(QStringLiteral("geometry")))
            restoreGeometry(
                ui.value(QStringLiteral("geometry")).toByteArray());
        if (ui.contains(QStringLiteral("state")))
            restoreState(ui.value(QStringLiteral("state")).toByteArray());
        if (ui.contains(QStringLiteral("splitTop")))
            topSplit->restoreState(
                ui.value(QStringLiteral("splitTop")).toByteArray());
        if (ui.contains(QStringLiteral("splitV")))
            vSplit->restoreState(
                ui.value(QStringLiteral("splitV")).toByteArray());
    }

    // --- Reload-Coalescing für Events ---
    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(400);
    connect(&m_reloadTimer, &QTimer::timeout, this,
            [this] { m_session->reloadServerData(); });

    // GUI-Loop-Watchdog: Timer-Verspaetung misst Eventloop-Blockierung.
    // Meldet Stalls >1,5 s in der Konsole (NR-Freeze-Diagnose).
    {
        auto* wd = new QTimer(this);
        auto* last = new qint64(QDateTime::currentMSecsSinceEpoch());
        wd->setInterval(250);
        connect(wd, &QTimer::timeout, this, [this, last, wd] {
            const qint64 now = QDateTime::currentMSecsSinceEpoch();
            const qint64 span = now - *last;
            *last = now;
            if (span - wd->interval() > 1500)
                m_console->appendLine(
                    tr("! GUI-Loop blockierte %1 ms").arg(span));
        });
        wd->start();
    }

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
                m_newChanAct->setEnabled(!rows.isEmpty());
                if (!rows.isEmpty())
                    m_session->selectServer(
                        m_serverBox->itemData(0).toInt());
            });
    connect(m_session, &QuerySession::channelsLoaded, this,
            [this](int, const QList<QVariantMap>& rows) {
                m_channels = rows;
                QElapsedTimer t;
                t.start();
                rebuildTree();
                logIfSlow(QStringLiteral("rebuildTree"), t.elapsed());
            });
    connect(m_session, &QuerySession::clientsLoaded, this,
            [this](int, const QList<QVariantMap>& rows) {
                m_clients = rows;
                QElapsedTimer t;
                t.start();
                rebuildTree();
                logIfSlow(QStringLiteral("rebuildTree"), t.elapsed());
            });
    connect(m_session, &QuerySession::serverInfoLoaded, this,
            [this](int, const QVariantMap& row) {
                m_serverInfo = row;
                // Server-Version in die Statuszeile
                const QString ver =
                    row.value(QStringLiteral("virtualserver_version"))
                        .toString()
                        .split(QLatin1Char('\n'))
                        .first()
                        .trimmed();
                if (!ver.isEmpty())
                    m_status->setText(
                        (m_session->isSsh() ? tr("SSH verbunden")
                                            : tr("WebQuery verbunden"))
                        + QStringLiteral(" — ") + ver);
                // Root-Item kann vor serverinfo gebaut worden sein →
                // Name/Props nachziehen, sonst leere Details am Root
                if (auto* root = m_model->item(0)) {
                    root->setText(row.value(QStringLiteral(
                                      "virtualserver_name"))
                                      .toString());
                    root->setData(row, Qt::UserRole);
                    root->setData(QStringLiteral("server"),
                                  Qt::UserRole + 1);
                    // Root aktuell selektiert → Grid mit echten Daten
                    // nachziehen (war mit leerer Map befüllt worden)
                    const QModelIndex cur = m_tree->currentIndex();
                    if (!cur.isValid() ||
                        m_model->itemFromIndex(
                            cur.siblingAtColumn(0)) == root)
                        showDetail(row);
                }
                // Serverwechsel/neue serverinfo → alle Tabs dirty;
                // nur der aktuell sichtbare laedt sofort (Lazy-Load)
                m_cleanTabs.clear();
                activateCurrentTab();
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
    connect(m_session, &QuerySession::slowCallback, this,
            [this](const QString& name, qint64 ms) {
                m_console->appendLine(
                    tr("! Callback „%1“ dauerte %2 ms").arg(name).arg(ms));
            });
    connect(m_perms, &PermissionsWidget::diagLine, this,
            [this](const QString& m) {
                m_console->appendLine(QStringLiteral("! ") + m);
            });
    connect(m_session, &QuerySession::commandFailed, this,
            [this](const QString& name, int code, const QString& msg) {
                m_console->appendLine(
                    QStringLiteral("! %1: error id=%2 %3")
                        .arg(name)
                        .arg(code)
                        .arg(msg));
            });
    connect(m_session, &QuerySession::closed, this, [this] {
        m_status->setText(tr("nicht verbunden"));
        m_serverBox->setEnabled(false);
        m_reloadAct->setEnabled(false);
        m_settingsAct->setEnabled(false);
        m_newChanAct->setEnabled(false);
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

void MainWindow::logIfSlow(const QString& what, qint64 ms) const {
    if (ms > 100)
        m_console->appendLine(tr("! %1 dauerte %2 ms").arg(what).arg(ms));
}

// Laedt den aktuell sichtbaren Tab — aber nur, wenn er seit dem
// letzten serverinfo noch „dirty" ist (Lazy-Loading: nicht-sichtbare
// Tabs werden gar nicht erst geladen).
void MainWindow::activateCurrentTab() {
    QWidget* w = m_tabs->currentWidget();
    const auto it = m_tabLoaders.constFind(w);
    if (it == m_tabLoaders.constEnd())
        return; // Details-Tab hat keinen Loader
    if (m_cleanTabs.contains(w))
        return; // schon geladen seit letztem serverinfo
    m_cleanTabs.insert(w);
    it.value()();
}

// Echte Sibling-Reihenfolge: channel_order enthält die cid des
// vorherigen Geschwisters (0 = erstes). Kette auflösen.
static QList<QVariantMap> orderByChain(const QList<QVariantMap>& chans,
                                       const QString& pid) {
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
    return ordered;
}

QList<QVariantMap> MainWindow::orderedChannels(const QString& pid) const {
    return orderByChain(m_channels, pid);
}

QList<QStandardItem*> MainWindow::orderSiblings(
    const QList<QVariantMap>& chans, const QString& pid) {
    const QList<QVariantMap> ordered = orderByChain(chans, pid);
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
    // Selektion über den Rebuild retten (Typ + Schlüssel merken)
    QString selType, selId;
    if (const QModelIndex cur = m_tree->currentIndex(); cur.isValid()) {
        if (auto* it = m_model->itemFromIndex(cur.siblingAtColumn(0))) {
            selType = it->data(Qt::UserRole + 1).toString();
            const auto p = it->data(Qt::UserRole).toMap();
            selId = p.value(selType == QStringLiteral("client")
                                ? QStringLiteral("client_database_id")
                                : QStringLiteral("cid"))
                        .toString();
        }
    }

    m_tree->setUpdatesEnabled(false);
    m_model->removeRows(0, m_model->rowCount());
    if (m_channels.isEmpty() && m_clients.isEmpty()) {
        m_tree->setUpdatesEnabled(true);
        return;
    }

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

    QHash<QString, QStandardItem*> byClid;
    for (const auto& cl : m_clients) {
        const QString cid = cl.value(QStringLiteral("cid")).toString();
        auto* parent = byCid.value(cid, root);
        auto* name = new QStandardItem(
            cl.value(QStringLiteral("client_nickname")).toString());
        name->setData(cl, Qt::UserRole);
        name->setData(QStringLiteral("client"), Qt::UserRole + 1);
        auto* id = new QStandardItem(
            cl.value(QStringLiteral("clid")).toString());
        byClid.insert(
            cl.value(QStringLiteral("client_database_id")).toString(),
            name);
        parent->appendRow({name, id});
    }

    m_tree->expandAll();
    // Gemerkte Selektion wiederherstellen, sonst Root → Details nie leer
    QStandardItem* sel = selType == QStringLiteral("client")
                             ? byClid.value(selId)
                             : byCid.value(selId, root);
    m_tree->setCurrentIndex(sel->index().siblingAtColumn(0));
    m_tree->setUpdatesEnabled(true);
}

// ---------- Tree-Kontextmenü (Channel/Client-Aktionen) ----------

void MainWindow::onTreeMenu(const QPoint& pos) {
    const QModelIndex idx = m_tree->indexAt(pos);
    if (!m_session->isOpen())
        return;
    if (!idx.isValid()) {
        // Leerraum: Top-Level-Channel anbieten
        QMenu menu(this);
        auto* aNew = menu.addAction(tr("Neuer Channel…"));
        if (menu.exec(m_tree->viewport()->mapToGlobal(pos)) == aNew)
            channelCreateDialog(QStringLiteral("0"));
        return;
    }
    auto* item = m_model->itemFromIndex(idx.siblingAtColumn(0));
    const QString type = item->data(Qt::UserRole + 1).toString();
    const QVariantMap props = item->data(Qt::UserRole).toMap();
    const int sid = m_session->currentSid();
    QMenu menu(this);
    QAction* chosen = nullptr;

    if (type == QStringLiteral("channel") || type == QStringLiteral("server")) {
        auto* aNew = menu.addAction(
            type == QStringLiteral("channel") ? tr("Neuer Sub-Channel…")
                                              : tr("Neuer Channel…"));
        QAction* aEdit = nullptr;
        QAction* aMove = nullptr;
        QAction* aDel = nullptr;
        if (type == QStringLiteral("channel")) {
            aEdit = menu.addAction(tr("Channel bearbeiten…"));
            aMove = menu.addAction(tr("Verschieben…"));
            menu.addSeparator();
            aDel = menu.addAction(tr("Channel löschen"));
        }
        chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        const QString pid =
            type == QStringLiteral("channel")
                ? props[QStringLiteral("cid")].toString()
                : QStringLiteral("0");
        if (chosen == aNew)
            channelCreateDialog(pid);
        else if (aEdit && chosen == aEdit)
            channelEditDialog(props);
        else if (aMove && chosen == aMove)
            channelMoveDialog(props[QStringLiteral("cid")].toString());
        else if (aDel && chosen == aDel) {
            if (QMessageBox::question(
                    this, tr("Channel löschen"),
                    tr("„%1“ inkl. Sub-Channels löschen (force=1)?")
                        .arg(props[QStringLiteral("channel_name")]
                                 .toString())) == QMessageBox::Yes)
                m_session->exec(
                    Command(QStringLiteral("channeldelete"), sid)
                        .param(QStringLiteral("cid"),
                               props[QStringLiteral("cid")].toString())
                        .param(QStringLiteral("force"), QStringLiteral("1")),
                    [this](const QueryResult& r) {
                        if (!r.ok())
                            QMessageBox::warning(this, tr("channeldelete"),
                                                 r.message);
                    });
        }
    } else if (type == QStringLiteral("client")) {
        const QString clid = props[QStringLiteral("clid")].toString();
        const QString cldbid =
            props[QStringLiteral("client_database_id")].toString();
        const QString nick =
            props[QStringLiteral("client_nickname")].toString();
        auto* aMsg = menu.addAction(tr("Nachricht senden…"));
        auto* aPoke = menu.addAction(tr("Poken…"));
        auto* aMove = menu.addAction(tr("In Channel verschieben…"));
        auto* aKickC = menu.addAction(tr("Kick aus Channel…"));
        auto* aKickS = menu.addAction(tr("Kick vom Server…"));
        auto* aBan = menu.addAction(tr("Bannen…"));
        menu.addSeparator();
        auto* aPerm = menu.addAction(tr("Effektive Rechte…"));
        chosen = menu.exec(m_tree->viewport()->mapToGlobal(pos));
        if (!chosen)
            return;
        const auto reload = [this](const QueryResult& r) {
            if (!r.ok())
                QMessageBox::warning(this, tr("Query"),
                                     tr("Fehler %1: %2")
                                         .arg(r.code).arg(r.message));
        };
        if (chosen == aMsg || chosen == aPoke) {
            bool ok = false;
            const QString msg = QInputDialog::getText(
                this, chosen->text(), tr("Nachricht:"),
                QLineEdit::Normal, {}, &ok);
            if (!ok || msg.isEmpty())
                return;
            Command c(chosen == aMsg ? QStringLiteral("sendtextmessage")
                                     : QStringLiteral("clientpoke"),
                      sid);
            if (chosen == aMsg)
                c.param(QStringLiteral("targetmode"), QStringLiteral("1"))
                    .param(QStringLiteral("target"), clid);
            else
                c.param(QStringLiteral("clid"), clid);
            m_session->exec(c.param(QStringLiteral("msg"), msg), reload);
        } else if (chosen == aMove) {
            const QString cid = pickChannel(tr("Client verschieben"));
            if (cid.isEmpty())
                return;
            m_session->exec(Command(QStringLiteral("clientmove"), sid)
                                .param(QStringLiteral("clid"), clid)
                                .param(QStringLiteral("cid"), cid),
                            reload);
        } else if (chosen == aKickC || chosen == aKickS) {
            bool ok = false;
            const QString reason = QInputDialog::getText(
                this, chosen->text(), tr("Grund (optional):"),
                QLineEdit::Normal, {}, &ok);
            if (!ok)
                return;
            Command c(QStringLiteral("clientkick"), sid);
            c.param(QStringLiteral("clid"), clid)
                .param(QStringLiteral("reasonid"),
                       chosen == aKickC ? QStringLiteral("4")
                                        : QStringLiteral("5"));
            if (!reason.isEmpty())
                c.param(QStringLiteral("reasonmsg"), reason);
            m_session->exec(c, reload);
        } else if (chosen == aBan) {
            bool ok = false;
            const int secs = QInputDialog::getInt(
                this, tr("Bannen"),
                tr("Dauer in Sekunden (0 = permanent):"), 0, 0,
                86400 * 365, 60, &ok);
            if (!ok)
                return;
            const QString reason = QInputDialog::getText(
                this, tr("Bannen"), tr("Grund (optional):"));
            Command c(QStringLiteral("banclient"), sid);
            c.param(QStringLiteral("clid"), clid)
                .param(QStringLiteral("time"), QString::number(secs));
            if (!reason.isEmpty())
                c.param(QStringLiteral("banreason"), reason);
            m_session->exec(c, reload);
        } else if (chosen == aPerm) {
            PermOverviewDialog dlg(m_session,
                                   props[QStringLiteral("cid")].toInt(),
                                   cldbid.toInt(), nick, this);
            dlg.exec();
        }
    }
    (void)sid;
}

// Channel-Auswahl-Dialog (für move-Aktionen)
QString MainWindow::pickChannel(const QString& title,
                                const QString& excludeCid) {
    QDialog dlg(this);
    dlg.setWindowTitle(title);
    auto* lay = new QVBoxLayout(&dlg);
    auto* combo = new QComboBox(&dlg);
    for (const auto& c : m_channels) {
        const QString cid = c[QStringLiteral("cid")].toString();
        if (cid == excludeCid)
            continue;
        combo->addItem(
            QStringLiteral("%1 (%2)")
                .arg(c[QStringLiteral("channel_name")].toString(), cid),
            cid);
    }
    lay->addWidget(combo);
    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    lay->addWidget(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted || combo->currentIndex() < 0)
        return {};
    return combo->currentData().toString();
}

void MainWindow::channelCreateDialog(const QString& cpid) {
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Neuer Channel"));
    auto* form = new QFormLayout(&dlg);
    auto* name = new QLineEdit(&dlg);
    auto* topic = new QLineEdit(&dlg);
    auto* pw = new QLineEdit(&dlg);
    pw->setEchoMode(QLineEdit::Password);
    auto* mode = new QComboBox(&dlg);
    mode->addItems({tr("permanent"), tr("semi-permanent"), tr("temporary")});
    auto* maxc = new QSpinBox(&dlg);
    maxc->setRange(-1, 1000);
    maxc->setValue(-1);
    maxc->setSpecialValueText(tr("unbegrenzt (-1)"));
    auto* orderBox = new QComboBox(&dlg);
    orderBox->addItem(tr("— ganz oben —"), QStringLiteral("0"));
    for (const auto& s : orderedChannels(cpid))
        orderBox->addItem(
            tr("unterhalb von %1 (%2)")
                .arg(s[QStringLiteral("channel_name")].toString(),
                     s[QStringLiteral("cid")].toString()),
            s[QStringLiteral("cid")].toString());
    orderBox->setCurrentIndex(orderBox->count() - 1); // Default: ganz unten
    form->addRow(tr("Name"), name);
    form->addRow(tr("Topic"), topic);
    form->addRow(tr("Passwort"), pw);
    form->addRow(tr("Typ"), mode);
    form->addRow(tr("Max. Clients"), maxc);
    form->addRow(tr("Einordnen"), orderBox);
    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted || name->text().isEmpty())
        return;

    Command c(QStringLiteral("channelcreate"), m_session->currentSid());
    c.param(QStringLiteral("channel_name"), name->text())
        .param(QStringLiteral("cpid"), cpid);
    static const char* flagKeys[] = {
        "channel_flag_permanent", "channel_flag_semi_permanent",
        "channel_flag_temporary"};
    c.param(QString::fromLatin1(flagKeys[mode->currentIndex()]),
            QStringLiteral("1"));
    if (!topic->text().isEmpty())
        c.param(QStringLiteral("channel_topic"), topic->text());
    if (!pw->text().isEmpty())
        c.param(QStringLiteral("channel_password"), pw->text());
    if (maxc->value() != -1)
        c.param(QStringLiteral("channel_maxclients"),
                QString::number(maxc->value()));
    c.param(QStringLiteral("channel_order"),
            orderBox->currentData().toString());
    m_session->exec(c, [this](const QueryResult& r) {
        if (r.ok())
            m_session->reloadServerData();
        else
            QMessageBox::warning(this, tr("channelcreate"),
                                 tr("Fehler %1: %2")
                                     .arg(r.code).arg(r.message));
    });
}

void MainWindow::channelEditDialog(const QVariantMap& props) {
    const QString cid = props[QStringLiteral("cid")].toString();
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Channel bearbeiten — %1")
                           .arg(props[QStringLiteral("channel_name")]
                                    .toString()));
    auto* form = new QFormLayout(&dlg);
    auto mk = [&](const char* label, const char* key, bool pw = false) {
        auto* le = new QLineEdit(props.value(QString::fromLatin1(key))
                                     .toString(),
                                 &dlg);
        if (pw)
            le->setEchoMode(QLineEdit::Password);
        form->addRow(tr(label), le);
        return le;
    };
    auto* name = mk("Name", "channel_name");
    auto* topic = mk("Topic", "channel_topic");
    auto* pw = mk("Passwort", "channel_password", true);
    auto* maxc = mk("Max. Clients", "channel_maxclients");
    auto* qual = mk("Codec-Qualität", "channel_codec_quality");
    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted)
        return;

    // Nur geänderte Felder senden
    Command c(QStringLiteral("channeledit"), m_session->currentSid());
    c.param(QStringLiteral("cid"), cid);
    int changed = 0;
    const QPair<QLineEdit*, const char*> fields[] = {
        {name, "channel_name"},       {topic, "channel_topic"},
        {pw, "channel_password"},     {maxc, "channel_maxclients"},
        {qual, "channel_codec_quality"},
    };
    for (const auto& f : fields) {
        const QString old =
            props.value(QString::fromLatin1(f.second)).toString();
        if (f.first->text() != old) {
            c.param(QString::fromLatin1(f.second), f.first->text());
            ++changed;
        }
    }
    if (!changed)
        return;
    m_session->exec(c, [this](const QueryResult& r) {
        if (r.ok())
            m_session->reloadServerData();
        else
            QMessageBox::warning(this, tr("channeledit"),
                                 tr("Fehler %1: %2")
                                     .arg(r.code).arg(r.message));
    });
}

// Alle cids im Subtree von rootCid (inkl. rootCid) — Zyklus-Schutz.
static QSet<QString> subtreeIds(const QList<QVariantMap>& chans,
                                const QString& rootCid) {
    QSet<QString> ids{rootCid};
    int grown;
    do {
        grown = ids.size();
        for (const auto& c : chans)
            if (ids.contains(c.value(QStringLiteral("pid")).toString()))
                ids.insert(c.value(QStringLiteral("cid")).toString());
    } while (ids.size() > grown);
    return ids;
}

void MainWindow::channelMoveDialog(const QString& cid) {
    const auto cur = std::find_if(
        m_channels.begin(), m_channels.end(), [&](const QVariantMap& c) {
            return c.value(QStringLiteral("cid")).toString() == cid;
        });
    if (cur == m_channels.end())
        return;
    const QString curPid = cur->value(QStringLiteral("pid")).toString();
    const QString curOrder =
        cur->value(QStringLiteral("channel_order")).toString();
    const QSet<QString> selfTree = subtreeIds(m_channels, cid);

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Channel verschieben"));
    auto* form = new QFormLayout(&dlg);
    auto* parent = new QComboBox(&dlg);
    parent->addItem(tr("— Server-Root —"), QStringLiteral("0"));
    for (const auto& c : m_channels) {
        const QString ccid = c.value(QStringLiteral("cid")).toString();
        if (selfTree.contains(ccid))
            continue;
        parent->addItem(
            QStringLiteral("%1 (%2)")
                .arg(c.value(QStringLiteral("channel_name")).toString(),
                     ccid),
            ccid);
    }
    parent->setCurrentIndex(parent->findData(curPid)); // aktueller Parent
    auto* order = new QComboBox(&dlg);
    auto fillOrder = [&] {
        order->clear();
        order->addItem(tr("— ganz oben —"), QStringLiteral("0"));
        for (const auto& s :
             orderedChannels(parent->currentData().toString())) {
            const QString scid =
                s.value(QStringLiteral("cid")).toString();
            if (scid == cid)
                continue;
            order->addItem(
                tr("unterhalb von %1 (%2)")
                    .arg(s.value(QStringLiteral("channel_name"))
                             .toString(),
                         scid),
                scid);
        }
        // Aktuelle Position vorselektieren (oder ganz unten)
        const int idx = order->findData(curOrder);
        order->setCurrentIndex(idx >= 0 ? idx : order->count() - 1);
    };
    connect(parent, &QComboBox::currentIndexChanged, &dlg,
            [fillOrder](int) { fillOrder(); });
    fillOrder();
    form->addRow(tr("Neuer Parent"), parent);
    form->addRow(tr("Einordnen"), order);
    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted)
        return;
    moveChannel(cid, parent->currentData().toString(),
                order->currentData().toString());
}

// channelmove = Parent-Wechsel; gleicher Parent → TS6 lehnt ab (770),
// Reorder dort via channeledit channel_order (live verifiziert beta15.1).
void MainWindow::moveChannel(const QString& cid, const QString& newPid,
                             const QString& orderCid) {
    const auto cur = std::find_if(
        m_channels.begin(), m_channels.end(), [&](const QVariantMap& c) {
            return c.value(QStringLiteral("cid")).toString() == cid;
        });
    if (cur == m_channels.end())
        return;
    const bool sameParent =
        cur->value(QStringLiteral("pid")).toString() == newPid;
    if (sameParent &&
        cur->value(QStringLiteral("channel_order")).toString() == orderCid)
        return; // keine Änderung

    Command c(sameParent ? QStringLiteral("channeledit")
                         : QStringLiteral("channelmove"),
              m_session->currentSid());
    c.param(QStringLiteral("cid"), cid);
    if (sameParent)
        c.param(QStringLiteral("channel_order"), orderCid);
    else
        c.param(QStringLiteral("cpid"), newPid)
            .param(QStringLiteral("order"), orderCid);
    m_session->exec(c, [this, sameParent](const QueryResult& r) {
        if (r.ok())
            m_session->reloadServerData();
        else
            QMessageBox::warning(
                this,
                sameParent ? tr("channeledit") : tr("channelmove"),
                tr("Fehler %1: %2").arg(r.code).arg(r.message));
    });
}

void MainWindow::showDetail(const QVariantMap& props) {
    QStringList keys = props.keys();
    keys.sort();
    m_detail->setUpdatesEnabled(false);
    auto* dh = m_detail->horizontalHeader();
    const auto dm0 = dh->sectionResizeMode(0);
    dh->setSectionResizeMode(0, QHeaderView::Fixed);
    m_detail->setRowCount(keys.size());
    for (int i = 0; i < keys.size(); ++i) {
        m_detail->setItem(i, 0, new QTableWidgetItem(keys[i]));
        m_detail->setItem(
            i, 1, new QTableWidgetItem(props.value(keys[i]).toString()));
    }
    dh->setSectionResizeMode(0, dm0);
    m_detail->setUpdatesEnabled(true);
}

// ---------- Drag&Drop + Geometrie ----------

bool MainWindow::eventFilter(QObject* o, QEvent* e) {
    if (o != m_tree->viewport() || !m_session->isOpen())
        return QMainWindow::eventFilter(o, e);
    auto* de = static_cast<QDropEvent*>(e);
    switch (e->type()) {
    case QEvent::DragEnter:
    case QEvent::DragMove:
        // durchlassen → View zeigt Drop-Indikator
        return QMainWindow::eventFilter(o, e);
    case QEvent::Drop: {
        const QModelIndex dst =
            m_tree->indexAt(de->position().toPoint());
        const QModelIndex src = m_tree->currentIndex();
        de->setDropAction(Qt::IgnoreAction);
        de->accept(); // Modell nicht anfassen — Server ist die Wahrheit
        if (src.isValid() && dst.isValid())
            handleTreeDrop(src, dst);
        return true;
    }
    default:
        break;
    }
    return QMainWindow::eventFilter(o, e);
}

void MainWindow::handleTreeDrop(const QModelIndex& src,
                                const QModelIndex& dst) {
    auto* si = m_model->itemFromIndex(src.siblingAtColumn(0));
    auto* di = m_model->itemFromIndex(dst.siblingAtColumn(0));
    if (!si || !di || si == di)
        return;
    const QString st = si->data(Qt::UserRole + 1).toString();
    const QString dt = di->data(Qt::UserRole + 1).toString();
    const QVariantMap sp = si->data(Qt::UserRole).toMap();
    const QVariantMap dp = di->data(Qt::UserRole).toMap();
    const int sid = m_session->currentSid();

    if (st == QStringLiteral("client") &&
        (dt == QStringLiteral("channel") ||
         dt == QStringLiteral("server"))) {
        // Client in Channel ziehen → clientmove (cpw leer)
        const QString cid = dt == QStringLiteral("channel")
                                ? dp[QStringLiteral("cid")].toString()
                                : QStringLiteral("0");
        if (cid == QStringLiteral("0"))
            return; // "in Server" ergibt keinen Sinn
        m_session->exec(
            Command(QStringLiteral("clientmove"), sid)
                .param(QStringLiteral("clid"),
                       sp[QStringLiteral("clid")].toString())
                .param(QStringLiteral("cid"), cid),
            [this](const QueryResult& r) {
                if (!r.ok())
                    QMessageBox::warning(this, tr("clientmove"),
                                         r.message);
                m_session->reloadServerData();
            });
    } else if (st == QStringLiteral("channel") &&
               (dt == QStringLiteral("channel") ||
                dt == QStringLiteral("server"))) {
        const QString cid = sp[QStringLiteral("cid")].toString();
        QString newPid, orderCid;
        if (dt == QStringLiteral("server")) {
            // Auf Server-Root → ganz unten auf Top-Level
            const auto top = orderedChannels(QStringLiteral("0"));
            newPid = QStringLiteral("0");
            orderCid = top.isEmpty()
                           ? QStringLiteral("0")
                           : top.last().value(QStringLiteral("cid"))
                                 .toString();
        } else {
            switch (static_cast<ChanTree*>(m_tree)->dropPos()) {
            case ChanTree::DropAt::Above: // oberhalb von dst
                newPid = dp[QStringLiteral("pid")].toString();
                orderCid = dp[QStringLiteral("channel_order")].toString();
                break;
            case ChanTree::DropAt::Below: // direkt unter dst
                newPid = dp[QStringLiteral("pid")].toString();
                orderCid = dp[QStringLiteral("cid")].toString();
                break;
            default: // OnItem → als letztes Sub-Channel hinein
                newPid = dp[QStringLiteral("cid")].toString();
                const auto kids = orderedChannels(newPid);
                orderCid = kids.isEmpty()
                               ? QStringLiteral("0")
                               : kids.last().value(QStringLiteral("cid"))
                                     .toString();
                break;
            }
        }
        if (cid == newPid)
            return; // Drop auf sich selbst
        if (subtreeIds(m_channels, cid).contains(newPid))
            return; // in eigenen Subtree → Zyklus
        moveChannel(cid, newPid, orderCid);
    }
    // andere Kombinationen: ignorieren
}

void MainWindow::closeEvent(QCloseEvent* e) {
    QSettings ui(QStringLiteral("TS6Admin"), QStringLiteral("TS6Admin"));
    ui.setValue(QStringLiteral("geometry"), saveGeometry());
    ui.setValue(QStringLiteral("state"), saveState());
    if (m_topSplit)
        ui.setValue(QStringLiteral("splitTop"), m_topSplit->saveState());
    if (m_vSplit)
        ui.setValue(QStringLiteral("splitV"), m_vSplit->saveState());
    QMainWindow::closeEvent(e);
}
