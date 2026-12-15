#pragma once

/**
 * 抽签 & 随机摇号（与网页 /lottery/ 一致）。
 * 名单、抽签页签与摇号记录保存在本地，行为与网页 localStorage 版本相同。
 */

#include <QWidget>

#include <functional>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTimer;

class LotteryPage : public QWidget
{
    Q_OBJECT
public:
    explicit LotteryPage(QWidget *parent = nullptr);

private:
    void buildUi();
    QWidget *buildDrawPanel();
    QWidget *buildNumberPanel();
    void showTab(const QString &tab);
    void startDraw();
    void startNumber();
    void roll(QLabel *label, const std::function<QString()> &pick, const QString &final,
              const std::function<void()> &done);
    void updateNameCount();
    void updateHistory();

    QPushButton *m_tabs[2] = {nullptr, nullptr};
    QStackedWidget *m_stack = nullptr;

    QPlainTextEdit *m_names = nullptr;
    QLabel *m_drawTip = nullptr;
    QLabel *m_drawResult = nullptr;
    QPushButton *m_drawButton = nullptr;

    QLineEdit *m_min = nullptr;
    QLineEdit *m_max = nullptr;
    QPushButton *m_repeat = nullptr;
    QLabel *m_numTip = nullptr;
    QLabel *m_numResult = nullptr;
    QLabel *m_history = nullptr;
    QPushButton *m_numButton = nullptr;
    QPushButton *m_resetButton = nullptr;
};
