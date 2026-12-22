#include "helpdialog.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QSplitter>
#include <QTextBrowser>
#include <QVBoxLayout>

HelpDialog::HelpDialog(const CommandRegistry* registry, QWidget* parent)
    : QDialog(parent), m_registry(registry) {
    setWindowTitle(tr("Befehlsreferenz"));
    resize(760, 540);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("Befehl filtern…"));
    m_list = new QListWidget(this);
    m_text = new QTextBrowser(this);
    m_text->setOpenExternalLinks(false);

    QStringList names = m_registry->names();
    names.sort();
    m_list->addItems(names);

    auto* split = new QSplitter(this);
    auto* left = new QWidget(split);
    auto* leftLay = new QVBoxLayout(left);
    leftLay->setContentsMargins(0, 0, 0, 0);
    leftLay->addWidget(m_filter);
    leftLay->addWidget(m_list);
    split->addWidget(left);
    split->addWidget(m_text);
    split->setStretchFactor(0, 1);
    split->setStretchFactor(1, 2);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Close, this);
    auto* lay = new QVBoxLayout(this);
    lay->addWidget(split, 1);
    lay->addWidget(btns);

    connect(btns, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_filter, &QLineEdit::textChanged, this,
            [this](const QString& f) {
                for (int i = 0; i < m_list->count(); ++i)
                    m_list->item(i)->setHidden(
                        !f.isEmpty() &&
                        !m_list->item(i)->text().contains(
                            f, Qt::CaseInsensitive));
            });
    connect(m_list, &QListWidget::currentTextChanged, this,
            &HelpDialog::showCommand);
    if (m_list->count())
        m_list->setCurrentRow(0);
}

void HelpDialog::showCommand(const QString& name) {
    const auto* c = m_registry->find(name);
    if (!c) {
        m_text->clear();
        return;
    }
    QString h = QStringLiteral("<h3>%1</h3>").arg(name.toHtmlEscaped());
    if (!c->webquery)
        h += QStringLiteral("<p><i>%1</i></p>")
                 .arg(tr("Nur ServerQuery (SSH) — nicht via WebQuery"));
    if (!c->usage.isEmpty())
        h += QStringLiteral("<pre>%1</pre>").arg(c->usage.toHtmlEscaped());
    if (!c->description.isEmpty())
        h += QStringLiteral("<p>%1</p>")
                 .arg(c->description.toHtmlEscaped());
    if (!c->parameters.isEmpty())
        h += QStringLiteral("<h4>%1</h4><pre>%2</pre>")
                 .arg(tr("Parameter"))
                 .arg(c->parameters.join(QStringLiteral("\n"))
                          .toHtmlEscaped());
    if (!c->permissions.isEmpty())
        h += QStringLiteral("<p><b>%1:</b> %2</p>")
                 .arg(tr("Benötigte Rechte"))
                 .arg(c->permissions.join(QStringLiteral(", ")));
    if (!c->example.isEmpty())
        h += QStringLiteral("<h4>%1</h4><pre>%2</pre>")
                 .arg(tr("Beispiel"))
                 .arg(c->example.toHtmlEscaped());
    m_text->setHtml(h);
}

void HelpDialog::overview(QWidget* parent) {
    QDialog dlg(parent);
    dlg.setWindowTitle(tr("Überblick & Bedienung"));
    dlg.resize(680, 560);
    auto* text = new QTextBrowser(&dlg);
    text->setOpenExternalLinks(false);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    auto* lay = new QVBoxLayout(&dlg);
    lay->addWidget(text, 1);
    lay->addWidget(btns);
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg,
                     &QDialog::reject);

    text->setHtml(tr(
        "<h2>TS6-Admin — Überblick</h2>"
        "<h3>Verbinden</h3>"
        "<p>Über <b>Verbinden…</b> legst du Server-Profile an. Zwei "
        "Transporte:<br/>"
        "<b>SSH (ServerQuery, :10022)</b> — Login + Passwort. "
        "<b>Empfohlen:</b> Dateitransfers und alle Befehle "
        "funktionieren.<br/>"
        "<b>WebQuery (:10080)</b> — API-Key. Schnell, aber einige "
        "Befehle (ft*, servernotify, u. a.) sind dort gesperrt.</p>"
        "<p>Secrets werden verschlüsselt gespeichert (Windows: DPAPI, "
        "Linux/macOS: Keyring), nie im Klartext.</p>"
        "<h3>Channel-Baum (links)</h3>"
        "<p><b>Rechtsklick</b> öffnet das Kontextmenü (Channel "
        "erstellen/bearbeiten/löschen/verschieben; Client: Nachricht, "
        "Poke, Move, Kick, Ban, effektive Rechte).<br/>"
        "<b>Drag &amp; Drop</b>: Client auf Channel = verschieben; "
        "Channel auf Channel = hinein; Channel zwischen zwei = "
        "Einordnen; auf den Server-Knoten = oberste Ebene.</p>"
        "<h3>Tabs</h3>"
        "<ul>"
        "<li><b>Statistik</b> — Host-/Server-Kennzahlen (Uptime, "
        "Clients, Traffic) live.</li>"
        "<li><b>Server</b> — gruppierte Server-Einstellungen "
        "(Darstellung, Erweitert, Sicherheit, Limits, Logging). "
        "Übernehmen sendet nur geänderte Felder.</li>"
        "<li><b>Details</b> — alle Roh-Felder des markierten "
        "Elements.</li>"
        "<li><b>Berechtigungen</b> — Editor über 5 Ebenen "
        "(Servergruppe, Client, Channel, Channelgruppe, "
        "Channel-Client). Mehrere Entitäten ankreuzen = "
        "Spaltenvergleich. Doppelklick editiert, Rechtsklick "
        "löscht.</li>"
        "<li><b>Gruppen</b> — Server-/Channel-Gruppen: anlegen, "
        "kopieren, umbenennen, löschen; Mitglieder verwalten.</li>"
        "<li><b>Bans &amp; Tokens</b> — Banliste + Privilege-Keys "
        "erzeugen/verwalten.</li>"
        "<li><b>Verwaltung</b> — virtuelle Server "
        "starten/stoppen/erstellen/löschen, Snapshots "
        "exportieren/importieren, Log-Viewer.</li>"
        "<li><b>Dateien</b> — Dateibrowser pro Channel (+ Icons/Root); "
        "Upload/Download, Ordner, Umbenennen. "
        "<b>Nur via SSH-Verbindung.</b></li>"
        "<li><b>User-DB</b> — alle bekannten Clients "
        "(clientdblist/-info/-edit/-delete).</li>"
        "<li><b>Sonstiges</b> — Beschwerden, Offline-Nachrichten, "
        "API-Keys, Temp-Passwörter.</li>"
        "</ul>"
        "<h3>Query-Konsole (unten)</h3>"
        "<p>Autovervollständigung aller Befehle, Verlauf mit ↑/↓, "
        "Werte mit Leerzeichen in \"Anführungszeichen\". Ein "
        "markiertes <b>!</b> bedeutet: über WebQuery gesperrt "
        "(nur SSH). Alle Befehle: siehe <i>Befehlsreferenz</i>.</p>")
        + tr(
        "<h3>Migration von TS3 / YaTQA</h3>"
        "<p>TS6 versteht das TS3-Snapshot-Format (version=3): eine "
        "Snapshot-Datei aus YaTQA kann direkt über <i>Verwaltung → "
        "Snapshot deployen</i> auf einen TS6-Server eingespielt "
        "werden — Channels, Gruppen und deren Mitglieder werden "
        "mitgenommen. Clients behalten ihre Identität (UID), "
        "Gruppenrechte greifen automatisch wieder.</p>"));
    dlg.exec();
}
