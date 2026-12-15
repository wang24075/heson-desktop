#pragma once

/**
 * 全局播放核心（单例）：唯一 QMediaPlayer + 队列 + 播放模式。
 * 播放条、迷你播放器、音乐页都只监听这里的信号，不各自持有播放器。
 */

#include "core/Models.h"

#include <QObject>
#include <QVector>

class QMediaPlayer;
class QAudioOutput;

class PlayerEngine : public QObject
{
    Q_OBJECT
public:
    enum RepeatMode {
        RepeatOff = 0,
        RepeatAll = 1,
        RepeatOne = 2,
    };

    static PlayerEngine &instance();

    void setQueue(const QVector<Song> &songs, int startIndex);
    void playSingle(const Song &song);

    void toggle();
    void next();
    void previous();
    void seekTo(qint64 positionMs);

    void setVolume(double volume);
    double volume() const;

    void setShuffle(bool enabled);
    bool shuffle() const;

    void setRepeatMode(int mode);
    int repeatMode() const;

    bool hasTrack() const;
    Song currentSong() const;
    bool isPlaying() const;
    qint64 position() const;
    qint64 duration() const;

    QVector<Song> queue() const { return m_queue; }

signals:
    void trackChanged(const Song &song);
    void playingChanged(bool playing);
    void positionChanged(qint64 position, qint64 duration);
    void volumeChanged(double volume);
    void modeChanged();
    void errorOccurred(const QString &message);

private:
    explicit PlayerEngine(QObject *parent = nullptr);

    void setCurrentIndex(int index, bool autoPlay);
    void playCurrent();
    void advanceFromEnded();
    int nextIndex(bool forward) const;
    int randomIndex() const;

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;
    QVector<Song> m_queue;
    int m_index = -1;
    bool m_shuffle = false;
    int m_repeat = RepeatAll;
    bool m_advancing = false;
};
