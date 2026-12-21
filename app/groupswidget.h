#pragma once

#include "session/querysession.h"
#include <QWidget>

class QListWidget;
class QTabWidget;

// Server- und Channel-Gruppen verwalten: Liste, Mitglieder,
// Neu/Umbenennen/Kopieren/Löschen, Mitgliedschaft setzen/entfernen.
class GroupsWidget : public QWidget {
    Q_OBJECT
public:
    explicit GroupsWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    struct GroupPane {
        QListWidget* groups = nullptr;
        QListWidget* members = nullptr;
        bool server = true; // true=Servergruppe, false=Channelgruppe
    };

    QWidget* buildPane(GroupPane& p, bool server);
    void loadGroups(GroupPane& p);
    void loadMembers(GroupPane& p);
    QVariantMap currentGroup(GroupPane& p) const;
    int sid() const { return m_session->currentSid(); }

    QuerySession* m_session;
    QTabWidget* m_tabs;
    GroupPane m_sg, m_cg;
};
