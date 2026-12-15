#pragma once

/**
 * 音乐页底部播放条：曲目信息、播放控制、进度拖拽、音量、播放模式、历史、迷你播放器入口。
 * 只转发操作给 PlayerEngine，不持有播放器。
 */

#include "core/Models.h"

#include <QFrame>

class QLabel;
class QPushButton;
class QSlider;

class PlayerBar : public QFrame
{
    Q_OBJECT
public:
    explicit PlayerBar(QWidget *parent = nullptr);

    void syncFromEngine();

signals:
    void miniPlayerRequested();
    void playRequestedWithoutTrack();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void buildUi();
    void updateTrack(const Song &song);
    void updatePlayIcon(bool playing);
    void updateModes();
    void showHistoryMenu();

    QLabel *m_cover = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_artist = nullptr;
    QLabel *m_current = nullptr;
    QLabel *m_total = nullptr;
    QSlider *m_seek = nullptr;
    QSlider *m_volume = nullptr;
    QPushButton *m_playButton = nullptr;
    QPushButton *m_prevButton = nullptr;
    QPushButton *m_nextButton = nullptr;
    QPushButton *m_shuffleButton = nullptr;
    QPushButton *m_repeatButton = nullptr;

    bool m_draggingSeek = false;
    bool m_syncingVolume = false;
};
