#pragma once

/**
 * 主窗口：无边框圆角窗口（自绘模糊壁纸 + 玻璃卡片）、顶部导航、
 * 页面栈、底部播放条、迷你播放器、启动动画与提示。
 */

#include <QString>
#include <QWidget>

class QLabel;
class QPushButton;
class QStackedWidget;
class QTimer;
class HomePage;
class MusicPage;
class ProfilePage;
class ToolsPage;
class GamesPage;
class WallpaperPage;
class LotteryPage;
class CountdownPage;
class ChangelogPage;
class PlayerBar;
class MiniPlayer;
class ShellWidget;
class StartupOverlay;
class ParticleOverlay;
class GlowOverlay;
class SettingsDialog;

class MainWindow : public QWidget
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    void showToast(const QString &message, bool error = false);

protected:
    void closeEvent(QCloseEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void buildUi();
    void buildHeader();
    void buildPages();

    void switchPage(int index, bool initial = false);
    void updateNavIcons();
    void updateUserChip();
    void updateConnection(bool online, const QString &message = QString());
    void updatePlayerVisibility();
    void checkHealth();
    void checkWeather();
    void openLogin();
    void openSettings();
    void applyParticles();
    void applyGlow();
    void loadCloudSettings();
    void scheduleSettingsSync();
    void syncSettingsNow();
    void toggleMaximize();
    void centerOnScreen();
    void positionToast();
    Qt::Edges edgesAt(const QPoint &position) const;

    ShellWidget *m_shell = nullptr;
    StartupOverlay *m_startup = nullptr;
    QWidget *m_topBar = nullptr;
    QStackedWidget *m_stack = nullptr;
    QPushButton *m_navButtons[3] = {nullptr, nullptr, nullptr};
    QPushButton *m_userChip = nullptr;
    QLabel *m_weatherLabel = nullptr;
    QLabel *m_statusDot = nullptr;
    QLabel *m_statusText = nullptr;
    QPushButton *m_maxButton = nullptr;
    QLabel *m_toast = nullptr;
    QTimer *m_toastTimer = nullptr;
    QTimer *m_healthTimer = nullptr;
    QTimer *m_settingsSync = nullptr;

    HomePage *m_home = nullptr;
    MusicPage *m_music = nullptr;
    ProfilePage *m_profile = nullptr;
    ToolsPage *m_tools = nullptr;
    GamesPage *m_games = nullptr;
    WallpaperPage *m_wallpaper = nullptr;
    LotteryPage *m_lottery = nullptr;
    CountdownPage *m_countdown = nullptr;
    ChangelogPage *m_changelog = nullptr;
    PlayerBar *m_playerBar = nullptr;
    MiniPlayer *m_miniPlayer = nullptr;
    ParticleOverlay *m_particles = nullptr;
    GlowOverlay *m_glow = nullptr;
    SettingsDialog *m_settings = nullptr;
    qint64 m_lastNoticeId = 0;
    double m_appliedCardAlpha = -1;
    bool m_cloudSettingsApplied = false; // 本次登录是否已把云端个性化设置回填过

    int m_currentPage = 0;
    bool m_online = false;
    bool m_healthChecked = false;
};
