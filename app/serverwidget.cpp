#include "serverwidget.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>

ServerWidget::ServerWidget(QuerySession* session, QWidget* parent)
    : QWidget(parent), m_session(session) {
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    auto* scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    auto* body = new QWidget;
    auto* lay = new QVBoxLayout(body);
    scroll->setWidget(body);
    outer->addWidget(scroll, 1);

    // --- Field registry: get/set per widget type ---
    const auto addEdit = [this](QFormLayout* f, const QString& label,
                                const QString& key, bool ro = false) {
        auto* w = new QLineEdit;
        w->setReadOnly(ro);
        if (ro)
            w->setStyleSheet(QStringLiteral("color:#666;"));
        addField(f, label, key, w);
    };
    const auto addMulti = [this](QFormLayout* f, const QString& label,
                                 const QString& key) {
        auto* w = new QPlainTextEdit;
        w->setMaximumHeight(70);
        addField(f, label, key, w);
    };
    const auto addSpin = [this](QFormLayout* f, const QString& label,
                                const QString& key, qint64 lo = 0,
                                qint64 hi = 1000000) {
        auto* w = new QSpinBox;
        w->setRange(int(qMin(lo, qint64(0x7FFFFFFF))),
                    int(qMin(hi, qint64(0x7FFFFFFF))));
        addField(f, label, key, w);
    };
    const auto addCheck = [this](QFormLayout* f, const QString& label,
                                 const QString& key) {
        addField(f, label, key, new QCheckBox);
    };
    const auto addCombo = [this](QFormLayout* f, const QString& label,
                                 const QString& key,
                                 const QStringList& items) {
        auto* w = new QComboBox;
        for (int i = 0; i < items.size(); ++i)
            w->addItem(items[i], QString::number(i));
        addField(f, label, key, w);
    };
    const auto group = [&](const QString& title, QFormLayout** f) {
        auto* g = new QGroupBox(title, body);
        *f = new QFormLayout(g);
        lay->addWidget(g);
        return *f;
    };
    QFormLayout* f;

    // === Appearance ===
    group(tr("Darstellung"), &f);
    addEdit(f, tr("Server-Name"), QStringLiteral("virtualserver_name"));
    addMulti(f, tr("Willkommensnachricht"),
             QStringLiteral("virtualserver_welcomemessage"));
    addMulti(f, tr("Host-Nachricht"),
             QStringLiteral("virtualserver_hostmessage"));
    addCombo(f, tr("Host-Nachricht Modus"),
             QStringLiteral("virtualserver_hostmessage_mode"),
             {tr("nicht anzeigen"), tr("im Chat-Log"), tr("als Dialog"),
              tr("Dialog + Beenden")});
    addEdit(f, tr("Host-Banner URL"),
            QStringLiteral("virtualserver_hostbanner_url"));
    addEdit(f, tr("Host-Banner Grafik-URL"),
            QStringLiteral("virtualserver_hostbanner_gfx_url"));
    addCombo(f, tr("Host-Banner Modus"),
             QStringLiteral("virtualserver_hostbanner_mode"),
             {tr("kein Anpassen"), tr("Seitenverhältnis ignorieren"),
              tr("Seitenverhältnis beibehalten")});
    addSpin(f, tr("Banner-Intervall (s)"),
            QStringLiteral("virtualserver_hostbanner_gfx_interval"), 0,
            86400);
    addEdit(f, tr("Host-Button URL"),
            QStringLiteral("virtualserver_hostbutton_url"));
    addEdit(f, tr("Host-Button Tooltip"),
            QStringLiteral("virtualserver_hostbutton_tooltip"));
    addEdit(f, tr("Host-Button Grafik-URL"),
            QStringLiteral("virtualserver_hostbutton_gfx_url"));
    addEdit(f, tr("Icon-ID"), QStringLiteral("virtualserver_icon_id"));

    // === Advanced ===
    group(tr("Erweitert"), &f);
    addSpin(f, tr("Default Servergruppe"),
            QStringLiteral("virtualserver_default_server_group"));
    addSpin(f, tr("Default Channelgruppe"),
            QStringLiteral("virtualserver_default_channel_group"));
    addSpin(f, tr("Default Channel-Admin-Gruppe"),
            QStringLiteral("virtualserver_default_channel_admin_group"));
    addSpin(f, tr("Beschwerden bis Autoban"),
            QStringLiteral("virtualserver_complain_autoban_count"));
    addSpin(f, tr("Autoban-Dauer (s)"),
            QStringLiteral("virtualserver_complain_autoban_time"));
    addSpin(f, tr("Beschwerde löschen nach (s)"),
            QStringLiteral("virtualserver_complain_remove_time"));
    addSpin(f, tr("AF: Punkte-Reduktion/Tick"),
            QStringLiteral("virtualserver_antiflood_points_tick_reduce"));
    addSpin(f,
            tr("AF: Punkte bis Befehlsblock"),
            QStringLiteral(
                "virtualserver_antiflood_points_needed_command_block"));
    addSpin(f, tr("AF: Punkte bis Plugin-Block"),
            QStringLiteral(
                "virtualserver_antiflood_points_needed_plugin_block"));
    addSpin(f, tr("AF: Punkte bis IP-Block"),
            QStringLiteral(
                "virtualserver_antiflood_points_needed_ip_block"));
    addSpin(f, tr("Forced-Silence ab Clients"),
            QStringLiteral(
                "virtualserver_min_clients_in_channel_before_forced_silence"));
    addEdit(f, tr("Min. Client-Version (Desktop)"),
            QStringLiteral("virtualserver_min_client_version"));
    addEdit(f, tr("Min. Client-Version (Android)"),
            QStringLiteral("virtualserver_min_android_version"));
    addEdit(f, tr("Min. Client-Version (iOS)"),
            QStringLiteral("virtualserver_min_ios_version"));

    // === Security ===
    group(tr("Sicherheit"), &f);
    {
        auto* pwEdit = new QLineEdit(this);
        auto* pwClear = new QCheckBox(tr("Passwort entfernen"), this);
        auto* pwRow = new QWidget(this);
        auto* h = new QHBoxLayout(pwRow);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(pwEdit, 1);
        h->addWidget(pwClear);
        Field pwf;
        pwf.set = [pwEdit, pwClear](const QString& v) {
            pwEdit->clear();
            pwEdit->setProperty("pw_orig", v);
            if (!v.isEmpty()) {
                pwEdit->setPlaceholderText(
                    tr("(gesetzt — leer lassen = unverändert)"));
                pwClear->setEnabled(true);
                pwClear->setChecked(false);
            } else {
                pwEdit->setPlaceholderText(tr("(nicht gesetzt)"));
                pwClear->setChecked(false);
                pwClear->setEnabled(false);
            }
        };
        pwf.get = [pwEdit, pwClear]() -> QString {
            if (pwClear->isChecked())
                return {};
            const QString t = pwEdit->text().trimmed();
            if (t.isEmpty())
                return pwEdit->property("pw_orig").toString();
            return t;
        };
        m_fields.append({QStringLiteral("virtualserver_password"), pwf});
        f->addRow(tr("Server-Passwort"), pwRow);
    }
    addSpin(f, tr("Identity-Security-Level"),
            QStringLiteral(
                "virtualserver_needed_identity_security_level"),
            0, 255);
    addCombo(f, tr("Codec-Verschlüsselung"),
             QStringLiteral("virtualserver_codec_encryption_mode"),
             {tr("pro Channel"), tr("global aus"), tr("global an")});
    addCheck(f, tr("Im Weblist-Verzeichnis listen"),
             QStringLiteral("virtualserver_weblist_enabled"));
    addSpin(f, tr("Max. Clients"),
            QStringLiteral("virtualserver_maxclients"), 1, 100000);
    addSpin(f, tr("Reservierte Slots"),
            QStringLiteral("virtualserver_reserved_slots"));

    // === File limits ===
    group(tr("Datei-Limits"), &f);
    addEdit(f, tr("Download-Quota (MB)"),
            QStringLiteral("virtualserver_download_quota"));
    addEdit(f, tr("Upload-Quota (MB)"),
            QStringLiteral("virtualserver_upload_quota"));
    addEdit(f, tr("Storage-Quota (MB)"),
            QStringLiteral("virtualserver_storage_quota"));
    addEdit(f, tr("Homebase-Quota (MB)"),
            QStringLiteral("virtualserver_homebase_storage_quota"));
    addEdit(f, tr("Max. Download-Bandbreite (B/s)"),
            QStringLiteral("virtualserver_max_download_total_bandwidth"));
    addEdit(f, tr("Max. Upload-Bandbreite (B/s)"),
            QStringLiteral("virtualserver_max_upload_total_bandwidth"));

    // === Logging ===
    group(tr("Logging"), &f);
    addCheck(f, tr("Client-Events"),
            QStringLiteral("virtualserver_log_client"));
    addCheck(f, tr("Server-Events"),
            QStringLiteral("virtualserver_log_server"));
    addCheck(f, tr("Query-Events"),
            QStringLiteral("virtualserver_log_query"));
    addCheck(f, tr("Channel-Events"),
            QStringLiteral("virtualserver_log_channel"));
    addCheck(f, tr("Rechte-Events"),
            QStringLiteral("virtualserver_log_permissions"));
    addCheck(f, tr("Filetransfer-Events"),
            QStringLiteral("virtualserver_log_filetransfer"));

    // === Counters (readonly) ===
    group(tr("Zähler (nur lesend)"), &f);
    addEdit(f, tr("Download diesen Monat (B)"),
            QStringLiteral("virtualserver_month_bytes_downloaded"), true);
    addEdit(f, tr("Upload diesen Monat (B)"),
            QStringLiteral("virtualserver_month_bytes_uploaded"), true);
    addEdit(f, tr("Aktuelle Clients"),
            QStringLiteral("virtualserver_clientsonline"), true);
    addEdit(f, tr("Uptime (s)"),
            QStringLiteral("virtualserver_uptime"), true);

    lay->addStretch();

    // --- Button bar ---
    auto* bar = new QHBoxLayout;
    auto* bApply = new QPushButton(tr("Übernehmen"), this);
    auto* bRel = new QPushButton(tr("Neu laden"), this);
    m_status = new QLabel(this);
    bar->addWidget(bApply);
    bar->addWidget(bRel);
    bar->addWidget(m_status);
    bar->addStretch();
    outer->addLayout(bar);

    connect(bApply, &QPushButton::clicked, this, &ServerWidget::apply);
    connect(bRel, &QPushButton::clicked, this, &ServerWidget::reload);
}

void ServerWidget::addField(QFormLayout* form, const QString& label,
                            const QString& key, QWidget* w) {
    Field fld;
    if (auto* le = qobject_cast<QLineEdit*>(w)) {
        fld.get = [le] { return le->text().trimmed(); };
        fld.set = [le](const QString& v) { le->setText(v); };
    } else if (auto* te = qobject_cast<QPlainTextEdit*>(w)) {
        fld.get = [te] { return te->toPlainText(); };
        fld.set = [te](const QString& v) { te->setPlainText(v); };
    } else if (auto* sb = qobject_cast<QSpinBox*>(w)) {
        fld.get = [sb] { return QString::number(sb->value()); };
        fld.set = [sb](const QString& v) { sb->setValue(v.toInt()); };
    } else if (auto* cb = qobject_cast<QCheckBox*>(w)) {
        fld.get = [cb] { return cb->isChecked() ? QStringLiteral("1")
                                                : QStringLiteral("0"); };
        fld.set = [cb](const QString& v) { cb->setChecked(v == QStringLiteral("1")); };
    } else if (auto* co = qobject_cast<QComboBox*>(w)) {
        fld.get = [co] { return co->currentData().toString(); };
        fld.set = [co](const QString& v) {
            const int i = co->findData(v);
            co->setCurrentIndex(i >= 0 ? i : 0);
        };
    }
    m_fields.append({key, fld});
    form->addRow(label, w);
}

void ServerWidget::reload() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    m_status->setText(tr("lade…"));
    m_session->exec(Command(QStringLiteral("serverinfo"), sid),
                    [this](const QueryResult& r) {
                        if (!r.ok() || r.rows.isEmpty()) {
                            m_status->setText(tr("Fehler %1: %2")
                                                  .arg(r.code)
                                                  .arg(r.message));
                            return;
                        }
                        m_orig = r.rows.first();
                        for (const auto& f : m_fields)
                            f.second.set(
                                m_orig.value(f.first).toString());
                        m_status->setText(
                            tr("%1 Eigenschaften geladen")
                                .arg(m_orig.size()));
                    });
}

void ServerWidget::apply() {
    const int sid = m_session->currentSid();
    if (!sid)
        return;
    Command c(QStringLiteral("serveredit"), sid);
    int changed = 0;
    for (const auto& f : m_fields) {
        const QString v = f.second.get();
        if (v != m_orig.value(f.first).toString()) {
            c.param(f.first, v);
            ++changed;
        }
    }
    if (!changed) {
        m_status->setText(tr("Keine Änderungen."));
        return;
    }
    m_status->setText(tr("sende %1 geänderte Felder…").arg(changed));
    m_session->exec(c, [this](const QueryResult& r) {
        if (r.ok()) {
            m_status->setText(tr("gespeichert."));
            reload();
        } else {
            m_status->setText(QString());
            QMessageBox::warning(this, tr("serveredit"),
                                 tr("Fehler %1: %2").arg(r.code).arg(r.message));
        }
    });
}
