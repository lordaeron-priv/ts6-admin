#include "userdbwidget.h"

#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>

static void fillGrid(QTableWidget* t, const QList<QVariantMap>& rows,
                     const QStringList& cols) {
    // Updates off: otherwise every setItem triggers layout/paint —
    // with large clientdblist results (= thousands of items) the
    // GUI would freeze noticeably.
    t->setUpdatesEnabled(false);
    t->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i)
        for (int c = 0; c < cols.size(); ++c) {
            QString v = rows[i].value(cols[c]).toString();
            if (cols[c].contains(QStringLiteral("created")) ||
                cols[c].contains(QStringLiteral("lastconnected"))) {
                const qint64 ts = v.toLongLong();
                if (ts > 0)
                    v = QDateTime::fromSecsSinceEpoch(ts)
                            .toString(QStringLiteral("dd.MM.yy HH:mm"));
            }
            auto* it = new QTableWidgetItem(v);
            it->setFlags(it->flags() & ~Qt::ItemIsEditable);
            t->setItem(i, c, it);
        }
    t->setUpdatesEnabled(true);
}

UserDbWidget::UserDbWidget(QuerySession* session, QWidget* parent)
    : QWidget(parent), m_session(session) {
    m_grid = new QTableWidget(this);
    static const QStringList cols = {
        QStringLiteral("cldbid"),            QStringLiteral("client_nickname"),
        QStringLiteral("client_unique_identifier"),
        QStringLiteral("client_created"),
        QStringLiteral("client_lastconnected"),
        QStringLiteral("client_totalconnections"),
        QStringLiteral("client_lastip"),     QStringLiteral("client_description"),
    };
    m_grid->setColumnCount(cols.size());
    m_grid->setHorizontalHeaderLabels(cols);
    m_grid->verticalHeader()->setVisible(false);
    m_grid->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_grid->setSelectionMode(QAbstractItemView::SingleSelection);
    m_grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_grid->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_grid->horizontalHeader()->setSectionResizeMode(
        2, QHeaderView::Stretch);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("Nickname/UID filtern…"));
    auto* bRel = new QPushButton(tr("Neu laden"), this);
    auto* bInfo = new QPushButton(tr("Details…"), this);
    auto* bEdit = new QPushButton(tr("Beschreibung…"), this);
    auto* bDel = new QPushButton(tr("Löschen"), this);

    auto* top = new QHBoxLayout;
    top->addWidget(m_filter, 1);
    top->addWidget(bRel);
    auto* btns = new QHBoxLayout;
    btns->addWidget(bInfo);
    btns->addWidget(bEdit);
    btns->addWidget(bDel);
    btns->addStretch();

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addLayout(top);
    lay->addWidget(m_grid);
    lay->addLayout(btns);

    connect(bRel, &QPushButton::clicked, this, &UserDbWidget::load);
    connect(bInfo, &QPushButton::clicked, this, &UserDbWidget::infoDialog);
    connect(bEdit, &QPushButton::clicked, this,
            &UserDbWidget::editDescription);
    connect(bDel, &QPushButton::clicked, this, &UserDbWidget::deleteEntry);
    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString& f) {
        for (int i = 0; i < m_grid->rowCount(); ++i) {
            const QString hay =
                m_grid->item(i, 1)->text() + m_grid->item(i, 2)->text();
            m_grid->setRowHidden(
                i, !f.isEmpty() &&
                       !hay.contains(f, Qt::CaseInsensitive));
        }
    });
    connect(m_grid, &QTableWidget::cellDoubleClicked, this,
            [this](int, int) { infoDialog(); });
}

void UserDbWidget::reload() { load(); }

void UserDbWidget::load() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    m_session->exec(Command(QStringLiteral("clientdblist"), sid)
                        .param(QStringLiteral("duration"),
                               QStringLiteral("500")),
                    [this](const QueryResult& r) {
                        if (!r.ok()) {
                            if (r.code != 1281)
                                QMessageBox::warning(
                                    this, tr("clientdblist"), r.message);
                            m_grid->setRowCount(0);
                            return;
                        }
                        m_rows = r.rows;
                        static const QStringList cols = {
                            QStringLiteral("cldbid"),
                            QStringLiteral("client_nickname"),
                            QStringLiteral("client_unique_identifier"),
                            QStringLiteral("client_created"),
                            QStringLiteral("client_lastconnected"),
                            QStringLiteral("client_totalconnections"),
                            QStringLiteral("client_lastip"),
                            QStringLiteral("client_description"),
                        };
                        fillGrid(m_grid, r.rows, cols);
                    });
}

QString curCldbid(QTableWidget* t) {
    const int r = t->currentRow();
    return r >= 0 ? t->item(r, 0)->text() : QString();
}

void UserDbWidget::infoDialog() {
    const QString cldbid = curCldbid(m_grid);
    if (cldbid.isEmpty())
        return;
    const int sid = m_session->currentSid();
    m_session->exec(
        Command(QStringLiteral("clientdbinfo"), sid)
            .param(QStringLiteral("cldbid"), cldbid),
        [this, cldbid](const QueryResult& r) {
            if (!r.ok() || r.rows.isEmpty())
                return;
            QDialog d(this);
            d.setWindowTitle(tr("Client-DB %1").arg(cldbid));
            auto* t = new QTableWidget(&d);
            const auto& row = r.rows.first();
            const auto keys = row.keys();
            t->setColumnCount(2);
            t->setRowCount(keys.size());
            t->setHorizontalHeaderLabels({tr("Eigenschaft"), tr("Wert")});
            t->verticalHeader()->setVisible(false);
            t->horizontalHeader()->setSectionResizeMode(
                0, QHeaderView::ResizeToContents);
            t->horizontalHeader()->setSectionResizeMode(1,
                                                        QHeaderView::Stretch);
            t->setEditTriggers(QAbstractItemView::NoEditTriggers);
            int i = 0;
            for (const QString& k : keys) {
                QString v = row.value(k).toString();
                if (k.contains(QStringLiteral("created")) ||
                    k.contains(QStringLiteral("connected"))) {
                    const qint64 ts = v.toLongLong();
                    if (ts > 0)
                        v = QDateTime::fromSecsSinceEpoch(ts).toString(
                            QStringLiteral("dd.MM.yy HH:mm"));
                }
                t->setItem(i, 0, new QTableWidgetItem(k));
                t->setItem(i, 1, new QTableWidgetItem(v));
                ++i;
            }
            auto* bb = new QDialogButtonBox(QDialogButtonBox::Close, &d);
            connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
            auto* l = new QVBoxLayout(&d);
            l->addWidget(t);
            l->addWidget(bb);
            d.resize(560, 480);
            d.exec();
        });
}

void UserDbWidget::editDescription() {
    const QString cldbid = curCldbid(m_grid);
    if (cldbid.isEmpty())
        return;
    bool ok = false;
    const QString d = QInputDialog::getMultiLineText(
        this, tr("Beschreibung — cldbid %1").arg(cldbid),
        tr("Beschreibung:"), {}, &ok);
    if (!ok)
        return;
    m_session->exec(
        Command(QStringLiteral("clientdbedit"), m_session->currentSid())
            .param(QStringLiteral("cldbid"), cldbid)
            .param(QStringLiteral("client_description"), d),
        [this](const QueryResult& r) {
            if (!r.ok())
                QMessageBox::warning(this, tr("clientdbedit"), r.message);
            load();
        });
}

void UserDbWidget::deleteEntry() {
    const QString cldbid = curCldbid(m_grid);
    if (cldbid.isEmpty())
        return;
    if (QMessageBox::question(
            this, tr("clientdbdelete"),
            tr("DB-Eintrag %1 wirklich löschen?").arg(cldbid)) !=
        QMessageBox::Yes)
        return;
    m_session->exec(
        Command(QStringLiteral("clientdbdelete"), m_session->currentSid())
            .param(QStringLiteral("cldbid"), cldbid),
        [this](const QueryResult& r) {
            if (!r.ok())
                QMessageBox::warning(this, tr("clientdbdelete"), r.message);
            load();
        });
}
