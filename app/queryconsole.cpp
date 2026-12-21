#include "queryconsole.h"

#include <QCompleter>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QStringListModel>
#include <QVBoxLayout>

QueryConsole::QueryConsole(const CommandRegistry* reg, QWidget* parent)
    : QWidget(parent), m_reg(reg) {
    m_out = new QPlainTextEdit(this);
    m_out->setReadOnly(true);
    m_out->setMaximumBlockCount(2000);

    m_in = new QLineEdit(this);
    m_in->setPlaceholderText(
        tr("query-befehl — z.B. channellist -topic oder clientkick clid=5 reasonid=5"));

    m_hint = new QLabel(this);
    m_hint->setStyleSheet(QStringLiteral("color: #888; font-size: 11px;"));

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addWidget(m_out);
    lay->addWidget(m_hint);
    lay->addWidget(m_in);

    if (m_reg) {
        auto* model = new QStringListModel(m_reg->names(), this);
        m_completer = new QCompleter(model, this);
        m_completer->setCaseSensitivity(Qt::CaseInsensitive);
        m_completer->setCompletionMode(QCompleter::PopupCompletion);
        m_in->setCompleter(m_completer);
    } else {
        m_completer = nullptr;
    }

    m_in->installEventFilter(this);
    connect(m_in, &QLineEdit::textChanged, this, [this](const QString& t) {
        if (!m_reg) {
            m_hint->clear();
            return;
        }
        const QString first = t.section(' ', 0, 0).toLower();
        const CommandInfo* ci = m_reg->find(first);
        if (!ci) {
            m_hint->setText(t.isEmpty() ? QString() : tr("unbekannter Befehl"));
            return;
        }
        QString hint = ci->usage.trimmed();
        if (m_web && !ci->webquery)
            hint += tr("   [nur via SSH]");
        m_hint->setText(hint);
    });
    connect(m_in, &QLineEdit::returnPressed, this, [this] {
        const QString line = m_in->text().trimmed();
        if (line.isEmpty())
            return;
        m_history.append(line);
        m_histIdx = m_history.size();
        m_in->clear();
        appendLine(QStringLiteral("> ") + line);
        Command c = parseLine(line);
        if (m_reg) {
            const CommandInfo* ci = m_reg->find(c.name.toLower());
            if (ci && m_web && !ci->webquery)
                appendLine(tr("! %1 ist über WebQuery gesperrt — wird "
                              "trotzdem gesendet (Server lehnt ggf. ab)")
                               .arg(c.name));
        }
        emit commandSubmitted(c, line);
    });
}

void QueryConsole::setWebQuery(bool web) { m_web = web; }

void QueryConsole::appendLine(const QString& line) {
    m_out->appendPlainText(line);
}

void QueryConsole::logResult(const QString& input, const QueryResult& r) {
    QString status = QStringLiteral("  error id=%1 msg=%2")
                         .arg(r.code)
                         .arg(r.message);
    m_out->appendPlainText(status);
    for (const auto& row : r.rows) {
        QStringList parts;
        for (auto it = row.begin(); it != row.end(); ++it)
            parts << it.key() + QLatin1Char('=') + it.value().toString();
        m_out->appendPlainText(QStringLiteral("  ") + parts.join(' '));
    }
    (void)input;
}

// "cmd k=v k2=\"v mit leerzeichen\" -flag" → Command.
// Tokenizer respektiert "…"-Quoting auch mitten im Token (k="a b").
Command QueryConsole::parseLine(const QString& line) {
    QStringList toks;
    QString cur;
    bool inQ = false;
    for (const QChar ch : line) {
        if (ch == QLatin1Char('"')) {
            inQ = !inQ;
            continue;
        }
        if (ch == QLatin1Char(' ') && !inQ) {
            if (!cur.isEmpty()) {
                toks << cur;
                cur.clear();
            }
            continue;
        }
        cur += ch;
    }
    if (!cur.isEmpty())
        toks << cur;
    Command c(toks.value(0).toLower());
    for (int i = 1; i < toks.size(); ++i) {
        const QString& t = toks[i];
        if (t.startsWith('-')) {
            c.flag(t.mid(1));
        } else {
            const int eq = t.indexOf('=');
            if (eq > 0)
                c.param(t.left(eq), t.mid(eq + 1));
        }
    }
    return c;
}

bool QueryConsole::eventFilter(QObject* o, QEvent* e) {
    if (o == m_in && e->type() == QEvent::KeyPress && !m_history.isEmpty()) {
        auto* k = static_cast<QKeyEvent*>(e);
        if (k->key() == Qt::Key_Up) {
            if (m_histIdx > 0)
                m_in->setText(m_history.value(--m_histIdx));
            return true;
        }
        if (k->key() == Qt::Key_Down) {
            if (m_histIdx < m_history.size() - 1)
                m_in->setText(m_history.value(++m_histIdx));
            else {
                m_histIdx = m_history.size();
                m_in->clear();
            }
            return true;
        }
    }
    return QWidget::eventFilter(o, e);
}
