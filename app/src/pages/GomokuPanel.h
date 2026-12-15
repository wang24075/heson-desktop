#pragma once

/**
 * 五子棋联机面板（与网页 /gomoku/ 对齐）：
 *   大厅（在线用户 / 我的对局 / 胜率榜 / 邀请）
 *   等待对方接受（历史交手 + 双方胜率）
 *   对局棋盘（15×15，黑先，轮询 1.5 秒；求和 / 认输 / 再来一局）
 */

#include "core/Models.h"

#include <QWidget>

class QComboBox;
class QFrame;
class QLabel;
class QPushButton;
class QStackedWidget;
class QTimer;
class QVBoxLayout;
class GomokuBoard;

namespace Ui {
class RankList;
}

class GomokuPanel : public QWidget
{
    Q_OBJECT
public:
    explicit GomokuPanel(QWidget *parent = nullptr);

    /** 显示 / 登录态变化时调用：无登录显示提示，否则恢复大厅或当前对局 */
    void refresh();
    /** 离开页面时停止所有轮询，回来后再由 refresh 恢复 */
    void stop();

signals:
    void loginRequested();
    void notifyRequested(const QString &message, bool error);

private:
    void buildUi();
    QWidget *buildLogin();
    QWidget *buildLobby();
    QWidget *buildWaiting();
    QWidget *buildRoom();

    void showPage(int index);
    void loadLobby(bool silent);
    void loadRanking();
    void loadNotices();
    void renderOnline(const QVector<OnlineUser> &users);
    void inviteUser(const OnlineUser &user);
    void acceptNotice(int id);
    void rejectNotice(int id);
    void enterRoom(const QString &code);
    void loadRoom();
    void applyRoom(const GomokuRoom &room);
    void showWaiting(const GomokuRoom &room);
    void loadVersus(int opponentId);
    void onCellClicked(int x, int y);
    void drawAction(const QString &action);
    void surrender();
    void leaveToLobby();
    void startRoomTimer();
    void startLobbyTimer();
    void setBusy(bool busy);
    void toast(const QString &message, bool error = false);
    int opponentId() const;
    int myId() const;
    void fillStat(QLabel *rate, QLabel *meta, const GomokuStat &stat, int total);

    QStackedWidget *m_stack = nullptr;

    // 大厅
    QVBoxLayout *m_onlineLayout = nullptr;
    QLabel *m_onlineHint = nullptr;
    QPushButton *m_refreshOnline = nullptr;
    QLabel *m_lobbyStatus = nullptr;
    QPushButton *m_backToGame = nullptr;
    Ui::RankList *m_rankList = nullptr;
    QFrame *m_noticeBox = nullptr;
    QLabel *m_noticeText = nullptr;
    QPushButton *m_noticeAccept = nullptr;
    QPushButton *m_noticeReject = nullptr;
    int m_noticeId = 0;

    // 等待页
    QLabel *m_waitRoom = nullptr;
    QLabel *m_waitName = nullptr;
    QLabel *m_waitTime = nullptr;
    QLabel *m_waitH2H = nullptr;
    QLabel *m_waitMyWins = nullptr;
    QLabel *m_waitOppWins = nullptr;
    QLabel *m_waitMeRate = nullptr;
    QLabel *m_waitMeMeta = nullptr;
    QLabel *m_waitOppRate = nullptr;
    QLabel *m_waitOppMeta = nullptr;
    QWidget *m_waitStats = nullptr;
    QPushButton *m_cancelInvite = nullptr;

    // 对局页
    GomokuBoard *m_board = nullptr;
    QLabel *m_roomCodeLabel = nullptr;
    QLabel *m_roomTurn = nullptr;
    QLabel *m_roomTitle = nullptr;
    QLabel *m_blackName = nullptr;
    QLabel *m_whiteName = nullptr;
    QLabel *m_roomResult = nullptr;
    QLabel *m_roomHint = nullptr;
    QComboBox *m_themeCombo = nullptr;
    QPushButton *m_drawButton = nullptr;
    QPushButton *m_surrenderButton = nullptr;
    QPushButton *m_againButton = nullptr;
    QPushButton *m_leaveButton = nullptr;
    QFrame *m_drawBox = nullptr;
    QLabel *m_drawText = nullptr;
    QPushButton *m_drawAccept = nullptr;
    QPushButton *m_drawReject = nullptr;

    QTimer *m_roomTimer = nullptr;
    QTimer *m_lobbyTimer = nullptr;
    QTimer *m_waitTimer = nullptr;

    GomokuRoom m_lastRoom;
    QString m_roomCode;
    qint64 m_waitStarted = 0;
    int m_versusKey = 0;
    bool m_busy = false;
    bool m_loggedIn = false;
};
