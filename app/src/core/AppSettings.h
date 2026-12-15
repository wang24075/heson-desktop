#pragma once

/**
 * 本地配置 / 缓存层（QSettings）。
 *   - 窗口几何、上次打开的页面、音量、播放模式、搜索引擎
 *   - 登录会话（token + 用户信息）
 *   - 播放历史（最近 30 首）
 * 统一入口，页面不直接读写 QSettings。
 */

#include "core/Models.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

class AppSettings
{
public:
    static AppSettings &instance();

    // 窗口
    QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray &data);
    bool windowMaximized() const;
    void setWindowMaximized(bool maximized);

    // 页面与偏好
    int lastPage() const;
    void setLastPage(int index);

    double volume() const;
    void setVolume(double value);

    bool shuffle() const;
    void setShuffle(bool enabled);

    int repeatMode() const; // 0 关闭 / 1 列表循环 / 2 单曲循环
    void setRepeatMode(int mode);

    int searchEngine() const;
    void setSearchEngine(int index);

    bool searchSuggest() const;      // 搜索联想（对应网页 startpage-settings.suggest）
    void setSearchSuggest(bool enabled);
    QStringList searchHistory() const;
    void pushSearchHistory(const QString &text);
    void clearSearchHistory();

    double maskAlpha() const;  // 背景遮罩 0-100（与网页设置一致）
    void setMaskAlpha(double value);
    double cardAlpha() const;  // 卡片背景透明度：固定 3%
    void setCardAlpha(double value);
    int cardBlur() const;      // 卡片背后模糊强度 0-20px

private:
    // 绘制热路径上的读取缓存（maskAlpha / cardBlur 每帧都会用到）
    mutable bool m_maskCached = false;
    mutable double m_maskValue = 30.0;
    mutable bool m_blurCached = false;
    mutable int m_blurValue = 10;

public:
    void setCardBlur(int value);

    bool particlesEnabled() const;   // 鼠标跟随粒子特效
    void setParticlesEnabled(bool enabled);
    bool glassGlow() const;          // 玻璃卡片高光跟随鼠标
    void setGlassGlow(bool enabled);
    int glowSize() const;            // 高光半径 60-400
    void setGlowSize(int size);
    int glowBrightness() const;      // 高光强度 20-200
    void setGlowBrightness(int value);
    bool homeSectionsVisible() const; // 首页快捷入口 / 关于我 区块显隐
    void setHomeSectionsVisible(bool visible);
    double uiScale() const;           // 界面缩放档位，默认 1.30（视作 100% 基准）
    void setUiScale(double scale);
    QString clockFont() const;        // 时钟字体：auto / sans / serif / mono / kai
    void setClockFont(const QString &font);
    int gomokuTheme() const;          // 五子棋棋盘主题 0-4
    void setGomokuTheme(int theme);
    /** 恢复默认个性化设置（不动登录会话与播放历史） */
    void resetAppearance();

    // 壁纸与模糊
    QString wallpaperPath() const; // 旧版本本地壁纸，保留兼容
    void setWallpaperPath(const QString &path);
    int blurStrength() const;
    void setBlurStrength(int value);

    // 云端壁纸（与网页 /wallpaper/ 的 startpage-wallpaper 结构一致）
    QString wallpaperMode() const;   // default / image / video / color
    QString wallpaperSrc() const;    // /images/xxx.jpg 或 /videos/xxx.mp4
    QString wallpaperColor() const;  // #rrggbb
    QString wallpaperJson() const;
    bool applyWallpaperJson(const QString &json);
    void setWallpaperConfig(const QString &mode, const QString &src, const QString &color);
    void resetWallpaper();

    // 小游戏最高分
    int gameBest(const QString &game) const;
    void setGameBest(const QString &game, int score);

    // 抽签 / 随机摇号（本地数据，与网页 localStorage 结构一致）
    QString lotteryNames() const;
    void setLotteryNames(const QString &names);
    QString lotteryTab() const;
    void setLotteryTab(const QString &tab);
    QStringList lotteryDrawn() const;
    void setLotteryDrawn(const QStringList &drawn);
    int lotteryMin() const;
    void setLotteryMin(int value);
    int lotteryMax() const;
    void setLotteryMax(int value);
    bool lotteryRepeat() const;
    void setLotteryRepeat(bool enabled);

    // 会话
    QString token() const;
    User user() const;
    bool isLoggedIn() const;
    void setSession(const QString &token, const User &user);
    void updateUser(const User &user);
    void clearSession();

    // 播放历史
    QVector<Song> history() const;
    void pushHistory(const Song &song);
    void clearHistory();

    // 迷你播放器
    bool miniPlayerEnabled() const;
    void setMiniPlayerEnabled(bool enabled);

private:
    AppSettings();
    QString tokenKey() const;
    QString userKey() const;
};
