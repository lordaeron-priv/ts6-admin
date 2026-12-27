#pragma once

#include "session/querysession.h"
#include <QDialog>

class QTableWidget;
class QLineEdit;

// Effective permissions of a client in a channel (permoverview):
// all layers t=0..4 (servergrp/client/channel/channelgrp/channelclient),
// permid->name resolved via permissionlist.
class PermOverviewDialog : public QDialog {
    Q_OBJECT
public:
    PermOverviewDialog(QuerySession* session, int cid, int cldbid,
                       const QString& label, QWidget* parent = nullptr);

private:
    void load();
    void fill(const QList<QVariantMap>& rows);

    QuerySession* m_session;
    int m_cid, m_cldbid;
    QTableWidget* m_grid;
    QLineEdit* m_filter;
    QHash<QString, QString> m_permNames; // permid(int als Str) → Name
};
