#include "core/AppSettings.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>

namespace {
constexpr int kHistoryLimit = 30;

QByteArray toJson(const QJsonArray &array)
{
    return QJsonDocument(array).toJson(QJsonDocument::Compact);
}
} // namespace

AppSettings &AppSettings::instance()
{
    static AppSettings settings;
    return settings;
}

AppSettings::AppSettings() = default;

QByteArray AppSettings::windowGeometry() const
{
    QSettings s;
    return s.value(QStringLiteral("window/geometry")).toByteArray();
}

void AppSettings::setWindowGeometry(const QByteArray &data)
{
    QSettings s;
    s.setValue(QStringLiteral("window/geometry"), data);
}

bool AppSettings::windowMaximized() const
{
    QSettings s;
    return s.value(QStringLiteral("window/maximized"), false).toBool();
}

void AppSettings::setWindowMaximized(bool maximized)
{
    QSettings s;
    s.setValue(QStringLiteral("window/maximized"), maximized);
}

int AppSettings::lastPage() const
{
    QSettings s;
    return qBound(0, s.value(QStringLiteral("nav/lastPage"), 0).toInt(), 8);
}

void AppSettings::setLastPage(int index)
{
    QSettings s;
    s.setValue(QStringLiteral("nav/lastPage"), qBound(0, index, 8));
}

double AppSettings::volume() const
{
    QSettings s;
    return qBound(0.0, s.value(QStringLiteral("player/volume"), 0.8).toDouble(), 1.0);
}

void AppSettings::setVolume(double value)
{
    QSettings s;
    s.setValue(QStringLiteral("player/volume"), qBound(0.0, value, 1.0));
}

bool AppSettings::shuffle() const
{
    QSettings s;
    return s.value(QStringLiteral("player/shuffle"), false).toBool();
}

void AppSettings::setShuffle(bool enabled)
{
    QSettings s;
    s.setValue(QStringLiteral("player/shuffle"), enabled);
}

int AppSettings::repeatMode() const
{
    QSettings s;
    return qBound(0, s.value(QStringLiteral("player/repeat"), 1).toInt(), 2);
}

void AppSettings::setRepeatMode(int mode)
{
    QSettings s;
    s.setValue(QStringLiteral("player/repeat"), qBound(0, mode, 2));
}

int AppSettings::searchEngine() const
{
    QSettings s;
    return qBound(0, s.value(QStringLiteral("home/searchEngine"), 0).toInt(), 3);
}

void AppSettings::setSearchEngine(int index)
{
    QSettings s;
    s.setValue(QStringLiteral("home/searchEngine"), qBound(0, index, 3));
}

double AppSettings::maskAlpha() const
{
    // 每次绘制都会读取，缓存一份，避免每帧构造 QSettings
    if (!m_maskCached) {
        QSettings s;
        m_maskValue = qBound(0.0, s.value(QStringLiteral("theme/mask"), 30.0).toDouble(), 100.0);
        m_maskCached = true;
    }
    return m_maskValue;
}

void AppSettings::setMaskAlpha(double value)
{
    m_maskValue = qBound(0.0, value, 100.0);
    m_maskCached = true;
    QSettings s;
    s.setValue(QStringLiteral("theme/mask"), m_maskValue);
}

double AppSettings::cardAlpha() const
{
    // 卡片背景透明度固定 3%，不再提供调节
    return 3.0;
}

void AppSettings::setCardAlpha(double)
{
    QSettings s;
    s.setValue(QStringLiteral("theme/card"), 3.0);
}

int AppSettings::cardBlur() const
{
    if (!m_blurCached) {
        QSettings s;
        // 卡片模糊度：0–20px，与网页 backdrop-filter 的 blur 半径同单位
        m_blurValue = qBound(0, s.value(QStringLiteral("theme/cardBlur"), 10).toInt(), 20);
        m_blurCached = true;
    }
    return m_blurValue;
}

void AppSettings::setCardBlur(int value)
{
    m_blurValue = qBound(0, value, 20);
    m_blurCached = true;
    QSettings s;
    s.setValue(QStringLiteral("theme/cardBlur"), m_blurValue);
}

bool AppSettings::searchSuggest() const
{
    QSettings s;
    return s.value(QStringLiteral("home/searchSuggest"), true).toBool();
}

void AppSettings::setSearchSuggest(bool enabled)
{
    QSettings s;
    s.setValue(QStringLiteral("home/searchSuggest"), enabled);
}

QStringList AppSettings::searchHistory() const
{
    QSettings s;
    return s.value(QStringLiteral("home/searchHistory")).toStringList().mid(0, 10);
}

void AppSettings::pushSearchHistory(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) return;

    QStringList list = searchHistory();
    list.removeAll(trimmed);
    list.prepend(trimmed);
    while (list.size() > 10) list.removeLast();

    QSettings s;
    s.setValue(QStringLiteral("home/searchHistory"), list);
}

void AppSettings::clearSearchHistory()
{
    QSettings s;
    s.remove(QStringLiteral("home/searchHistory"));
}

bool AppSettings::particlesEnabled() const
{
    QSettings s;
    return s.value(QStringLiteral("theme/particles"), true).toBool();
}

void AppSettings::setParticlesEnabled(bool enabled)
{
    QSettings s;
    s.setValue(QStringLiteral("theme/particles"), enabled);
}

bool AppSettings::glassGlow() const
{
    QSettings s;
    return s.value(QStringLiteral("theme/glow"), true).toBool();
}

void AppSettings::setGlassGlow(bool enabled)
{
    QSettings s;
    s.setValue(QStringLiteral("theme/glow"), enabled);
}

int AppSettings::glowSize() const
{
    QSettings s;
    return qBound(60, s.value(QStringLiteral("theme/glowSize"), 240).toInt(), 400);
}

void AppSettings::setGlowSize(int size)
{
    QSettings s;
    s.setValue(QStringLiteral("theme/glowSize"), qBound(60, size, 400));
}

int AppSettings::glowBrightness() const
{
    QSettings s;
    return qBound(20, s.value(QStringLiteral("theme/glowBrightness"), 100).toInt(), 200);
}

void AppSettings::setGlowBrightness(int value)
{
    QSettings s;
    s.setValue(QStringLiteral("theme/glowBrightness"), qBound(20, value, 200));
}

bool AppSettings::homeSectionsVisible() const
{
    QSettings s;
    return s.value(QStringLiteral("home/sectionsVisible"), true).toBool();
}

void AppSettings::setHomeSectionsVisible(bool visible)
{
    QSettings s;
    s.setValue(QStringLiteral("home/sectionsVisible"), visible);
}

double AppSettings::uiScale() const
{
    QSettings s;
    return qBound(0.85, s.value(QStringLiteral("ui/scale"), 1.30).toDouble(), 1.60);
}

void AppSettings::setUiScale(double scale)
{
    QSettings s;
    s.setValue(QStringLiteral("ui/scale"), qBound(0.85, scale, 1.60));
}

QString AppSettings::clockFont() const
{
    QSettings s;
    const QString value = s.value(QStringLiteral("ui/clockFont"), QStringLiteral("auto")).toString();
    static const QStringList allowed = {QStringLiteral("auto"), QStringLiteral("sans"),
                                        QStringLiteral("serif"), QStringLiteral("mono"),
                                        QStringLiteral("kai")};
    return allowed.contains(value) ? value : QStringLiteral("auto");
}

void AppSettings::setClockFont(const QString &font)
{
    QSettings s;
    s.setValue(QStringLiteral("ui/clockFont"), font);
}

int AppSettings::gomokuTheme() const
{
    QSettings s;
    return qBound(0, s.value(QStringLiteral("games/gomokuTheme"), 0).toInt(), 4);
}

void AppSettings::setGomokuTheme(int theme)
{
    QSettings s;
    s.setValue(QStringLiteral("games/gomokuTheme"), qBound(0, theme, 4));
}

void AppSettings::resetAppearance()
{
    QSettings s;
    s.remove(QStringLiteral("theme/mask"));
    s.remove(QStringLiteral("theme/cardBlur"));
    m_maskCached = false;
    m_blurCached = false;
    s.remove(QStringLiteral("theme/card"));
    s.remove(QStringLiteral("theme/blur"));
    s.remove(QStringLiteral("theme/wallpaper"));
    s.remove(QStringLiteral("theme/particles"));
    s.remove(QStringLiteral("theme/glow"));
    s.remove(QStringLiteral("theme/glowSize"));
    s.remove(QStringLiteral("theme/glowBrightness"));
    s.remove(QStringLiteral("home/sectionsVisible"));
    s.remove(QStringLiteral("home/searchSuggest"));
    s.remove(QStringLiteral("games/gomokuTheme"));
    resetWallpaper();
}

QString AppSettings::wallpaperPath() const
{
    QSettings s;
    return s.value(QStringLiteral("theme/wallpaper")).toString();
}

void AppSettings::setWallpaperPath(const QString &path)
{
    QSettings s;
    s.setValue(QStringLiteral("theme/wallpaper"), path);
}

int AppSettings::blurStrength() const
{
    QSettings s;
    return qBound(0, s.value(QStringLiteral("theme/blur"), 18).toInt(), 40);
}

void AppSettings::setBlurStrength(int value)
{
    QSettings s;
    s.setValue(QStringLiteral("theme/blur"), qBound(0, value, 40));
}

QString AppSettings::wallpaperMode() const
{
    QSettings s;
    const QString mode = s.value(QStringLiteral("theme/wpMode"), QStringLiteral("default")).toString();
    return (mode == QLatin1String("image") || mode == QLatin1String("video")
            || mode == QLatin1String("color"))
        ? mode
        : QStringLiteral("default");
}

QString AppSettings::wallpaperSrc() const
{
    QSettings s;
    return s.value(QStringLiteral("theme/wpSrc")).toString();
}

QString AppSettings::wallpaperColor() const
{
    QSettings s;
    return s.value(QStringLiteral("theme/wpColor"), QStringLiteral("#0b1220")).toString();
}

QString AppSettings::wallpaperJson() const
{
    QJsonObject cfg;
    const QString mode = wallpaperMode();
    cfg.insert(QStringLiteral("mode"), mode);
    if (mode == QLatin1String("image") || mode == QLatin1String("video"))
        cfg.insert(QStringLiteral("src"), wallpaperSrc());
    else if (mode == QLatin1String("color"))
        cfg.insert(QStringLiteral("color"), wallpaperColor());
    return QString::fromUtf8(QJsonDocument(cfg).toJson(QJsonDocument::Compact));
}

bool AppSettings::applyWallpaperJson(const QString &json)
{
    if (json.trimmed().isEmpty()) return false;

    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isObject()) return false;

    const QJsonObject object = doc.object();
    const QString mode = object.value(QStringLiteral("mode")).toString();
    if (mode == QLatin1String("image") || mode == QLatin1String("video")) {
        const QString src = object.value(QStringLiteral("src")).toString();
        if (src.isEmpty()) return false;
        setWallpaperConfig(mode, src, QString());
        return true;
    }
    if (mode == QLatin1String("color")) {
        const QString color = object.value(QStringLiteral("color")).toString();
        if (color.isEmpty()) return false;
        setWallpaperConfig(mode, QString(), color);
        return true;
    }
    if (mode == QLatin1String("default")) {
        setWallpaperConfig(mode, QString(), QString());
        return true;
    }
    return false;
}

void AppSettings::setWallpaperConfig(const QString &mode, const QString &src, const QString &color)
{
    QSettings s;
    s.setValue(QStringLiteral("theme/wpMode"), mode);
    s.setValue(QStringLiteral("theme/wpSrc"), src);
    if (!color.isEmpty()) s.setValue(QStringLiteral("theme/wpColor"), color);
}

void AppSettings::resetWallpaper()
{
    QSettings s;
    s.remove(QStringLiteral("theme/wpMode"));
    s.remove(QStringLiteral("theme/wpSrc"));
    s.remove(QStringLiteral("theme/wpColor"));
    s.remove(QStringLiteral("theme/wallpaper"));
}

int AppSettings::gameBest(const QString &game) const
{
    QSettings s;
    return qMax(0, s.value(QStringLiteral("games/%1/best").arg(game), 0).toInt());
}

void AppSettings::setGameBest(const QString &game, int score)
{
    if (score <= gameBest(game)) return;
    QSettings s;
    s.setValue(QStringLiteral("games/%1/best").arg(game), score);
}

QString AppSettings::lotteryNames() const
{
    QSettings s;
    return s.value(QStringLiteral("lottery/names")).toString();
}

void AppSettings::setLotteryNames(const QString &names)
{
    QSettings s;
    s.setValue(QStringLiteral("lottery/names"), names);
}

QString AppSettings::lotteryTab() const
{
    QSettings s;
    return s.value(QStringLiteral("lottery/tab"), QStringLiteral("draw")).toString();
}

void AppSettings::setLotteryTab(const QString &tab)
{
    QSettings s;
    s.setValue(QStringLiteral("lottery/tab"), tab);
}

QStringList AppSettings::lotteryDrawn() const
{
    QSettings s;
    return s.value(QStringLiteral("lottery/drawn")).toStringList();
}

void AppSettings::setLotteryDrawn(const QStringList &drawn)
{
    QSettings s;
    s.setValue(QStringLiteral("lottery/drawn"), drawn);
}

int AppSettings::lotteryMin() const
{
    QSettings s;
    return s.value(QStringLiteral("lottery/min"), 1).toInt();
}

void AppSettings::setLotteryMin(int value)
{
    QSettings s;
    s.setValue(QStringLiteral("lottery/min"), value);
}

int AppSettings::lotteryMax() const
{
    QSettings s;
    return s.value(QStringLiteral("lottery/max"), 100).toInt();
}

void AppSettings::setLotteryMax(int value)
{
    QSettings s;
    s.setValue(QStringLiteral("lottery/max"), value);
}

bool AppSettings::lotteryRepeat() const
{
    QSettings s;
    return s.value(QStringLiteral("lottery/repeat"), true).toBool();
}

void AppSettings::setLotteryRepeat(bool enabled)
{
    QSettings s;
    s.setValue(QStringLiteral("lottery/repeat"), enabled);
}

QString AppSettings::tokenKey() const
{
    return QStringLiteral("auth/token");
}

QString AppSettings::userKey() const
{
    return QStringLiteral("auth/user");
}

QString AppSettings::token() const
{
    QSettings s;
    return s.value(tokenKey()).toString();
}

User AppSettings::user() const
{
    QSettings s;
    const QByteArray raw = s.value(userKey()).toByteArray();
    if (raw.isEmpty()) return User{};
    const QJsonObject obj = QJsonDocument::fromJson(raw).object();
    return User::fromJson(obj);
}

bool AppSettings::isLoggedIn() const
{
    return !token().isEmpty() && user().isValid();
}

void AppSettings::setSession(const QString &token, const User &user)
{
    QSettings s;
    s.setValue(tokenKey(), token);
    s.setValue(userKey(), QJsonDocument(user.toJson()).toJson(QJsonDocument::Compact));
}

void AppSettings::updateUser(const User &user)
{
    QSettings s;
    s.setValue(userKey(), QJsonDocument(user.toJson()).toJson(QJsonDocument::Compact));
}

void AppSettings::clearSession()
{
    QSettings s;
    s.remove(tokenKey());
    s.remove(userKey());
}

QVector<Song> AppSettings::history() const
{
    QSettings s;
    const QByteArray raw = s.value(QStringLiteral("player/history")).toByteArray();
    QVector<Song> list;
    if (raw.isEmpty()) return list;

    const QJsonArray array = QJsonDocument::fromJson(raw).array();
    list.reserve(array.size());
    for (const QJsonValue &value : array) {
        const Song song = Song::fromJson(value.toObject());
        if (song.isValid()) list.push_back(song);
    }
    return list;
}

void AppSettings::pushHistory(const Song &song)
{
    if (!song.isValid()) return;

    QVector<Song> list = history();
    if (!list.isEmpty() && list.first().id == song.id) return;

    for (int i = list.size() - 1; i >= 0; --i) {
        if (list.at(i).id == song.id) list.removeAt(i);
    }
    list.prepend(song);
    while (list.size() > kHistoryLimit) list.removeLast();

    QJsonArray array;
    for (const Song &item : list) array.append(item.toJson());

    QSettings s;
    s.setValue(QStringLiteral("player/history"), toJson(array));
}

void AppSettings::clearHistory()
{
    QSettings s;
    s.remove(QStringLiteral("player/history"));
}

bool AppSettings::miniPlayerEnabled() const
{
    QSettings s;
    return s.value(QStringLiteral("player/mini"), true).toBool();
}

void AppSettings::setMiniPlayerEnabled(bool enabled)
{
    QSettings s;
    s.setValue(QStringLiteral("player/mini"), enabled);
}
