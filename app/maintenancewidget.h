#pragma once

#include "session/querysession.h"
#include <QWidget>

class QTableWidget;
class QPlainTextEdit;
class QSpinBox;
class QCheckBox;

// Verwaltungs-Tab: virtuelle Server (create/start/stop/delete),
// Snapshots (create→Datei, deploy←Datei), Log-Viewer.
class MaintenanceWidget : public QWidget {
    Q_OBJECT
public:
    explicit MaintenanceWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    void loadServers();
    void createServerDialog();
    void serverAction(const QString& action); // start/stop/delete
    void snapshotCreate();
    void snapshotDeploy(bool migration = false);
    void loadLog();

    QuerySession* m_session;
    QTableWidget* m_servers;
    QPlainTextEdit* m_log;
    QSpinBox* m_logLines;
    QCheckBox* m_logInstance;
};
