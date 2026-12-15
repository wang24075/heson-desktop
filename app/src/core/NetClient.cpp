#include "core/NetClient.h"

#include "config.h"

#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>

NetClient &NetClient::instance()
{
    static NetClient client;
    return client;
}

NetClient::NetClient(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
    connect(m_manager, &QNetworkAccessManager::finished, this, [](QNetworkReply *reply) {
        reply->deleteLater();
    });
}

void NetClient::setToken(const QString &token)
{
    m_token = token;
}

QString NetClient::token() const
{
    return m_token;
}

bool NetClient::isAuthEndpoint(const QUrl &url) const
{
    const QString path = url.path();
    return path.endsWith(QLatin1String("/auth/login"))
        || path.endsWith(QLatin1String("/auth/register"))
        || path.endsWith(QLatin1String("/login"))
        || path.endsWith(QLatin1String("/register"));
}

QNetworkRequest NetClient::makeRequest(const QUrl &url) const
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json; charset=utf-8"));
    request.setRawHeader("Accept", "application/json");
    // 仅向自建接口附加 token，避免把会话凭证带给天气等第三方服务
    if (!m_token.isEmpty() && url.toString().startsWith(Config::apiBase()))
        request.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    request.setTransferTimeout(15000);
    return request;
}

void NetClient::get(const QString &path, JsonCallback callback)
{
    QNetworkReply *reply = m_manager->get(makeRequest(Config::apiUrl(path)));
    handleJson(reply, std::move(callback));
}

void NetClient::post(const QString &path, const QJsonObject &body, JsonCallback callback)
{
    const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    QNetworkReply *reply = m_manager->post(makeRequest(Config::apiUrl(path)), payload);
    handleJson(reply, std::move(callback));
}

void NetClient::put(const QString &path, const QJsonObject &body, JsonCallback callback)
{
    const QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    QNetworkReply *reply = m_manager->put(makeRequest(Config::apiUrl(path)), payload);
    handleJson(reply, std::move(callback));
}

void NetClient::getAbsolute(const QUrl &url, JsonCallback callback)
{
    QNetworkReply *reply = m_manager->get(makeRequest(url));
    handleJson(reply, std::move(callback));
}

void NetClient::getRaw(const QUrl &url, RawCallback callback)
{
    QNetworkReply *reply = m_manager->get(makeRequest(url));
    handleRaw(reply, std::move(callback));
}

void NetClient::handleJson(QNetworkReply *reply, JsonCallback callback)
{
    const QUrl url = reply->url();
    connect(reply, &QNetworkReply::finished, this, [this, reply, callback = std::move(callback), url]() {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QNetworkReply::NetworkError netError = reply->error();

        QJsonParseError parseError{};
        const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
        const bool hasJson = parseError.error == QJsonParseError::NoError && doc.isObject();

        if (status == 401 && !isAuthEndpoint(url)) {
            emit unauthorized();
        }

        if (!hasJson) {
            if (netError != QNetworkReply::NoError) {
                callback(QJsonObject{}, reply->errorString(), status);
            } else {
                callback(QJsonObject{}, QStringLiteral("服务器返回内容无法解析"), status);
            }
            return;
        }

        const QJsonObject root = doc.object();
        if (root.value(QStringLiteral("ok")).toBool()) {
            callback(root.value(QStringLiteral("data")).toObject(), QString(), status);
            return;
        }

        QString message;
        const QJsonValue errorValue = root.value(QStringLiteral("error"));
        if (errorValue.isObject())
            message = errorValue.toObject().value(QStringLiteral("message")).toString();
        if (message.isEmpty())
            message = status > 0 ? QStringLiteral("请求失败（HTTP %1）").arg(status)
                                 : QStringLiteral("网络请求失败");
        callback(QJsonObject{}, message, status);
    });
}

void NetClient::handleRaw(QNetworkReply *reply, RawCallback callback)
{
    connect(reply, &QNetworkReply::finished, this, [reply, callback = std::move(callback)]() {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        if (reply->error() != QNetworkReply::NoError) {
            callback(body, reply->errorString(), status);
            return;
        }
        callback(body, QString(), status);
    });
}
