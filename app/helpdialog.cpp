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
        "<h3>Server verbinden</h3>"
        "<p>Über <b>Verbinden…</b> legst du ein Profil für einen "
        "Server an. Es gibt zwei Wege:<br/>"
        "<b>SSH</b> — der volle Funktionsumfang, auch Dateien und "
        "Live-Meldungen. <b>Empfohlen.</b><br/>"
        "<b>WebQuery</b> — geht schneller, aber einige Funktionen "
        "fehlen dort.</p>"
        "<p>Passwörter und Schlüssel werden verschlüsselt "
        "gespeichert, niemals im Klartext.</p>"
        "<h3>Kanal-Baum (links)</h3>"
        "<p><b>Rechtsklick</b> auf einen Kanal oder Nutzer öffnet das "
        "Menü mit allem Wichtigen (Kanal anlegen, ändern, löschen, "
        "verschieben; bei Nutzern: Nachricht schicken, anstupsen, "
        "verschieben, kicken, sperren, Rechte anzeigen).<br/>"
        "<b>Ziehen mit der Maus</b>: Nutzer auf einen Kanal ziehen "
        "verschiebt ihn dorthin; Kanäle lassen sich so umsortieren "
        "und ineinander verschachteln.</p>"
        "<h3>Reiter</h3>"
        "<ul>"
        "<li><b>Statistik</b> — Zahlen zum Server: Laufzeit, "
        "Nutzer, Datenverkehr.</li>"
        "<li><b>Server</b> — die wichtigsten Einstellungen in "
        "Gruppen. <i>Übernehmen</i> sendet nur, was du geändert "
        "hast.</li>"
        "<li><b>Details</b> — alle Roh-Angaben zum markierten "
        "Eintrag.</li>"
        "<li><b>Berechtigungen</b> — wer was darf, auf allen "
        "Ebenen. Mehrere Einträge anhaken = Vergleich "
        "nebeneinander.</li>"
        "<li><b>Gruppen</b> — Server- und Kanalgruppen anlegen und "
        "Mitglieder zuordnen.</li>"
        "<li><b>Bans &amp; Tokens</b> — Sperrliste und "
        "Einladungsschlüssel.</li>"
        "<li><b>Verwaltung</b> — virtuelle Server, Sicherungen "
        "(Snapshots), Logbuch.</li>"
        "<li><b>Dateien</b> — Dateien je Kanal hochladen und "
        "verwalten — <b>nur bei SSH.</b></li>"
        "<li><b>User-DB</b> — alle bekannten Nutzer ansehen und "
        "bearbeiten.</li>"
        "<li><b>Sonstiges</b> — Beschwerden, Nachrichten, "
        "API-Schlüssel, befristete Passwörter.</li>"
        "</ul>"
        "<h3>Befehlszeile (unten)</h3>"
        "<p>Hier kannst du jeden Server-Befehl direkt eintippen — "
        "mit Vervollständigung und Verlauf (↑/↓). Die "
        "<i>Befehlsreferenz</i> im Hilfe-Menü erklärt jeden "
        "Befehl.</p>")
        + tr(
        "<h3>Von TS3 umziehen</h3>"
        "<p>Eine Sicherungs-Datei aus YaTQA (TS3) kann direkt über "
        "<i>Verwaltung → Snapshots → TS3/YaTQA-Snapshot "
        "importieren</i> auf einen TS6-Server eingespielt werden — "
        "Kanäle, Gruppen und Mitglieder werden übernommen. Nutzer "
        "behalten ihre Identität, die Rechte greifen automatisch "
        "wieder.</p>"));
    dlg.exec();
}
