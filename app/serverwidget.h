#pragma once

#include "session/querysession.h"
#include <QWidget>
#include <QVariantMap>
#include <functional>

class QLabel;
class QFormLayout;

// Gruppierte Server-Einstellungen (YaTQA-"Miscellaneous"-Parität):
// Darstellung / Erweitert / Sicherheit / Datei-Limits / Logging / Zähler.
// Felder werden zentral registriert — Apply sendet nur Diffs via serveredit.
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
