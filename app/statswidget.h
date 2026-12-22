#pragma once

#include "session/querysession.h"
#include <QWidget>

class QTableWidget;
class QLabel;

// Statistik-Dashboard: hostinfo (Instanz) + serverinfo (V-Server)
// als gruppierte Kachel-Tabellen im YaTQA-Stil.
class StatsWidget : public QWidget {
    Q_OBJECT
public:
    explicit StatsWidget(QuerySession* session, QWidget* parent = nullptr);
    void reload();

private:
    void addSection(const QString& title, const QList<QPair<QString, QString>>& kv);
    static QString fmtUptime(qint64 secs);
    static QString fmtBytes(qint64 b);

    QuerySession* m_session;
    QTableWidget* m_grid;
    QLabel* m_stamp;
};
