#include "statswidget.h"

#include <QDateTime>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

StatsWidget::StatsWidget(QuerySession* session, QWidget* parent)
    : QWidget(parent), m_session(session) {
    m_grid = new QTableWidget(this);
    m_grid->setColumnCount(2);
    m_grid->setHorizontalHeaderLabels({tr("Eigenschaft"), tr("Wert")});
    m_grid->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    m_grid->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_grid->verticalHeader()->setVisible(false);
    m_grid->setEditTriggers(QAbstractItemView::NoEditTriggers);

    auto* bRel = new QPushButton(tr("Neu laden"), this);
    m_stamp = new QLabel(this);
    m_stamp->setStyleSheet(QStringLiteral("color:#888;font-size:11px;"));

    auto* top = new QHBoxLayout;
    top->addWidget(bRel);
    top->addWidget(m_stamp, 1);
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addLayout(top);
    lay->addWidget(m_grid);

    connect(bRel, &QPushButton::clicked, this, &StatsWidget::reload);
}

QString StatsWidget::fmtUptime(qint64 s) {
    return QStringLiteral("%1d %2:%3:%4")
        .arg(s / 86400)
        .arg(s % 86400 / 3600, 2, 10, QLatin1Char('0'))
        .arg(s % 3600 / 60, 2, 10, QLatin1Char('0'))
        .arg(s % 60, 2, 10, QLatin1Char('0'));
}

QString StatsWidget::fmtBytes(qint64 b) {
    const char* u[] = {"B", "KiB", "MiB", "GiB", "TiB"};
    double v = double(b);
    int i = 0;
    while (v >= 1024 && i < 4) { v /= 1024; ++i; }
    return QStringLiteral("%1 %2").arg(v, 0, 'f', 1).arg(u[i]);
}

void StatsWidget::addSection(const QString& title,
                             const QList<QPair<QString, QString>>& kv) {
    const int r0 = m_grid->rowCount();
    // ResizeToContents → Fixed waehrend Fuellung (O(n²)-Geometrie)
    auto* hh = m_grid->horizontalHeader();
    const auto m0 = hh->sectionResizeMode(0);
    const auto m1 = hh->sectionResizeMode(1);
    hh->setSectionResizeMode(0, QHeaderView::Fixed);
    hh->setSectionResizeMode(1, QHeaderView::Fixed);
    m_grid->insertRow(r0);
    auto* hdr = new QTableWidgetItem(title);
    hdr->setBackground(QColor(40, 60, 100));
    hdr->setForeground(Qt::white);
    hdr->setFlags(hdr->flags() & ~Qt::ItemIsSelectable);
    m_grid->setItem(r0, 0, hdr);
    m_grid->setSpan(r0, 0, 1, 2);
    for (const auto& [k, v] : kv) {
        const int r = m_grid->rowCount();
        m_grid->insertRow(r);
        auto* ki = new QTableWidgetItem(k);
        ki->setFlags(ki->flags() & ~Qt::ItemIsEditable);
        auto* vi = new QTableWidgetItem(v);
        vi->setFlags(vi->flags() & ~Qt::ItemIsEditable);
        m_grid->setItem(r, 0, ki);
        m_grid->setItem(r, 1, vi);
    }
    hh->setSectionResizeMode(0, m0);
    hh->setSectionResizeMode(1, m1);
}

void StatsWidget::reload() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    m_grid->setRowCount(0);

    // Instanz-Ebene: hostinfo
    m_session->exec(Command(QStringLiteral("hostinfo"), 0),
                    [this](const QueryResult& r) {
                        if (!r.ok() || r.rows.isEmpty())
                            return;
                        const auto& h = r.rows.first();
                        addSection(
                            tr("Instanz"),
                            {{tr("Uptime"),
                              fmtUptime(h[QStringLiteral(
                                               "instance_uptime")]
                                               .toLongLong())},
                             {tr("Server lokal"), h[QStringLiteral(
                                                        "virtualservers_running_total")]
                                                       .toString()},
                             {tr("Clients online"),
                              h[QStringLiteral(
                                     "virtualservers_total_clients_online")]
                                  .toString()},
                             {tr("Channels gesamt"),
                              h[QStringLiteral(
                                     "virtualservers_total_channels_online")]
                                  .toString()},
                             {tr("Max. Clients"),
                              h[QStringLiteral(
                                     "virtualservers_total_maxclients")]
                                  .toString()},
                             {tr("Homebases"),
                              h[QStringLiteral(
                                     "virtualservers_total_homebases")]
                                  .toString()}});
                    });

    // V-Server-Ebene: serverinfo
    m_session->exec(Command(QStringLiteral("serverinfo"), sid),
                    [this](const QueryResult& r) {
                        if (!r.ok() || r.rows.isEmpty())
                            return;
                        const auto& s = r.rows.first();
                        QList<QPair<QString, QString>> kv = {
                            {tr("Name"), s[QStringLiteral(
                                              "virtualserver_name")].toString()},
                            {tr("Clients online"),
                             s[QStringLiteral("virtualserver_clientsonline")]
                                 .toString() +
                                 QStringLiteral(" / ") +
                                 s[QStringLiteral("virtualserver_maxclients")]
                                     .toString()},
                            {tr("Channels"),
                             s[QStringLiteral("virtualserver_channelsonline")]
                                 .toString()},
                            {tr("Uptime"),
                             fmtUptime(s[QStringLiteral("virtualserver_uptime")]
                                           .toLongLong())},
                            {tr("Platform"),
                             s[QStringLiteral("virtualserver_platform")]
                                 .toString()},
                            {tr("Version"),
                             s[QStringLiteral("virtualserver_version")]
                                 .toString()},
                        };
                        addSection(tr("Virtueller Server"), kv);

                        // Traffic-Counter (paarweise vorhanden)
                        QList<QPair<QString, QString>> tkv;
                        for (const QString& k : {QStringLiteral(
                                 "connection_bytes_sent_total"),
                             QStringLiteral("connection_bytes_received_total"),
                             QStringLiteral(
                                 "connection_packets_sent_total"),
                             QStringLiteral(
                                 "connection_packets_received_total"),
                             QStringLiteral(
                                 "connection_filetransfer_bytes_sent_total"),
                             QStringLiteral(
                                 "connection_filetransfer_bytes_received_total"),
                             QStringLiteral(
                                 "connection_bandwidth_sent_last_second_total"),
                             QStringLiteral(
                                 "connection_bandwidth_received_last_second_total")}) {
                            if (s.contains(k)) {
                                const qint64 v = s.value(k).toLongLong();
                                tkv.append({k, k.contains(
                                                   QStringLiteral("packets"))
                                                       ? QString::number(v)
                                                       : fmtBytes(v)});
                            }
                        }
                        if (!tkv.isEmpty())
                            addSection(tr("Traffic"), tkv);
                    });

    m_stamp->setText(
        QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")));
}
