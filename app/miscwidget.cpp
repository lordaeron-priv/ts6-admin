#include "miscwidget.h"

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
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QTabWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>

static void fillT(QTableWidget* t, const QList<QVariantMap>& rows,
                  const QStringList& cols) {
    t->setUpdatesEnabled(false);
    t->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i)
        for (int c = 0; c < cols.size(); ++c) {
            QString v = rows[i].value(cols[c]).toString();
            if (cols[c].contains(QStringLiteral("created")) ||
                cols[c].contains(QStringLiteral("timestamp"))) {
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

static QTableWidget* mkTable(QWidget* p, const QStringList& cols) {
    auto* t = new QTableWidget(p);
    t->setColumnCount(cols.size());
    t->setHorizontalHeaderLabels(cols);
    t->verticalHeader()->setVisible(false);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    return t;
}

MiscWidget::MiscWidget(QuerySession* session, QWidget* parent)
    : QWidget(parent), m_session(session) {
    auto* tabs = new QTabWidget(this);
    tabs->addTab(buildComplaints(), tr("Beschwerden"));
    tabs->addTab(buildMessages(), tr("Nachrichten"));
    tabs->addTab(buildApiKeys(), tr("API-Keys"));
    tabs->addTab(buildTempPw(), tr("Temp-Passwörter"));
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addWidget(tabs);
}

void MiscWidget::reload() {
    loadComplaints();
    loadMessages();
    loadApiKeys();
    loadTempPw();
}

// ---------- Beschwerden ----------
QWidget* MiscWidget::buildComplaints() {
    auto* w = new QWidget(this);
    m_complaints = mkTable(w, {QStringLiteral("tcldbid"),
                               QStringLiteral("tname"),
                               QStringLiteral("fcldbid"),
                               QStringLiteral("fname"),
                               QStringLiteral("message"),
                               QStringLiteral("timestamp")});
    auto* bRel = new QPushButton(tr("Neu laden"), w);
    auto* bDel = new QPushButton(tr("Eintrag löschen"), w);
    auto* bDelAll = new QPushButton(tr("Alle für Ziel löschen"), w);
    auto* btns = new QHBoxLayout;
    btns->addWidget(bRel);
    btns->addWidget(bDel);
    btns->addWidget(bDelAll);
    btns->addStretch();
    auto* l = new QVBoxLayout(w);
    l->addWidget(m_complaints);
    l->addLayout(btns);

    connect(bRel, &QPushButton::clicked, this,
            &MiscWidget::loadComplaints);
    connect(bDel, &QPushButton::clicked, this, [this] {
        const int r = m_complaints->currentRow();
        if (r < 0)
            return;
        m_session->exec(
            Command(QStringLiteral("complaindel"), m_session->currentSid())
                .param(QStringLiteral("tcldbid"),
                       m_complaints->item(r, 0)->text())
                .param(QStringLiteral("fcldbid"),
                       m_complaints->item(r, 2)->text()),
            [this](const QueryResult& res) {
                if (!res.ok())
                    QMessageBox::warning(this, tr("complaindel"),
                                         res.message);
                loadComplaints();
            });
    });
    connect(bDelAll, &QPushButton::clicked, this, [this] {
        const int r = m_complaints->currentRow();
        if (r < 0)
            return;
        m_session->exec(
            Command(QStringLiteral("complaindelall"),
                    m_session->currentSid())
                .param(QStringLiteral("tcldbid"),
                       m_complaints->item(r, 0)->text()),
            [this](const QueryResult& res) {
                if (!res.ok())
                    QMessageBox::warning(this, tr("complaindelall"),
                                         res.message);
                loadComplaints();
            });
    });
    return w;
}

void MiscWidget::loadComplaints() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    m_session->exec(Command(QStringLiteral("complainlist"), sid),
                    [this](const QueryResult& r) {
                        if (!r.ok()) {
                            if (r.code != 1281)
                                QMessageBox::warning(
                                    this, tr("complainlist"), r.message);
                            m_complaints->setRowCount(0);
                            return;
                        }
                        fillT(m_complaints, r.rows,
                              {QStringLiteral("tcldbid"),
                               QStringLiteral("tname"),
                               QStringLiteral("fcldbid"),
                               QStringLiteral("fname"),
                               QStringLiteral("message"),
                               QStringLiteral("timestamp")});
                    });
}

// ---------- Offline-Nachrichten ----------
QWidget* MiscWidget::buildMessages() {
    auto* w = new QWidget(this);
    m_msgs = mkTable(w, {QStringLiteral("msgid"), QStringLiteral("subject"),
                         QStringLiteral("sender"), QStringLiteral("timestamp"),
                         QStringLiteral("flag_read")});
    m_msgView = new QPlainTextEdit(w);
    m_msgView->setReadOnly(true);
    auto* bRel = new QPushButton(tr("Neu laden"), w);
    auto* bRead = new QPushButton(tr("Gelesen umschalten"), w);
    auto* bDel = new QPushButton(tr("Löschen"), w);
    auto* btns = new QHBoxLayout;
    btns->addWidget(bRel);
    btns->addWidget(bRead);
    btns->addWidget(bDel);
    btns->addStretch();

    auto* split = new QSplitter(Qt::Vertical, w);
    split->addWidget(m_msgs);
    split->addWidget(m_msgView);
    split->setStretchFactor(0, 2);
    split->setStretchFactor(1, 1);
    auto* l = new QVBoxLayout(w);
    l->addWidget(split);
    l->addLayout(btns);

    connect(bRel, &QPushButton::clicked, this, &MiscWidget::loadMessages);
    connect(m_msgs, &QTableWidget::cellClicked, this, [this](int r, int) {
        m_session->exec(
            Command(QStringLiteral("messageget"), m_session->currentSid())
                .param(QStringLiteral("msgid"), m_msgs->item(r, 0)->text()),
            [this](const QueryResult& res) {
                if (res.ok() && !res.rows.isEmpty())
                    m_msgView->setPlainText(
                        res.rows.first()
                            .value(QStringLiteral("message"))
                            .toString());
            });
    });
    connect(bRead, &QPushButton::clicked, this, [this] {
        const int r = m_msgs->currentRow();
        if (r < 0)
            return;
        const bool read = m_msgs->item(r, 4)->text() == QStringLiteral("1");
        m_session->exec(
            Command(QStringLiteral("messageupdateflag"),
                    m_session->currentSid())
                .param(QStringLiteral("msgid"), m_msgs->item(r, 0)->text())
                .param(QStringLiteral("flag"), read ? QStringLiteral("0")
                                                    : QStringLiteral("1")),
            [this](const QueryResult& res) {
                if (!res.ok())
                    QMessageBox::warning(this, tr("messageupdateflag"),
                                         res.message);
                loadMessages();
            });
    });
    connect(bDel, &QPushButton::clicked, this, [this] {
        const int r = m_msgs->currentRow();
        if (r < 0)
            return;
        m_session->exec(
            Command(QStringLiteral("messagedel"), m_session->currentSid())
                .param(QStringLiteral("msgid"), m_msgs->item(r, 0)->text()),
            [this](const QueryResult& res) {
                if (!res.ok())
                    QMessageBox::warning(this, tr("messagedel"),
                                         res.message);
                loadMessages();
            });
    });
    return w;
}

void MiscWidget::loadMessages() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    m_session->exec(Command(QStringLiteral("messagelist"), sid),
                    [this](const QueryResult& r) {
                        if (!r.ok()) {
                            if (r.code != 1281)
                                QMessageBox::warning(
                                    this, tr("messagelist"), r.message);
                            m_msgs->setRowCount(0);
                            m_msgView->clear();
                            return;
                        }
                        fillT(m_msgs, r.rows,
                              {QStringLiteral("msgid"),
                               QStringLiteral("subject"),
                               QStringLiteral("sender"),
                               QStringLiteral("timestamp"),
                               QStringLiteral("flag_read")});
                    });
}

// ---------- API-Keys ----------
QWidget* MiscWidget::buildApiKeys() {
    auto* w = new QWidget(this);
    m_keys = mkTable(w, {QStringLiteral("id"), QStringLiteral("apikeyhash"),
                         QStringLiteral("sid"), QStringLiteral("cldbid"),
                         QStringLiteral("scope"), QStringLiteral("lifetime"),
                         QStringLiteral("created_at"),
                         QStringLiteral("expires_at")});
    auto* bRel = new QPushButton(tr("Neu laden"), w);
    auto* bAdd = new QPushButton(tr("Erzeugen…"), w);
    auto* bDel = new QPushButton(tr("Löschen"), w);
    auto* btns = new QHBoxLayout;
    btns->addWidget(bRel);
    btns->addWidget(bAdd);
    btns->addWidget(bDel);
    btns->addStretch();
    auto* l = new QVBoxLayout(w);
    l->addWidget(m_keys);
    l->addLayout(btns);

    connect(bRel, &QPushButton::clicked, this, &MiscWidget::loadApiKeys);
    connect(bAdd, &QPushButton::clicked, this, [this] {
        QDialog d(this);
        d.setWindowTitle(tr("API-Key erzeugen"));
        auto* scope = new QComboBox(&d);
        scope->addItems({QStringLiteral("manage"), QStringLiteral("write"),
                         QStringLiteral("read")});
        auto* days = new QSpinBox(&d);
        days->setRange(0, 3650);
        days->setValue(0);
        days->setSuffix(tr(" Tage (0 = unbegrenzt)"));
        auto* cldb = new QLineEdit(&d);
        cldb->setPlaceholderText(tr("optional — sonst eigener Account"));
        auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok |
                                            QDialogButtonBox::Cancel,
                                        &d);
        auto* f = new QFormLayout(&d);
        f->addRow(tr("Scope:"), scope);
        f->addRow(tr("Lifetime:"), days);
        f->addRow(tr("cldbid:"), cldb);
        f->addRow(bb);
        connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
        if (d.exec() != QDialog::Accepted)
            return;
        Command c(QStringLiteral("apikeyadd"), m_session->currentSid());
        c.param(QStringLiteral("scope"), scope->currentText());
        if (days->value() > 0)
            c.param(QStringLiteral("lifetime"),
                    QString::number(days->value()));
        if (!cldb->text().isEmpty())
            c.param(QStringLiteral("cldbid"), cldb->text());
        m_session->exec(c, [this](const QueryResult& res) {
            if (!res.ok()) {
                QMessageBox::warning(this, tr("apikeyadd"), res.message);
            } else if (!res.rows.isEmpty()) {
                const QString key =
                    res.rows.first().value(QStringLiteral("apikey")).toString();
                QMessageBox::information(this, tr("API-Key"),
                                         tr("Key erzeugt:\n%1").arg(key));
            }
            loadApiKeys();
        });
    });
    connect(bDel, &QPushButton::clicked, this, [this] {
        const int r = m_keys->currentRow();
        if (r < 0)
            return;
        m_session->exec(
            Command(QStringLiteral("apikeydel"), m_session->currentSid())
                .param(QStringLiteral("id"), m_keys->item(r, 0)->text()),
            [this](const QueryResult& res) {
                if (!res.ok())
                    QMessageBox::warning(this, tr("apikeydel"),
                                         res.message);
                loadApiKeys();
            });
    });
    return w;
}

void MiscWidget::loadApiKeys() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    m_session->exec(Command(QStringLiteral("apikeylist"), sid)
                        .param(QStringLiteral("cldbid"),
                               QStringLiteral("*")),
                    [this](const QueryResult& r) {
                        if (!r.ok()) {
                            if (r.code != 1281)
                                QMessageBox::warning(
                                    this, tr("apikeylist"), r.message);
                            m_keys->setRowCount(0);
                            return;
                        }
                        fillT(m_keys, r.rows,
                              {QStringLiteral("id"),
                               QStringLiteral("apikeyhash"),
                               QStringLiteral("sid"),
                               QStringLiteral("cldbid"),
                               QStringLiteral("scope"),
                               QStringLiteral("lifetime"),
                               QStringLiteral("created_at"),
                               QStringLiteral("expires_at")});
                    });
}

// ---------- Temp-Passwörter ----------
QWidget* MiscWidget::buildTempPw() {
    auto* w = new QWidget(this);
    m_tpw = mkTable(w, {QStringLiteral("pw_clear"),
                        QStringLiteral("nick"),
                        QStringLiteral("uid"),
                        QStringLiteral("desc"),
                        QStringLiteral("start"),
                        QStringLiteral("end"),
                        QStringLiteral("tcid")});
    auto* bRel = new QPushButton(tr("Neu laden"), w);
    auto* bAdd = new QPushButton(tr("Erzeugen…"), w);
    auto* bDel = new QPushButton(tr("Löschen"), w);
    auto* btns = new QHBoxLayout;
    btns->addWidget(bRel);
    btns->addWidget(bAdd);
    btns->addWidget(bDel);
    btns->addStretch();
    auto* l = new QVBoxLayout(w);
    l->addWidget(m_tpw);
    l->addLayout(btns);

    connect(bRel, &QPushButton::clicked, this, &MiscWidget::loadTempPw);
    connect(bAdd, &QPushButton::clicked, this, [this] {
        QDialog d(this);
        d.setWindowTitle(tr("Temporäres Passwort erzeugen"));
        auto* pw = new QLineEdit(&d);
        auto* desc = new QLineEdit(&d);
        auto* dur = new QSpinBox(&d);
        dur->setRange(60, 30 * 86400);
        dur->setValue(86400);
        dur->setSuffix(tr(" s"));
        auto* tcid = new QSpinBox(&d);
        tcid->setRange(0, 999999);
        auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok |
                                            QDialogButtonBox::Cancel,
                                        &d);
        auto* f = new QFormLayout(&d);
        f->addRow(tr("Passwort:"), pw);
        f->addRow(tr("Beschreibung:"), desc);
        f->addRow(tr("Dauer:"), dur);
        f->addRow(tr("Ziel-Channel cid:"), tcid);
        f->addRow(bb);
        connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
        if (d.exec() != QDialog::Accepted || pw->text().isEmpty())
            return;
        m_session->exec(
            Command(QStringLiteral("servertemppasswordadd"),
                    m_session->currentSid())
                .param(QStringLiteral("pw"), pw->text())
                .param(QStringLiteral("desc"), desc->text())
                .param(QStringLiteral("duration"),
                       QString::number(dur->value()))
                .param(QStringLiteral("tcid"),
                       QString::number(tcid->value()))
                .param(QStringLiteral("tcpw"), QString()),
            [this](const QueryResult& res) {
                if (!res.ok())
                    QMessageBox::warning(
                        this, tr("servertemppasswordadd"), res.message);
                loadTempPw();
            });
    });
    connect(bDel, &QPushButton::clicked, this, [this] {
        const int r = m_tpw->currentRow();
        if (r < 0)
            return;
        m_session->exec(
            Command(QStringLiteral("servertemppassworddel"),
                    m_session->currentSid())
                .param(QStringLiteral("pw"), m_tpw->item(r, 0)->text()),
            [this](const QueryResult& res) {
                if (!res.ok())
                    QMessageBox::warning(this,
                                         tr("servertemppassworddel"),
                                         res.message);
                loadTempPw();
            });
    });
    return w;
}

void MiscWidget::loadTempPw() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    m_session->exec(Command(QStringLiteral("servertemppasswordlist"), sid),
                    [this](const QueryResult& r) {
                        if (!r.ok()) {
                            if (r.code != 1281)
                                QMessageBox::warning(
                                    this,
                                    tr("servertemppasswordlist"),
                                    r.message);
                            m_tpw->setRowCount(0);
                            return;
                        }
                        fillT(m_tpw, r.rows,
                              {QStringLiteral("pw_clear"),
                               QStringLiteral("nick"),
                               QStringLiteral("uid"),
                               QStringLiteral("desc"),
                               QStringLiteral("start"),
                               QStringLiteral("end"),
                               QStringLiteral("tcid")});
                    });
}
