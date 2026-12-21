#pragma once

#include <QObject>
#include <QTcpSocket>
#include <QByteArray>
#include <functional>

// Klassisches TS-Dateitransfer-Protokoll (TCP :30033):
// ftkey senden → Bytes streamen (Upload) bzw. genau size Bytes lesen
// (Download). Der ftkey ist an die lebende Query-Session gebunden —
// FT muss solange die Session offen ist laufen.
// Verifiziert gegen TS6 beta15.1 (21.12.).
namespace FileTransfer {

// Upload: ftkey + data → server. done(ok, fehlertext)
void upload(const QString& host, quint16 port, const QString& ftkey,
            const QByteArray& data, QObject* parent,
            std::function<void(bool, const QString&)> done);

// Download: ftkey senden, exakt size Bytes lesen. done(ok, daten, fehlertext)
void download(const QString& host, quint16 port, const QString& ftkey,
              qint64 size, QObject* parent,
              std::function<void(bool, const QByteArray&, const QString&)> done);

} // namespace FileTransfer
