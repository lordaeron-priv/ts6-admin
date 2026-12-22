#pragma once

#include "session/querysession.h"
#include <QWidget>

class QTableWidget;
class QTabWidget;
class QPlainTextEdit;

// Kleinfeatures-Sammeltab: Beschwerden, Offline-Nachrichten,
// API-Keys, Temporäre Passwörter (je ein Unter-Tab).
class MiscWidget : public QWidget {
    Q_OBJECT
public:
    explicit MiscWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    QWidget* buildComplaints();
    QWidget* buildMessages();
    QWidget* buildApiKeys();
    QWidget* buildTempPw();

    void loadComplaints();
    void loadMessages();
    void loadApiKeys();
    void loadTempPw();

    QuerySession* m_session;
    QTableWidget* m_complaints;
    QTableWidget* m_msgs;
    QPlainTextEdit* m_msgView;
    QTableWidget* m_keys;
    QTableWidget* m_tpw;
};
