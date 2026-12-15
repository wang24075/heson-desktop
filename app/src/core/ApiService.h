#pragma once

/**
 * 业务接口层：把后端接口翻译成语义化的方法，页面只调用这里。
 * 所有请求最终交给 NetClient 单例。
 */

#include "core/Models.h"

#include <QJsonObject>
#include <QHash>
#include <QObject>
#include <QUrl>
#include <QUrlQuery>
#include <QVector>

#include <functional>

class QTimer;

class ApiService : public QObject
{
    Q_OBJECT
public:
    using HealthCallback = std::function<void(bool ok, const QString &message)>;
    using SimpleCallback = std::function<void(const QString &error)>;
    using UserCallback = std::function<void(const User &user, const QString &error)>;
    using LoginCallback = std::function<void(const QString &token, const User &user, const QString &error)>;
    using SongsCallback = std::function<void(const QVector<Song> &songs, bool hasMore, const QString &error)>;

    // 小游戏排行榜
    using RankCallback = std::function<void(const QVector<GameRankItem> &list, const QString &error)>;
    using MyBestCallback = std::function<void(const QHash<QString, int> &scores, const QString &error)>;
    using SubmitCallback = std::function<void(int bestScore, bool updated, const QString &error)>;

    // 五子棋
    using OnlineCallback = std::function<void(const QVector<OnlineUser> &users, const QString &error)>;
    using RoomCallback = std::function<void(const GomokuRoom &room, const QString &error)>;
    using GomokuRankCallback = std::function<void(const QVector<GomokuRankItem> &list, int totalPlayers,
                                                  const QString &error)>;
    using VersusCallback = std::function<void(const GomokuVersus &versus, const QString &error)>;
    using NoticeCallback = std::function<void(const QVector<GomokuNotice> &list, const QString &error)>;

    // 云端个性化 / 倒数日
    using SettingsCallback = std::function<void(const CloudSettings &settings, const QString &error)>;
    using CountdownCallback = std::function<void(const QVector<CountdownItem> &list, const QString &error)>;
    using CountdownItemCallback = std::function<void(const CountdownItem &item, const QString &error)>;

    static ApiService &instance();

    // 基础
    void health(HealthCallback callback);
    void visitHome();

    // 账号
    void login(const QString &account, const QString &password, LoginCallback callback);
    void registerAccount(const QString &username, const QString &password, LoginCallback callback);
    void me(UserCallback callback);
    void logout();
    bool isLoggedIn() const;

    void updateSignature(const QString &signature, UserCallback callback);
    void updateUsername(const QString &username, UserCallback callback);
    void updateProfile(const QString &phone, const QString &email, UserCallback callback);
    void cancelAccount(const QString &password, SimpleCallback callback);
    void updatePassword(const QString &oldPassword, const QString &newPassword, SimpleCallback callback);

    /** 在线心跳：登录后每 40 秒上报一次，关闭窗口时标记离线 */
    void heartbeat(bool active = true);

    // 音乐（Subsonic 代理，需要登录）
    void musicSearch(const QString &query, int offset, int size, SongsCallback callback);
    QUrl streamUrl(const QString &songId) const;
    QUrl coverUrl(const QString &coverId, int size = 96) const;
    bool musicReady() const;

    // 媒体资源（头像等静态文件在站点根目录）
    QUrl avatarUrl(const QString &avatarPath) const;

    // 小游戏成绩 / 排行榜（与网页 /games/ 完全一致）
    void gameRanking(const QString &gameType, int limit, RankCallback callback);
    void gameMyBest(MyBestCallback callback);
    void gameSubmitScore(const QString &gameType, int score, SubmitCallback callback);

    // 五子棋联机（与网页 /gomoku/ 完全一致）
    void gomokuOnlineUsers(OnlineCallback callback);
    void gomokuInvite(int targetUserId, RoomCallback callback);
    void gomokuActive(RoomCallback callback);
    void gomokuRoom(const QString &roomCode, RoomCallback callback);
    void gomokuMove(const QString &roomCode, int x, int y, RoomCallback callback);
    void gomokuDraw(const QString &roomCode, const QString &action, RoomCallback callback);
    void gomokuSurrender(const QString &roomCode, RoomCallback callback);
    void gomokuRanking(int limit, GomokuRankCallback callback);
    void gomokuVersus(int opponentId, VersusCallback callback);

    // 邀请通知
    void inviteNotices(NoticeCallback callback);
    void inviteAccept(int noticeId, RoomCallback callback);
    void inviteReject(int noticeId, SimpleCallback callback);

    // 云端个性化配置
    void cloudSettings(SettingsCallback callback);
    void saveCloudSettings(const QJsonObject &body, SimpleCallback callback);

    // 倒数日
    void countdownList(CountdownCallback callback);
    void countdownAdd(const QJsonObject &body, CountdownItemCallback callback);
    void countdownUpdate(int id, const QJsonObject &body, CountdownItemCallback callback);
    void countdownDelete(int id, SimpleCallback callback);
    void countdownPin(int id, bool pinned, CountdownItemCallback callback);

signals:
    void sessionChanged();
    void userUpdated(const User &user);
    void sessionExpired();

private:
    explicit ApiService(QObject *parent = nullptr);
    QUrl musicUrl(const QString &method, const QUrlQuery &params, bool json) const;
    void applyLoginData(const QJsonObject &data, LoginCallback callback);
    void clearSession();

    QString m_token;
    QTimer *m_heartbeat = nullptr;
};
