#pragma once

#include "itransport.h"
#include <QNetworkAccessManager>
#include <QUrl>

// WebQuery-Transport: stateless HTTP, x-api-key Auth.
// Parameter URL-encoded im Query-String (Spec-Query §2 beta15.1-Regression).
class WebQueryTransport : public ITransport {
    Q_OBJECT
public:
    WebQueryTransport(QUrl baseUrl, QString apiKey, QObject* parent = nullptr);

    bool open() override;
    void close() override;
    bool isOpen() const override;
    QueryResult send(const Command& cmd) override;

private:
    QUrl requestUrl(const Command& cmd) const;
    static QueryResult parseResponse(const QByteArray& body, int httpStatus);

    QUrl m_baseUrl;
    QString m_apiKey;
    QNetworkAccessManager m_nam;
    bool m_open = false;
};
