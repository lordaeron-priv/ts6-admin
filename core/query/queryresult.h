#pragma once

#include <QString>
#include <QVariantMap>
#include <QList>

// Unified result of both transports (Spec-Query §6.3).
// code==0 or code==1281 (database_empty_result) count as success;
// with 1281 rows is empty — not an error state.
struct QueryResult {
    int code = -1;
    QString message;
    QString extraMessage;
    QList<QVariantMap> rows;

    bool ok() const { return code == 0 || code == 1281; }
    bool empty() const { return rows.isEmpty(); }
};

// Error codes we handle explicitly in the UI (subset).
namespace QueryError {
constexpr int Ok = 0;
constexpr int EmptyResult = 1281;
constexpr int InvalidParameter = 1538;
constexpr int InvalidClientId = 512;
constexpr int InvalidPermissionId = 2562;
}
