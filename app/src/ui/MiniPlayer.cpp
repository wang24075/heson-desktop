#include "ui/MiniPlayer.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/AppSettings.h"
#include "core/PlayerEngine.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>
#include <QWindow>

MiniPlayer::MiniPlayer(QWidget *parent)
    : QWidget(parent)
{
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setAttribute(Qt::WA_ShowWithoutActivating, true);
    setFixedSize(430, 82);
    buildUi();

    auto &engine = PlayerEngine::instance();
    connect(&engine, &PlayerEngine::trackChanged, this, &MiniPlayer::updateTrack);
    connect(&engine, &PlayerEngine::playingChanged, this, &MiniPlayer::updatePlayIcon);

    updateTrack(engine.currentSong());
    updatePlayIcon(engine.isPlaying());
}

void MiniPlayer::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(8, 8, 8, 8);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("miniPlayer"));
    m_card->setAttribute(Qt::WA_StyledBackground, true);
    outer->addWidget(m_card);

    auto *layout = new QHBoxLayout(m_card);
    layout->setContentsMargins(10, 9, 10, 9);
    layout->setSpacing(9);

    m_cover = new QLabel(m_card);
    m_cover->setObjectName(QStringLiteral("miniCover"));
    m_cover->setFixedSize(46, 46);
    layout->addWidget(m_cover);

    auto *info = new QVBoxLayout();
    info->setSpacing(1);
    m_title = Ui::label(QStringLiteral("未在播放"), QStringLiteral("playerTitle"), m_card);
    m_artist = Ui::label(QStringLiteral("Heson"), QStringLiteral("playerArtist"), m_card);
    m_title->setMaximumWidth(190);
    m_artist->setMaximumWidth(190);
    info->addWidget(m_title);
    info->addWidget(m_artist);
    layout->addLayout(info);
    layout->addStretch(1);

    auto *prev = Ui::iconButton(QStringLiteral("prev"), QStringLiteral("iconBtn"), 16, m_card);
    prev->setToolTip(QStringLiteral("上一首"));
    layout->addWidget(prev);

    m_playButton = new QPushButton(m_card);
    m_playButton->setObjectName(QStringLiteral("miniPlayButton"));
    m_playButton->setFixedSize(32, 32);
    m_playButton->setCursor(Qt::PointingHandCursor);
    m_playButton->setIcon(Icons::get(QStringLiteral("play"), Config::Color::onBrand(), 14));
    m_playButton->setIconSize(QSize(14, 14));
    layout->addWidget(m_playButton);

    auto *next = Ui::iconButton(QStringLiteral("next"), QStringLiteral("iconBtn"), 16, m_card);
    next->setToolTip(QStringLiteral("下一首"));
    layout->addWidget(next);

    auto *close = Ui::iconButton(QStringLiteral("close"), QStringLiteral("ghostIconBtn"), 14, m_card);
    close->setToolTip(QStringLiteral("关闭悬浮播放器"));
    layout->addWidget(close);

    auto &engine = PlayerEngine::instance();
    connect(prev, &QPushButton::clicked, &engine, &PlayerEngine::previous);
    connect(next, &QPushButton::clicked, &engine, &PlayerEngine::next);
    connect(m_playButton, &QPushButton::clicked, &engine, &PlayerEngine::toggle);
    connect(close, &QPushButton::clicked, this, [this]() {
        AppSettings::instance().setMiniPlayerEnabled(false);
        hide();
    });
}

void MiniPlayer::updateTrack(const Song &song)
{
    if (!song.isValid()) {
        m_title->setText(QStringLiteral("未在播放"));
        m_artist->setText(QStringLiteral("Heson"));
        m_cover->clear();
        return;
    }

    m_title->setText(song.title);
    m_artist->setText(song.artist.isEmpty() ? song.album : song.artist);
    m_cover->clear();

    if (song.coverArt.isEmpty()) return;
    QPointer<QLabel> cover = m_cover;
    Ui::ImageCache::instance().load(ApiService::instance().coverUrl(song.coverArt, 96),
                                    [cover](const QPixmap &pixmap) {
        if (!cover || pixmap.isNull()) return;
        cover->setPixmap(Ui::roundedPixmap(pixmap, 12, QSize(46, 46)));
    });
}

void MiniPlayer::updatePlayIcon(bool playing)
{
    m_playButton->setIcon(Icons::get(playing ? QStringLiteral("pause") : QStringLiteral("play"),
                                     Config::Color::onBrand(), 14));
}

void MiniPlayer::showAtCorner()
{
    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        const QRect rect = screen->availableGeometry();
        move(rect.right() - width() - 26, rect.bottom() - height() - 26);
    }
    show();
    raise();
}

void MiniPlayer::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
        m_dragging = true;

        if (windowHandle()) windowHandle()->startSystemMove();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void MiniPlayer::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && event->buttons().testFlag(Qt::LeftButton)) {
        // startSystemMove 已经接管时不会再收到 move 事件；这里作为普通窗口的兜底
        move(event->globalPosition().toPoint() - m_dragOffset);
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}
