#pragma once

/**
 * 数据模型：歌曲、用户、留言。
 * 只负责 JSON <-> 结构体转换，不包含任何网络逻辑。
 */

#include <QDate>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QMetaType>
#include <QPoint>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QVariant>
#include <QVector>

struct Song
{
    QString id;
    QString title;
    QString artist;
    QString album;
    QString coverArt;
    int duration = 0; // 秒

    QString subtitle() const
    {
        QStringList parts;
        if (!artist.isEmpty()) parts << artist;
        if (!album.isEmpty()) parts << album;
        return parts.isEmpty() ? QStringLiteral("未知艺术家") : parts.join(QStringLiteral(" · "));
    }

    bool isValid() const { return !id.isEmpty(); }

    QJsonObject toJson() const
    {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), id);
        obj.insert(QStringLiteral("title"), title);
        obj.insert(QStringLiteral("artist"), artist);
        obj.insert(QStringLiteral("album"), album);
        obj.insert(QStringLiteral("coverArt"), coverArt);
        obj.insert(QStringLiteral("duration"), duration);
        return obj;
    }

    static Song fromJson(const QJsonObject &obj)
    {
        Song song;
        song.id = QString::number(obj.value(QStringLiteral("id")).toVariant().toLongLong());
        if (song.id == QLatin1String("0")) song.id = obj.value(QStringLiteral("id")).toString();
        song.title = obj.value(QStringLiteral("title")).toString();
        song.artist = obj.value(QStringLiteral("artist")).toString();
        song.album = obj.value(QStringLiteral("album")).toString();
        song.coverArt = obj.value(QStringLiteral("coverArt")).toString();
        song.duration = obj.value(QStringLiteral("duration")).toInt();
        return song;
    }
};

struct User
{
    int id = 0;
    QString username;
    QString phone;
    QString email;
    QString avatarPath;
    QString signature;
    QString role = QStringLiteral("user");
    qint64 createdAt = 0;

    bool isValid() const { return id > 0; }
    bool isAdmin() const { return role == QLatin1String("admin"); }
    QString roleLabel() const { return isAdmin() ? QStringLiteral("管理员") : QStringLiteral("普通用户"); }

    static User fromJson(const QJsonObject &obj)
    {
        User user;
        user.id = obj.value(QStringLiteral("id")).toInt();
        user.username = obj.value(QStringLiteral("username")).toString();
        user.phone = obj.value(QStringLiteral("phone")).toString();
        user.email = obj.value(QStringLiteral("email")).toString();
        user.avatarPath = obj.value(QStringLiteral("avatarPath")).toString();
        user.signature = obj.value(QStringLiteral("signature")).toString();
        user.role = obj.value(QStringLiteral("role")).toString(QStringLiteral("user"));
        user.createdAt = static_cast<qint64>(obj.value(QStringLiteral("createdAt")).toDouble());
        return user;
    }

    QJsonObject toJson() const
    {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), id);
        obj.insert(QStringLiteral("username"), username);
        obj.insert(QStringLiteral("phone"), phone);
        obj.insert(QStringLiteral("email"), email);
        obj.insert(QStringLiteral("avatarPath"), avatarPath);
        obj.insert(QStringLiteral("signature"), signature);
        obj.insert(QStringLiteral("role"), role);
        obj.insert(QStringLiteral("createdAt"), static_cast<double>(createdAt));
        return obj;
    }
};

Q_DECLARE_METATYPE(Song)
Q_DECLARE_METATYPE(User)

// ---------------------------------------------------------------------------
// 小游戏排行榜 / 五子棋联机：字段与后端 routes/game.js、routes/gomoku.js 对齐
// ---------------------------------------------------------------------------

/** 小游戏排行榜条目（GET /api/game/score/ranking） */
struct GameRankItem
{
    int rank = 0;
    int userId = 0;
    QString username;
    int score = 0;
    qint64 achievedAt = 0;
    bool isSelf = false;
};

struct GomokuPlayer
{
    int id = 0;
    QString username;
};

/** 五子棋房间视图（GET /api/gomoku/room） */
struct GomokuRoom
{
    bool valid = false;
    QString roomCode;
    QString status;   // waiting / playing / finished / aborted
    QString turn;     // black / white
    QString myColor;  // black / white / 空
    GomokuPlayer black;
    GomokuPlayer white;
    QVector<QPoint> moves; // [x, y]，按落子顺序，黑先
    int winnerId = 0;
    int drawOfferBy = 0;
    bool isDraw = false;
    qint64 createdAt = 0;
    qint64 updatedAt = 0;

    bool isPlaying() const { return status == QLatin1String("playing"); }
    bool isFinished() const { return status == QLatin1String("finished"); }

    static GomokuRoom fromJson(const QJsonObject &obj)
    {
        GomokuRoom room;
        room.valid = true;
        room.roomCode = obj.value(QStringLiteral("roomCode")).toString();
        room.status = obj.value(QStringLiteral("status")).toString();
        room.turn = obj.value(QStringLiteral("turn")).toString();
        room.myColor = obj.value(QStringLiteral("myColor")).toString();
        room.winnerId = obj.value(QStringLiteral("winnerId")).toInt();
        room.drawOfferBy = obj.value(QStringLiteral("drawOfferBy")).toInt();
        room.isDraw = obj.value(QStringLiteral("isDraw")).toBool();
        room.createdAt = static_cast<qint64>(obj.value(QStringLiteral("createdAt")).toDouble());
        room.updatedAt = static_cast<qint64>(obj.value(QStringLiteral("updatedAt")).toDouble());

        const QJsonObject black = obj.value(QStringLiteral("black")).toObject();
        room.black.id = black.value(QStringLiteral("id")).toInt();
        room.black.username = black.value(QStringLiteral("username")).toString();
        const QJsonObject white = obj.value(QStringLiteral("white")).toObject();
        room.white.id = white.value(QStringLiteral("id")).toInt();
        room.white.username = white.value(QStringLiteral("username")).toString();

        const QJsonArray moves = obj.value(QStringLiteral("moves")).toArray();
        room.moves.reserve(moves.size());
        for (const QJsonValue &value : moves) {
            const QJsonArray point = value.toArray();
            if (point.size() != 2) continue;
            room.moves.append(QPoint(point.at(0).toInt(), point.at(1).toInt()));
        }
        return room;
    }
};

/** 五子棋胜率榜条目（GET /api/gomoku/ranking） */
struct GomokuRankItem
{
    int rank = 0;
    int userId = 0;
    QString username;
    int games = 0;
    int wins = 0;
    int losses = 0;
    int draws = 0;
    int winRate = 0;
};

/** 单个用户的五子棋战绩（/api/gomoku/versus 里的 me / opponent.stats） */
struct GomokuStat
{
    bool valid = false;
    int games = 0;
    int wins = 0;
    int losses = 0;
    int draws = 0;
    int winRate = 0;
    int rank = 0;

    static GomokuStat fromJson(const QJsonObject &obj)
    {
        GomokuStat stat;
        if (obj.isEmpty()) return stat;
        stat.valid = true;
        stat.games = obj.value(QStringLiteral("games")).toInt();
        stat.wins = obj.value(QStringLiteral("wins")).toInt();
        stat.losses = obj.value(QStringLiteral("losses")).toInt();
        stat.draws = obj.value(QStringLiteral("draws")).toInt();
        stat.winRate = obj.value(QStringLiteral("winRate")).toInt();
        stat.rank = obj.value(QStringLiteral("rank")).toInt();
        return stat;
    }
};

/** 等待页的双方历史交手与胜率（GET /api/gomoku/versus） */
struct GomokuVersus
{
    GomokuStat me;
    GomokuStat opponent;
    QString opponentName;
    int games = 0;
    int myWins = 0;
    int oppWins = 0;
    int draws = 0;
    int totalPlayers = 0;
    bool valid = false;
};

/** 可邀请的在线用户（GET /api/gomoku/online-users） */
struct OnlineUser
{
    int userId = 0;
    QString username;
    QString signature;
    bool isFriend = false;
};

/** 待处理的五子棋邀请（GET /api/notification/list） */
struct GomokuNotice
{
    int id = 0;
    int inviterId = 0;
    QString inviterName;
    QString roomCode;
    qint64 createdAt = 0;
};

/** 云端个性化配置（GET /api/settings，字段与 auth.js 一致） */
struct CloudSettings
{
    bool valid = false;
    QString wallpaper; // JSON 文本 { mode, src | color }
    QString theme;
    int mask = -1;
    int card = -1;
    bool glow = true;
    int glowSize = -1;
    int glowBrightness = -1;
    int cardBlur = -1;
    QString clockFont;

    static CloudSettings fromJson(const QJsonObject &data)
    {
        CloudSettings settings;
        settings.valid = true;
        settings.wallpaper = data.value(QStringLiteral("wallpaper")).toString();
        settings.theme = data.value(QStringLiteral("theme")).toString();
        const QJsonObject other = data.value(QStringLiteral("otherConfig")).toObject();
        if (other.value(QStringLiteral("mask")).isDouble())
            settings.mask = other.value(QStringLiteral("mask")).toInt();
        if (other.value(QStringLiteral("card")).isDouble())
            settings.card = other.value(QStringLiteral("card")).toInt();
        if (other.contains(QStringLiteral("glow")))
            settings.glow = other.value(QStringLiteral("glow")).toBool();
        if (other.value(QStringLiteral("glowSize")).isDouble())
            settings.glowSize = other.value(QStringLiteral("glowSize")).toInt();
        if (other.value(QStringLiteral("glowBrightness")).isDouble())
            settings.glowBrightness = other.value(QStringLiteral("glowBrightness")).toInt();
        settings.clockFont = other.value(QStringLiteral("clockFont")).toString();
        if (other.value(QStringLiteral("cardBlur")).isDouble())
            settings.cardBlur = other.value(QStringLiteral("cardBlur")).toInt();
        return settings;
    }
};

/** 倒数日 / 正数日（/api/countdown/*） */
struct CountdownItem
{
    int id = 0;
    QString title;
    QString remark;
    QString targetDate; // yyyy-MM-dd
    int type = 0;       // 0 倒数日 / 1 正数日
    QString fontStyle = QStringLiteral("default");
    int repeatType = 0; // 0 不重复 / 1 每月 / 2 每年
    bool pinned = false;
    qint64 createdAt = 0;

    static CountdownItem fromJson(const QJsonObject &obj)
    {
        CountdownItem item;
        item.id = obj.value(QStringLiteral("id")).toInt();
        item.title = obj.value(QStringLiteral("title")).toString();
        item.remark = obj.value(QStringLiteral("remark")).toString();
        item.targetDate = obj.value(QStringLiteral("targetDate")).toString();
        item.type = obj.value(QStringLiteral("type")).toInt() == 1 ? 1 : 0;
        item.fontStyle = obj.value(QStringLiteral("fontStyle")).toString();
        if (item.fontStyle.isEmpty()) item.fontStyle = QStringLiteral("default");
        item.repeatType = obj.value(QStringLiteral("repeatType")).toInt();
        item.pinned = obj.value(QStringLiteral("pinned")).toInt() == 1;
        item.createdAt = static_cast<qint64>(obj.value(QStringLiteral("createdAt")).toDouble());
        return item;
    }
};

// ---------------------------------------------------------------------------
// 倒数日计算：与网页 countdown 逻辑保持一致
// ---------------------------------------------------------------------------
inline QDate countdownClampDate(int year, int month, int day)
{
    const QDate first(year, month, 1);
    return QDate(year, month, qMin(day, first.daysInMonth()));
}

inline QDate countdownOccurrence(const QDate &target, int repeatType, int type)
{
    const QDate today = QDate::currentDate();
    if (repeatType == 0) return target;

    if (repeatType == 1) {
        QDate occurrence = countdownClampDate(today.year(), today.month(), target.day());
        if (type == 0 && occurrence < today) {
            const QDate next = today.addMonths(1);
            occurrence = countdownClampDate(next.year(), next.month(), target.day());
        } else if (type == 1 && occurrence > today) {
            const QDate prev = today.addMonths(-1);
            occurrence = countdownClampDate(prev.year(), prev.month(), target.day());
        }
        return occurrence;
    }

    QDate occurrence = countdownClampDate(today.year(), target.month(), target.day());
    if (type == 0 && occurrence < today)
        occurrence = countdownClampDate(today.year() + 1, target.month(), target.day());
    else if (type == 1 && occurrence > today)
        occurrence = countdownClampDate(today.year() - 1, target.month(), target.day());
    return occurrence;
}

inline QString countdownText(const CountdownItem &item)
{
    const QDate target = QDate::fromString(item.targetDate, QStringLiteral("yyyy-MM-dd"));
    if (!target.isValid()) return QStringLiteral("日期无效");

    const QDateTime occurrence(countdownOccurrence(target, item.repeatType, item.type), QTime(0, 0));
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 raw = now.secsTo(occurrence);
    const qint64 magnitude = (item.type == 0 && item.repeatType > 0)
        ? qMax<qint64>(0, raw)
        : qAbs(raw);
    const bool past = item.type == 1 || (item.repeatType == 0 && raw < 0);

    qint64 rest = magnitude;
    const qint64 days = rest / 86400;
    rest %= 86400;
    const qint64 hours = rest / 3600;
    rest %= 3600;
    const qint64 minutes = rest / 60;
    const qint64 seconds = rest % 60;

    return QStringLiteral("%1 %2 天 %3 时 %4 分 %5 秒")
        .arg(past ? QStringLiteral("已过") : QStringLiteral("还有"))
        .arg(days)
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}

/** JSON 里的数组字段有时是单对象（Subsonic 常见），统一拍平成数组 */
inline QJsonArray jsonArrayFrom(const QJsonValue &value)
{
    if (value.isArray()) return value.toArray();
    if (value.isObject()) return QJsonArray{value.toObject()};
    return QJsonArray();
}
