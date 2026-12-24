#include "permissionswidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>

PermissionsWidget::PermissionsWidget(QuerySession* session, QWidget* parent)
    : QWidget(parent), m_session(session) {
    m_scope = new QComboBox(this);
    m_scope->addItems({tr("Servergruppe"), tr("Client (DB)"), tr("Channel"),
                       tr("Channelgruppe"), tr("Channel-Client")});

    m_ccClient = new QComboBox(this);
    m_ccClient->setVisible(false);
    m_ccClient->setToolTip(tr("Client (cldbid) für Channel-Client-Ebene"));

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("Rechte filtern…"));
    m_filter->setClearButtonEnabled(true);

    m_apply = new QPushButton(tr("Laden / Aktualisieren"), this);

    auto* top = new QHBoxLayout;
    top->addWidget(m_scope);
    top->addWidget(m_ccClient);
    top->addWidget(m_filter, 1);
    top->addWidget(m_apply);

    m_entities = new QListWidget(this);
    m_entities->setMaximumWidth(220);

    m_grid = new QTableWidget(this);
    m_grid->setSelectionMode(QAbstractItemView::SingleSelection);
    m_grid->setSelectionBehavior(QAbstractItemView::SelectItems);
    m_grid->horizontalHeader()->setSectionResizeMode(
        QHeaderView::ResizeToContents);
    m_grid->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_grid->setContextMenuPolicy(Qt::CustomContextMenu);

    auto* body = new QHBoxLayout;
    body->addWidget(m_entities);
    body->addWidget(m_grid, 1);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addLayout(top);
    lay->addLayout(body, 1);

    connect(m_scope, &QComboBox::activated, this, [this](int) {
        m_ccClient->setVisible(m_scope->currentIndex() == ChannelClient);
        loadEntities();
    });
    connect(m_apply, &QPushButton::clicked, this,
            &PermissionsWidget::loadPerms);
    connect(m_filter, &QLineEdit::textChanged, this,
            &PermissionsWidget::fillGrid);
    connect(m_grid, &QTableWidget::cellDoubleClicked, this,
            &PermissionsWidget::editCell);
    connect(m_grid, &QTableWidget::customContextMenuRequested, this,
            [this](const QPoint& p) {
                const QModelIndex idx = m_grid->indexAt(p);
                if (!idx.isValid() || idx.column() < 0)
                    return;
                QMenu m(this);
                auto* del = m.addAction(tr("Recht entfernen (delperm)"));
                if (m.exec(m_grid->viewport()->mapToGlobal(p)) == del) {
                    const QString psid =
                        m_grid->verticalHeaderItem(idx.row())->text();
                    m_session->exec(
                        delPermCmd(m_colCtx.value(idx.column()), psid),
                        [this](const QueryResult& r) {
                            if (r.ok())
                                loadPerms();
                        });
                }
            });
}

void PermissionsWidget::reload() { loadEntities(); }

void PermissionsWidget::ensurePermNames(std::function<void()> then) {
    if (!m_permNames.isEmpty()) {
        then();
        return;
    }
    const int sid = m_session->currentSid();
    m_session->exec(Command(QStringLiteral("permissionlist"), sid),
                    [this, then](const QueryResult& r) {
                        if (r.ok()) {
                            QSet<QString> seen;
                            for (const auto& row : r.rows) {
                                QString n =
                                    row.value(QStringLiteral("permsid"))
                                        .toString();
                                if (n.isEmpty())
                                    n = row.value(QStringLiteral("permname"))
                                            .toString();
                                if (!n.isEmpty() && !seen.contains(n)) {
                                    seen.insert(n);
                                    m_permNames << n;
                                }
                            }
                            m_permNames.sort();
                        }
                        then();
                    });
}

void PermissionsWidget::loadEntities() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    const Scope sc = static_cast<Scope>(m_scope->currentIndex());
    QString cmd;
    QString idKey;
    QString labelKey;
    switch (sc) {
    case ServerGroup:
        cmd = QStringLiteral("servergrouplist");
        idKey = QStringLiteral("sgid");
        labelKey = QStringLiteral("name");
        break;
    case ClientDb:
        cmd = QStringLiteral("clientdblist");
        idKey = QStringLiteral("cldbid");
        labelKey = QStringLiteral("client_nickname");
        break;
    case Channel:
    case ChannelClient:
        cmd = QStringLiteral("channellist");
        idKey = QStringLiteral("cid");
        labelKey = QStringLiteral("channel_name");
        break;
    case ChannelGroup:
        cmd = QStringLiteral("channelgrouplist");
        idKey = QStringLiteral("cgid");
        labelKey = QStringLiteral("name");
        break;
    }
    Command c(cmd, sid);
    if (sc == ClientDb)
        c.param(QStringLiteral("duration"), QStringLiteral("500"));
    m_session->exec(c, [this, idKey, labelKey](const QueryResult& r) {
        if (!r.ok())
            return;
        m_entities->clear();
        for (const auto& row : r.rows) {
            auto* it = new QListWidgetItem(
                QStringLiteral("%1 (%2)")
                    .arg(row.value(labelKey).toString(),
                         row.value(idKey).toString()),
                m_entities);
            it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
            it->setCheckState(Qt::Unchecked);
            it->setData(Qt::UserRole, row.value(idKey).toString());
        }
        // Bis zu 8 Entitäten vorselektieren → sinnvoller Vergleich
        for (int i = 0; i < m_entities->count() && i < 8; ++i)
            m_entities->item(i)->setCheckState(Qt::Checked);
        loadPerms();
    });

    // Für ChannelClient-Ebene zusätzlich Clientliste füllen
    if (sc == ChannelClient) {
        m_ccClient->clear();
        Command cc(QStringLiteral("clientdblist"), sid);
        cc.param(QStringLiteral("duration"), QStringLiteral("500"));
        m_session->exec(cc, [this](const QueryResult& r) {
            if (!r.ok())
                return;
            for (const auto& row : r.rows)
                m_ccClient->addItem(
                    QStringLiteral("%1 (%2)")
                        .arg(row.value(QStringLiteral("client_nickname"))
                                 .toString(),
                             row.value(QStringLiteral("cldbid")).toString()),
                    row.value(QStringLiteral("cldbid")));
        });
    }
}

Command PermissionsWidget::listPermCmd(const QVariantMap& ctx) const {
    const int sid = m_session->currentSid();
    const Scope sc = static_cast<Scope>(m_scope->currentIndex());
    Command c;
    switch (sc) {
    case ServerGroup:
        c = Command(QStringLiteral("servergrouppermlist"), sid)
                .param(QStringLiteral("sgid"), ctx[QStringLiteral("id")].toString());
        break;
    case ClientDb:
        c = Command(QStringLiteral("clientpermlist"), sid)
                .param(QStringLiteral("cldbid"), ctx[QStringLiteral("id")].toString());
        break;
    case Channel:
        c = Command(QStringLiteral("channelpermlist"), sid)
                .param(QStringLiteral("cid"), ctx[QStringLiteral("id")].toString());
        break;
    case ChannelGroup:
        c = Command(QStringLiteral("channelgrouppermlist"), sid)
                .param(QStringLiteral("cgid"), ctx[QStringLiteral("id")].toString());
        break;
    case ChannelClient:
        c = Command(QStringLiteral("channelclientpermlist"), sid)
                .param(QStringLiteral("cid"), ctx[QStringLiteral("id")].toString())
                .param(QStringLiteral("cldbid"),
                       m_ccClient->currentData().toString());
        break;
    }
    return c.flag(QStringLiteral("-permsid"));
}

Command PermissionsWidget::addPermCmd(const QVariantMap& ctx,
                                      const QString& permsid,
                                      const QString& value, bool negated,
                                      bool skip) const {
    const int sid = m_session->currentSid();
    const Scope sc = static_cast<Scope>(m_scope->currentIndex());
    Command c;
    auto id = [&](const char* k) {
        c.param(QString::fromLatin1(k), ctx[QStringLiteral("id")].toString());
    };
    switch (sc) {
    case ServerGroup:
        c = Command(QStringLiteral("servergroupaddperm"), sid);
        id("sgid");
        c.param(QStringLiteral("permnegated"), negated ? "1" : "0")
            .param(QStringLiteral("permskip"), skip ? "1" : "0");
        break;
    case ClientDb:
        c = Command(QStringLiteral("clientaddperm"), sid);
        id("cldbid");
        c.param(QStringLiteral("permskip"), skip ? "1" : "0");
        break;
    case Channel:
        c = Command(QStringLiteral("channeladdperm"), sid);
        id("cid");
        break;
    case ChannelGroup:
        c = Command(QStringLiteral("channelgroupaddperm"), sid);
        id("cgid");
        break;
    case ChannelClient:
        c = Command(QStringLiteral("channelclientaddperm"), sid);
        id("cid");
        c.param(QStringLiteral("cldbid"), m_ccClient->currentData().toString());
        break;
    }
    c.param(QStringLiteral("permsid"), permsid)
        .param(QStringLiteral("permvalue"), value);
    return c;
}

Command PermissionsWidget::delPermCmd(const QVariantMap& ctx,
                                      const QString& permsid) const {
    const int sid = m_session->currentSid();
    const Scope sc = static_cast<Scope>(m_scope->currentIndex());
    Command c;
    auto id = [&](const char* k) {
        c.param(QString::fromLatin1(k), ctx[QStringLiteral("id")].toString());
    };
    switch (sc) {
    case ServerGroup:
        c = Command(QStringLiteral("servergroupdelperm"), sid);
        id("sgid");
        break;
    case ClientDb:
        c = Command(QStringLiteral("clientdelperm"), sid);
        id("cldbid");
        break;
    case Channel:
        c = Command(QStringLiteral("channeldelperm"), sid);
        id("cid");
        break;
    case ChannelGroup:
        c = Command(QStringLiteral("channelgroupdelperm"), sid);
        id("cgid");
        break;
    case ChannelClient:
        c = Command(QStringLiteral("channelclientdelperm"), sid);
        id("cid");
        c.param(QStringLiteral("cldbid"), m_ccClient->currentData().toString());
        break;
    }
    return c.param(QStringLiteral("permsid"), permsid);
}

void PermissionsWidget::loadPerms() {
    if (m_loading)
        return;
    const int sid = m_session->currentSid();
    if (!sid)
        return;

    m_colCtx.clear();
    m_colPerms.clear();
    for (int i = 0; i < m_entities->count(); ++i)
        if (m_entities->item(i)->checkState() == Qt::Checked)
            m_colCtx.append(
                QVariantMap{{QStringLiteral("id"),
                             m_entities->item(i)->data(Qt::UserRole)}});
    m_colPerms.resize(m_colCtx.size());
    if (m_colCtx.isEmpty()) {
        fillGrid();
        return;
    }

    m_loading = true;
    auto remaining = std::make_shared<int>(int(m_colCtx.size()));
    for (int col = 0; col < m_colCtx.size(); ++col) {
        m_session->exec(listPermCmd(m_colCtx[col]),
                        [this, col, remaining](const QueryResult& r) {
                            QElapsedTimer t;
                            t.start();
                            if (r.ok())
                                for (const auto& row : r.rows) {
                                    QString n = row
                                                    .value(QStringLiteral(
                                                        "permsid"))
                                                    .toString();
                                    if (n.isEmpty())
                                        n = row.value(QStringLiteral("permid"))
                                                .toString();
                                    m_colPerms[col].insert(n, row);
                                }
                            const qint64 tIns = t.elapsed();
                            if (--(*remaining) == 0) {
                                m_loading = false;
                                fillGrid();
                            }
                            const qint64 tAll = t.elapsed();
                            if (tAll > 200)
                                emit diagLine(QStringLiteral(
                                    "permcb col=%1: ins=%2ms fill=%3ms "
                                    "rows=%4")
                                    .arg(col)
                                    .arg(tIns)
                                    .arg(tAll - tIns)
                                    .arg(r.rows.size()));
                        });
    }
}

void PermissionsWidget::fillGrid() {
    // grosses Grid (Perms × Entities) — Updates aus, sonst triggert
    // jede Zelle Layout/Paint. Zusaetzlich Header-Modi temporaer auf
    // Fixed: ResizeToContents loest pro setItem eine Geometrie-
    // Neuberechnung aus → O(n²) → ~6 s Stall (gemessen!).
    m_grid->setUpdatesEnabled(false);
    auto* hh = m_grid->horizontalHeader();
    auto* vh = m_grid->verticalHeader();
    hh->setSectionResizeMode(QHeaderView::Fixed);
    vh->setSectionResizeMode(QHeaderView::Fixed);
    QElapsedTimer seg;
    seg.start();
    // Perm-Namen-Quelle: permissionlist ∪ gefundene permsids (Homebase-Lücke)
    QStringList names = m_permNames;
    QSet<QString> seen(names.begin(), names.end());
    for (const auto& m : m_colPerms)
        for (const auto& k : m.keys())
            if (!seen.contains(k)) {
                seen.insert(k);
                names << k;
            }
    const QString f = m_filter->text().toLower();
    if (!f.isEmpty())
        names.erase(std::remove_if(names.begin(), names.end(),
                                   [&](const QString& n) {
                                       return !n.toLower().contains(f);
                                   }),
                    names.end());
    names.sort();
    const qint64 tNames = seg.elapsed();

    // Spaltentitel aus Entities-Liste rekonstruieren
    QStringList headers;
    int ci = 0;
    for (int i = 0; i < m_entities->count(); ++i)
        if (m_entities->item(i)->checkState() == Qt::Checked)
            headers << m_entities->item(i)->text();
    m_grid->clear();
    m_grid->setRowCount(names.size());
    m_grid->setColumnCount(headers.size());
    m_grid->setHorizontalHeaderLabels(headers);
    const qint64 tReset = seg.elapsed();

    for (int r = 0; r < names.size(); ++r) {
        auto* hi = new QTableWidgetItem(names[r]);
        m_grid->setVerticalHeaderItem(r, hi);
        for (int c = 0; c < m_colPerms.size(); ++c) {
            const auto it = m_colPerms[c].constFind(names[r]);
            if (it == m_colPerms[c].constEnd()) {
                auto* cell = new QTableWidgetItem(QString());
                cell->setFlags(cell->flags() & ~Qt::ItemIsEditable);
                m_grid->setItem(r, c, cell);
                continue;
            }
            const QVariantMap& row = it.value();
            const QString v = row.value(QStringLiteral("permvalue")).toString();
            auto* cell = new QTableWidgetItem(v);
            QString tip = QStringLiteral("permvalue=%1").arg(v);
            for (const char* k : {"permnegated", "permskip", "permgrant"})
                if (row.contains(QString::fromLatin1(k)))
                    tip += QStringLiteral("  %1=%2")
                               .arg(QString::fromLatin1(k),
                                    row.value(QString::fromLatin1(k)).toString());
            cell->setToolTip(tip);
            if (row.value(QStringLiteral("permnegated")).toString() ==
                QStringLiteral("1"))
                cell->setForeground(Qt::red);
            if (row.value(QStringLiteral("permskip")).toString() ==
                QStringLiteral("1"))
                cell->setBackground(QColor(255, 240, 200));
            cell->setFlags(cell->flags() & ~Qt::ItemIsEditable);
            m_grid->setItem(r, c, cell);
        }
    }
    (void)ci;
    const qint64 tCells = seg.elapsed();
    // Header-Modi zurueck → eine einzige Resize-Pass am Ende
    hh->setSectionResizeMode(QHeaderView::ResizeToContents);
    vh->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_grid->setUpdatesEnabled(true);
    const qint64 tTotal = seg.elapsed();
    if (tTotal > 200)
        emit diagLine(QStringLiteral(
                          "fillGrid: namen=%1ms reset=%2ms zellen=%3ms "
                          "restore=%4ms (rows=%5 cols=%6)")
                          .arg(tNames)
                          .arg(tReset - tNames)
                          .arg(tCells - tReset)
                          .arg(tTotal - tCells)
                          .arg(names.size())
                          .arg(headers.size()));
}

void PermissionsWidget::editCell(int row, int col) {
    if (col < 0 || col >= m_colCtx.size())
        return;
    const QString psid = m_grid->verticalHeaderItem(row)->text();
    const QVariantMap cur =
        m_colPerms[col].value(psid); // leer = bisher nicht gesetzt
    const Scope sc = static_cast<Scope>(m_scope->currentIndex());
    const bool hasFlags = (sc == ServerGroup || sc == ClientDb);

    // Kleiner Edit-Dialog: Wert (+ negated/skip wo unterstützt)
    QDialog dlg(this);
    dlg.setWindowTitle(psid);
    auto* form = new QFormLayout(&dlg);
    auto* val = new QLineEdit(cur.value(QStringLiteral("permvalue")).toString(),
                              &dlg);
    auto* neg = new QCheckBox(tr("negiert"), &dlg);
    auto* skp = new QCheckBox(tr("skip"), &dlg);
    neg->setChecked(cur.value(QStringLiteral("permnegated")).toString() ==
                    QStringLiteral("1"));
    skp->setChecked(cur.value(QStringLiteral("permskip")).toString() ==
                    QStringLiteral("1"));
    neg->setVisible(hasFlags);
    skp->setVisible(hasFlags);
    form->addRow(tr("Wert"), val);
    form->addRow(neg);
    form->addRow(skp);
    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    auto* delBtn =
        btns->addButton(tr("Entfernen"), QDialogButtonBox::DestructiveRole);
    form->addRow(btns);
    QObject::connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    bool wantDelete = false;
    QObject::connect(delBtn, &QPushButton::clicked, &dlg,
                     [&] { wantDelete = true; dlg.accept(); });

    if (dlg.exec() != QDialog::Accepted)
        return;

    if (wantDelete) {
        m_session->exec(delPermCmd(m_colCtx[col], psid),
                        [this](const QueryResult& r) {
                            if (r.ok())
                                loadPerms();
                            else
                                QMessageBox::warning(
                                    this, tr("delperm"),
                                    tr("Fehler %1: %2")
                                        .arg(r.code)
                                        .arg(r.message));
                        });
        return;
    }
    m_session->exec(
        addPermCmd(m_colCtx[col], psid, val->text().trimmed(),
                   neg->isChecked(), skp->isChecked()),
        [this](const QueryResult& r) {
            if (r.ok())
                loadPerms();
            else
                QMessageBox::warning(this, tr("addperm"),
                                     tr("Fehler %1: %2")
                                         .arg(r.code)
                                         .arg(r.message));
        });
}
