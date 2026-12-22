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
