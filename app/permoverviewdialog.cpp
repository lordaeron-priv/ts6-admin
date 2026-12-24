#include "permoverviewdialog.h"

#include <QHeaderView>
#include <QLineEdit>
#include <QPointer>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>

static const char* kTypeNames[] = {
    "Server-Gruppe", "Client", "Channel", "Channel-Gruppe", "Channel-Client"};

PermOverviewDialog::PermOverviewDialog(QuerySession* session, int cid,
                                       int cldbid, const QString& label,
                                       QWidget* parent)
    : QDialog(parent), m_session(session), m_cid(cid), m_cldbid(cldbid) {
    setWindowTitle(tr("Effektive Rechte — %1").arg(label));
    resize(720, 560);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("Rechte filtern…"));
    m_filter->setClearButtonEnabled(true);
    auto* btnReload = new QPushButton(tr("Neu laden"), this);
    auto* top = new QHBoxLayout;
    top->addWidget(m_filter, 1);
    top->addWidget(btnReload);

    m_grid = new QTableWidget(this);
    m_grid->setColumnCount(6);
    m_grid->setHorizontalHeaderLabels({tr("Ebene"), tr("Permission"),
                                       tr("Wert"), tr("negiert"),
                                       tr("skip"), tr("id1/id2")});
    m_grid->verticalHeader()->setVisible(false);
    m_grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_grid->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_grid->horizontalHeader()->setSectionResizeMode(0,
                                                   QHeaderView::ResizeToContents);

    auto* lay = new QVBoxLayout(this);
    lay->addLayout(top);
    lay->addWidget(m_grid);

    connect(btnReload, &QPushButton::clicked, this, &PermOverviewDialog::load);
    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString& f) {
        for (int r = 0; r < m_grid->rowCount(); ++r)
            m_grid->setRowHidden(
                r, !f.isEmpty() &&
                       !m_grid->item(r, 1)->text().toLower().contains(
                           f.toLower()));
    });

    load();
}

void PermOverviewDialog::load() {
    const int sid = m_session->currentSid();
    // Modal-Dialog kann vor Antwort-Eingang geschlossen werden → Guard
    const QPointer<PermOverviewDialog> self(this);
    // Erst permid→Name-Map (permoverview liefert nur numerische p=)
    m_session->exec(
        Command(QStringLiteral("permissionlist"), sid),
        [self, sid](const QueryResult& r) {
            if (!self)
                return;
            if (r.ok()) {
                self->m_permNames.clear();
                for (const auto& row : r.rows) {
                    const QString id =
                        row.value(QStringLiteral("permid")).toString();
                    const QString n =
                        row.value(QStringLiteral("permname")).toString();
                    if (!id.isEmpty() && !n.isEmpty())
                        self->m_permNames.insert(id, n);
                }
            }
            self->m_session->exec(
                Command(QStringLiteral("permoverview"), sid)
                    .param(QStringLiteral("cid"), QString::number(self->m_cid))
                    .param(QStringLiteral("cldbid"),
                           QString::number(self->m_cldbid))
                    .param(QStringLiteral("permid"), QStringLiteral("0")),
                [self](const QueryResult& r2) {
                    if (!self)
                        return;
                    if (r2.ok())
                        self->fill(r2.rows);
                });
        });
}

void PermOverviewDialog::fill(const QList<QVariantMap>& rows) {
    // Sortieren: erst Ebene (t), dann Name
    QList<QVariantMap> sorted = rows;
    std::sort(sorted.begin(), sorted.end(),
              [this](const QVariantMap& a, const QVariantMap& b) {
                  const int ta = a[QStringLiteral("t")].toInt();
                  const int tb = b[QStringLiteral("t")].toInt();
                  if (ta != tb)
                      return ta < tb;
                  return m_permNames
                             .value(a[QStringLiteral("p")].toString(),
                                    a[QStringLiteral("p")].toString()) <
                         m_permNames.value(b[QStringLiteral("p")].toString(),
                                           b[QStringLiteral("p")].toString());
              });

    m_grid->setUpdatesEnabled(false);
    auto* hh = m_grid->horizontalHeader();
    const auto m0 = hh->sectionResizeMode(0);
    hh->setSectionResizeMode(0, QHeaderView::Fixed);
    m_grid->setRowCount(sorted.size());
    for (int i = 0; i < sorted.size(); ++i) {
        const auto& r = sorted[i];
        const int t = r[QStringLiteral("t")].toInt();
        const QString pname = m_permNames.value(
            r[QStringLiteral("p")].toString(),
            QStringLiteral("#") + r[QStringLiteral("p")].toString());
        const QStringList vals = {
            t >= 0 && t < 5 ? QString::fromLatin1(kTypeNames[t])
                            : QString::number(t),
            pname,
            r[QStringLiteral("v")].toString(),
            r[QStringLiteral("n")].toString() == QStringLiteral("1")
                ? QStringLiteral("ja")
                : QString(),
            r[QStringLiteral("s")].toString() == QStringLiteral("1")
                ? QStringLiteral("ja")
                : QString(),
            QStringLiteral("%1/%2")
                .arg(r[QStringLiteral("id1")].toString(),
                     r[QStringLiteral("id2")].toString()),
        };
        for (int c = 0; c < vals.size(); ++c) {
            auto* it = new QTableWidgetItem(vals[c]);
            if (r[QStringLiteral("n")].toString() == QStringLiteral("1"))
                it->setForeground(Qt::red);
            m_grid->setItem(i, c, it);
        }
    }
    hh->setSectionResizeMode(0, m0);
    m_grid->setUpdatesEnabled(true);
}
