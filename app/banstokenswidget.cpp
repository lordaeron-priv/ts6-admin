#include "banstokenswidget.h"

#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>

static void fillTable(QTableWidget* t, const QList<QVariantMap>& rows,
                      const QStringList& cols) {
    t->setUpdatesEnabled(false); // Batch-Fuellung ohne Paint-Storm
    auto* hh = t->horizontalHeader();
    const auto mode = hh->sectionResizeMode();
    hh->setSectionResizeMode(QHeaderView::Fixed);
    t->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i)
        for (int c = 0; c < cols.size(); ++c) {
            QString v = rows[i].value(cols[c]).toString();
            if (cols[c] == QStringLiteral("created") ||
                cols[c] == QStringLiteral("token_created")) {
                const qint64 ts = v.toLongLong();
                if (ts > 0)
                    v = QDateTime::fromSecsSinceEpoch(ts)
                            .toString(QStringLiteral("dd.MM.yy HH:mm"));
            }
            auto* it = new QTableWidgetItem(v);
            it->setFlags(it->flags() & ~Qt::ItemIsEditable);
            t->setItem(i, c, it);
        }
    hh->setSectionResizeMode(mode);
    t->setUpdatesEnabled(true);
}

BansTokensWidget::BansTokensWidget(QuerySession* session, QWidget* parent)
    : QWidget(parent), m_session(session) {
    m_tabs = new QTabWidget(this);
    m_tabs->addTab(buildBanPane(), tr("Bans"));
    m_tabs->addTab(buildTokenPane(), tr("Privilege-Keys"));
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addWidget(m_tabs);
}

QWidget* BansTokensWidget::buildBanPane() {
    auto* w = new QWidget(this);
    static const QStringList cols = {
        QStringLiteral("banid"),         QStringLiteral("name"),
        QStringLiteral("uid"),           QStringLiteral("ip"),
        QStringLiteral("mytsid"),        QStringLiteral("lastnickname"),
        QStringLiteral("created"),       QStringLiteral("duration"),
        QStringLiteral("invoker"),       QStringLiteral("reason"),
    };
    m_bans = new QTableWidget(w);
    m_bans->setColumnCount(cols.size());
    m_bans->setHorizontalHeaderLabels(cols);
    m_bans->verticalHeader()->setVisible(false);
    m_bans->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_bans->setSelectionMode(QAbstractItemView::SingleSelection);
    m_bans->horizontalHeader()->setSectionResizeMode(
        QHeaderView::ResizeToContents);

    auto* btnAdd = new QPushButton(tr("Ban hinzufügen"), w);
    auto* btnDel = new QPushButton(tr("Löschen"), w);
    auto* btnAll = new QPushButton(tr("Alle löschen"), w);
    auto* btnRel = new QPushButton(tr("Neu laden"), w);
    auto* btns = new QHBoxLayout;
    btns->addWidget(btnAdd);
    btns->addWidget(btnDel);
    btns->addWidget(btnAll);
    btns->addStretch();
    btns->addWidget(btnRel);

    auto* lay = new QVBoxLayout(w);
    lay->addWidget(m_bans);
    lay->addLayout(btns);

    connect(btnRel, &QPushButton::clicked, this, &BansTokensWidget::loadBans);
    connect(btnAdd, &QPushButton::clicked, this,
            &BansTokensWidget::addBanDialog);
    connect(btnDel, &QPushButton::clicked, this, [this] {
        const int r = m_bans->currentRow();
        if (r < 0)
            return;
        const QString banid = m_bans->item(r, 0)->text();
        m_session->exec(Command(QStringLiteral("bandel"),
                                m_session->currentSid())
                            .param(QStringLiteral("banid"), banid),
                        [this](const QueryResult& r2) {
                            if (r2.ok())
                                loadBans();
                            else
                                QMessageBox::warning(
                                    this, tr("bandel"),
                                    tr("Fehler %1: %2")
                                        .arg(r2.code).arg(r2.message));
                        });
    });
    connect(btnAll, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, tr("Bans"),
                                  tr("Wirklich ALLE Bans löschen?")) !=
            QMessageBox::Yes)
            return;
        m_session->exec(Command(QStringLiteral("bandelall"),
                                m_session->currentSid()),
                        [this](const QueryResult& r2) {
                            if (r2.ok())
                                loadBans();
                        });
    });
    return w;
}

QWidget* BansTokensWidget::buildTokenPane() {
    auto* w = new QWidget(this);
    static const QStringList cols = {
        QStringLiteral("token"),        QStringLiteral("token_type"),
        QStringLiteral("token_id1"),    QStringLiteral("token_id2"),
        QStringLiteral("token_created"), QStringLiteral("token_description"),
        QStringLiteral("token_customset"),
    };
    m_tokens = new QTableWidget(w);
    m_tokens->setColumnCount(cols.size());
    m_tokens->setHorizontalHeaderLabels(cols);
    m_tokens->verticalHeader()->setVisible(false);
    m_tokens->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tokens->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tokens->horizontalHeader()->setSectionResizeMode(
        QHeaderView::ResizeToContents);

    auto* btnAdd = new QPushButton(tr("Token erzeugen"), w);
    auto* btnDel = new QPushButton(tr("Löschen"), w);
    auto* btnRel = new QPushButton(tr("Neu laden"), w);
    auto* btns = new QHBoxLayout;
    btns->addWidget(btnAdd);
    btns->addWidget(btnDel);
    btns->addStretch();
    btns->addWidget(btnRel);

    auto* lay = new QVBoxLayout(w);
    lay->addWidget(m_tokens);
    lay->addLayout(btns);

    connect(btnRel, &QPushButton::clicked, this,
            &BansTokensWidget::loadTokens);
    connect(btnAdd, &QPushButton::clicked, this,
            &BansTokensWidget::addTokenDialog);
    connect(btnDel, &QPushButton::clicked, this, [this] {
        const int r = m_tokens->currentRow();
        if (r < 0)
            return;
        const QString tok = m_tokens->item(r, 0)->text();
        m_session->exec(Command(QStringLiteral("privilegekeydelete"),
                                m_session->currentSid())
                            .param(QStringLiteral("token"), tok),
                        [this](const QueryResult& r2) {
                            if (r2.ok())
                                loadTokens();
                            else
                                QMessageBox::warning(
                                    this, tr("privilegekeydelete"),
                                    tr("Fehler %1: %2")
                                        .arg(r2.code).arg(r2.message));
                        });
    });
    return w;
}

void BansTokensWidget::loadBans() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    Command c(QStringLiteral("banlist"), sid);
    c.param(QStringLiteral("duration"), QStringLiteral("200"));
    m_session->exec(c, [this](const QueryResult& r) {
        if (r.ok())
            fillTable(m_bans, r.rows,
                      {QStringLiteral("banid"), QStringLiteral("name"),
                       QStringLiteral("uid"), QStringLiteral("ip"),
                       QStringLiteral("mytsid"),
                       QStringLiteral("lastnickname"),
                       QStringLiteral("created"), QStringLiteral("duration"),
                       QStringLiteral("invoker"), QStringLiteral("reason")});
    });
}

void BansTokensWidget::loadTokens() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    m_session->exec(Command(QStringLiteral("privilegekeylist"), sid),
                    [this](const QueryResult& r) {
                        if (r.ok())
                            fillTable(m_tokens, r.rows,
                                      {QStringLiteral("token"),
                                       QStringLiteral("token_type"),
                                       QStringLiteral("token_id1"),
                                       QStringLiteral("token_id2"),
                                       QStringLiteral("token_created"),
                                       QStringLiteral("token_description"),
                                       QStringLiteral("token_customset")});
                    });
}

void BansTokensWidget::addBanDialog() {
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Ban hinzufügen"));
    auto* form = new QFormLayout(&dlg);
    auto* ip = new QLineEdit(&dlg);
    auto* name = new QLineEdit(&dlg);
    auto* uid = new QLineEdit(&dlg);
    auto* mytsid = new QLineEdit(&dlg);
    auto* time = new QSpinBox(&dlg);
    time->setRange(0, 86400 * 30);
    time->setSuffix(tr(" s (0 = permanent)"));
    auto* reason = new QLineEdit(&dlg);
    form->addRow(tr("IP (regex)"), ip);
    form->addRow(tr("Name (regex)"), name);
    form->addRow(tr("UID"), uid);
    form->addRow(tr("myTS-ID"), mytsid);
    form->addRow(tr("Dauer"), time);
    form->addRow(tr("Grund"), reason);
    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted)
        return;
    if (ip->text().isEmpty() && name->text().isEmpty() &&
        uid->text().isEmpty() && mytsid->text().isEmpty()) {
        QMessageBox::warning(this, tr("banadd"),
                             tr("Mindestens ip, name, uid oder mytsid setzen."));
        return;
    }
    Command c(QStringLiteral("banadd"), m_session->currentSid());
    if (!ip->text().isEmpty()) c.param(QStringLiteral("ip"), ip->text());
    if (!name->text().isEmpty()) c.param(QStringLiteral("name"), name->text());
    if (!uid->text().isEmpty()) c.param(QStringLiteral("uid"), uid->text());
    if (!mytsid->text().isEmpty())
        c.param(QStringLiteral("mytsid"), mytsid->text());
    if (time->value() > 0)
        c.param(QStringLiteral("time"), QString::number(time->value()));
    if (!reason->text().isEmpty())
        c.param(QStringLiteral("banreason"), reason->text());
    m_session->exec(c, [this](const QueryResult& r) {
        if (r.ok())
            loadBans();
        else
            QMessageBox::warning(this, tr("banadd"),
                                 tr("Fehler %1: %2").arg(r.code).arg(r.message));
    });
}

void BansTokensWidget::addTokenDialog() {
    const int sid = m_session->currentSid();
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Privilege-Key erzeugen"));
    auto* form = new QFormLayout(&dlg);
    auto* type = new QComboBox(&dlg);
    type->addItem(tr("Server-Gruppe"), 0);
    type->addItem(tr("Channel-Gruppe"), 1);
    auto* group = new QComboBox(&dlg);
    auto* channel = new QComboBox(&dlg);
    channel->setEnabled(false);
    auto* desc = new QLineEdit(&dlg);
    form->addRow(tr("Typ"), type);
    form->addRow(tr("Gruppe"), group);
    form->addRow(tr("Channel"), channel);
    form->addRow(tr("Beschreibung"), desc);
    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    // Gruppen + Channels async füllen
    auto fillGroups = [this, group, channel](int t) {
        m_session->exec(
            Command(t == 0 ? QStringLiteral("servergrouplist")
                           : QStringLiteral("channelgrouplist"),
                    m_session->currentSid()),
            [group](const QueryResult& r) {
                group->clear();
                if (!r.ok())
                    return;
                const QString idk = QStringLiteral("sgid");
                const QString idc = QStringLiteral("cgid");
                for (const auto& row : r.rows) {
                    const QString id = row.value(idk).toString().isEmpty()
                                           ? row.value(idc).toString()
                                           : row.value(idk).toString();
                    group->addItem(
                        QStringLiteral("%1 (%2)")
                            .arg(row.value(QStringLiteral("name")).toString(),
                                 id),
                        id);
                }
            });
        channel->setEnabled(t == 1);
    };
    connect(type, &QComboBox::activated, this, fillGroups);
    fillGroups(0);
    m_session->exec(Command(QStringLiteral("channellist"), sid),
                    [channel](const QueryResult& r) {
                        if (!r.ok())
                            return;
                        for (const auto& row : r.rows)
                            channel->addItem(
                                QStringLiteral("%1 (%2)")
                                    .arg(row.value(QStringLiteral(
                                                       "channel_name"))
                                             .toString(),
                                         row.value(QStringLiteral("cid"))
                                             .toString()),
                                row.value(QStringLiteral("cid")));
                    });

    if (dlg.exec() != QDialog::Accepted || group->currentIndex() < 0)
        return;
    Command c(QStringLiteral("privilegekeyadd"), sid);
    c.param(QStringLiteral("tokentype"), QString::number(type->currentData().toInt()))
        .param(QStringLiteral("tokenid1"), group->currentData().toString())
        .param(QStringLiteral("tokenid2"),
               type->currentData().toInt() == 1
                   ? channel->currentData().toString()
                   : QStringLiteral("0"));
    if (!desc->text().isEmpty())
        c.param(QStringLiteral("tokendescription"), desc->text());
    m_session->exec(c, [this](const QueryResult& r) {
        if (r.ok()) {
            QString tok;
            if (!r.rows.isEmpty())
                tok = r.rows.first().value(QStringLiteral("token")).toString();
            QMessageBox::information(this, tr("Token"),
                                     tr("Token erzeugt:\n%1").arg(tok));
            loadTokens();
        } else {
            QMessageBox::warning(this, tr("privilegekeyadd"),
                                 tr("Fehler %1: %2").arg(r.code).arg(r.message));
        }
    });
}

void BansTokensWidget::reload() {
    loadBans();
    loadTokens();
}
