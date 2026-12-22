#include "maintenancewidget.h"

#include <QCheckBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFile>

MaintenanceWidget::MaintenanceWidget(QuerySession* session, QWidget* parent)
    : QWidget(parent), m_session(session) {
    auto* tabs = new QTabWidget(this);

    // --- Tab: Virtuelle Server ---
    {
        auto* w = new QWidget(this);
        static const QStringList cols = {
            QStringLiteral("virtualserver_id"),
            QStringLiteral("virtualserver_name"),
            QStringLiteral("virtualserver_port"),
            QStringLiteral("virtualserver_status"),
            QStringLiteral("virtualserver_clientsonline"),
            QStringLiteral("virtualserver_maxclients"),
            QStringLiteral("virtualserver_uptime"),
        };
        m_servers = new QTableWidget(w);
        m_servers->setColumnCount(cols.size());
        m_servers->setHorizontalHeaderLabels(cols);
        m_servers->verticalHeader()->setVisible(false);
        m_servers->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_servers->setSelectionMode(QAbstractItemView::SingleSelection);
        m_servers->horizontalHeader()->setSectionResizeMode(
            QHeaderView::ResizeToContents);

        auto* bNew = new QPushButton(tr("Neu…"), w);
        auto* bStart = new QPushButton(tr("Start"), w);
        auto* bStop = new QPushButton(tr("Stop"), w);
        auto* bDel = new QPushButton(tr("Löschen"), w);
        auto* bRel = new QPushButton(tr("Neu laden"), w);
        auto* btns = new QHBoxLayout;
        btns->addWidget(bNew);
        btns->addWidget(bStart);
        btns->addWidget(bStop);
        btns->addWidget(bDel);
        btns->addStretch();
        btns->addWidget(bRel);
        auto* lay = new QVBoxLayout(w);
        lay->addWidget(m_servers);
        lay->addLayout(btns);

        connect(bRel, &QPushButton::clicked, this,
                &MaintenanceWidget::loadServers);
        connect(bNew, &QPushButton::clicked, this,
                &MaintenanceWidget::createServerDialog);
        connect(bStart, &QPushButton::clicked, this,
                [this] { serverAction(QStringLiteral("serverstart")); });
        connect(bStop, &QPushButton::clicked, this,
                [this] { serverAction(QStringLiteral("serverstop")); });
        connect(bDel, &QPushButton::clicked, this,
                [this] { serverAction(QStringLiteral("serverdelete")); });
        tabs->addTab(w, tr("Virtuelle Server"));
    }

    // --- Tab: Snapshots ---
    {
        auto* w = new QWidget(this);
        auto* info = new QLabel(
            tr("Snapshot = komplette Server-Konfiguration (Channels, Gruppen,\n"
               "Rechte, Clients-DB). Erstellen → Datei, Deploy ← Datei.\n"
               "Deploy läuft ohne Rechteprüfung — Vorsicht."),
            w);
        info->setWordWrap(true);
        auto* bCreate = new QPushButton(tr("Snapshot erstellen → Datei"), w);
        auto* bDeploy = new QPushButton(tr("Snapshot deployen ← Datei"), w);
        auto* bMigrate = new QPushButton(
            tr("TS3/YaTQA-Snapshot importieren…"), w);
        auto* lay = new QVBoxLayout(w);
        lay->addWidget(info);
        lay->addWidget(bCreate);
        lay->addWidget(bDeploy);
        lay->addWidget(bMigrate);
        lay->addStretch();
        connect(bCreate, &QPushButton::clicked, this,
                &MaintenanceWidget::snapshotCreate);
        connect(bDeploy, &QPushButton::clicked, this,
                [this] { snapshotDeploy(false); });
        connect(bMigrate, &QPushButton::clicked, this,
                [this] { snapshotDeploy(true); });
        tabs->addTab(w, tr("Snapshots"));
    }

    // --- Tab: Log ---
    {
        auto* w = new QWidget(this);
        m_log = new QPlainTextEdit(w);
        m_log->setReadOnly(true);
        m_log->setMaximumBlockCount(5000);
        m_logLines = new QSpinBox(w);
        m_logLines->setRange(10, 1000);
        m_logLines->setValue(100);
        m_logInstance = new QCheckBox(tr("Instance-Log"), w);
        auto* bLoad = new QPushButton(tr("Laden"), w);
        auto* top = new QHBoxLayout;
        top->addWidget(new QLabel(tr("Zeilen:"), w));
        top->addWidget(m_logLines);
        top->addWidget(m_logInstance);
        top->addStretch();
        top->addWidget(bLoad);
        auto* lay = new QVBoxLayout(w);
        lay->addLayout(top);
        lay->addWidget(m_log);
        connect(bLoad, &QPushButton::clicked, this,
                &MaintenanceWidget::loadLog);
        tabs->addTab(w, tr("Log"));
    }

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addWidget(tabs);
}

void MaintenanceWidget::reload() { loadServers(); }

void MaintenanceWidget::loadServers() {
    m_session->exec(Command(QStringLiteral("serverlist")),
                    [this](const QueryResult& r) {
                        if (!r.ok())
                            return;
                        static const QStringList cols = {
                            QStringLiteral("virtualserver_id"),
                            QStringLiteral("virtualserver_name"),
                            QStringLiteral("virtualserver_port"),
                            QStringLiteral("virtualserver_status"),
                            QStringLiteral("virtualserver_clientsonline"),
                            QStringLiteral("virtualserver_maxclients"),
                            QStringLiteral("virtualserver_uptime"),
                        };
                        m_servers->setRowCount(r.rows.size());
                        for (int i = 0; i < r.rows.size(); ++i)
                            for (int c = 0; c < cols.size(); ++c) {
                                QString v = r.rows[i].value(cols[c]).toString();
                                if (cols[c] ==
                                    QStringLiteral("virtualserver_uptime"))
                                    v = QStringLiteral("%1 s").arg(v);
                                auto* it = new QTableWidgetItem(v);
                                it->setFlags(it->flags() &
                                             ~Qt::ItemIsEditable);
                                m_servers->setItem(i, c, it);
                            }
                    });
}

void MaintenanceWidget::createServerDialog() {
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Virtuellen Server anlegen"));
    auto* form = new QFormLayout(&dlg);
    auto* name = new QLineEdit(tr("TS6 Server"), &dlg);
    auto* slotCount = new QSpinBox(&dlg);
    slotCount->setRange(1, 512);
    slotCount->setValue(32);
    auto* port = new QSpinBox(&dlg);
    port->setRange(0, 65535);
    port->setSpecialValueText(tr("auto"));
    port->setValue(0);
    form->addRow(tr("Name"), name);
    form->addRow(tr("Slots"), slotCount);
    form->addRow(tr("Port"), port);
    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted)
        return;

    Command c(QStringLiteral("servercreate")); // Instance-Scope
    c.param(QStringLiteral("virtualserver_name"), name->text())
        .param(QStringLiteral("virtualserver_maxclients"),
               QString::number(slotCount->value()));
    if (port->value() > 0)
        c.param(QStringLiteral("virtualserver_port"),
                QString::number(port->value()));
    m_session->exec(c, [this](const QueryResult& r) {
        if (r.ok()) {
            QString msg = tr("Server angelegt.");
            if (!r.rows.isEmpty()) {
                const auto& row = r.rows.first();
                msg += QStringLiteral(
                           "\nsid=%1 port=%2\nAdmin-Privilege-Key:\n%3")
                           .arg(row.value(QStringLiteral("sid")).toString(),
                                row.value(QStringLiteral("virtualserver_port"))
                                    .toString(),
                                row.value(QStringLiteral("token")).toString());
            }
            QMessageBox::information(this, tr("servercreate"), msg);
            loadServers();
        } else {
            QMessageBox::warning(this, tr("servercreate"),
                                 tr("Fehler %1: %2").arg(r.code).arg(r.message));
        }
    });
}

void MaintenanceWidget::serverAction(const QString& action) {
    const int row = m_servers->currentRow();
    if (row < 0)
        return;
    const QString sid = m_servers->item(row, 0)->text();
    const QString name = m_servers->item(row, 1)->text();
    if (action == QStringLiteral("serverdelete")) {
        if (QMessageBox::question(
                this, tr("Löschen"),
                tr("Virtuellen Server „%1“ (sid %2) wirklich löschen?\n"
                   "Muss gestoppt sein!")
                    .arg(name, sid)) != QMessageBox::Yes)
            return;
    }
    m_session->exec(Command(action).param(QStringLiteral("sid"), sid),
                    [this, action](const QueryResult& r) {
                        if (r.ok())
                            loadServers();
                        else
                            QMessageBox::warning(
                                this, action,
                                tr("Fehler %1: %2").arg(r.code).arg(r.message));
                    });
}

void MaintenanceWidget::snapshotCreate() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    m_session->exec(
        Command(QStringLiteral("serversnapshotcreate"), sid),
        [this](const QueryResult& r) {
            if (!r.ok()) {
                QMessageBox::warning(this, tr("Snapshot"),
                                     tr("Fehler %1: %2")
                                         .arg(r.code).arg(r.message));
                return;
            }
            // TS6-Format: „version=N data=…" — ALLE Key/Value-Paare der
            // Zeilen übernehmen, nicht nur den Blob (sonst fehlt dem
            // Deploy später der version=-Parameter → error 1537).
            QStringList rows;
            for (const auto& row : r.rows) {
                QStringList kv;
                for (auto it = row.constBegin(); it != row.constEnd(); ++it)
                    kv << it.key() + QLatin1Char('=')
                          + it.value().toString();
                rows << kv.join(QLatin1Char(' '));
            }
            const QString data = rows.join(QLatin1Char('|'));
            if (data.isEmpty()) {
                QMessageBox::warning(this, tr("Snapshot"),
                                     tr("Keine Daten im Ergebnis "
                                        "(beta15.1-Verhalten prüfen)."));
                return;
            }
            const QString path = QFileDialog::getSaveFileName(
                this, tr("Snapshot speichern"),
                QStringLiteral("snapshot-sid%1.txt")
                    .arg(m_session->currentSid()),
                tr("Snapshots (*.txt *.snap)"));
            if (path.isEmpty())
                return;
            QFile f(path);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                f.write(data.toUtf8());
                QMessageBox::information(
                    this, tr("Snapshot"),
                    tr("Gespeichert: %1 (%2 Zeichen)").arg(path).arg(data.size()));
            }
        });
}

void MaintenanceWidget::snapshotDeploy(bool migration) {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    const QString path = QFileDialog::getOpenFileName(
        this,
        migration ? tr("TS3/YaTQA-Snapshot wählen")
                  : tr("Snapshot laden (auch TS3/YaTQA)"), {},
        tr("Snapshots (*.txt *.snap *.snapshot);;Alle (*)"));
    if (path.isEmpty())
        return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    QString data = QString::fromUtf8(f.readAll()).trimmed();
    // Alt-Dateien (nur Blob, ohne version=) → als data=<blob> mit
    // Format-Version 3 interpretieren, sonst error 1537.
    if (!data.contains(QLatin1Char('=')))
        data.prepend(QStringLiteral("data="));
    if (!data.contains(QStringLiteral("version=")))
        data.prepend(QStringLiteral("version=3 "));
    const QString confirm = migration
        ? tr("TS3-/YaTQA-Snapshot auf Server sid %1 einspielen?\n"
             "Die bestehende Konfiguration wird komplett ersetzt.\n"
             "Channels, Gruppen und Mitglieder werden migriert —\n"
             "Client-Identitäten (UID) bleiben erhalten.").arg(sid)
        : tr("Snapshot auf Server sid %1 deployen?\n"
             "TS3-/YaTQA-Snapshots werden ebenfalls akzeptiert —\n"
             "die bestehende Konfiguration wird überschrieben!").arg(sid);
    if (QMessageBox::question(this, tr("Deploy"), confirm)
            != QMessageBox::Yes)
        return;
    // Snapshot-String ist schon server-formatiert (version=… data=…)
    // → unescapet anhängen, sonst wird er zu einem einzigen Token.
    m_session->exec(Command(QStringLiteral("serversnapshotdeploy"), sid)
                        .raw(data),
                    [this, sid, migration](const QueryResult& r) {
                        if (r.ok()) {
                            QMessageBox::information(
                                this, tr("Deploy"),
                                migration ? tr("TS3-Snapshot eingespielt — "
                                               "Migration abgeschlossen.")
                                          : tr("Snapshot deployed."));
                            // Deploy baut den vServer intern neu auf → die
                            // Query-Bindung (use) geht verloren, danach liefert
                            // jeder Befehl error 1024 → erneut binden+laden.
                            m_session->selectServer(sid);
                            loadServers();
                        } else {
                            QMessageBox::warning(
                                this, tr("Deploy"),
                                tr("Fehler %1: %2").arg(r.code).arg(r.message));
                        }
                    });
}

void MaintenanceWidget::loadLog() {
    const int sid = m_session->currentSid();
    Command c(QStringLiteral("logview"), sid);
    c.param(QStringLiteral("lines"), QString::number(m_logLines->value()))
        .param(QStringLiteral("reverse"), QStringLiteral("1"))
        .param(QStringLiteral("instance"),
               m_logInstance->isChecked() ? QStringLiteral("1")
                                          : QStringLiteral("0"));
    m_session->exec(c, [this](const QueryResult& r) {
        if (!r.ok()) {
            m_log->setPlainText(tr("Fehler %1: %2").arg(r.code).arg(r.message));
            return;
        }
        QStringList lines;
        for (const auto& row : r.rows) {
            QString l = row.value(QStringLiteral("l")).toString();
            if (l.isEmpty()) {
                QStringList parts;
                for (auto it = row.begin(); it != row.end(); ++it)
                    parts << it.value().toString();
                l = parts.join(' ');
            }
            lines << l;
        }
        m_log->setPlainText(lines.join('\n'));
    });
}
