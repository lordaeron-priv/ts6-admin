#include "connectiondialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

ConnectionDialog::ConnectionDialog(ProfileStore* store, QWidget* parent)
    : QDialog(parent), m_store(store) {
    setWindowTitle(tr("Verbinden"));
    setMinimumSize(560, 360);

    m_list = new QListWidget(this);
    m_list->setMaximumWidth(180);

    m_name = new QLineEdit(this);
    m_host = new QLineEdit(this);
    m_httpPort = new QSpinBox(this);
    m_httpPort->setRange(1, 65535);
    m_httpPort->setValue(10080);
    m_sshPort = new QSpinBox(this);
    m_sshPort->setRange(1, 65535);
    m_sshPort->setValue(10022);

    m_rbWeb = new QRadioButton(tr("WebQuery (HTTP)"), this);
    m_rbSsh = new QRadioButton(tr("SSH-Query"), this);
    m_rbWeb->setChecked(true);

    m_apiKey = new QLineEdit(this);
    m_apiKey->setEchoMode(QLineEdit::PasswordEchoOnEdit);
    m_sshUser = new QLineEdit(this);
    m_sshPass = new QLineEdit(this);
    m_sshPass->setEchoMode(QLineEdit::Password);

    auto* form = new QFormLayout;
    form->addRow(tr("Name"), m_name);
    form->addRow(tr("Host"), m_host);
    form->addRow(tr("WebQuery-Port"), m_httpPort);
    form->addRow(tr("SSH-Port"), m_sshPort);
    auto* trBox = new QGroupBox(tr("Transport"), this);
    auto* trLay = new QVBoxLayout(trBox);
    trLay->addWidget(m_rbWeb);
    trLay->addWidget(m_rbSsh);
    form->addRow(trBox);
    form->addRow(tr("API-Key"), m_apiKey);
    form->addRow(tr("SSH-Benutzer"), m_sshUser);
    form->addRow(tr("SSH-Passwort"), m_sshPass);

    auto* btnNew = new QPushButton(tr("Neu"), this);
    auto* btnSave = new QPushButton(tr("Speichern"), this);
    auto* btnDel = new QPushButton(tr("Löschen"), this);
    auto* btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    btns->button(QDialogButtonBox::Ok)->setText(tr("Verbinden"));

    auto* editLay = new QVBoxLayout;
    editLay->addLayout(form);
    auto* editBtns = new QHBoxLayout;
    editBtns->addWidget(btnNew);
    editBtns->addWidget(btnSave);
    editBtns->addWidget(btnDel);
    editBtns->addStretch();
    editLay->addLayout(editBtns);
    editLay->addStretch();

    auto* right = new QVBoxLayout;
    right->addLayout(editLay);
    right->addWidget(btns);

    auto* root = new QHBoxLayout(this);
    root->addWidget(m_list);
    root->addLayout(right, 1);

    auto refreshCreds = [this] {
        m_apiKey->setEnabled(m_rbWeb->isChecked());
        m_sshUser->setEnabled(m_rbSsh->isChecked());
        m_sshPass->setEnabled(m_rbSsh->isChecked());
    };
    connect(m_rbWeb, &QRadioButton::toggled, this, refreshCreds);
    refreshCreds();

    connect(m_list, &QListWidget::currentTextChanged, this,
            [this](const QString& name) {
                for (const auto& p : m_store->load())
                    if (p.name == name) {
                        toForm(p);
                        break;
                    }
            });
    connect(btnNew, &QPushButton::clicked, this, [this] {
        m_list->clearSelection();
        toForm(ConnectionProfile{});
        m_name->clear();
        m_name->setFocus();
    });
    connect(btnSave, &QPushButton::clicked, this, [this] {
        ConnectionProfile p = fromForm();
        if (p.name.isEmpty()) {
            QMessageBox::warning(this, tr("Fehlt"), tr("Name fehlt."));
            return;
        }
        auto ps = m_store->load();
        ps.removeIf([&](const ConnectionProfile& q) { return q.name == p.name; });
        ps.append(p);
        m_store->save(ps);
        reload();
    });
    connect(btnDel, &QPushButton::clicked, this, [this] {
        auto* it = m_list->currentItem();
        if (!it)
            return;
        auto ps = m_store->load();
        ps.removeIf([&](const ConnectionProfile& q) {
            return q.name == it->text();
        });
        m_store->save(ps);
        reload();
    });
    connect(btns, &QDialogButtonBox::accepted, this, [this] {
        m_selected = fromForm();
        if (m_selected.host.isEmpty()) {
            QMessageBox::warning(this, tr("Fehlt"), tr("Host fehlt."));
            return;
        }
        accept();
    });
    connect(btns, &QDialogButtonBox::rejected, this, &QDialog::reject);

    reload();
}

void ConnectionDialog::reload() {
    m_list->clear();
    for (const auto& p : m_store->load())
        m_list->addItem(p.name);
}

void ConnectionDialog::toForm(const ConnectionProfile& p) {
    m_name->setText(p.name);
    m_host->setText(p.host);
    m_httpPort->setValue(p.httpPort);
    m_sshPort->setValue(p.sshPort);
    m_rbSsh->setChecked(p.useSsh);
    m_rbWeb->setChecked(!p.useSsh);
    m_apiKey->setText(p.apiKey);
    m_sshUser->setText(p.sshUser);
    m_sshPass->setText(p.sshPassword);
}

ConnectionProfile ConnectionDialog::fromForm() const {
    ConnectionProfile p;
    p.name = m_name->text().trimmed();
    QString host = m_host->text().trimmed();
    // „host:port"-Eingabe (YaTQA-Gewohnheit) → Port abschneiden,
    // die Port-Felder sind separat; ein Voice-Port würde sonst
    // als Hostname aufgelöst und schlägt in DNS fehl.
    if (const int ci = host.lastIndexOf(QLatin1Char(':')); ci > 0) {
        bool ok = false;
        host.mid(ci + 1).toUShort(&ok);
        if (ok)
            host = host.left(ci);
    }
    p.host = host;
    p.httpPort = static_cast<quint16>(m_httpPort->value());
    p.sshPort = static_cast<quint16>(m_sshPort->value());
    p.useSsh = m_rbSsh->isChecked();
    p.useWebQuery = !p.useSsh;
    p.apiKey = m_apiKey->text().trimmed();
    p.sshUser = m_sshUser->text().trimmed();
    p.sshPassword = m_sshPass->text();
    return p;
}
