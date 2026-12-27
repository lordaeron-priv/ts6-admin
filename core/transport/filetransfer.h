#pragma once

#include <QObject>
#include <QTcpSocket>
#include <QByteArray>
#include <functional>

// Classic TS file transfer protocol (TCP :30033):
// send ftkey -> stream bytes (upload) or read exactly size bytes
// (download). The ftkey is bound to the live query session —
// FT must run while the session is open.
// Verified against TS6 beta15.1 (Dec 21).
namespace FileTransfer {

// Upload: ftkey + data -> server. done(ok, error text)
void upload(const QString& host, quint16 port, const QString& ftkey,
            const QByteArray& data, QObject* parent,
            std::function<void(bool, const QString&)> done);

// Download: send ftkey, read exactly size bytes. done(ok, data, error text)
void download(const QString& host, quint16 port, const QString& ftkey,
              qint64 size, QObject* parent,
              std::function<void(bool, const QByteArray&, const QString&)> done);

} // namespace FileTransfer
