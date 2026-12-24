#include "serversettingsdialog.h"

#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

// Whitelist: nur diese Felder sind in Phase 2 editierbar.
const QSet<QString>& ServerSettingsDialog::editableKeys() {
    static const QSet<QString> k = {
        QStringLiteral("virtualserver_name"),
        QStringLiteral("virtualserver_welcomemessage"),
        QStringLiteral("virtualserver_hostmessage"),
        QStringLiteral("virtualserver_maxclients"),
        QStringLiteral("virtualserver_hostbanner_url"),
        QStringLiteral("virtualserver_hostbutton_tooltip"),
        QStringLiteral("virtualserver_hostbutton_url"),
    };
    return k;
}

ServerSettingsDialog::ServerSettingsDialog(QuerySession* session, int sid,
                                           QWidget* parent)
    : QDialog(parent), m_session(session), m_sid(sid) {
    setWindowTitle(tr("Server-Einstellungen (sid %1)").arg(sid));
    resize(640, 560);

    m_grid = new QTableWidget(this);
    m_grid->setColumnCount(2);
    m_grid->setHorizontalHeaderLabels({tr("Eigenschaft"), tr("Wert")});
    m_grid->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_grid->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_grid->verticalHeader()->setVisible(false);
    m_grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_grid->setSelectionMode(QAbstractItemView::SingleSelection);

    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Apply | QDialogButtonBox::Close, this);
    auto* hint = new QLabel(
        tr("Grau hinterlegte Zeilen sind schreibgeschützt."), this);
    hint->setStyleSheet(QStringLiteral("color:#888;font-size:11px;"));

    auto* lay = new QVBoxLayout(this);
    lay->addWidget(m_grid);
    lay->addWidget(hint);
    lay->addWidget(btns);

    connect(btns->button(QDialogButtonBox::Apply), &QPushButton::clicked,
            this, &ServerSettingsDialog::apply);
    connect(btns->button(QDialogButtonBox::Close), &QPushButton::clicked,
            this, &QDialog::accept);

    load();
}

void ServerSettingsDialog::load() {
    // Modal-Dialog kann vor Antwort-Eingang geschlossen werden → Guard
    const QPointer<ServerSettingsDialog> self(this);
    m_session->exec(Command(QStringLiteral("serverinfo"), m_sid),
                    [self](const QueryResult& r) {
                        if (!self)
                            return;
                        if (!r.ok()) {
                            QMessageBox::warning(
                                self, tr("serverinfo"),
                                tr("Fehler %1: %2").arg(r.code).arg(r.message));
                            return;
                        }
                        if (r.rows.isEmpty())
                            return;
                        const QVariantMap row = r.rows.first();
                        QStringList keys = row.keys();
                        keys.sort();
                        self->m_grid->setUpdatesEnabled(false);
                        auto* hh = self->m_grid->horizontalHeader();
                        const auto m0 = hh->sectionResizeMode(0);
                        hh->setSectionResizeMode(0, QHeaderView::Fixed);
                        self->m_grid->setRowCount(keys.size());
                        self->m_orig.clear();
                        for (int i = 0; i < keys.size(); ++i) {
                            const QString& k = keys[i];
                            const QString v = row.value(k).toString();
                            self->m_orig.insert(k, v);
                            auto* ki = new QTableWidgetItem(k);
                            ki->setFlags(ki->flags() & ~Qt::ItemIsEditable);
                            auto* vi = new QTableWidgetItem(v);
                            if (editableKeys().contains(k)) {
                                vi->setFlags(vi->flags() | Qt::ItemIsEditable);
                                vi->setToolTip(tr("editierbar"));
                            } else {
                                vi->setFlags(vi->flags() & ~Qt::ItemIsEditable);
                                vi->setBackground(QColor(240, 240, 240));
                            }
                            self->m_grid->setItem(i, 0, ki);
                            self->m_grid->setItem(i, 1, vi);
                        }
                        hh->setSectionResizeMode(0, m0);
                        self->m_grid->setUpdatesEnabled(true);
                    });
}

void ServerSettingsDialog::apply() {
    Command c(QStringLiteral("serveredit"), m_sid);
    int changed = 0;
    for (int i = 0; i < m_grid->rowCount(); ++i) {
        const QString k = m_grid->item(i, 0)->text();
        if (!editableKeys().contains(k))
            continue;
        const QString v = m_grid->item(i, 1)->text();
        if (v != m_orig.value(k)) {
            c.param(k, v);
            ++changed;
        }
    }
    if (!changed) {
        QMessageBox::information(this, tr("Server"),
                                 tr("Keine Änderungen."));
        return;
    }
    const QPointer<ServerSettingsDialog> self(this);
    m_session->exec(c, [self](const QueryResult& r) {
        if (!self)
            return;
        if (r.ok())
            self->load();
        else
            QMessageBox::warning(self, tr("serveredit"),
                                 tr("Fehler %1: %2").arg(r.code).arg(r.message));
    });
}
