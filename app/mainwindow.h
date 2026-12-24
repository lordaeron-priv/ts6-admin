#pragma once

#include "session/querysession.h"
#include "session/connectionprofile.h"
#include "query/commandregistry.h"
#include <QMainWindow>
#include <QTimer>
#include <QHash>
#include <QSet>
#include <functional>

class QTreeView;
class QStandardItemModel;
class QStandardItem;
class QTableWidget;
class QComboBox;
class QLabel;
class QTabWidget;
class QSplitter;
class QueryConsole;
class PermissionsWidget;
class GroupsWidget;
class BansTokensWidget;
class MaintenanceWidget;
class FilesWidget;
class StatsWidget;
class ServerWidget;
class UserDbWidget;
class MiscWidget;

// Hauptfenster: Toolbar (Connect/Server-Wahl/Reload/Settings),
// links Channel-Tree mit Clients, rechts Detail-Grid, unten Konsole.
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(const CommandRegistry* reg, QWidget* parent = nullptr);
    ~MainWindow() override;

private:
    void connectDialog();
    void rebuildTree();
    void showDetail(const QVariantMap& props);
    void scheduleReload();
    void onTreeMenu(const QPoint& pos);
    void channelCreateDialog(const QString& cpid);
    void channelEditDialog(const QVariantMap& props);
    void channelMoveDialog(const QString& cid);
    void closeEvent(QCloseEvent* e) override;
    bool eventFilter(QObject* o, QEvent* e) override;
    void handleTreeDrop(const QModelIndex& src, const QModelIndex& dst);
    void moveChannel(const QString& cid, const QString& newPid,
                     const QString& orderCid);
    QString pickChannel(const QString& title, const QString& excludeCid = {});
    QList<QStandardItem*> orderSiblings(const QList<QVariantMap>& chans,
                                        const QString& pid);
    QList<QVariantMap> orderedChannels(const QString& pid) const;
    void activateCurrentTab();
    void logIfSlow(const QString& what, qint64 ms) const;

    const CommandRegistry* m_registry;
    ProfileStore m_store;
    QuerySession* m_session;

    QComboBox* m_serverBox;
    QTreeView* m_tree;
    QStandardItemModel* m_model;
    QTableWidget* m_detail;
    QTabWidget* m_tabs;
    PermissionsWidget* m_perms;
    GroupsWidget* m_groups;
    BansTokensWidget* m_bansTokens;
    MaintenanceWidget* m_maint;
    FilesWidget* m_files;
    StatsWidget* m_stats;
    ServerWidget* m_server;
    UserDbWidget* m_userDb;
    MiscWidget* m_misc;
    QueryConsole* m_console;
    QLabel* m_status;
    QSplitter* m_topSplit;
    QSplitter* m_vSplit;
    QAction* m_settingsAct;
    QAction* m_reloadAct;
    QAction* m_newChanAct;

    QList<QVariantMap> m_channels, m_clients, m_servers;
    QVariantMap m_serverInfo;
    QTimer m_reloadTimer;

    // Lazy-Tab-Loading: Widget→Loader; m_cleanTabs = seit letztem
    // serverinfo bereits geladene Tabs (Rest laedt bei Aktivierung)
    QHash<QWidget*, std::function<void()>> m_tabLoaders;
    QSet<QWidget*> m_cleanTabs;
};
