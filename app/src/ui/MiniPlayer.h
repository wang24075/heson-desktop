#pragma once

/**
 * 迷你悬浮播放器：独立置顶小窗，离开音乐页时仍可控制播放。
 */

#include "core/Models.h"

#include <QWidget>

class QLabel;
class QPushButton;
class QFrame;

class MiniPlayer : public QWidget
{
    Q_OBJECT
public:
    explicit MiniPlayer(QWidget *parent = nullptr);

    void showAtCorner();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;

private:
    void buildUi();
    void updateTrack(const Song &song);
    void updatePlayIcon(bool playing);

    QFrame *m_card = nullptr;
    QLabel *m_cover = nullptr;
    QLabel *m_title = nullptr;
    QLabel *m_artist = nullptr;
    QPushButton *m_playButton = nullptr;
    QPoint m_dragOffset;
    bool m_dragging = false;
};
