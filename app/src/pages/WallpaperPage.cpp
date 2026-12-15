#include "pages/WallpaperPage.h"

#include "config.h"
#include "core/AppSettings.h"
#include "core/NetClient.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QButtonGroup>
#include <QColor>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QShowEvent>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

QString modeTitle(const QString &mode)
{
    if (mode == QLatin1String("image")) return QStringLiteral("静态图片");
    if (mode == QLatin1String("video")) return QStringLiteral("动态视频");
    if (mode == QLatin1String("color")) return QStringLiteral("纯色背景");
    return QStringLiteral("默认背景");
}

QUrl thumbUrl(const QString &src)
{
    return Config::apiUrl(QStringLiteral("/api/wallpaper/thumb?src=%1&size=520")
                              .arg(QString::fromUtf8(QUrl::toPercentEncoding(src))));
}

} // namespace

WallpaperPage::WallpaperPage(QWidget *parent)
    : QWidget(parent)
{
    buildUi();
    refresh();
}

void WallpaperPage::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto *page = new Ui::PageContainer(true, 760, 980, this);
    rootLayout->addWidget(page);

    auto *content = page->contentWidget();
    auto *layout = page->contentLayout();
    layout->setContentsMargins(0, 18, 0, 18);
    layout->setSpacing(8);

    layout->addWidget(Ui::label(QStringLiteral("HESON / WALLPAPER"), QStringLiteral("pageOverline"),
                                content));
    layout->addWidget(Ui::label(QStringLiteral("壁纸切换"), QStringLiteral("pageTitle"), content));
    layout->addWidget(Ui::label(QStringLiteral("壁纸来自站点列表，保存后与网页 /wallpaper/ 使用同一份配置。"),
                                QStringLiteral("muted"), content));

    auto *tabRow = new QHBoxLayout();
    tabRow->setSpacing(6);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    const QStringList labels = {QStringLiteral("默认背景"), QStringLiteral("静态图片"),
                                QStringLiteral("动态视频"), QStringLiteral("纯色背景")};
    for (int i = 0; i < 4; ++i) {
        m_tabs[i] = new QPushButton(labels.at(i), content);
        m_tabs[i]->setObjectName(QStringLiteral("gameTab"));
        m_tabs[i]->setCheckable(true);
        m_tabs[i]->setCursor(Qt::PointingHandCursor);
        m_tabs[i]->setFocusPolicy(Qt::NoFocus);
        group->addButton(m_tabs[i], i);
        tabRow->addWidget(m_tabs[i]);
    }
    m_tabs[0]->setChecked(true);
    tabRow->addStretch(1);
    layout->addLayout(tabRow);

    m_stack = new QStackedWidget(content);
    m_stack->addWidget(buildDefaultPage());
    m_stack->addWidget(buildImagePage());
    m_stack->addWidget(buildVideoPage());
    m_stack->addWidget(buildColorPage());
    layout->addWidget(m_stack);

    auto *footer = new QHBoxLayout();
    footer->setSpacing(10);
    m_status = Ui::label(QString(), QStringLiteral("muted"), content);
    m_status->setWordWrap(true);
    footer->addWidget(m_status, 1);
    m_saveButton = Ui::button(QStringLiteral("保存并同步"), QStringLiteral("brandBtn"), QString(),
                              Config::Color::onBrand(), content);
    m_saveButton->setMinimumHeight(34);
    footer->addWidget(m_saveButton);
    layout->addLayout(footer);
    layout->addStretch(1);

    connect(group, &QButtonGroup::idClicked, this, [this](int id) {
        showMode(QStringList{QStringLiteral("default"), QStringLiteral("image"),
                             QStringLiteral("video"), QStringLiteral("color")}
                     .value(id));
    });
    connect(m_saveButton, &QPushButton::clicked, this, &WallpaperPage::save);
}

QWidget *WallpaperPage::buildDefaultPage()
{
    auto *panel = new QWidget;
    auto *card = Ui::card(panel);
    auto *outer = new QVBoxLayout(panel);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(14);

    auto *preview = new QFrame(card);
    preview->setObjectName(QStringLiteral("defaultPreview"));
    preview->setAttribute(Qt::WA_StyledBackground, true);
    preview->setMinimumHeight(280);
    auto *previewLayout = new QVBoxLayout(preview);
    previewLayout->setContentsMargins(24, 24, 24, 24);
    previewLayout->setSpacing(10);
    previewLayout->addStretch(1);

    auto *icon = new QLabel(preview);
    icon->setPixmap(Icons::get(QStringLiteral("image"), Config::Color::brand(), 40).pixmap(40, 40));
    icon->setAlignment(Qt::AlignCenter);
    icon->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    previewLayout->addWidget(icon);

    auto *title = Ui::label(QStringLiteral("内置渐变背景"), QStringLiteral("cardTitle"), preview);
    title->setAlignment(Qt::AlignCenter);
    title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    previewLayout->addWidget(title);

    auto *hint = Ui::label(QStringLiteral("不加载任何图片或视频，适合网络较慢时使用。"),
                           QStringLiteral("muted"), preview);
    hint->setAlignment(Qt::AlignCenter);
    hint->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    previewLayout->addWidget(hint);

    auto *apply = Ui::button(QStringLiteral("应用默认背景"), QStringLiteral("brandBtn"), QString(),
                             Config::Color::onBrand(), preview);
    apply->setMinimumHeight(34);
    connect(apply, &QPushButton::clicked, this, [this]() {
        select(QStringLiteral("default"), QString(), QString(), true);
        m_tabs[0]->setChecked(true);
        m_stack->setCurrentIndex(0);
    });
    previewLayout->addWidget(apply, 0, Qt::AlignHCenter);
    previewLayout->addStretch(1);

    layout->addWidget(preview);
    return panel;
}

QWidget *WallpaperPage::buildImagePage()
{
    auto *panel = new QWidget;
    auto *card = Ui::card(panel);
    auto *outer = new QVBoxLayout(panel);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);
    auto *header = new QHBoxLayout();
    header->addWidget(Ui::label(QStringLiteral("站点图片"), QStringLiteral("cardTitle"), card));
    header->addStretch(1);
    m_imageStatus = Ui::label(QStringLiteral("加载中…"), QStringLiteral("smallMuted"), card);
    header->addWidget(m_imageStatus);
    layout->addLayout(header);

    m_imageGrid = new QGridLayout();
    m_imageGrid->setHorizontalSpacing(12);
    m_imageGrid->setVerticalSpacing(12);
    for (int column = 0; column < 4; ++column) m_imageGrid->setColumnStretch(column, 1);
    m_imageGrid->setAlignment(Qt::AlignTop);
    layout->addLayout(m_imageGrid);
    layout->addStretch(1);
    return panel;
}

QWidget *WallpaperPage::buildVideoPage()
{
    auto *panel = new QWidget;
    auto *card = Ui::card(panel);
    auto *outer = new QVBoxLayout(panel);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);
    auto *header = new QHBoxLayout();
    header->addWidget(Ui::label(QStringLiteral("站点视频"), QStringLiteral("cardTitle"), card));
    header->addStretch(1);
    m_videoStatus = Ui::label(QStringLiteral("加载中…"), QStringLiteral("smallMuted"), card);
    header->addWidget(m_videoStatus);
    layout->addLayout(header);
    layout->addWidget(Ui::label(QStringLiteral("客户端内直接播放站点视频壁纸，保存后与网页共用同一份配置。"),
                                QStringLiteral("smallMuted"), card));

    m_videoGrid = new QGridLayout();
    m_videoGrid->setHorizontalSpacing(12);
    m_videoGrid->setVerticalSpacing(12);
    for (int column = 0; column < 4; ++column) m_videoGrid->setColumnStretch(column, 1);
    m_videoGrid->setAlignment(Qt::AlignTop);
    layout->addLayout(m_videoGrid);
    layout->addStretch(1);
    return panel;
}

QWidget *WallpaperPage::buildColorPage()
{
    auto *panel = new QWidget;
    auto *card = Ui::card(panel);
    auto *outer = new QVBoxLayout(panel);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(12);
    layout->addWidget(Ui::label(QStringLiteral("纯色背景"), QStringLiteral("cardTitle"), card));

    auto *swatches = new QHBoxLayout();
    swatches->setSpacing(8);
    const QStringList colors = {QStringLiteral("#0b1220"), QStringLiteral("#141b24"),
                                QStringLiteral("#1b2a33"), QStringLiteral("#2a1f2b"),
                                QStringLiteral("#f2efe8"), QStringLiteral("#5ec8d8")};
    for (const QString &color : colors) {
        auto *swatch = new QPushButton(card);
        swatch->setObjectName(QStringLiteral("colorSwatch"));
        swatch->setFixedSize(34, 34);
        swatch->setCursor(Qt::PointingHandCursor);
        swatch->setStyleSheet(QStringLiteral("background:%1;").arg(color));
        connect(swatch, &QPushButton::clicked, this, [this, color]() {
            m_colorEdit->setText(color);
            select(QStringLiteral("color"), QString(), color, true);
            m_tabs[3]->setChecked(true);
            m_stack->setCurrentIndex(3);
        });
        swatches->addWidget(swatch);
    }
    swatches->addStretch(1);
    layout->addLayout(swatches);

    auto *row = new QHBoxLayout();
    row->setSpacing(10);
    row->addWidget(Ui::label(QStringLiteral("颜色值"), QStringLiteral("fieldLabel"), card));
    m_colorEdit = new QLineEdit(AppSettings::instance().wallpaperColor(), card);
    m_colorEdit->setObjectName(QStringLiteral("field"));
    m_colorEdit->setPlaceholderText(QStringLiteral("#0b1220"));
    m_colorEdit->setMaxLength(7);
    row->addWidget(m_colorEdit, 1);
    layout->addLayout(row);

    connect(m_colorEdit, &QLineEdit::editingFinished, this, [this]() {
        const QString color = m_colorEdit->text().trimmed();
        if (QColor(color).isValid()) {
            select(QStringLiteral("color"), QString(), color, true);
            m_tabs[3]->setChecked(true);
            m_stack->setCurrentIndex(3);
        } else {
            setStatus(QStringLiteral("颜色格式应为 #rrggbb"), true);
        }
    });
    return panel;
}

void WallpaperPage::loadLists()
{
    if (m_loaded) return;
    m_loaded = true;

    NetClient::instance().getRaw(Config::siteUrl(QStringLiteral("/images/list.json")),
                                 [this](const QByteArray &body, const QString &error, int) {
        if (!error.isEmpty()) {
            m_imageStatus->setText(QStringLiteral("图片列表加载失败"));
            return;
        }
        const QJsonArray array = QJsonDocument::fromJson(body).array();
        m_imageStatus->setText(QStringLiteral("共 %1 张").arg(array.size()));
        int index = 0;
        for (const QJsonValue &value : array) {
            const QString name = value.toString();
            if (name.isEmpty()) continue;
            const QString src = name.startsWith(QLatin1Char('/')) ? name
                                                                 : QStringLiteral("/images/") + name;
            auto *tile = new QToolButton(this);
            tile->setObjectName(QStringLiteral("wallpaperTile"));
            tile->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            tile->setIconSize(QSize(172, 96));
            tile->setMinimumWidth(164);
            tile->setFixedHeight(128);
            tile->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            tile->setText(name.section(QLatin1Char('/'), -1));
            tile->setToolTip(src);
            tile->setCheckable(true);
            tile->setCursor(Qt::PointingHandCursor);
            tile->setProperty("mode", QStringLiteral("image"));
            tile->setProperty("src", src);
            m_tiles.append(tile);

            Ui::ImageCache::instance().load(thumbUrl(src), [tile](const QPixmap &pixmap) {
                if (!pixmap.isNull()) tile->setIcon(QIcon(pixmap));
            });
            connect(tile, &QToolButton::clicked, this, [this, src]() {
                select(QStringLiteral("image"), src, QString(), true);
                updateSelectionButtons();
            });
            m_imageGrid->addWidget(tile, index / 4, index % 4);
            ++index;
        }
        updateSelectionButtons();
    });

    NetClient::instance().getRaw(Config::siteUrl(QStringLiteral("/videos/list.json")),
                                 [this](const QByteArray &body, const QString &error, int) {
        if (!error.isEmpty()) {
            m_videoStatus->setText(QStringLiteral("视频列表加载失败"));
            return;
        }
        const QJsonArray array = QJsonDocument::fromJson(body).array();
        m_videoStatus->setText(QStringLiteral("共 %1 个").arg(array.size()));
        int index = 0;
        for (const QJsonValue &value : array) {
            const QString name = value.toString();
            if (name.isEmpty()) continue;
            const QString src = name.startsWith(QLatin1Char('/')) ? name
                                                                 : QStringLiteral("/videos/") + name;
            auto *tile = new QToolButton(this);
            tile->setObjectName(QStringLiteral("wallpaperTile"));
            tile->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
            tile->setIconSize(QSize(172, 96));
            tile->setMinimumWidth(164);
            tile->setFixedHeight(128);
            tile->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            tile->setText(name.section(QLatin1Char('/'), -1));
            tile->setToolTip(src);
            tile->setCheckable(true);
            tile->setCursor(Qt::PointingHandCursor);
            tile->setProperty("mode", QStringLiteral("video"));
            tile->setProperty("src", src);
            m_tiles.append(tile);

            Ui::ImageCache::instance().load(thumbUrl(src), [tile](const QPixmap &pixmap) {
                if (!pixmap.isNull()) tile->setIcon(QIcon(pixmap));
            });
            connect(tile, &QToolButton::clicked, this, [this, src]() {
                select(QStringLiteral("video"), src, QString(), true);
                updateSelectionButtons();
            });
            m_videoGrid->addWidget(tile, index / 4, index % 4);
            ++index;
        }
        updateSelectionButtons();
    });
}

void WallpaperPage::showMode(const QString &mode)
{
    if (mode.isEmpty()) return;
    m_stack->setCurrentIndex(mode == QLatin1String("image") ? 1
                            : mode == QLatin1String("video") ? 2
                            : mode == QLatin1String("color") ? 3
                            : 0);
    loadLists();
    setStatus(QStringLiteral("当前：%1").arg(modeTitle(m_mode)));
}

void WallpaperPage::select(const QString &mode, const QString &src, const QString &color,
                           bool preview)
{
    m_mode = mode;
    m_src = src;
    if (!color.isEmpty()) m_color = color;

    AppSettings::instance().setWallpaperConfig(mode, src, m_color);
    if (preview) emit previewChanged();
    setStatus(QStringLiteral("预览：%1，点击「保存并同步」写到账号").arg(modeTitle(mode)));
    updateSelectionButtons();
}

void WallpaperPage::updateSelectionButtons()
{
    for (QToolButton *tile : m_tiles) {
        const bool match = tile->property("mode").toString() == m_mode
            && tile->property("src").toString() == m_src;
        tile->setChecked(match);
    }
}

void WallpaperPage::save()
{
    select(m_mode, m_src, m_color, false);
    emit previewChanged();
    emit saveRequested();
    setStatus(QStringLiteral("已保存，正在同步到账号…"));
}

void WallpaperPage::refresh()
{
    m_mode = AppSettings::instance().wallpaperMode();
    m_src = AppSettings::instance().wallpaperSrc();
    m_color = AppSettings::instance().wallpaperColor();
    if (m_colorEdit) m_colorEdit->setText(m_color);

    m_tabs[0]->setChecked(m_mode == QLatin1String("default"));
    m_tabs[1]->setChecked(m_mode == QLatin1String("image"));
    m_tabs[2]->setChecked(m_mode == QLatin1String("video"));
    m_tabs[3]->setChecked(m_mode == QLatin1String("color"));
    m_stack->setCurrentIndex(m_mode == QLatin1String("image") ? 1
                            : m_mode == QLatin1String("video") ? 2
                            : m_mode == QLatin1String("color") ? 3
                            : 0);
    updateSelectionButtons();
    setStatus(QStringLiteral("当前：%1").arg(modeTitle(m_mode)));
}

void WallpaperPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    loadLists();
    refresh();
}

void WallpaperPage::setStatus(const QString &text, bool error)
{
    m_status->setStyleSheet(error ? QStringLiteral("color:%1").arg(Config::Color::danger().name())
                                  : QString());
    m_status->setText(text);
}
