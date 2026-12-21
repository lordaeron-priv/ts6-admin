#include "webquerytransport.h"

#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>

WebQueryTransport::WebQueryTransport(QUrl baseUrl, QString apiKey, QObject* parent)
    : ITransport(parent), m_baseUrl(std::move(baseUrl)), m_apiKey(std::move(apiKey)) {}

bool WebQueryTransport::open() {
    // Stateless: nur Format prüfen, Erreichbarkeit zeigt der erste send().
    m_open = m_baseUrl.isValid() && !m_apiKey.isEmpty();
    return m_open;
}

void WebQueryTransport::close() { m_open = false; }
bool WebQueryTransport::isOpen() const { return m_open; }

QUrl WebQueryTransport::requestUrl(const Command& cmd) const {
    QUrl url(m_baseUrl);
    QString path = '/' + cmd.name;
    if (cmd.sid > 0)
        path = QString("/%1").arg(cmd.sid) + path;
    url.setPath(path);
    url.setQuery(cmd.params);
    return url;
}

QueryResult WebQueryTransport::send(const Command& cmd) {
    QueryResult r;
    if (!m_open) {
        r.code = -2;
        r.message = QStringLiteral("transport not open");
        return r;
    }

    QNetworkRequest req(requestUrl(cmd));
    req.setRawHeader("x-api-key", m_apiKey.toUtf8());

    QNetworkReply* reply = m_nam.post(req, QByteArray{});
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    const int httpStatus =
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    r = parseResponse(reply->readAll(), httpStatus);
    reply->deleteLater();
    return r;
}

QueryResult WebQueryTransport::parseResponse(const QByteArray& body, int httpStatus) {
    QueryResult r;
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (!doc.isObject()) {
        r.code = -3;
        r.message = QStringLiteral("unparseable response (http %1)").arg(httpStatus);
        return r;
    }
    const QJsonObject root = doc.object();
    const QJsonObject status = root.value(QStringLiteral("status")).toObject();
    r.code = status.value(QStringLiteral("code")).toInt(-1);
    r.message = status.value(QStringLiteral("message")).toString();
    r.extraMessage = status.value(QStringLiteral("extra_message")).toString();
    for (const auto& v : root.value(QStringLiteral("body")).toArray())
        r.rows.append(v.toObject().toVariantMap());
    return r;
}
