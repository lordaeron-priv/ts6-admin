#pragma once

#include "query/commandregistry.h"
#include <QDialog>

class QListWidget;
class QLineEdit;
class QTextBrowser;

// Command reference: all ServerQuery commands from the registry with
// usage/description/params/permissions/example — like YaTQA's help,
// but straight from the bundled serverquerydocs.
class HelpDialog : public QDialog {
    Q_OBJECT
public:
    explicit HelpDialog(const CommandRegistry* registry,
                        QWidget* parent = nullptr);

    // Localized usage guide (tr() -> all 3 languages).
    static void overview(QWidget* parent);

private:
    void showCommand(const QString& name);

    const CommandRegistry* m_registry;
    QLineEdit* m_filter;
    QListWidget* m_list;
    QTextBrowser* m_text;
};
