#pragma once

#include "query/command.h"
#include "query/commandregistry.h"
#include "query/queryresult.h"
#include <QWidget>

class QPlainTextEdit;
class QLineEdit;
class QLabel;
class QCompleter;

// Freitext-Query-Konsole (Escape-Hatch, Spec-Features).
// Parst "cmd key=value -flag" → Command; Autocomplete+Usage aus Registry.
class QueryConsole : public QWidget {
    Q_OBJECT
public:
    explicit QueryConsole(const CommandRegistry* reg, QWidget* parent = nullptr);

    void setWebQuery(bool web);   // steuert Warnung bei gesperrten Befehlen
    void appendLine(const QString& line);          // Events/Status
    void logResult(const QString& input, const QueryResult& r);

    static Command parseLine(const QString& line); // "cmd k=v -f" → Command

signals:
    void commandSubmitted(const Command& cmd, const QString& rawLine);

protected:
    bool eventFilter(QObject* o, QEvent* e) override;

private:
    const CommandRegistry* m_reg;
    QPlainTextEdit* m_out;
    QLineEdit* m_in;
    QLabel* m_hint;
    QCompleter* m_completer;
    QStringList m_history;
    int m_histIdx = -1;
    bool m_web = true;
};
