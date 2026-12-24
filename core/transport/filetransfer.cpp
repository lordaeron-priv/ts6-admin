#include "filetransfer.h"

#include <QTimer>
#include <memory>

namespace {

// Socket mit ftkey-Handshake + Abschluss-Guards (done genau einmal).
QTcpSocket* dial(QObject* parent, const QString& host, quint16 port,
                 const QString& ftkey, std::shared_ptr<bool> fired,
                 std::function<void(bool, const QString&)> done) {
    auto* s = new QTcpSocket(parent);
    auto* timeout = new QTimer(s);
    timeout->setSingleShot(true);
    timeout->setInterval(30000);

    auto finish = [fired, done, s, timeout](bool ok, const QString& err) {
        if (*fired)
            return;
        *fired = true;
        timeout->stop();
        if (done)
            done(ok, err);
        s->deleteLater();
    };

    QObject::connect(timeout, &QTimer::timeout, s, [s, finish] {
        s->abort();
        finish(false, QStringLiteral("transfer timeout"));
    });
    QObject::connect(s, &QTcpSocket::connected, s,
                     [s, ftkey] { s->write(ftkey.toUtf8()); });
    QObject::connect(s, &QTcpSocket::errorOccurred, s,
                     [finish](QAbstractSocket::SocketError e) {
                         if (e != QAbstractSocket::RemoteHostClosedError)
                             finish(false, QStringLiteral("socket error"));
                     });
    timeout->start();
    s->connectToHost(host, port);
    return s;
}

} // namespace

void FileTransfer::upload(const QString& host, quint16 port,
                          const QString& ftkey, const QByteArray& data,
                          QObject* parent,
                          std::function<void(bool, const QString&)> done) {
    auto fired = std::make_shared<bool>(false);
    auto* s = dial(parent, host, port, ftkey, fired,
                   [done](bool ok, const QString& err) {
                       if (!ok && done)
                           done(ok, err);
                   });
    // Nach ftkey die Daten hinterherschieben (dial() schreibt zuerst den Key
    // — connect-Reihenfolge sichert Puffer-Reihenfolge im Socket).
    QObject::connect(s, &QTcpSocket::connected, s,
                     [s, data] {
                         s->write(data);
                         s->disconnectFromHost(); // flusht, dann FIN
                     });
    QObject::connect(s, &QTcpSocket::disconnected, s, [s, fired, done] {
        if (*fired)
            return;
        *fired = true;
        if (done)
            done(true, {});
        s->deleteLater();
    });
}

void FileTransfer::download(const QString& host, quint16 port,
                            const QString& ftkey, qint64 size,
                            QObject* parent,
                            std::function<void(bool, const QByteArray&,
                                               const QString&)> done) {
    auto fired = std::make_shared<bool>(false);
    auto* s = dial(parent, host, port, ftkey, fired,
                   [done](bool ok, const QString& err) {
                       if (!ok && done)
                           done(ok, {}, err);
                   });
    auto* buf = new QByteArray;
    buf->reserve(int(size));
    QObject::connect(s, &QTcpSocket::readyRead, s, [s, buf, size] {
        buf->append(s->readAll());
        if (buf->size() >= size) {
            buf->truncate(int(size));
            s->disconnectFromHost();
        }
    });
    QObject::connect(s, &QTcpSocket::disconnected, s,
                     [s, buf, fired, done, size] {
                         if (*fired)
                             return;
                         *fired = true;
                         // Kurze Antwort = abgebrochener Transfer — nicht
                         // als Erfolg melden (sonst stille Datenkorruption)
                         const bool ok = buf->size() >= size;
                         if (done)
                             done(ok, ok ? *buf : QByteArray{},
                                  ok ? QString()
                                     : QStringLiteral(
                                           "transfer truncated (%1/%2 bytes)")
                                           .arg(buf->size())
                                           .arg(size));
                         delete buf;
                         s->deleteLater();
                     });
}
