#include "fileswidget.h"
#include "transport/filetransfer.h"

#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>

FilesWidget::FilesWidget(QuerySession* session, QWidget* parent)
    : QWidget(parent), m_session(session) {
    m_chanBox = new QComboBox(this);
    // Breite am laengsten Eintrag ausrichten — sonst gequetscht
    m_chanBox->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_chanBox->setMinimumWidth(220);
    m_pathLabel = new QLabel(QStringLiteral("/"), this);
    m_status = new QLabel(this);
    m_status->setStyleSheet(QStringLiteral("color:#888;font-size:11px;"));

    m_files = new QTableWidget(this);
    m_files->setColumnCount(4);
    m_files->setHorizontalHeaderLabels(
        {tr("Typ"), tr("Name"), tr("Größe"), tr("Geändert")});
    m_files->verticalHeader()->setVisible(false);
    m_files->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_files->setSelectionMode(QAbstractItemView::SingleSelection);
    m_files->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_files->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_files->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    m_files->horizontalHeader()->setSectionResizeMode(
        2, QHeaderView::ResizeToContents);
    m_files->horizontalHeader()->setSectionResizeMode(
        3, QHeaderView::ResizeToContents);

    auto* bUp = new QPushButton(tr("↑ .."), this);
    auto* bRel = new QPushButton(tr("Neu laden"), this);
    auto* bUpl = new QPushButton(tr("Hochladen…"), this);
    auto* bDl = new QPushButton(tr("Herunterladen"), this);
    auto* bMk = new QPushButton(tr("Ordner anlegen"), this);
    auto* bRen = new QPushButton(tr("Umbenennen"), this);
    auto* bDel = new QPushButton(tr("Löschen"), this);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("Channel:"), this));
    top->addWidget(m_chanBox);
    top->addWidget(new QLabel(tr("Pfad:"), this));
    top->addWidget(m_pathLabel, 1);
    top->addWidget(bUp);
    top->addWidget(bRel);
    auto* btns = new QHBoxLayout;
    btns->addWidget(bUpl);
    btns->addWidget(bDl);
    btns->addWidget(bMk);
    btns->addWidget(bRen);
    btns->addWidget(bDel);
    btns->addStretch();

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addLayout(top);
    lay->addWidget(m_files);
    lay->addLayout(btns);
    lay->addWidget(m_status);

    connect(m_chanBox, &QComboBox::activated, this, [this](int) {
        m_path = QStringLiteral("/");
        loadFiles();
    });
    connect(bRel, &QPushButton::clicked, this, &FilesWidget::loadFiles);
    connect(bUp, &QPushButton::clicked, this, [this] {
        if (m_path != QStringLiteral("/")) {
            m_path = m_path.left(m_path.lastIndexOf(QLatin1Char('/'), -2) + 1);
            loadFiles();
        }
    });
    connect(bUpl, &QPushButton::clicked, this, &FilesWidget::uploadFile);
    connect(bDl, &QPushButton::clicked, this, &FilesWidget::downloadFile);
    connect(bMk, &QPushButton::clicked, this, &FilesWidget::mkdir);
    connect(bRen, &QPushButton::clicked, this, &FilesWidget::renameFile);
    connect(bDel, &QPushButton::clicked, this, &FilesWidget::deleteFile);
    connect(m_files, &QTableWidget::cellDoubleClicked, this,
            [this](int row, int) {
                if (m_files->item(row, 0)->text() == QStringLiteral("DIR")) {
                    m_path += m_files->item(row, 1)->text() +
                              QStringLiteral("/");
                    loadFiles();
                }
            });
}

QString FilesWidget::curCid() const {
    return m_chanBox->currentData().toString();
}

QString FilesWidget::fullPath(const QString& name) const {
    return m_path + name;
}

void FilesWidget::reload() {
    loadChannels();
    loadFiles();
}

void FilesWidget::loadChannels() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    const QString keep = m_chanBox->currentData().toString();
    m_session->exec(Command(QStringLiteral("channellist"), sid),
                    [this, keep](const QueryResult& r) {
                        if (!r.ok())
                            return;
                        m_chanBox->clear();
                        int sel = 0;
                        m_chanBox->addItem(tr("— Server (Icons/Root) —"),
                                           QStringLiteral("0"));
                        for (const auto& row : r.rows) {
                            const QString cid =
                                row[QStringLiteral("cid")].toString();
                            m_chanBox->addItem(
                                QStringLiteral("%1 (%2)")
                                    .arg(row[QStringLiteral("channel_name")]
                                             .toString(),
                                         cid),
                                cid);
                            if (cid == keep)
                                sel = m_chanBox->count() - 1;
                        }
                        if (m_chanBox->count())
                            m_chanBox->setCurrentIndex(sel);
                    });
}

void FilesWidget::loadFiles() {
    const int sid = m_session->currentSid();
    const QString cid = curCid();
    if (!sid || cid.isEmpty()) {
        m_files->setRowCount(0);
        return;
    }
    m_pathLabel->setText(m_path);
    m_status->setText(tr("lade…"));
    m_session->exec(
        Command(QStringLiteral("ftgetfilelist"), sid)
            .param(QStringLiteral("cid"), cid)
            .param(QStringLiteral("cpw"), m_cpw)
            .param(QStringLiteral("path"), m_path),
        [this](const QueryResult& r) {
            if (!r.ok()) {
                m_status->setText(tr("Fehler %1: %2").arg(r.code).arg(r.message));
                m_files->setRowCount(0);
                return;
            }
            m_files->setUpdatesEnabled(false);
            auto* fh = m_files->horizontalHeader();
            const auto fm0 = fh->sectionResizeMode(0);
            const auto fm2 = fh->sectionResizeMode(2);
            const auto fm3 = fh->sectionResizeMode(3);
            fh->setSectionResizeMode(QHeaderView::Fixed);
            m_files->setRowCount(r.rows.size());
            for (int i = 0; i < r.rows.size(); ++i) {
                const auto& f = r.rows[i];
                const bool isDir =
                    f[QStringLiteral("type")].toString() ==
                    QStringLiteral("0");
                auto mk = [&](const QString& t) {
                    auto* it = new QTableWidgetItem(t);
                    it->setFlags(it->flags() & ~Qt::ItemIsEditable);
                    return it;
                };
                m_files->setItem(i, 0,
                                 mk(isDir ? QStringLiteral("DIR")
                                          : QStringLiteral("file")));
                m_files->setItem(
                    i, 1, mk(f[QStringLiteral("name")].toString()));
                m_files->setItem(
                    i, 2, mk(f[QStringLiteral("size")].toString()));
                const qint64 ts =
                    f[QStringLiteral("datetime")].toString().toLongLong() / 1000;
                m_files->setItem(
                    i, 3,
                    mk(ts > 0 ? QDateTime::fromSecsSinceEpoch(ts).toString(
                                    QStringLiteral("dd.MM.yy HH:mm"))
                              : QString()));
            }
            fh->setSectionResizeMode(0, fm0);
            fh->setSectionResizeMode(2, fm2);
            fh->setSectionResizeMode(3, fm3);
            m_files->setUpdatesEnabled(true);
            m_status->setText(tr("%1 Einträge").arg(r.rows.size()));
        });
}

void FilesWidget::uploadFile() {
    const int sid = m_session->currentSid();
    const QString cid = curCid();
    if (!sid || cid.isEmpty())
        return;
    const QString local = QFileDialog::getOpenFileName(this, tr("Upload"));
    if (local.isEmpty())
        return;
    QFile f(local);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QByteArray data = f.readAll();
    const QString name = QFileInfo(local).fileName();
    const QString remote = fullPath(name);

    const int fid = ++m_ftfidSeq;
    m_session->exec(
        Command(QStringLiteral("ftinitupload"), sid)
            .param(QStringLiteral("clientftfid"), QString::number(fid))
            .param(QStringLiteral("name"), remote)
            .param(QStringLiteral("cid"), cid)
            .param(QStringLiteral("cpw"), m_cpw)
            .param(QStringLiteral("size"), QString::number(data.size()))
            .param(QStringLiteral("overwrite"), QStringLiteral("1"))
            .param(QStringLiteral("resume"), QStringLiteral("0")),
        [this, data](const QueryResult& r) {
            if (!r.ok() || r.rows.isEmpty()) {
                m_status->setText(tr("ftinitupload: %1 %2")
                                      .arg(r.code)
                                      .arg(r.message));
                return;
            }
            const auto& row = r.rows.first();
            if (row.contains(QStringLiteral("status"))) {
                m_status->setText(tr("ftinitupload: status %1 %2")
                                      .arg(row[QStringLiteral("status")]
                                               .toString(),
                                           row[QStringLiteral("msg")]
                                               .toString()));
                return;
            }
            const QString key = row[QStringLiteral("ftkey")].toString();
            const quint16 port =
                row[QStringLiteral("port")].toString().toUShort();
            const QString host = row.contains(QStringLiteral("ip"))
                                     ? row[QStringLiteral("ip")].toString()
                                     : m_session->host();
            m_status->setText(tr("uploade %1 Bytes…").arg(data.size()));
            FileTransfer::upload(host, port, key, data, this,
                                 [this](bool ok, const QString& err) {
                                     m_status->setText(
                                         ok ? tr("Upload fertig.")
                                            : tr("Upload-Fehler: %1").arg(err));
                                     if (ok)
                                         loadFiles();
                                 });
        });
}

void FilesWidget::downloadFile() {
    const int sid = m_session->currentSid();
    const int row = m_files->currentRow();
    if (!sid || row < 0 ||
        m_files->item(row, 0)->text() == QStringLiteral("DIR"))
        return;
    const QString name = m_files->item(row, 1)->text();
    const QString cid = curCid();
    const int fid = ++m_ftfidSeq;
    m_session->exec(
        Command(QStringLiteral("ftinitdownload"), sid)
            .param(QStringLiteral("clientftfid"), QString::number(fid))
            .param(QStringLiteral("name"), fullPath(name))
            .param(QStringLiteral("cid"), cid)
            .param(QStringLiteral("cpw"), m_cpw)
            .param(QStringLiteral("seekpos"), QStringLiteral("0")),
        [this, name](const QueryResult& r) {
            if (!r.ok() || r.rows.isEmpty()) {
                m_status->setText(tr("ftinitdownload: %1 %2")
                                      .arg(r.code)
                                      .arg(r.message));
                return;
            }
            const auto& rw = r.rows.first();
            if (rw.contains(QStringLiteral("status"))) {
                m_status->setText(tr("ftinitdownload: status %1 %2")
                                      .arg(rw[QStringLiteral("status")]
                                               .toString(),
                                           rw[QStringLiteral("msg")]
                                               .toString()));
                return;
            }
            const QString key = rw[QStringLiteral("ftkey")].toString();
            const quint16 port =
                rw[QStringLiteral("port")].toString().toUShort();
            const qint64 size = rw[QStringLiteral("size")].toString().toLongLong();
            const QString host = rw.contains(QStringLiteral("ip"))
                                     ? rw[QStringLiteral("ip")].toString()
                                     : m_session->host();
            const QString local = QFileDialog::getSaveFileName(
                this, tr("Speichern unter"), name);
            if (local.isEmpty())
                return;
            m_status->setText(tr("lade %1 Bytes…").arg(size));
            FileTransfer::download(
                host, port, key, size, this,
                [this, local](bool ok, const QByteArray& data,
                              const QString& err) {
                    if (!ok) {
                        m_status->setText(tr("Download-Fehler: %1").arg(err));
                        return;
                    }
                    QFile f(local);
                    if (f.open(QIODevice::WriteOnly)) {
                        f.write(data);
                        m_status->setText(
                            tr("Gespeichert: %1 (%2 Bytes)")
                                .arg(local)
                                .arg(data.size()));
                    }
                });
        });
}

void FilesWidget::deleteFile() {
    const int row = m_files->currentRow();
    const QString cid = curCid();
    const int sid = m_session->currentSid();
    if (!sid || row < 0)
        return;
    const QString name = m_files->item(row, 1)->text();
    if (QMessageBox::question(this, tr("Löschen"),
                              tr("„%1“ löschen?").arg(fullPath(name))) !=
        QMessageBox::Yes)
        return;
    m_session->exec(Command(QStringLiteral("ftdeletefile"), sid)
                        .param(QStringLiteral("cid"), cid)
                        .param(QStringLiteral("cpw"), m_cpw)
                        .param(QStringLiteral("name"), fullPath(name)),
                    [this](const QueryResult& r) {
                        if (r.ok())
                            loadFiles();
                        else
                            m_status->setText(tr("Fehler %1: %2")
                                                  .arg(r.code)
                                                  .arg(r.message));
                    });
}

void FilesWidget::renameFile() {
    const int row = m_files->currentRow();
    const QString cid = curCid();
    const int sid = m_session->currentSid();
    if (!sid || row < 0)
        return;
    const QString oldName = m_files->item(row, 1)->text();
    bool ok = false;
    const QString newName = QInputDialog::getText(
        this, tr("Umbenennen"), tr("Neuer Name:"), QLineEdit::Normal, oldName,
        &ok);
    if (!ok || newName.isEmpty() || newName == oldName)
        return;
    m_session->exec(Command(QStringLiteral("ftrenamefile"), sid)
                        .param(QStringLiteral("cid"), cid)
                        .param(QStringLiteral("cpw"), m_cpw)
                        .param(QStringLiteral("oldname"), fullPath(oldName))
                        .param(QStringLiteral("newname"), fullPath(newName)),
                    [this](const QueryResult& r) {
                        if (r.ok())
                            loadFiles();
                        else
                            m_status->setText(tr("Fehler %1: %2")
                                                  .arg(r.code)
                                                  .arg(r.message));
                    });
}

void FilesWidget::mkdir() {
    const QString cid = curCid();
    const int sid = m_session->currentSid();
    if (!sid || cid.isEmpty())
        return;
    bool ok = false;
    const QString name = QInputDialog::getText(
        this, tr("Ordner anlegen"), tr("Name:"), QLineEdit::Normal, {}, &ok);
    if (!ok || name.isEmpty())
        return;
    m_session->exec(Command(QStringLiteral("ftcreatedir"), sid)
                        .param(QStringLiteral("cid"), cid)
                        .param(QStringLiteral("cpw"), m_cpw)
                        .param(QStringLiteral("dirname"), fullPath(name)),
                    [this](const QueryResult& r) {
                        if (r.ok())
                            loadFiles();
                        else
                            m_status->setText(tr("Fehler %1: %2")
                                                  .arg(r.code)
                                                  .arg(r.message));
                    });
}
