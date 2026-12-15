#pragma once

/**
 * 小游戏：贪吃蛇 / 2048 / Dino Run / 联机五子棋。
 * 全部在客户端内运行，成绩与排行榜对接后端 /api/game/score/*，五子棋对接 /api/gomoku/*。
 */

#include <QHash>
#include <QWidget>

class QLabel;
class QPushButton;
class QStackedWidget;
class ArcadeBoard;
class GomokuPanel;

namespace Ui {
class RankList;
}

class GamesPage : public QWidget
{
    Q_OBJECT
public:
    explicit GamesPage(QWidget *parent = nullptr);

    /** 登录状态变化后由主窗口调用：刷新服务端最高分与五子棋大厅 */
    void refreshAccount();

signals:
    void loginRequested();
    void notifyRequested(const QString &message, bool error);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void buildUi();
    QWidget *buildArcade();
    void selectTab(int index);
    void applyGameMode();
    void updateScore(int score);
    void updateBest();
    void loadRanking();
    void submitScore(int score);
    QString gameType() const;
    QString gameTitle(const QString &type) const;

    QStackedWidget *m_stack = nullptr;
    QPushButton *m_tabs[4] = {nullptr, nullptr, nullptr, nullptr};

    ArcadeBoard *m_board = nullptr;
    QLabel *m_scoreValue = nullptr;
    QLabel *m_bestValue = nullptr;
    QLabel *m_stateLabel = nullptr;
    QLabel *m_boardTitle = nullptr;
    QLabel *m_rankTitle = nullptr;
    QLabel *m_rankCount = nullptr;
    QPushButton *m_pauseButton = nullptr;
    QPushButton *m_padUp = nullptr;
    QPushButton *m_padLeft = nullptr;
    QPushButton *m_padRight = nullptr;
    QPushButton *m_padDown = nullptr;
    Ui::RankList *m_rankList = nullptr;

    GomokuPanel *m_gomoku = nullptr;

    QHash<QString, int> m_serverBest;
    int m_rankSeq = 0;
    int m_activeTab = 0;
    bool m_bestLoaded = false;
};
