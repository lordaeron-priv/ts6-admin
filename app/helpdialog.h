#pragma once

#include "query/commandregistry.h"
#include <QDialog>

class QListWidget;
class QLineEdit;
class QTextBrowser;

// Befehlsreferenz: alle ServerQuery-Kommandos aus der Registry mit
// Usage/Beschreibung/Parametern/Rechten/Beispiel — wie YaTQAs Hilfe,
// nur direkt aus den mitgelieferten serverquerydocs.
class HelpDialog : public QDialog {
    Q_OBJECT
public:
    explicit HelpDialog(const CommandRegistry* registry,
                        QWidget* parent = nullptr);

    // Lokalisierte Bedienungsanleitung (tr() → alle 3 Sprachen).
    static void overview(QWidget* parent);

private:
    void showCommand(const QString& name);

    const CommandRegistry* m_registry;
    QLineEdit* m_filter;
    QListWidget* m_list;
    QTextBrowser* m_text;
};
