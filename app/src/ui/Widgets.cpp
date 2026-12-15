#include "ui/Widgets.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/AppSettings.h"
#include "ui/Icons.h"

#include <QApplication>
#include <QEvent>
#include <QFile>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

namespace Ui {

QPixmap &Backdrop::wallpaper()
{
    static QPixmap pixmap;
    return pixmap;
}

QPixmap &Backdrop::blurred()
{
    static QPixmap pixmap;
    return pixmap;
}

QRect &Backdrop::body()
{
    static QRect rect;
    return rect;
}

PageContainer::PageContainer(bool scrollable, int minWidth, int maxWidth, QWidget *parent)
    : QWidget(parent)
    , m_scrollable(scrollable)
    , m_minWidth(minWidth)
    , m_maxWidth(maxWidth)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    if (m_scrollable) {
        m_scroll = new QScrollArea(this);
        m_scroll->setWidgetResizable(true);
        m_scroll->setFrameShape(QFrame::NoFrame);
        m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        outer->addWidget(m_scroll);

        auto *holder = new QWidget();
        auto *holderLayout = new QVBoxLayout(holder);
        holderLayout->setContentsMargins(0, 0, 0, 0);
        holderLayout->setSpacing(0);

        m_content = new QWidget(holder);
        m_content->setFixedWidth(m_maxWidth);
        holderLayout->addWidget(m_content, 0, Qt::AlignHCenter | Qt::AlignTop);
        m_scroll->setWidget(holder);
        m_scroll->viewport()->installEventFilter(this);
    } else {
        m_content = new QWidget(this);
        m_content->setFixedWidth(m_maxWidth);
        outer->addWidget(m_content, 1, Qt::AlignHCenter);
    }

    m_contentLayout = new QVBoxLayout(m_content);
    m_contentLayout->setContentsMargins(0, 0, 0, 0);
    m_contentLayout->setSpacing(0);
}

void PageContainer::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const int available = m_scrollable && m_scroll ? m_scroll->viewport()->width() : width();
    applyWidth(available);
}

bool PageContainer::eventFilter(QObject *watched, QEvent *event)
{
    if (m_scroll && watched == m_scroll->viewport() && event->type() == QEvent::Resize)
        applyWidth(m_scroll->viewport()->width());
    return QWidget::eventFilter(watched, event);
}

void PageContainer::applyWidth(int availableWidth)
{
    const int usable = availableWidth - 48;
    int target = qBound(m_minWidth, usable, m_maxWidth);
    if (usable < m_minWidth) target = qMax(200, usable);
    if (m_content && m_content->width() != target) m_content->setFixedWidth(target);
}

namespace {

/** 底图版本号：每次重建模糊底图时 +1，用于让控件的玻璃缓存失效 */
int s_backdropSerial = 0;

} // namespace

void notifyBackdropChanged()
{
    ++s_backdropSerial;
}

void paintGlass(QWidget *widget, qreal radius, int tint, int border)
{
    if (!widget) return;

    // 模糊度为 0 时就是「不加滤镜」：卡片保持透明，直接透出下面的壁纸/视频，
    // 既不重采样也不会发虚；模糊度 > 0 才叠模糊底图
    const QPixmap &blurred = Backdrop::blurred();
    const int blurValue = AppSettings::instance().cardBlur();
    const bool canBlur = !blurred.isNull() && blurValue > 0;

    const qreal dpr = widget->devicePixelRatioF();
    const QPoint position = widget->mapTo(widget->window(), QPoint(0, 0));
    const bool hover = widget->underMouse();

    // 玻璃效果先渲染成一张小图缓存：位置/尺寸/悬停/底图版本都不变时直接贴图，
    // 视频播放或悬停动画期间不再重复做裁切 + 圆角 + 描边
    const QString cacheKey = QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8")
                                 .arg(s_backdropSerial)
                                 .arg(position.x())
                                 .arg(position.y())
                                 .arg(widget->width())
                                 .arg(widget->height())
                                 .arg(blurValue)
                                 .arg(hover ? 1 : 0)
                                 .arg(canBlur ? 1 : 0);

    if (widget->property("glassCacheKey").toString() == cacheKey) {
        const QPixmap cachedPixmap = widget->property("glassCachePixmap").value<QPixmap>();
        if (!cachedPixmap.isNull()) {
            QPainter painter(widget);
            painter.drawPixmap(0, 0, cachedPixmap);
            return;
        }
    }

    QPixmap pixmap(QSize(qMax(1, qRound(widget->width() * dpr)),
                         qMax(1, qRound(widget->height() * dpr))));
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);

    {
        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::Antialiasing, true);
        const QRectF area(0, 0, widget->width(), widget->height());

        if (canBlur) {
            // 圆角裁剪在离屏图上完成：缓存贴图时不再做 clip / 圆角计算
            QPainterPath clip;
            clip.addRoundedRect(area, radius, radius);
            painter.save();
            painter.setClipPath(clip);

            // 底图未覆盖到的边缘先铺深色底，避免出现透明缺口
            painter.fillRect(area, QColor(18, 26, 32));

            // 底图是物理像素尺寸，源矩形按 DPR 换算，保证与设备像素 1:1 直接拷贝
            const QPoint offset = position - Backdrop::body().topLeft();
            const QRect source(qRound(offset.x() * dpr), qRound(offset.y() * dpr),
                               qRound(widget->width() * dpr), qRound(widget->height() * dpr));
            const QRect available = source.intersected(QRect(QPoint(0, 0), blurred.size()));
            if (!available.isEmpty()) {
                const QRect target(available.topLeft() - source.topLeft(), available.size());
                const QRectF targetLogical(target.x() / dpr, target.y() / dpr,
                                           target.width() / dpr, target.height() / dpr);
                painter.drawPixmap(targetLogical, blurred, available);

                const int maskAlpha = int(AppSettings::instance().maskAlpha() / 100.0 * 255.0);
                if (maskAlpha > 0) painter.fillRect(area, QColor(0, 0, 0, maskAlpha));
            }
            painter.restore();
        }

        // 与网页 .glass 对齐：白色 3% 底 + 半透明边框
        painter.fillRect(area, QColor(255, 255, 255, tint));
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(255, 255, 255, border), 1));
        painter.drawRoundedRect(area.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    }

    QPainter painter(widget);
    painter.drawPixmap(0, 0, pixmap);

    widget->setProperty("glassCacheKey", cacheKey);
    widget->setProperty("glassCachePixmap", pixmap);
}

class GlassCard : public QFrame
{
public:
    using QFrame::QFrame;

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QFrame::paintEvent(event);
        paintGlass(this, 16, underMouse() ? 18 : 8, underMouse() ? 58 : 40);
    }
};

QFrame *card(QWidget *parent)
{
    auto *frame = new GlassCard(parent);
    frame->setObjectName(QStringLiteral("glassCard"));
    frame->setAttribute(Qt::WA_StyledBackground, true);
    return frame;
}

GlassPanel::GlassPanel(int radius, QWidget *parent)
    : QFrame(parent)
    , m_radius(radius)
{
    setAttribute(Qt::WA_StyledBackground, true);
}

void GlassPanel::paintEvent(QPaintEvent *event)
{
    QFrame::paintEvent(event);
    paintGlass(this, m_radius);
}

QFrame *glassPanel(const QString &objectName, int radius, QWidget *parent)
{
    auto *panel = new GlassPanel(radius, parent);
    panel->setObjectName(objectName);
    return panel;
}

GlassButton::GlassButton(int radius, QWidget *parent)
    : QPushButton(parent)
    , m_radius(radius)
{
    setAttribute(Qt::WA_Hover, true);
}

void GlassButton::paintEvent(QPaintEvent *event)
{
    // 先铺玻璃底，再交给控件自己画图标 / 文字（QSS 背景已设为透明）
    paintGlass(this, m_radius, underMouse() ? 18 : 8, underMouse() ? 58 : 40);
    QPushButton::paintEvent(event);
}

QPushButton *glassButton(const QString &objectName, int radius, QWidget *parent)
{
    auto *button = new GlassButton(radius, parent);
    button->setObjectName(objectName);
    return button;
}

QLabel *label(const QString &text, const QString &objectName, QWidget *parent)
{
    auto *item = new QLabel(text, parent);
    if (!objectName.isEmpty()) item->setObjectName(objectName);
    item->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    return item;
}

QPushButton *button(const QString &text, const QString &objectName, const QString &iconName,
                    const QColor &iconColor, QWidget *parent)
{
    auto *item = new QPushButton(text, parent);
    item->setObjectName(objectName);
    item->setCursor(Qt::PointingHandCursor);
    if (!iconName.isEmpty()) {
        item->setIcon(Icons::get(iconName, iconColor, 16));
        item->setIconSize(QSize(16, 16));
    }
    return item;
}

QPushButton *iconButton(const QString &iconName, const QString &objectName, int size, QWidget *parent)
{
    auto *item = new QPushButton(parent);
    item->setObjectName(objectName);
    item->setCursor(Qt::PointingHandCursor);
    item->setIcon(Icons::get(iconName, Config::Color::text(), size));
    item->setIconSize(QSize(size, size));
    item->setFixedSize(size + 18, size + 18);
    return item;
}

QWidget *sectionTitle(const QString &title, const QString &subtitle, QWidget *parent)
{
    auto *row = new QWidget(parent);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto *accent = new QFrame(row);
    accent->setObjectName(QStringLiteral("accentBar"));
    accent->setFixedSize(4, 20);
    accent->setAttribute(Qt::WA_StyledBackground, true);
    layout->addWidget(accent, 0, Qt::AlignVCenter);

    layout->addWidget(label(title, QStringLiteral("sectionTitle"), row), 0, Qt::AlignVCenter);
    if (!subtitle.isEmpty())
        layout->addWidget(label(subtitle, QStringLiteral("sectionSub"), row), 0, Qt::AlignVCenter);
    layout->addStretch(1);
    return row;
}

QPixmap roundedPixmap(const QPixmap &source, int radius, const QSize &target)
{
    if (source.isNull()) return QPixmap();

    QSize outSize = target.isValid() ? target : source.deviceIndependentSize().toSize();
    if (outSize.isEmpty()) outSize = QSize(48, 48);

    QPixmap scaled = source.scaled(outSize, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
    const int dx = qMax(0, (scaled.width() - outSize.width()) / 2);
    const int dy = qMax(0, (scaled.height() - outSize.height()) / 2);
    scaled = scaled.copy(dx, dy, outSize.width(), outSize.height());

    QPixmap output(outSize);
    output.fill(Qt::transparent);

    QPainter painter(&output);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath path;
    path.addRoundedRect(QRectF(QPointF(0, 0), QSizeF(outSize)), radius, radius);
    painter.setClipPath(path);
    painter.drawPixmap(0, 0, scaled);
    painter.end();
    return output;
}

QString formatDuration(int seconds)
{
    if (seconds <= 0) return QStringLiteral("--:--");
    return QStringLiteral("%1:%2")
        .arg(seconds / 60)
        .arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

QString formatTimestamp(qint64 milliseconds)
{
    const qint64 total = qMax<qint64>(0, milliseconds / 1000);
    return QStringLiteral("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QLatin1Char('0'));
}

// ---------------------------------------------------------------------------
// ImageCache
// ---------------------------------------------------------------------------

ImageCache &ImageCache::instance()
{
    static ImageCache cache;
    return cache;
}

ImageCache::ImageCache(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
}

void ImageCache::load(const QUrl &url, std::function<void(const QPixmap &)> callback)
{
    if (!url.isValid() || !callback) return;

    const QString key = url.toString();
    const auto hit = m_cache.constFind(key);
    if (hit != m_cache.constEnd()) {
        callback(hit.value());
        return;
    }

    m_waiters[key].push_back(std::move(callback));
    if (m_pending.contains(key)) return;
    m_pending.insert(key);

    QNetworkRequest request(url);
    request.setTransferTimeout(15000);
    QNetworkReply *reply = m_manager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, key]() {
        const QByteArray body = reply->readAll();
        QPixmap pixmap;
        if (reply->error() == QNetworkReply::NoError) pixmap.loadFromData(body);

        m_cache.insert(key, pixmap);
        m_pending.remove(key);

        const auto waiters = m_waiters.take(key);
        for (const auto &fn : waiters) fn(pixmap);

        reply->deleteLater();
    });
}

// ---------------------------------------------------------------------------
// Spinner
// ---------------------------------------------------------------------------

Spinner::Spinner(int size, QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(size, size);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);

    auto *timer = new QTimer(this);
    timer->setInterval(40);
    connect(timer, &QTimer::timeout, this, [this]() {
        m_angle = (m_angle + 14) % 360;
        update();
    });
    timer->start();
}

void Spinner::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF rect = QRectF(this->rect()).adjusted(5, 5, -5, -5);
    QPen trackPen(QColor(255, 255, 255, 36), 2.4);
    trackPen.setCapStyle(Qt::RoundCap);
    painter.setPen(trackPen);
    painter.drawArc(rect, 0, 360 * 16);

    QPen pen(Config::Color::brand(), 2.4);
    pen.setCapStyle(Qt::RoundCap);
    painter.setPen(pen);
    painter.drawArc(rect, -m_angle * 16, -270 * 16);
}

// ---------------------------------------------------------------------------
// AvatarView
// ---------------------------------------------------------------------------

AvatarView::AvatarView(int size, QWidget *parent)
    : QWidget(parent)
    , m_size(size)
{
    setFixedSize(size, size);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
}

void AvatarView::setUser(const User &user)
{
    if (!user.username.isEmpty()) m_initial = user.username.left(1).toUpper();
    setAvatarPath(user.avatarPath);
}

void AvatarView::setAvatarPath(const QString &path)
{
    m_pixmap = QPixmap();
    update();
    if (path.isEmpty()) return;

    QPointer<AvatarView> self(this);
    ImageCache::instance().load(ApiService::instance().avatarUrl(path), [self](const QPixmap &pixmap) {
        if (!self) return;
        self->m_pixmap = pixmap;
        self->update();
    });
}

void AvatarView::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF rect(0.5, 0.5, m_size - 1.0, m_size - 1.0);
    QPainterPath circle;
    circle.addEllipse(rect);
    painter.setClipPath(circle);

    if (!m_pixmap.isNull()) {
        QPixmap scaled = m_pixmap.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const int dx = qMax(0, (scaled.width() - width()) / 2);
        const int dy = qMax(0, (scaled.height() - height()) / 2);
        painter.drawPixmap(0, 0, scaled.copy(dx, dy, width(), height()));
    } else {
        QLinearGradient gradient(rect.topLeft(), rect.bottomRight());
        gradient.setColorAt(0.0, Config::Color::brand());
        gradient.setColorAt(1.0, Config::Color::brandDeep());
        painter.fillRect(rect, gradient);

        QFont font = painter.font();
        font.setPixelSize(int(m_size * 0.4));
        font.setBold(true);
        painter.setFont(font);
        painter.setPen(Config::Color::onBrand());
        painter.drawText(rect, Qt::AlignCenter, m_initial);
    }

    painter.setClipping(false);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 255, 255, 46), 1));
    painter.drawEllipse(rect);
}

// ---------------------------------------------------------------------------
// CardDialog
// ---------------------------------------------------------------------------

CardDialog::CardDialog(const QString &title, QWidget *parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(18, 18, 18, 18);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("dialogCard"));
    m_card->setAttribute(Qt::WA_StyledBackground, true);
    outer->addWidget(m_card);

    auto *cardLayout = new QVBoxLayout(m_card);
    cardLayout->setContentsMargins(24, 20, 24, 22);
    cardLayout->setSpacing(12);

    auto *header = new QHBoxLayout();
    header->setSpacing(8);
    header->addWidget(label(title, QStringLiteral("dialogTitle"), m_card));
    header->addStretch(1);
    auto *closeButton = iconButton(QStringLiteral("close"), QStringLiteral("ghostIconBtn"), 16, m_card);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    header->addWidget(closeButton);
    cardLayout->addLayout(header);

    m_body = new QVBoxLayout();
    m_body->setSpacing(6);
    cardLayout->addLayout(m_body);

    m_error = new QLabel(m_card);
    m_error->setObjectName(QStringLiteral("errorLabel"));
    m_error->setWordWrap(true);
    m_error->hide();
    cardLayout->addWidget(m_error);

    m_submit = button(QStringLiteral("确定"), QStringLiteral("brandBtn"), QString(), QColor(), m_card);
    m_submit->setMinimumHeight(38);
    connect(m_submit, &QPushButton::clicked, this, [this]() {
        if (m_handler) m_handler();
    });
    cardLayout->addWidget(m_submit);

    setMinimumWidth(420);
}

QLineEdit *CardDialog::addInput(const QString &labelText, const QString &placeholder, bool password)
{
    m_body->addWidget(label(labelText, QStringLiteral("fieldLabel"), m_card));

    auto *edit = new QLineEdit(m_card);
    edit->setObjectName(QStringLiteral("field"));
    edit->setPlaceholderText(placeholder);
    edit->setMinimumHeight(38);
    if (password) edit->setEchoMode(QLineEdit::Password);
    connect(edit, &QLineEdit::returnPressed, this, [this]() {
        if (m_handler) m_handler();
    });
    m_body->addWidget(edit);
    m_body->addSpacing(6);
    return edit;
}

void CardDialog::setSubmitText(const QString &text)
{
    m_submitText = text;
    m_submit->setText(text);
}

void CardDialog::onSubmit(std::function<void()> handler)
{
    m_handler = std::move(handler);
}

void CardDialog::showError(const QString &error)
{
    m_error->setText(error);
    m_error->setVisible(!error.isEmpty());
}

void CardDialog::clearError()
{
    m_error->clear();
    m_error->hide();
}

void CardDialog::setBusy(bool busy)
{
    m_submit->setEnabled(!busy);
    m_submit->setText(busy ? QStringLiteral("处理中…") : m_submitText);
    if (busy) clearError();
}

void CardDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    adjustSize();

    QWidget *anchor = parentWidget() ? parentWidget()->window() : nullptr;
    if (anchor) {
        const QPoint center = anchor->frameGeometry().center();
        move(center - QPoint(width() / 2, height() / 2));
    } else if (QScreen *s = screen()) {
        move(s->availableGeometry().center() - QPoint(width() / 2, height() / 2));
    }
}

void CardDialog::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
        return;
    }
    QDialog::mousePressEvent(event);
}

void CardDialog::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && event->buttons().testFlag(Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - m_dragOffset);
        event->accept();
        return;
    }
    QDialog::mouseMoveEvent(event);
}

void CardDialog::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    QDialog::mouseReleaseEvent(event);
}

// ---------------------------------------------------------------------------
// 通用排行榜列表
// ---------------------------------------------------------------------------
RankList::RankList(QWidget *parent)
    : QWidget(parent)
{
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(3);

    m_message = Ui::label(QString(), QStringLiteral("rankMessage"), this);
    m_message->setAlignment(Qt::AlignCenter);
    m_message->setMinimumHeight(52);
    m_layout->addWidget(m_message);
    m_layout->addStretch(1);
}

void RankList::clearRows()
{
    for (QWidget *row : m_rows) {
        m_layout->removeWidget(row);
        row->deleteLater();
    }
    m_rows.clear();
    m_message->hide();
}

void RankList::showMessage(const QString &text)
{
    clearRows();
    m_message->setText(text);
    m_message->show();
}

void RankList::setRows(const QVector<RankRow> &rows)
{
    clearRows();
    if (rows.isEmpty()) {
        showMessage(QStringLiteral("暂无排行榜记录，快来挑战第一名"));
        return;
    }

    for (const RankRow &data : rows) {
        auto *row = new QFrame(this);
        row->setObjectName(QStringLiteral("rankRow"));
        row->setAttribute(Qt::WA_StyledBackground, true);
        row->setProperty("top", data.rank);
        row->setProperty("self", data.isSelf);
        row->setFixedHeight(30);

        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(5, 0, 6, 0);
        layout->setSpacing(8);

        auto *rank = Ui::label(QString::number(data.rank), QStringLiteral("rankNo"), row);
        rank->setProperty("top", data.rank);
        rank->setAlignment(Qt::AlignCenter);
        rank->setFixedSize(22, 22);
        layout->addWidget(rank);

        auto *name = Ui::label(data.name.isEmpty() ? QStringLiteral("—") : data.name,
                               QStringLiteral("rankName"), row);
        name->setToolTip(data.name);
        layout->addWidget(name, 1);

        if (!data.value.isEmpty()) {
            auto *value = Ui::label(data.value, QStringLiteral("rankValue"), row);
            value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            layout->addWidget(value);
        }
        if (!data.meta.isEmpty()) {
            auto *meta = Ui::label(data.meta, QStringLiteral("rankMeta"), row);
            meta->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            layout->addWidget(meta);
        }

        m_layout->insertWidget(m_layout->count() - 1, row);
        m_rows.append(row);
    }
}

// ---------------------------------------------------------------------------
// 整体样式：基础 QSS + 卡片透明度覆盖
// ---------------------------------------------------------------------------
void applyAppTheme()
{
    static const QString base = []() {
        QFile file(QStringLiteral(":/style.qss"));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            qWarning("无法加载内置样式表 :/style.qss");
            return QString();
        }
        return QString::fromUtf8(file.readAll());
    }();

    // 卡片底色固定 3%，卡片模糊度只影响背景模糊，不再改变白色浓度
    const int cardTint = 8;
    const int cardBorder = 40;
    const int cardHoverTint = 18;
    const int cardHoverBorder = 58;

    const QString overlay = QStringLiteral(
        "\n/* ---- 卡片：固定 3% 底色，模糊度由绘制层处理 ---- */\n"
        "QFrame#glassCard, QFrame#quickCard {\n"
        "    background: qlineargradient(x1: 0, y1: 0, x2: 1, y2: 1,\n"
        "        stop: 0    rgba(255, 255, 255, %1),\n"
        "        stop: 0.42 rgba(255, 255, 255, %1),\n"
        "        stop: 1    rgba(255, 255, 255, %1));\n"
        "    border: 1px solid rgba(255, 255, 255, %2);\n"
        "}\n"
        "QFrame#quickCard:hover {\n"
        "    background: qlineargradient(x1: 0, y1: 0, x2: 1, y2: 1,\n"
        "        stop: 0    rgba(255, 255, 255, %3),\n"
        "        stop: 0.42 rgba(255, 255, 255, %3),\n"
        "        stop: 1    rgba(255, 255, 255, %3));\n"
        "    border: 1px solid rgba(255, 255, 255, %4);\n"
        "}\n")
        .arg(cardTint).arg(cardBorder).arg(cardHoverTint).arg(cardHoverBorder);

    if (qApp) qApp->setStyleSheet(base + overlay);
}

} // namespace Ui
