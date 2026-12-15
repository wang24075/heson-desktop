#pragma once

/**
 * 网络单例层：统一封装 QNetworkAccessManager。
 *   - 自动附加 Bearer token
 *   - 统一解析后端 { ok, data, error } 信封
 *   - 统一超时与 401 广播（登录接口除外）
 * 页面层不直接使用 QNetworkAccessManager。
 */

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

#include <functional>

class QNetworkReply;

class NetClient : public QObject
{
    Q_OBJECT
public:
    using JsonCallback = std::function<void(const QJsonObject &data, const QString &error, int status)>;
    using RawCallback = std::function<void(const QByteArray &body, const QString &error, int status)>;

    static NetClient &instance();

    void setToken(const QString &token);
    QString token() const;

    void get(const QString &path, JsonCallback callback);
    void post(const QString &path, const QJsonObject &body, JsonCallback callback);
    void put(const QString &path, const QJsonObject &body, JsonCallback callback);

    /** 请求完整 URL，仍按 { ok, data } 信封解析（用于天气等第三方接口时改用 getRaw） */
    void getAbsolute(const QUrl &url, JsonCallback callback);
    /** 请求完整 URL，返回原始响应体（音乐 Subsonic 接口） */
    void getRaw(const QUrl &url, RawCallback callback);

signals:
    void unauthorized();

private:
    explicit NetClient(QObject *parent = nullptr);

    QNetworkRequest makeRequest(const QUrl &url) const;
    void handleJson(QNetworkReply *reply, JsonCallback callback);
    void handleRaw(QNetworkReply *reply, RawCallback callback);
    bool isAuthEndpoint(const QUrl &url) const;

    QNetworkAccessManager *m_manager = nullptr;
    QString m_token;
};
