#pragma once

/**
 * 首页：时钟、快捷入口、搜索（联想 + 历史）、关于我。
 * 结构与网页 /index.html 保持一致，并支持首页区块显隐。
 */

#include "core/Models.h"

#include <QPair>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QComboBox;
class QFrame;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QShowEvent;
class QTimer;
class QVBoxLayout;

class HomePage : public QWidget
{
    Q_OBJECT
public:
    explicit HomePage(QWidget *parent = nullptr);

    void focusSearch();
    /** 首页「快捷入口」与「关于我」显隐（对应网页右下角眼睛开关） */
    void setSectionsVisible(bool visible);
    /** 登录后拉取固定在首页的倒数日（最多 3 个） */
    void refreshCountdown();
    /** 应用时钟字体（与账号同步） */
    void applyClockFont();

signals:
    void musicRequested();
    void gamesRequested();
    void wallpaperRequested();
    void countdownRequested();
    void aboutRequested();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    void buildUi();
    void updateClock();
    void updateDate();
    void runSearch();
    void openSite(const QString &path);
    void scheduleSuggestions(const QString &text);
    void requestSuggestions(const QString &text);
    void showHistory();
    void showSuggestions(const QStringList &items, bool historyMode);
    void hideSuggestions();

    QLabel *m_clock = nullptr;
    QLabel *m_date = nullptr;
    QComboBox *m_engine = nullptr;
    QLineEdit *m_search = nullptr;
    QFrame *m_searchBar = nullptr;
    QWidget *m_shortcutSection = nullptr;
    QWidget *m_aboutSection = nullptr;

    QFrame *m_suggestPanel = nullptr;
    QVBoxLayout *m_suggestLayout = nullptr;
    QTimer *m_suggestTimer = nullptr;
    QString m_suggestQuery;

    QWidget *m_countdownSection = nullptr;
    QVBoxLayout *m_countdownRows = nullptr;
    QTimer *m_countdownTimer = nullptr;
    QFrame *m_aboutCard = nullptr;
    QVector<QPair<QLabel *, CountdownItem>> m_countdownLive;
    bool m_sectionsVisible = true;
};
