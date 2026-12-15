#include "core/PlayerEngine.h"

#include "core/ApiService.h"
#include "core/AppSettings.h"

#include <QAudioOutput>
#include <QMediaPlayer>
#include <QRandomGenerator>

PlayerEngine &PlayerEngine::instance()
{
    static PlayerEngine engine;
    return engine;
}

PlayerEngine::PlayerEngine(QObject *parent)
    : QObject(parent)
    , m_player(new QMediaPlayer(this))
    , m_audio(new QAudioOutput(this))
{
    qRegisterMetaType<Song>("Song");
    qRegisterMetaType<User>("User");

    m_shuffle = AppSettings::instance().shuffle();
    m_repeat = AppSettings::instance().repeatMode();

    m_player->setAudioOutput(m_audio);
    m_audio->setVolume(static_cast<float>(AppSettings::instance().volume()));

    connect(m_player, &QMediaPlayer::playbackStateChanged, this, [this](QMediaPlayer::PlaybackState state) {
        emit playingChanged(state == QMediaPlayer::PlayingState);
    });
    connect(m_player, &QMediaPlayer::positionChanged, this, [this](qint64 position) {
        emit positionChanged(position, m_player->duration());
    });
    connect(m_player, &QMediaPlayer::durationChanged, this, [this](qint64 duration) {
        emit positionChanged(m_player->position(), duration);
    });
    connect(m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::EndOfMedia) advanceFromEnded();
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error, const QString &message) {
        emit errorOccurred(message.isEmpty() ? QStringLiteral("音频加载失败，请稍后重试") : message);
    });
}

bool PlayerEngine::hasTrack() const
{
    return m_index >= 0 && m_index < m_queue.size();
}

Song PlayerEngine::currentSong() const
{
    return hasTrack() ? m_queue.at(m_index) : Song{};
}

bool PlayerEngine::isPlaying() const
{
    return m_player->playbackState() == QMediaPlayer::PlayingState;
}

qint64 PlayerEngine::position() const
{
    return m_player->position();
}

qint64 PlayerEngine::duration() const
{
    return m_player->duration();
}

void PlayerEngine::setQueue(const QVector<Song> &songs, int startIndex)
{
    if (songs.isEmpty()) return;

    m_queue = songs;
    const int index = qBound(0, startIndex, m_queue.size() - 1);
    setCurrentIndex(index, true);
}

void PlayerEngine::playSingle(const Song &song)
{
    if (!song.isValid()) return;
    m_queue = {song};
    setCurrentIndex(0, true);
}

void PlayerEngine::setCurrentIndex(int index, bool autoPlay)
{
    if (index < 0 || index >= m_queue.size()) return;

    m_index = index;
    const Song song = currentSong();
    emit trackChanged(song);
    AppSettings::instance().pushHistory(song);

    if (autoPlay) playCurrent();
    else m_player->stop();
}

void PlayerEngine::playCurrent()
{
    const Song song = currentSong();
    if (!song.isValid()) return;

    if (!ApiService::instance().musicReady()) {
        emit errorOccurred(QStringLiteral("请先登录后再播放音乐"));
        return;
    }

    m_player->setSource(ApiService::instance().streamUrl(song.id));
    m_player->play();
}

void PlayerEngine::toggle()
{
    if (!hasTrack()) {
        if (m_queue.isEmpty()) return;
        setCurrentIndex(0, true);
        return;
    }

    if (m_player->playbackState() == QMediaPlayer::PlayingState) {
        m_player->pause();
        return;
    }

    if (m_player->source().isEmpty()) playCurrent();
    else m_player->play();
}

int PlayerEngine::randomIndex() const
{
    if (m_queue.size() <= 1) return m_index;
    int index = m_index;
    for (int i = 0; i < 8 && index == m_index; ++i)
        index = QRandomGenerator::global()->bounded(m_queue.size());
    return index;
}

int PlayerEngine::nextIndex(bool forward) const
{
    if (m_queue.isEmpty()) return -1;
    if (m_queue.size() == 1) return 0;
    if (m_shuffle) return randomIndex();
    if (forward) return (m_index + 1) % m_queue.size();
    return (m_index - 1 + m_queue.size()) % m_queue.size();
}

void PlayerEngine::next()
{
    if (m_queue.isEmpty()) return;
    setCurrentIndex(nextIndex(true), true);
}

void PlayerEngine::previous()
{
    if (m_queue.isEmpty()) return;
    setCurrentIndex(nextIndex(false), true);
}

void PlayerEngine::advanceFromEnded()
{
    if (m_advancing || m_queue.isEmpty()) return;
    m_advancing = true;

    if (m_repeat == RepeatOne) {
        m_player->setPosition(0);
        m_player->play();
        m_advancing = false;
        return;
    }

    const bool atEnd = m_index >= m_queue.size() - 1;
    if (m_repeat == RepeatOff && !m_shuffle && atEnd) {
        m_advancing = false;
        return;
    }

    setCurrentIndex(nextIndex(true), true);
    m_advancing = false;
}

void PlayerEngine::seekTo(qint64 positionMs)
{
    const qint64 total = m_player->duration();
    if (total <= 0) return;
    m_player->setPosition(qBound<qint64>(0, positionMs, total));
}

void PlayerEngine::setVolume(double value)
{
    const double clamped = qBound(0.0, value, 1.0);
    m_audio->setVolume(static_cast<float>(clamped));
    AppSettings::instance().setVolume(clamped);
    emit volumeChanged(clamped);
}

double PlayerEngine::volume() const
{
    return m_audio->volume();
}

void PlayerEngine::setShuffle(bool enabled)
{
    if (m_shuffle == enabled) return;
    m_shuffle = enabled;
    AppSettings::instance().setShuffle(enabled);
    emit modeChanged();
}

bool PlayerEngine::shuffle() const
{
    return m_shuffle;
}

void PlayerEngine::setRepeatMode(int mode)
{
    const int clamped = qBound(0, mode, 2);
    if (m_repeat == clamped) return;
    m_repeat = clamped;
    AppSettings::instance().setRepeatMode(clamped);
    emit modeChanged();
}

int PlayerEngine::repeatMode() const
{
    return m_repeat;
}
