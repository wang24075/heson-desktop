#pragma once

/**
 * 全局常量与配置入口。
 * 所有后端地址、接口路径、配色令牌都集中在这里，方便统一调整。
 *
 * 后端地址可通过环境变量覆盖（便于本地 / 线上切换）：
 *   HESON_API_BASE   接口服务，默认 https://heson.top（与站点同源，nginx 负责转发到后端）
 *   HESON_SITE_BASE  站点静态资源（头像、壁纸等），默认 https://heson.top
 */

#include <QColor>
#include <QString>
#include <QUrl>

namespace Config {

inline QString normalizeBase(const QString &url)
{
    QString text = url.trimmed();
    while (text.endsWith(QLatin1Char('/'))) text.chop(1);
    return text;
}

inline QString apiBase()
{
    // 默认与站点同源：https://heson.top/api/** 由 nginx 转发到后端（无需配置真实 IP）
    const QString env = qEnvironmentVariable("HESON_API_BASE").trimmed();
    return normalizeBase(env.isEmpty() ? QStringLiteral("https://heson.top") : env);
}

inline QString siteBase()
{
    const QString env = qEnvironmentVariable("HESON_SITE_BASE").trimmed();
    return normalizeBase(env.isEmpty() ? QStringLiteral("https://heson.top") : env);
}

inline QUrl apiUrl(const QString &path)
{
    return QUrl(apiBase() + path);
}

inline QUrl siteUrl(const QString &path)
{
    if (path.isEmpty()) return QUrl();
    if (path.startsWith(QLatin1String("http://")) || path.startsWith(QLatin1String("https://")))
        return QUrl(path);
    return QUrl(siteBase() + (path.startsWith(QLatin1Char('/')) ? path : QLatin1String("/") + path));
}

/** 与站点更新日志（/changelog/data.js）保持一致 */
inline QString version() { return QStringLiteral("v1.2.4"); }

// ---------------------------------------------------------------------------
// 视觉令牌：与网页 style.qss 中的注释配色一一对应，改色只改这里 + style.qss
// ---------------------------------------------------------------------------
namespace Color {
inline QColor brand()      { return QColor(0x5E, 0xC8, 0xD8); } // oklch(78% .13 195)
inline QColor brandDeep()  { return QColor(0x2E, 0x8E, 0x9E); }
inline QColor onBrand()    { return QColor(0x08, 0x20, 0x26); }
inline QColor text()       { return QColor(0xF2, 0xF5, 0xF7); }
inline QColor textMuted()  { return QColor(0xEC, 0xF1, 0xF5, 188); }
inline QColor danger()     { return QColor(0xF2, 0x6D, 0x6D); }
inline QColor success()    { return QColor(0x53, 0xD6, 0x9B); }
} // namespace Color

namespace Api {
inline const char *health           = "/api/health";
inline const char *login            = "/api/auth/login";
inline const char *registerAccount  = "/api/auth/register";
inline const char *me               = "/api/auth/me";
inline const char *logout           = "/api/auth/logout";
inline const char *settings         = "/api/settings";
inline const char *visit            = "/api/stats/visit";
inline const char *stats            = "/api/stats";
inline const char *updateSignature  = "/api/user/signature";
inline const char *updateUsername   = "/api/user/username/update";
inline const char *updateProfile    = "/api/user/profile/update";
inline const char *cancelAccount    = "/api/user/account/cancel";
inline const char *updatePassword   = "/api/user/password/update";
inline const char *heartbeat        = "/api/user/heartbeat";
inline const char *musicRest        = "/api/music/rest/";

// 小游戏排行榜（snake / 2048 / dino_run）
inline const char *gameSubmit       = "/api/game/score/submit";
inline const char *gameRanking      = "/api/game/score/ranking";
inline const char *gameMyBest       = "/api/game/score/my-best";

// 五子棋联机
inline const char *gomokuOnline     = "/api/gomoku/online-users";
inline const char *gomokuInvite     = "/api/gomoku/invite";
inline const char *gomokuActive     = "/api/gomoku/active";
inline const char *gomokuRoom       = "/api/gomoku/room";
inline const char *gomokuMove       = "/api/gomoku/move";
inline const char *gomokuDraw       = "/api/gomoku/draw";
inline const char *gomokuSurrender  = "/api/gomoku/surrender";
inline const char *gomokuRanking    = "/api/gomoku/ranking";
inline const char *gomokuVersus     = "/api/gomoku/versus";
inline const char *gomokuHistory    = "/api/gomoku/history";

// 邀请通知
inline const char *noticeList       = "/api/notification/list";
inline const char *inviteAccept     = "/api/invite/accept";
inline const char *inviteReject     = "/api/invite/reject";

// 倒数日
inline const char *countdownList    = "/api/countdown/list";
inline const char *countdownAdd     = "/api/countdown/add";
inline const char *countdownUpdate  = "/api/countdown/update";
inline const char *countdownDelete  = "/api/countdown/delete";
inline const char *countdownPin     = "/api/countdown/pin";

// 壁纸缩略图（网页 /api/wallpaper/thumb?src=...&size=...）
inline const char *wallpaperThumb   = "/api/wallpaper/thumb";
} // namespace Api

} // namespace Config
