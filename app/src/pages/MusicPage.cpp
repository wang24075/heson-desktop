#include "pages/MusicPage.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/PlayerEngine.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScrollBar>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVBoxLayout>

namespace {

enum SongRole {
    IdRole = Qt::UserRole,
    SubtitleRole,
    DurationRole,
    CoverIdRole,
    CoverPixmapRole,
    CoverRequestedRole,
    ActiveRole,
};

constexpr int kPageSize = 100;
constexpr int kRowHeight = 56;

class SongDelegate : public QStyledItemDelegate
{
public:
    explicit SongDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &) const override
    {
        return QSize(option.rect.width(), kRowHeight);
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);

        const QRect row = option.rect.adjusted(4, 2, -4, -2);
        const bool active = index.data(ActiveRole).toBool();
        const bool hovered = option.state.testFlag(QStyle::State_MouseOver);

        if (active) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(94, 200, 216, 30));
            painter->drawRoundedRect(row, 12, 12);
            painter->setBrush(Config::Color::brand());
            painter->drawRoundedRect(QRectF(row.left() + 5, row.center().y() - 9, 3, 18), 1.5, 1.5);
        } else if (hovered) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(255, 255, 255, 15));
            painter->drawRoundedRect(row, 12, 12);
        }

        const QRect coverRect(row.left() + 16, row.center().y() - 20, 40, 40);
        const QPixmap cover = index.data(CoverPixmapRole).value<QPixmap>();
        if (!cover.isNull()) {
            painter->drawPixmap(coverRect, cover);
        } else {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(255, 255, 255, 18));
            painter->drawRoundedRect(coverRect, 8, 8);

            QFont noteFont = option.font;
            noteFont.setPixelSize(16);
            painter->setFont(noteFont);
            painter->setPen(QColor(236, 241, 245, 130));
            painter->drawText(coverRect, Qt::AlignCenter, QStringLiteral("♪"));
        }

        const int textLeft = coverRect.right() + 12;
        const int textRight = row.right() - 72;

        QFont titleFont = option.font;
        titleFont.setPixelSize(13);
        titleFont.setWeight(active ? QFont::DemiBold : QFont::Normal);
        painter->setFont(titleFont);
        painter->setPen(active ? Config::Color::brand() : Config::Color::text());

        const QFontMetrics titleMetrics(titleFont);
        const QRect titleRect(textLeft, row.center().y() - 18, qMax(0, textRight - textLeft), 18);
        painter->drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter,
                          titleMetrics.elidedText(index.data(Qt::DisplayRole).toString(),
                                                  Qt::ElideRight, titleRect.width()));

        QFont subFont = option.font;
        subFont.setPixelSize(11);
        painter->setFont(subFont);
        painter->setPen(QColor(236, 241, 245, 150));
        const QFontMetrics subMetrics(subFont);
        const QRect subRect(textLeft, row.center().y() + 1, qMax(0, textRight - textLeft), 16);
        painter->drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter,
                          subMetrics.elidedText(index.data(SubtitleRole).toString(),
                                                Qt::ElideRight, subRect.width()));

        const QRect durationRect(row.right() - 64, row.center().y() - 8, 52, 16);
        painter->drawText(durationRect, Qt::AlignRight | Qt::AlignVCenter,
                          index.data(DurationRole).toString());

        painter->restore();
    }
};

} // namespace

MusicPage::MusicPage(QWidget *parent)
    : QWidget(parent)
{
    buildUi();
}

void MusicPage::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto *page = new Ui::PageContainer(false, 620, 980, this);
    rootLayout->addWidget(page);

    auto *content = page->contentWidget();
    auto *layout = page->contentLayout();
    layout->setContentsMargins(0, 24, 0, 18);
    layout->setSpacing(12);

    layout->addWidget(Ui::label(QStringLiteral("HESON / MUSIC"), QStringLiteral("pageOverline"), content));
    layout->addWidget(Ui::label(QStringLiteral("音乐库"), QStringLiteral("pageTitle"), content));
    layout->addSpacing(4);

    // -------- 搜索 --------
    auto *searchBar = Ui::glassPanel(QStringLiteral("searchBar"), 23, content);
    auto *searchLayout = new QHBoxLayout(searchBar);
    searchLayout->setContentsMargins(14, 4, 10, 4);
    searchLayout->setSpacing(8);

    auto *searchIcon = new QLabel(searchBar);
    searchIcon->setPixmap(Icons::get(QStringLiteral("search"), Config::Color::textMuted(), 16).pixmap(16, 16));
    searchIcon->setFixedSize(18, 18);
    searchIcon->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    searchLayout->addWidget(searchIcon);

    m_search = new QLineEdit(searchBar);
    m_search->setObjectName(QStringLiteral("searchInput"));
    m_search->setPlaceholderText(QStringLiteral("搜索歌名 / 艺术家 / 专辑"));
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumHeight(34);
    searchLayout->addWidget(m_search, 1);
    layout->addWidget(searchBar);

    m_count = Ui::label(QString(), QStringLiteral("countLabel"), content);
    layout->addWidget(m_count);

    // -------- 状态卡（加载 / 失败 / 空） --------
    m_statusCard = new QFrame(content);
    m_statusCard->setObjectName(QStringLiteral("statusCard"));
    m_statusCard->setAttribute(Qt::WA_StyledBackground, true);
    auto *statusLayout = new QVBoxLayout(m_statusCard);
    statusLayout->setContentsMargins(20, 18, 20, 18);
    statusLayout->setSpacing(10);

    m_spinner = new Ui::Spinner(26, m_statusCard);
    statusLayout->addWidget(m_spinner, 0, Qt::AlignHCenter);

    m_statusText = Ui::label(QString(), QStringLiteral("statusText"), m_statusCard);
    m_statusText->setAlignment(Qt::AlignCenter);
    m_statusText->setWordWrap(true);
    statusLayout->addWidget(m_statusText);

    auto *statusButtons = new QHBoxLayout();
    statusButtons->setSpacing(10);
    statusButtons->addStretch(1);
    m_retryButton = Ui::button(QStringLiteral("重试"), QStringLiteral("glassBtn"), QStringLiteral("refresh"),
                               Config::Color::text(), m_statusCard);
    m_loginButton = Ui::button(QStringLiteral("去登录"), QStringLiteral("brandBtn"), QString(), QColor(),
                               m_statusCard);
    statusButtons->addWidget(m_retryButton);
    statusButtons->addWidget(m_loginButton);
    statusButtons->addStretch(1);
    statusLayout->addLayout(statusButtons);

    m_statusCard->hide();
    layout->addWidget(m_statusCard);

    // -------- 歌曲列表 --------
    m_list = new QListWidget(content);
    m_list->setObjectName(QStringLiteral("songList"));
    m_list->setItemDelegate(new SongDelegate(m_list));
    m_list->setSelectionMode(QAbstractItemView::NoSelection);
    m_list->setFocusPolicy(Qt::NoFocus);
    m_list->setMouseTracking(true);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setSpacing(0);
    layout->addWidget(m_list, 1);

    m_moreButton = Ui::button(QStringLiteral("加载更多"), QStringLiteral("glassBtn"), QString(), QColor(), content);
    auto *moreRow = new QHBoxLayout();
    moreRow->addStretch(1);
    moreRow->addWidget(m_moreButton);
    moreRow->addStretch(1);
    layout->addLayout(moreRow);
    m_moreButton->hide();

    // -------- 信号 --------
    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(350);
    connect(m_debounce, &QTimer::timeout, this, &MusicPage::reload);
    connect(m_search, &QLineEdit::textChanged, this, &MusicPage::scheduleSearch);
    connect(m_retryButton, &QPushButton::clicked, this, &MusicPage::retry);
    connect(m_loginButton, &QPushButton::clicked, this, [this]() { emit loginRequested(); });
    connect(m_moreButton, &QPushButton::clicked, this, [this]() {
        if (!m_loading) requestPage(m_songs.size());
    });
    connect(m_list, &QListWidget::itemClicked, this, [this](QListWidgetItem *item) {
        playRow(m_list->row(item));
    });
    connect(m_list->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
        loadVisibleCovers();
    });
    connect(m_list->verticalScrollBar(), &QScrollBar::rangeChanged, this, [this](int, int) {
        loadVisibleCovers();
    });

    auto &engine = PlayerEngine::instance();
    connect(&engine, &PlayerEngine::trackChanged, this, [this](const Song &) { updateActiveRow(); });
    connect(&engine, &PlayerEngine::playingChanged, this, [this](bool) {
        if (m_list) m_list->viewport()->update();
    });
}

void MusicPage::ensureLoaded()
{
    if (!ApiService::instance().musicReady()) {
        setStatus(QStringLiteral("请先登录后再使用音乐库"), false, false, false);
        m_loginButton->setVisible(true);
        m_loaded = false;
        return;
    }
    m_loginButton->hide();
    if (!m_loaded && !m_loading) reload();
}

void MusicPage::retry()
{
    if (!ApiService::instance().musicReady()) {
        emit loginRequested();
        return;
    }
    reload();
}

void MusicPage::scheduleSearch()
{
    m_debounce->start();
}

void MusicPage::reload()
{
    if (!ApiService::instance().musicReady()) {
        setStatus(QStringLiteral("请先登录后再使用音乐库"), false, false, false);
        m_loginButton->setVisible(true);
        return;
    }

    m_loginButton->hide();
    ++m_sequence;
    m_query = m_search->text().trimmed();
    m_searchMode = !m_query.isEmpty();
    m_moreButton->hide();
    requestPage(0);
}

void MusicPage::requestPage(int offset)
{
    const int sequence = m_sequence;
    const QString query = m_query;
    m_loading = true;
    setStatus(QStringLiteral("正在加载…"), false, false, true);
    m_moreButton->hide();

    QPointer<MusicPage> self(this);
    ApiService::instance().musicSearch(query, offset, kPageSize,
                                       [self, sequence, offset](const QVector<Song> &songs, bool hasMore,
                                                                const QString &error) {
        if (!self || sequence != self->m_sequence) return;
        self->m_loading = false;

        if (!error.isEmpty()) {
            self->setStatus(QStringLiteral("加载失败：%1").arg(error), true, true, false);
            self->m_moreButton->hide();
            return;
        }

        if (offset == 0) self->m_songs = songs;
        else self->m_songs += songs;

        self->m_hasMore = hasMore && !self->m_searchMode;
        self->m_loaded = true;

        self->m_list->clear();
        for (const Song &song : self->m_songs) {
            auto *item = new QListWidgetItem(self->m_list);
            item->setData(Qt::DisplayRole, song.title);
            item->setData(SubtitleRole, song.subtitle());
            item->setData(DurationRole, Ui::formatDuration(song.duration));
            item->setData(IdRole, song.id);
            item->setData(CoverIdRole, song.coverArt);
            item->setData(CoverRequestedRole, false);
            item->setData(ActiveRole, false);
            item->setSizeHint(QSize(0, kRowHeight));
        }

        if (self->m_songs.isEmpty()) {
            self->setStatus(self->m_searchMode ? QStringLiteral("没有找到相关歌曲")
                                               : QStringLiteral("曲库为空"),
                            false, false, false);
        } else {
            self->hideStatus();
        }

        self->m_count->setText(self->m_searchMode
                                   ? QStringLiteral("搜索到 %1 首").arg(self->m_songs.size())
                                   : QStringLiteral("共 %1 首（曲库）").arg(self->m_songs.size()));
        self->m_moreButton->setVisible(self->m_hasMore && !self->m_songs.isEmpty());
        self->m_list->scrollToTop();

        self->updateActiveRow();
        QTimer::singleShot(0, self, [self]() {
            if (self) self->loadVisibleCovers();
        });
    });
}

void MusicPage::setStatus(const QString &text, bool error, bool showRetry, bool showSpinner)
{
    m_statusCard->show();
    m_statusText->setText(text);
    m_statusText->setProperty("error", error);
    m_statusText->style()->unpolish(m_statusText);
    m_statusText->style()->polish(m_statusText);

    m_spinner->setVisible(showSpinner);
    m_retryButton->setVisible(showRetry);
    m_loginButton->setVisible(!ApiService::instance().musicReady());
}

void MusicPage::hideStatus()
{
    m_statusCard->hide();
}

void MusicPage::loadVisibleCovers()
{
    if (!m_list || m_list->count() == 0) return;

    const QRect viewport = m_list->viewport()->rect();
    int first = m_list->indexAt(viewport.topLeft()).row();
    int last = m_list->indexAt(viewport.bottomLeft()).row();
    if (first < 0) first = 0;
    if (last < 0) last = m_list->count() - 1;
    if (last - first > 40) last = first + 40;

    for (int row = first; row <= last && row < m_list->count(); ++row) {
        QListWidgetItem *item = m_list->item(row);
        if (!item) continue;

        const QString coverId = item->data(CoverIdRole).toString();
        if (coverId.isEmpty()) continue;
        if (item->data(CoverRequestedRole).toBool()) continue;
        item->setData(CoverRequestedRole, true);

        QPointer<MusicPage> self(this);
        Ui::ImageCache::instance().load(ApiService::instance().coverUrl(coverId, 96),
                                        [self, coverId](const QPixmap &pixmap) {
            if (!self || pixmap.isNull() || !self->m_list) return;
            const QPixmap rounded = Ui::roundedPixmap(pixmap, 8, QSize(40, 40));
            for (int i = 0; i < self->m_list->count(); ++i) {
                QListWidgetItem *target = self->m_list->item(i);
                if (target && target->data(CoverIdRole).toString() == coverId) {
                    target->setData(CoverPixmapRole, rounded);
                    break;
                }
            }
            self->m_list->viewport()->update();
        });
    }
}

void MusicPage::playRow(int row)
{
    if (row < 0 || row >= m_songs.size()) return;

    if (!ApiService::instance().musicReady()) {
        emit loginRequested();
        return;
    }

    auto &engine = PlayerEngine::instance();
    if (engine.currentSong().id == m_songs.at(row).id) {
        engine.toggle();
        return;
    }
    engine.setQueue(m_songs, row);
}

void MusicPage::updateActiveRow()
{
    if (!m_list) return;
    const QString activeId = PlayerEngine::instance().currentSong().id;
    for (int i = 0; i < m_list->count(); ++i) {
        QListWidgetItem *item = m_list->item(i);
        if (item) item->setData(ActiveRole, item->data(IdRole).toString() == activeId);
    }
    m_list->viewport()->update();
}
