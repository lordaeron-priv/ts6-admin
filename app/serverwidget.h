#pragma once

#include "session/querysession.h"
#include <QWidget>
#include <QVariantMap>
#include <functional>

class QLabel;
class QFormLayout;

// Grouped server settings (YaTQA "Miscellaneous" parity):
// appearance / advanced / security / file limits / logging / counters.
// Fields are centrally registered — Apply sends only diffs via serveredit.
class ServerWidget : public QWidget {
    Q_OBJECT
public:
    explicit ServerWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    struct Field {
        std::function<QString()> get;
        std::function<void(const QString&)> set;
    };
    void addField(QFormLayout* form, const QString& label,
                  const QString& key, QWidget* w);
    void apply();

    QuerySession* m_session;
    QVariantMap m_orig;
    QList<QPair<QString, Field>> m_fields;
    QLabel* m_status;
};
