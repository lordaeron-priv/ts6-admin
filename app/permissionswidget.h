#pragma once

#include "session/querysession.h"
#include <QWidget>

class QComboBox;
class QListWidget;
class QLineEdit;
class QTableWidget;
class QPushButton;

// Core feature: permission editor across all 5 TS levels.
// Rows = permission names (permissionlist), columns = selected
// entities (groups/clients/channels) -> group comparison like YaTQA.
class PermissionsWidget : public QWidget {
    Q_OBJECT
public:
    explicit PermissionsWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    enum Scope { ServerGroup = 0, ClientDb, Channel, ChannelGroup, ChannelClient };

    void loadEntities();
    void ensurePermNames(std::function<void()> then);
    void loadPerms();
    void fillGrid();
    void editCell(int row, int col);

    // Scope-specific commands
    Command listPermCmd(const QVariantMap& ctx) const;
    Command addPermCmd(const QVariantMap& ctx, const QString& permsid,
                       const QString& value, bool negated, bool skip) const;
    Command delPermCmd(const QVariantMap& ctx, const QString& permsid) const;

    QuerySession* m_session;
    QComboBox* m_scope;
    QComboBox* m_ccClient;       // ChannelClient scope only
    QListWidget* m_entities;     // checkable; UserRole = id (sgid/cldbid/cid/cgid)
    QLineEdit* m_filter;
    QTableWidget* m_grid;
    QPushButton* m_apply;

    QStringList m_permNames;                      // permissionlist (sortiert)
    QList<QVariantMap> m_colCtx;                  // Params je Spalte
    QList<QMap<QString, QVariantMap>> m_colPerms; // permsid→row je Spalte
    bool m_loading = false;
};
