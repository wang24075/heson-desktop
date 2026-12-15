#pragma once

/**
 * 音乐库页面：曲库 / 搜索、加载更多、播放；播放控制由底部播放条负责。
 */

#include "core/Models.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTimer;

namespace Ui {
class Spinner;
}

class MusicPage : public QWidget
{
    Q_OBJECT
public:
    explicit MusicPage(QWidget *parent = nullptr);

    void ensureLoaded();
    void retry();

signals:
    void loginRequested();

private:
    void buildUi();
    void scheduleSearch();
    void reload();
    void requestPage(int offset);
    void setStatus(const QString &text, bool error, bool showRetry, bool showSpinner);
    void hideStatus();
    void loadVisibleCovers();
    void playRow(int row);
    void updateActiveRow();

    QLineEdit *m_search = nullptr;
    QListWidget *m_list = nullptr;
    QLabel *m_count = nullptr;
    QLabel *m_statusText = nullptr;
    QWidget *m_statusCard = nullptr;
    QPushButton *m_retryButton = nullptr;
    QPushButton *m_moreButton = nullptr;
    QPushButton *m_loginButton = nullptr;
    QTimer *m_debounce = nullptr;
    Ui::Spinner *m_spinner = nullptr;

    QVector<Song> m_songs;
    QString m_query;
    bool m_loaded = false;
    bool m_loading = false;
    bool m_searchMode = false;
    bool m_hasMore = false;
    int m_sequence = 0;
};
