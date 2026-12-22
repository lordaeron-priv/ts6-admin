#pragma once

#include "session/querysession.h"
#include <QWidget>

class QTableWidget;
class QLineEdit;

// User-DB-Browser: clientdblist (seitenweise) + clientdbinfo/-edit/-delete.
class UserDbWidget : public QWidget {
    Q_OBJECT
public:
    explicit UserDbWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    void load();
    void infoDialog();
    void editDescription();
    void deleteEntry();

    QuerySession* m_session;
    QTableWidget* m_grid;
    QLineEdit* m_filter;
    QList<QVariantMap> m_rows;
};
