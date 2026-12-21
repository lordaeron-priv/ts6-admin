#pragma once

#include "session/querysession.h"
#include <QDialog>
#include <QSet>

class QTableWidget;
class QTableWidgetItem;

// Server-Eigenschaften (serverinfo) als Grid; eine kleine Whitelist
// editierbarer Felder wird per serveredit zurückgeschrieben.
class ServerSettingsDialog : public QDialog {
    Q_OBJECT
public:
    ServerSettingsDialog(QuerySession* session, int sid, QWidget* parent = nullptr);

private:
    void load();
    void apply();

    QuerySession* m_session;
    int m_sid;
    QTableWidget* m_grid;
    QHash<QString, QString> m_orig;
    static const QSet<QString>& editableKeys();
};
