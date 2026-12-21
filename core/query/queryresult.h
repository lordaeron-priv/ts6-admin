#pragma once

#include <QString>
#include <QVariantMap>
#include <QList>

// Einheitliches Ergebnis beider Transporte (Spec-Query §6.3).
// code==0 oder code==1281 (database_empty_result) gelten als Erfolg;
// bei 1281 ist rows leer — kein Fehlerzustand.
struct QueryResult {
    int code = -1;
    QString message;
    QString extraMessage;
    QList<QVariantMap> rows;

    bool ok() const { return code == 0 || code == 1281; }
    bool empty() const { return rows.isEmpty(); }
};

// Fehlercodes, die wir im UI explizit behandeln (Teilmenge).
namespace QueryError {
constexpr int Ok = 0;
constexpr int EmptyResult = 1281;
constexpr int InvalidParameter = 1538;
constexpr int InvalidClientId = 512;
constexpr int InvalidPermissionId = 2562;
}
