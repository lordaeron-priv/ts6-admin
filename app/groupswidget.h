#pragma once

#include "session/querysession.h"
#include <QHash>
#include <QWidget>

class QComboBox;
class QLabel;
class QListWidget;
class QTabWidget;

// Manage server and channel groups: list, members,
// create/rename/copy/delete, assign/remove membership
// (shuttle principle: members <-> all clients).
class GroupsWidget : public QWidget {
    Q_OBJECT
public:
    explicit GroupsWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    struct GroupPane {
        QListWidget* groups = nullptr;
        QListWidget* members = nullptr;
        QListWidget* allClients = nullptr;
        QComboBox* channel = nullptr;   // channel groups only
        QLabel* channelLabel = nullptr; //
        bool server = true; // true=Servergruppe, false=Channelgruppe
    };

    QWidget* buildPane(GroupPane& p, bool server);
    void loadGroups(GroupPane& p);
    void loadMembers(GroupPane& p);
    void loadClients();                  // clientdblist → both panes
    void loadChannels(GroupPane& p);     // channellist → Channel-Combo
    QVariantMap currentGroup(GroupPane& p) const;
    int sid() const { return m_session->currentSid(); }

    QuerySession* m_session;
    QTabWidget* m_tabs;
    GroupPane m_sg, m_cg;
    QHash<QString, QString> m_clientNames;   // cldbid → Nick
    QHash<QString, QString> m_channelNames;  // cid → Channelname
};
