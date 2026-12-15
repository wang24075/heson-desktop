#include "ui/PlayerBar.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/AppSettings.h"
#include "core/PlayerEngine.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPointer>
#include <QPushButton>
#include <QSlider>
#include <QVBoxLayout>

PlayerBar::PlayerBar(QWidget *parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("playerBar"));
    setAttribute(Qt::WA_StyledBackground, true);
    buildUi();
    syncFromEngine();
}

void PlayerBar::paintEvent(QPaintEvent *event)
{
    QFrame::paintEvent(event);
    Ui::paintGlass(this, 16);
}

void PlayerBar::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(14, 10, 14, 10);
    outer->setSpacing(7);

    // -------- 第一行：封面 + 信息 + 控制按钮 --------
    auto *top = new QHBoxLayout();
    top->setSpacing(10);

    m_cover = new QLabel(this);
    m_cover->setObjectName(QStringLiteral("coverThumb"));
    m_cover->setFixedSize(44, 44);
    m_cover->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    top->addWidget(m_cover);

    auto *info = new QVBoxLayout();
    info->setSpacing(1);
    m_title = Ui::label(QStringLiteral("未在播放"), QStringLiteral("playerTitle"), this);
    m_artist = Ui::label(QStringLiteral("点击歌曲开始播放"), QStringLiteral("playerArtist"), this);
    m_title->setMaximumWidth(320);
    m_artist->setMaximumWidth(320);
    info->addWidget(m_title);
    info->addWidget(m_artist);
    top->addLayout(info);
    top->addStretch(1);

    m_shuffleButton = Ui::iconButton(QStringLiteral("shuffle"), QStringLiteral("iconBtn"), 17, this);
    m_shuffleButton->setCheckable(true);
    m_shuffleButton->setToolTip(QStringLiteral("随机播放"));
    top->addWidget(m_shuffleButton);

    m_prevButton = Ui::iconButton(QStringLiteral("prev"), QStringLiteral("iconBtn"), 18, this);
    m_prevButton->setToolTip(QStringLiteral("上一首"));
    top->addWidget(m_prevButton);

    m_playButton = new QPushButton(this);
    m_playButton->setObjectName(QStringLiteral("playButton"));
    m_playButton->setFixedSize(36, 36);
    m_playButton->setCursor(Qt::PointingHandCursor);
    m_playButton->setIcon(Icons::get(QStringLiteral("play"), Config::Color::onBrand(), 16));
    m_playButton->setIconSize(QSize(16, 16));
    m_playButton->setToolTip(QStringLiteral("播放 / 暂停"));
    top->addWidget(m_playButton);

    m_nextButton = Ui::iconButton(QStringLiteral("next"), QStringLiteral("iconBtn"), 18, this);
    m_nextButton->setToolTip(QStringLiteral("下一首"));
    top->addWidget(m_nextButton);

    m_repeatButton = Ui::iconButton(QStringLiteral("repeat"), QStringLiteral("iconBtn"), 17, this);
    m_repeatButton->setCheckable(true);
    top->addWidget(m_repeatButton);

    auto *historyButton = Ui::iconButton(QStringLiteral("history"), QStringLiteral("iconBtn"), 17, this);
    historyButton->setToolTip(QStringLiteral("播放历史"));
    top->addWidget(historyButton);

    auto *miniButton = Ui::iconButton(QStringLiteral("float"), QStringLiteral("miniToggle"), 17, this);
    miniButton->setToolTip(QStringLiteral("迷你悬浮播放器"));
    top->addWidget(miniButton);

    outer->addLayout(top);

    // -------- 第二行：进度 + 音量 --------
    auto *bottom = new QHBoxLayout();
    bottom->setSpacing(8);

    m_current = Ui::label(QStringLiteral("0:00"), QStringLiteral("timeLabel"), this);
    m_current->setFixedWidth(34);
    m_current->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    bottom->addWidget(m_current);

    m_seek = new QSlider(Qt::Horizontal, this);
    m_seek->setRange(0, 0);
    m_seek->setSingleStep(1000);
    m_seek->setPageStep(10000);
    m_seek->setCursor(Qt::PointingHandCursor);
    bottom->addWidget(m_seek, 1);

    m_total = Ui::label(QStringLiteral("0:00"), QStringLiteral("timeLabel"), this);
    m_total->setFixedWidth(34);
    bottom->addWidget(m_total);

    bottom->addSpacing(8);
    auto *volumeIcon = new QLabel(this);
    volumeIcon->setPixmap(Icons::get(QStringLiteral("volume"), Config::Color::textMuted(), 15).pixmap(15, 15));
    volumeIcon->setFixedSize(18, 18);
    volumeIcon->setAlignment(Qt::AlignCenter);
    bottom->addWidget(volumeIcon);

    m_volume = new QSlider(Qt::Horizontal, this);
    m_volume->setRange(0, 100);
    m_volume->setFixedWidth(86);
    m_volume->setCursor(Qt::PointingHandCursor);
    bottom->addWidget(m_volume);

    outer->addLayout(bottom);

    // -------- 信号 --------
    auto &engine = PlayerEngine::instance();

    connect(m_playButton, &QPushButton::clicked, this, [this]() {
        if (!PlayerEngine::instance().hasTrack()) emit playRequestedWithoutTrack();
        else PlayerEngine::instance().toggle();
    });
    connect(m_prevButton, &QPushButton::clicked, &engine, &PlayerEngine::previous);
    connect(m_nextButton, &QPushButton::clicked, &engine, &PlayerEngine::next);
    connect(historyButton, &QPushButton::clicked, this, &PlayerBar::showHistoryMenu);
    connect(miniButton, &QPushButton::clicked, this, [this]() {
        AppSettings::instance().setMiniPlayerEnabled(true);
        emit miniPlayerRequested();
    });

    connect(m_shuffleButton, &QPushButton::clicked, &engine, [&engine](bool checked) {
        engine.setShuffle(checked);
    });
    connect(m_repeatButton, &QPushButton::clicked, &engine, [&engine]() {
        int mode = engine.repeatMode();
        mode = (mode + 1) % 3;
        engine.setRepeatMode(mode);
    });

    connect(m_seek, &QSlider::sliderPressed, this, [this]() { m_draggingSeek = true; });
    connect(m_seek, &QSlider::sliderReleased, this, [this]() {
        m_draggingSeek = false;
        PlayerEngine::instance().seekTo(m_seek->value());
    });
    connect(m_seek, &QSlider::sliderMoved, this, [this](int value) {
        m_current->setText(Ui::formatTimestamp(value));
    });

    connect(m_volume, &QSlider::valueChanged, this, [this](int value) {
        if (m_syncingVolume) return;
        PlayerEngine::instance().setVolume(value / 100.0);
    });

    connect(&engine, &PlayerEngine::trackChanged, this, &PlayerBar::updateTrack);
    connect(&engine, &PlayerEngine::playingChanged, this, &PlayerBar::updatePlayIcon);
    connect(&engine, &PlayerEngine::positionChanged, this, [this](qint64 position, qint64 duration) {
        if (!m_draggingSeek) {
            m_seek->setRange(0, static_cast<int>(qMax<qint64>(0, duration)));
            m_seek->setValue(static_cast<int>(position));
            m_current->setText(Ui::formatTimestamp(position));
        }
        m_total->setText(duration > 0 ? Ui::formatTimestamp(duration) : QStringLiteral("0:00"));
    });
    connect(&engine, &PlayerEngine::volumeChanged, this, [this](double value) {
        m_syncingVolume = true;
        m_volume->setValue(int(value * 100));
        m_syncingVolume = false;
    });
    connect(&engine, &PlayerEngine::modeChanged, this, &PlayerBar::updateModes);
}

void PlayerBar::syncFromEngine()
{
    auto &engine = PlayerEngine::instance();
    updateTrack(engine.currentSong());
    updatePlayIcon(engine.isPlaying());
    updateModes();

    m_seek->setRange(0, static_cast<int>(qMax<qint64>(0, engine.duration())));
    m_seek->setValue(static_cast<int>(engine.position()));
    m_current->setText(Ui::formatTimestamp(engine.position()));
    m_total->setText(engine.duration() > 0 ? Ui::formatTimestamp(engine.duration()) : QStringLiteral("0:00"));

    m_syncingVolume = true;
    m_volume->setValue(int(engine.volume() * 100));
    m_syncingVolume = false;
}

void PlayerBar::updateTrack(const Song &song)
{
    if (!song.isValid()) {
        m_title->setText(QStringLiteral("未在播放"));
        m_artist->setText(QStringLiteral("点击歌曲开始播放"));
        m_cover->clear();
        return;
    }

    m_title->setText(song.title);
    m_artist->setText(song.subtitle());
    m_cover->clear();

    if (song.coverArt.isEmpty()) return;

    QPointer<QLabel> cover = m_cover;
    Ui::ImageCache::instance().load(ApiService::instance().coverUrl(song.coverArt, 96),
                                    [cover](const QPixmap &pixmap) {
        if (!cover || pixmap.isNull()) return;
        cover->setPixmap(Ui::roundedPixmap(pixmap, 10, QSize(44, 44)));
    });
}

void PlayerBar::updatePlayIcon(bool playing)
{
    m_playButton->setIcon(Icons::get(playing ? QStringLiteral("pause") : QStringLiteral("play"),
                                     Config::Color::onBrand(), 16));
    m_playButton->setToolTip(playing ? QStringLiteral("暂停") : QStringLiteral("播放"));
}

void PlayerBar::updateModes()
{
    auto &engine = PlayerEngine::instance();

    m_shuffleButton->setChecked(engine.shuffle());
    m_shuffleButton->setIcon(Icons::get(QStringLiteral("shuffle"),
                                        engine.shuffle() ? Config::Color::brand() : Config::Color::textMuted(), 17));

    const int mode = engine.repeatMode();
    m_repeatButton->setChecked(mode != PlayerEngine::RepeatOff);
    if (mode == PlayerEngine::RepeatOne) {
        m_repeatButton->setIcon(Icons::get(QStringLiteral("repeatOne"), Config::Color::brand(), 17));
        m_repeatButton->setToolTip(QStringLiteral("单曲循环"));
    } else if (mode == PlayerEngine::RepeatAll) {
        m_repeatButton->setIcon(Icons::get(QStringLiteral("repeat"), Config::Color::brand(), 17));
        m_repeatButton->setToolTip(QStringLiteral("列表循环"));
    } else {
        m_repeatButton->setIcon(Icons::get(QStringLiteral("repeat"), Config::Color::textMuted(), 17));
        m_repeatButton->setToolTip(QStringLiteral("顺序播放"));
    }
}

void PlayerBar::showHistoryMenu()
{
    const QVector<Song> history = AppSettings::instance().history();

    auto *menu = new QMenu(this);
    if (history.isEmpty()) {
        QAction *empty = menu->addAction(QStringLiteral("暂无播放记录"));
        empty->setEnabled(false);
    } else {
        for (const Song &song : history) {
            QAction *action = menu->addAction(song.title + QStringLiteral(" — ") + song.subtitle());
            connect(action, &QAction::triggered, this, [song]() {
                PlayerEngine::instance().playSingle(song);
            });
        }
    }

    menu->setAttribute(Qt::WA_DeleteOnClose);
    menu->popup(mapToGlobal(QPoint(width() - 220, -menu->sizeHint().height() - 8)));
}
