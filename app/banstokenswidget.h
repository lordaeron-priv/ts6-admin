#pragma once

#include "session/querysession.h"
#include <QWidget>

class QTableWidget;
class QTabWidget;

// Bans + Privilege-Keys (Token) verwalten.
class BansTokensWidget : public QWidget {
    Q_OBJECT
public:
    explicit BansTokensWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    QWidget* buildBanPane();
    QWidget* buildTokenPane();
    void loadBans();
    void loadTokens();
    void addBanDialog();
    void addTokenDialog();

    QuerySession* m_session;
    QTabWidget* m_tabs;
    QTableWidget* m_bans;
    QTableWidget* m_tokens;
};
