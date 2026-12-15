#include "core/ApiService.h"

#include "config.h"
#include "core/AppSettings.h"
#include "core/NetClient.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QTimer>

ApiService &ApiService::instance()
{
    static ApiService service;
    return service;
}

ApiService::ApiService(QObject *parent)
    : QObject(parent)
    , m_token(AppSettings::instance().token())
{
    NetClient::instance().setToken(m_token);

    // 任意自建接口返回 401 时统一清理会话，避免页面长期停留在一个失效的登录态
    connect(&NetClient::instance(), &NetClient::unauthorized, this, [this]() {
        if (m_token.isEmpty()) return;
        if (m_heartbeat) m_heartbeat->stop();
        clearSession();
        emit sessionExpired();
    });

    // 在线心跳：五子棋在线用户 / 邀请依赖后端在线状态
    m_heartbeat = new QTimer(this);
    m_heartbeat->setInterval(40000);
    connect(m_heartbeat, &QTimer::timeout, this, [this]() { heartbeat(true); });
    if (!m_token.isEmpty()) {
        heartbeat(true);
        m_heartbeat->start();
    }
}

void ApiService::heartbeat(bool active)
{
    if (m_token.isEmpty()) return;

    QJsonObject body;
    body.insert(QStringLiteral("active"), active);
    NetClient::instance().post(QLatin1String(Config::Api::heartbeat), body,
                               [](const QJsonObject &, const QString &, int) {});
}

bool ApiService::isLoggedIn() const
{
    return !m_token.isEmpty() && AppSettings::instance().isLoggedIn();
}

bool ApiService::musicReady() const
{
    return !m_token.isEmpty();
}

void ApiService::health(HealthCallback callback)
{
    NetClient::instance().get(QLatin1String(Config::Api::health),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(false, error);
            return;
        }
        callback(data.value(QStringLiteral("status")).toString() == QLatin1String("up"),
                 data.value(QStringLiteral("status")).toString());
    });
}

void ApiService::visitHome()
{
    QJsonObject body;
    body.insert(QStringLiteral("path"), QStringLiteral("/"));
    NetClient::instance().post(QLatin1String(Config::Api::visit), body,
                               [](const QJsonObject &, const QString &, int) {});
}

void ApiService::applyLoginData(const QJsonObject &data, LoginCallback callback)
{
    const QString token = data.value(QStringLiteral("token")).toString();
    const User user = User::fromJson(data.value(QStringLiteral("user")).toObject());
    if (token.isEmpty() || !user.isValid()) {
        callback(QString(), User{}, QStringLiteral("登录返回数据异常"));
        return;
    }

    m_token = token;
    NetClient::instance().setToken(token);
    AppSettings::instance().setSession(token, user);
    heartbeat(true);
    if (m_heartbeat) m_heartbeat->start();
    emit sessionChanged();
    callback(token, user, QString());
}

void ApiService::login(const QString &account, const QString &password, LoginCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("account"), account);
    body.insert(QStringLiteral("password"), password);

    NetClient::instance().post(QLatin1String(Config::Api::login), body,
                               [this, callback = std::move(callback)](const QJsonObject &data,
                                                                      const QString &error, int) {
        if (!error.isEmpty()) {
            callback(QString(), User{}, error);
            return;
        }
        applyLoginData(data, std::move(callback));
    });
}

void ApiService::registerAccount(const QString &username, const QString &password, LoginCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("username"), username);
    body.insert(QStringLiteral("password"), password);

    NetClient::instance().post(QLatin1String(Config::Api::registerAccount), body,
                               [this, callback = std::move(callback)](const QJsonObject &data,
                                                                      const QString &error, int) {
        if (!error.isEmpty()) {
            callback(QString(), User{}, error);
            return;
        }
        applyLoginData(data, std::move(callback));
    });
}

void ApiService::me(UserCallback callback)
{
    if (m_token.isEmpty()) {
        callback(User{}, QStringLiteral("请先登录"));
        return;
    }

    NetClient::instance().get(QLatin1String(Config::Api::me),
                              [this, callback = std::move(callback)](const QJsonObject &data,
                                                                     const QString &error, int) {
        if (!error.isEmpty()) {
            callback(User{}, error);
            return;
        }
        const User user = User::fromJson(data.value(QStringLiteral("user")).toObject());
        if (user.isValid()) {
            AppSettings::instance().updateUser(user);
            emit userUpdated(user);
        }
        callback(user, QString());
    });
}

void ApiService::logout()
{
    if (!m_token.isEmpty()) {
        heartbeat(false);
        NetClient::instance().post(QLatin1String(Config::Api::logout), QJsonObject{},
                                   [](const QJsonObject &, const QString &, int) {});
    }
    if (m_heartbeat) m_heartbeat->stop();
    clearSession();
}

void ApiService::clearSession()
{
    m_token.clear();
    NetClient::instance().setToken(QString());
    AppSettings::instance().clearSession();
    emit sessionChanged();
}

void ApiService::updateSignature(const QString &signature, UserCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("signature"), signature);

    NetClient::instance().post(QLatin1String(Config::Api::updateSignature), body,
                               [this, callback = std::move(callback)](const QJsonObject &data,
                                                                      const QString &error, int) {
        if (!error.isEmpty()) {
            callback(User{}, error);
            return;
        }
        User user = AppSettings::instance().user();
        user.signature = data.value(QStringLiteral("signature")).toString();
        AppSettings::instance().updateUser(user);
        emit userUpdated(user);
        callback(user, QString());
    });
}

void ApiService::updateUsername(const QString &username, UserCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("new_username"), username);

    NetClient::instance().post(QLatin1String(Config::Api::updateUsername), body,
                               [this, callback = std::move(callback)](const QJsonObject &data,
                                                                      const QString &error, int) {
        if (!error.isEmpty()) {
            callback(User{}, error);
            return;
        }
        const User user = User::fromJson(data.value(QStringLiteral("user")).toObject());
        if (user.isValid()) {
            AppSettings::instance().updateUser(user);
            emit userUpdated(user);
        }
        callback(user, QString());
    });
}

void ApiService::updateProfile(const QString &phone, const QString &email, UserCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("phone"), phone);
    body.insert(QStringLiteral("email"), email);

    NetClient::instance().post(QLatin1String(Config::Api::updateProfile), body,
                               [this, callback = std::move(callback)](const QJsonObject &data,
                                                                      const QString &error, int) {
        if (!error.isEmpty()) {
            callback(User{}, error);
            return;
        }
        const User user = User::fromJson(data.value(QStringLiteral("user")).toObject());
        if (user.isValid()) {
            AppSettings::instance().updateUser(user);
            emit userUpdated(user);
        }
        callback(user, QString());
    });
}

void ApiService::cancelAccount(const QString &password, SimpleCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("password"), password);

    NetClient::instance().post(QLatin1String(Config::Api::cancelAccount), body,
                               [this, callback = std::move(callback)](const QJsonObject &,
                                                                      const QString &error, int) {
        if (!error.isEmpty()) {
            callback(error);
            return;
        }
        clearSession();
        emit sessionChanged();
        callback(QString());
    });
}

void ApiService::updatePassword(const QString &oldPassword, const QString &newPassword,
                                SimpleCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("old_password"), oldPassword);
    body.insert(QStringLiteral("new_password"), newPassword);

    NetClient::instance().post(QLatin1String(Config::Api::updatePassword), body,
                               [this, callback = std::move(callback)](const QJsonObject &, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(error);
            return;
        }
        // 后端会自增 token 版本使旧登录态失效，客户端同步退出并要求重新登录
        clearSession();
        emit sessionExpired();
        callback(QString());
    });
}

QUrl ApiService::musicUrl(const QString &method, const QUrlQuery &params, bool json) const
{
    QUrl url(Config::apiBase() + QLatin1String(Config::Api::musicRest) + method + QStringLiteral(".view"));
    QUrlQuery query = params;
    query.addQueryItem(QStringLiteral("v"), QStringLiteral("1.16.1"));
    query.addQueryItem(QStringLiteral("c"), QStringLiteral("heson-desktop"));
    if (json) query.addQueryItem(QStringLiteral("f"), QStringLiteral("json"));
    if (!m_token.isEmpty()) query.addQueryItem(QStringLiteral("token"), m_token);
    url.setQuery(query);
    return url;
}

void ApiService::musicSearch(const QString &queryText, int offset, int size, SongsCallback callback)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("query"), queryText);
    query.addQueryItem(QStringLiteral("songCount"), QString::number(size));
    query.addQueryItem(QStringLiteral("songOffset"), QString::number(offset));
    query.addQueryItem(QStringLiteral("artistCount"), QStringLiteral("0"));
    query.addQueryItem(QStringLiteral("albumCount"), QStringLiteral("0"));

    NetClient::instance().getRaw(
        musicUrl(QStringLiteral("search3"), query, true),
        [callback = std::move(callback), size](const QByteArray &body, const QString &error, int status) {
            if (!error.isEmpty()) {
                callback({}, false, QStringLiteral("无法连接音乐服务：%1").arg(error));
                return;
            }

            QJsonParseError parseError{};
            const QJsonDocument doc = QJsonDocument::fromJson(body, &parseError);
            if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
                const QString hint = status == 401 ? QStringLiteral("请先登录后再使用音乐库")
                                                   : QStringLiteral("音乐服务返回内容无法识别");
                callback({}, false, hint);
                return;
            }

            const QJsonObject root = doc.object();
            const QJsonObject response = root.value(QStringLiteral("subsonic-response")).toObject();
            if (response.value(QStringLiteral("status")).toString() != QLatin1String("ok")) {
                const QJsonObject errorObject = response.value(QStringLiteral("error")).toObject();
                QString message = errorObject.value(QStringLiteral("message")).toString();
                if (message.isEmpty()) message = QStringLiteral("音乐服务返回异常");
                callback({}, false, message);
                return;
            }

            const QJsonObject result = response.value(QStringLiteral("searchResult3")).toObject();
            const QJsonArray array = jsonArrayFrom(result.value(QStringLiteral("song")));
            QVector<Song> songs;
            songs.reserve(array.size());
            for (const QJsonValue &value : array) {
                const Song song = Song::fromJson(value.toObject());
                if (song.isValid()) songs.push_back(song);
            }

            const bool hasMore = songs.size() >= size && size > 0;
            callback(songs, hasMore, QString());
        });
}

QUrl ApiService::streamUrl(const QString &songId) const
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("id"), songId);
    return musicUrl(QStringLiteral("stream"), query, false);
}

QUrl ApiService::coverUrl(const QString &coverId, int size) const
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("id"), coverId);
    query.addQueryItem(QStringLiteral("size"), QString::number(size));
    return musicUrl(QStringLiteral("getCoverArt"), query, false);
}

QUrl ApiService::avatarUrl(const QString &avatarPath) const
{
    return Config::siteUrl(avatarPath);
}

// ---------------------------------------------------------------------------
// 小游戏排行榜
// ---------------------------------------------------------------------------

void ApiService::gameRanking(const QString &gameType, int limit, RankCallback callback)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("game_type"), gameType);
    query.addQueryItem(QStringLiteral("limit"), QString::number(limit));

    NetClient::instance().get(QLatin1String(Config::Api::gameRanking) + QLatin1Char('?') + query.query(),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback({}, error);
            return;
        }
        QVector<GameRankItem> list;
        const QJsonArray array = data.value(QStringLiteral("list")).toArray();
        list.reserve(array.size());
        for (const QJsonValue &value : array) {
            const QJsonObject obj = value.toObject();
            GameRankItem item;
            item.rank = obj.value(QStringLiteral("rank")).toInt();
            item.userId = obj.value(QStringLiteral("userId")).toInt();
            item.username = obj.value(QStringLiteral("username")).toString();
            item.score = obj.value(QStringLiteral("score")).toInt();
            item.achievedAt = static_cast<qint64>(obj.value(QStringLiteral("achievedAt")).toDouble());
            item.isSelf = obj.value(QStringLiteral("isSelf")).toBool();
            list.append(item);
        }
        callback(list, QString());
    });
}

void ApiService::gameMyBest(MyBestCallback callback)
{
    if (m_token.isEmpty()) {
        callback({}, QStringLiteral("请先登录"));
        return;
    }

    NetClient::instance().get(QLatin1String(Config::Api::gameMyBest),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback({}, error);
            return;
        }
        QHash<QString, int> scores;
        const QJsonObject object = data.value(QStringLiteral("scores")).toObject();
        for (auto it = object.begin(); it != object.end(); ++it)
            scores.insert(it.key(), it.value().toInt());
        callback(scores, QString());
    });
}

void ApiService::gameSubmitScore(const QString &gameType, int score, SubmitCallback callback)
{
    if (m_token.isEmpty()) {
        callback(0, false, QStringLiteral("请先登录"));
        return;
    }

    QJsonObject body;
    body.insert(QStringLiteral("game_type"), gameType);
    body.insert(QStringLiteral("score"), score);

    NetClient::instance().post(QLatin1String(Config::Api::gameSubmit), body,
                               [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(0, false, error);
            return;
        }
        callback(data.value(QStringLiteral("bestScore")).toInt(),
                 data.value(QStringLiteral("updated")).toBool(), QString());
    });
}

// ---------------------------------------------------------------------------
// 五子棋联机
// ---------------------------------------------------------------------------

void ApiService::gomokuOnlineUsers(OnlineCallback callback)
{
    NetClient::instance().get(QLatin1String(Config::Api::gomokuOnline),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback({}, error);
            return;
        }
        QVector<OnlineUser> users;
        const QJsonArray array = data.value(QStringLiteral("users")).toArray();
        users.reserve(array.size());
        for (const QJsonValue &value : array) {
            const QJsonObject obj = value.toObject();
            OnlineUser user;
            user.userId = obj.value(QStringLiteral("userId")).toInt();
            user.username = obj.value(QStringLiteral("username")).toString();
            user.signature = obj.value(QStringLiteral("signature")).toString();
            user.isFriend = obj.value(QStringLiteral("isFriend")).toBool();
            users.append(user);
        }
        callback(users, QString());
    });
}

void ApiService::gomokuInvite(int targetUserId, RoomCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("target_user_id"), targetUserId);

    NetClient::instance().post(QLatin1String(Config::Api::gomokuInvite), body,
                               [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(GomokuRoom{}, error);
            return;
        }
        callback(GomokuRoom::fromJson(data.value(QStringLiteral("room")).toObject()), QString());
    });
}

void ApiService::gomokuActive(RoomCallback callback)
{
    NetClient::instance().get(QLatin1String(Config::Api::gomokuActive),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(GomokuRoom{}, error);
            return;
        }
        const QJsonValue value = data.value(QStringLiteral("room"));
        callback(value.isObject() ? GomokuRoom::fromJson(value.toObject()) : GomokuRoom{}, QString());
    });
}

void ApiService::gomokuRoom(const QString &roomCode, RoomCallback callback)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("code"), roomCode);
    NetClient::instance().get(QLatin1String(Config::Api::gomokuRoom) + QLatin1Char('?') + query.query(),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(GomokuRoom{}, error);
            return;
        }
        callback(GomokuRoom::fromJson(data.value(QStringLiteral("room")).toObject()), QString());
    });
}

void ApiService::gomokuMove(const QString &roomCode, int x, int y, RoomCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("room_code"), roomCode);
    body.insert(QStringLiteral("x"), x);
    body.insert(QStringLiteral("y"), y);

    NetClient::instance().post(QLatin1String(Config::Api::gomokuMove), body,
                               [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(GomokuRoom{}, error);
            return;
        }
        callback(GomokuRoom::fromJson(data.value(QStringLiteral("room")).toObject()), QString());
    });
}

void ApiService::gomokuDraw(const QString &roomCode, const QString &action, RoomCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("room_code"), roomCode);
    body.insert(QStringLiteral("action"), action);

    NetClient::instance().post(QLatin1String(Config::Api::gomokuDraw), body,
                               [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(GomokuRoom{}, error);
            return;
        }
        callback(GomokuRoom::fromJson(data.value(QStringLiteral("room")).toObject()), QString());
    });
}

void ApiService::gomokuSurrender(const QString &roomCode, RoomCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("room_code"), roomCode);

    NetClient::instance().post(QLatin1String(Config::Api::gomokuSurrender), body,
                               [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(GomokuRoom{}, error);
            return;
        }
        callback(GomokuRoom::fromJson(data.value(QStringLiteral("room")).toObject()), QString());
    });
}

void ApiService::gomokuRanking(int limit, GomokuRankCallback callback)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("limit"), QString::number(limit));
    NetClient::instance().get(QLatin1String(Config::Api::gomokuRanking) + QLatin1Char('?') + query.query(),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback({}, 0, error);
            return;
        }
        QVector<GomokuRankItem> list;
        const QJsonArray array = data.value(QStringLiteral("ranking")).toArray();
        list.reserve(array.size());
        for (const QJsonValue &value : array) {
            const QJsonObject obj = value.toObject();
            GomokuRankItem item;
            item.rank = obj.value(QStringLiteral("rank")).toInt();
            item.userId = obj.value(QStringLiteral("userId")).toInt();
            item.username = obj.value(QStringLiteral("username")).toString();
            item.games = obj.value(QStringLiteral("games")).toInt();
            item.wins = obj.value(QStringLiteral("wins")).toInt();
            item.losses = obj.value(QStringLiteral("losses")).toInt();
            item.draws = obj.value(QStringLiteral("draws")).toInt();
            item.winRate = obj.value(QStringLiteral("winRate")).toInt();
            list.append(item);
        }
        callback(list, data.value(QStringLiteral("totalPlayers")).toInt(), QString());
    });
}

void ApiService::gomokuVersus(int opponentId, VersusCallback callback)
{
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("user_id"), QString::number(opponentId));
    NetClient::instance().get(QLatin1String(Config::Api::gomokuVersus) + QLatin1Char('?') + query.query(),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(GomokuVersus{}, error);
            return;
        }
        GomokuVersus versus;
        versus.valid = true;
        versus.me = GomokuStat::fromJson(data.value(QStringLiteral("me")).toObject());
        const QJsonObject opponent = data.value(QStringLiteral("opponent")).toObject();
        versus.opponentName = opponent.value(QStringLiteral("username")).toString();
        versus.opponent = GomokuStat::fromJson(opponent.value(QStringLiteral("stats")).toObject());
        const QJsonObject h2h = data.value(QStringLiteral("versus")).toObject();
        versus.games = h2h.value(QStringLiteral("games")).toInt();
        versus.myWins = h2h.value(QStringLiteral("myWins")).toInt();
        versus.oppWins = h2h.value(QStringLiteral("oppWins")).toInt();
        versus.draws = h2h.value(QStringLiteral("draws")).toInt();
        versus.totalPlayers = data.value(QStringLiteral("totalPlayers")).toInt();
        callback(versus, QString());
    });
}

void ApiService::inviteNotices(NoticeCallback callback)
{
    if (m_token.isEmpty()) {
        callback({}, QString());
        return;
    }

    NetClient::instance().get(QLatin1String(Config::Api::noticeList),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback({}, error);
            return;
        }
        QVector<GomokuNotice> list;
        const QJsonArray array = data.value(QStringLiteral("notifications")).toArray();
        list.reserve(array.size());
        for (const QJsonValue &value : array) {
            const QJsonObject obj = value.toObject();
            GomokuNotice notice;
            notice.id = obj.value(QStringLiteral("id")).toInt();
            notice.inviterId = obj.value(QStringLiteral("inviterId")).toInt();
            notice.inviterName = obj.value(QStringLiteral("inviterName")).toString();
            notice.roomCode = obj.value(QStringLiteral("roomCode")).toString();
            notice.createdAt = static_cast<qint64>(obj.value(QStringLiteral("createdAt")).toDouble());
            list.append(notice);
        }
        callback(list, QString());
    });
}

void ApiService::inviteAccept(int noticeId, RoomCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("notification_id"), noticeId);

    NetClient::instance().post(QLatin1String(Config::Api::inviteAccept), body,
                               [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(GomokuRoom{}, error);
            return;
        }
        callback(GomokuRoom::fromJson(data.value(QStringLiteral("room")).toObject()), QString());
    });
}

void ApiService::inviteReject(int noticeId, SimpleCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("notification_id"), noticeId);

    NetClient::instance().post(QLatin1String(Config::Api::inviteReject), body,
                               [callback = std::move(callback)](const QJsonObject &, const QString &error, int) {
        callback(error);
    });
}

// ---------------------------------------------------------------------------
// 云端个性化配置 / 倒数日
// ---------------------------------------------------------------------------

void ApiService::cloudSettings(SettingsCallback callback)
{
    if (m_token.isEmpty()) {
        callback(CloudSettings{}, QStringLiteral("请先登录"));
        return;
    }

    NetClient::instance().get(QLatin1String(Config::Api::settings),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(CloudSettings{}, error);
            return;
        }
        callback(CloudSettings::fromJson(data), QString());
    });
}

void ApiService::saveCloudSettings(const QJsonObject &body, SimpleCallback callback)
{
    if (m_token.isEmpty()) {
        callback(QStringLiteral("请先登录"));
        return;
    }

    NetClient::instance().put(QLatin1String(Config::Api::settings), body,
                              [callback = std::move(callback)](const QJsonObject &, const QString &error, int) {
        callback(error);
    });
}

void ApiService::countdownList(CountdownCallback callback)
{
    if (m_token.isEmpty()) {
        callback({}, QStringLiteral("请先登录"));
        return;
    }

    NetClient::instance().get(QLatin1String(Config::Api::countdownList),
                              [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback({}, error);
            return;
        }
        QVector<CountdownItem> items;
        const QJsonArray array = data.value(QStringLiteral("list")).toArray();
        items.reserve(array.size());
        for (const QJsonValue &value : array)
            items.append(CountdownItem::fromJson(value.toObject()));
        callback(items, QString());
    });
}

void ApiService::countdownAdd(const QJsonObject &body, CountdownItemCallback callback)
{
    NetClient::instance().post(QLatin1String(Config::Api::countdownAdd), body,
                               [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(CountdownItem{}, error);
            return;
        }
        callback(CountdownItem::fromJson(data), QString());
    });
}

void ApiService::countdownUpdate(int id, const QJsonObject &body, CountdownItemCallback callback)
{
    QJsonObject payload = body;
    payload.insert(QStringLiteral("id"), id);

    NetClient::instance().post(QLatin1String(Config::Api::countdownUpdate), payload,
                               [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(CountdownItem{}, error);
            return;
        }
        callback(CountdownItem::fromJson(data), QString());
    });
}

void ApiService::countdownDelete(int id, SimpleCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("id"), id);

    NetClient::instance().post(QLatin1String(Config::Api::countdownDelete), body,
                               [callback = std::move(callback)](const QJsonObject &, const QString &error, int) {
        callback(error);
    });
}

void ApiService::countdownPin(int id, bool pinned, CountdownItemCallback callback)
{
    QJsonObject body;
    body.insert(QStringLiteral("id"), id);
    body.insert(QStringLiteral("pinned"), pinned ? 1 : 0);

    NetClient::instance().post(QLatin1String(Config::Api::countdownPin), body,
                               [callback = std::move(callback)](const QJsonObject &data, const QString &error, int) {
        if (!error.isEmpty()) {
            callback(CountdownItem{}, error);
            return;
        }
        callback(CountdownItem::fromJson(data), QString());
    });
}
