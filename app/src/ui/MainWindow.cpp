#include "ui/MainWindow.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/AppSettings.h"
#include "core/NetClient.h"
#include "core/PlayerEngine.h"
#include "pages/HomePage.h"
#include "pages/MusicPage.h"
#include "pages/ProfilePage.h"
#include "pages/ToolsPage.h"
#include "pages/GamesPage.h"
#include "pages/WallpaperPage.h"
#include "pages/LotteryPage.h"
#include "pages/CountdownPage.h"
#include "pages/ChangelogPage.h"
#include "ui/Icons.h"
#include "ui/LoginDialog.h"
#include "ui/MiniPlayer.h"
#include "ui/PlayerBar.h"
#include "ui/SettingsDialog.h"
#include "ui/Widgets.h"

#include <QAbstractAnimation>
#include <QApplication>
#include <QAtomicInt>
#include <QCloseEvent>
#include <QCursor>
#include <QDateTime>
#include <QDebug>
#include <QElapsedTimer>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLinearGradient>
#include <QMediaPlayer>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QScreen>
#include <QSet>
#include <QStackedWidget>
#include <QStyle>
#include <QThread>
#include <QThreadPool>
#include <QTimer>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QVector>
#include <QVideoFrame>
#include <QVideoSink>
#include <QWindow>

// ---------------------------------------------------------------------------
// 窗口底板：圆角 + 阴影 + 内置 / 自定义壁纸（高质量模糊）
// ---------------------------------------------------------------------------
namespace {

/** 单方向盒式模糊（滑动窗口），三次叠加近似高斯模糊 */
void boxBlurPass(QImage &image, int radius, bool horizontal)
{
    if (radius < 1 || image.isNull()) return;

    const int width = image.width();
    const int height = image.height();
    const int diameter = radius * 2 + 1;

    if (horizontal) {
        QImage output(width, height, QImage::Format_ARGB32);
        for (int y = 0; y < height; ++y) {
            const auto *src = reinterpret_cast<const QRgb *>(image.constScanLine(y));
            auto *dst = reinterpret_cast<QRgb *>(output.scanLine(y));
            int sumA = 0, sumR = 0, sumG = 0, sumB = 0;
            for (int x = -radius; x <= radius; ++x) {
                const QRgb pixel = src[qBound(0, x, width - 1)];
                sumA += qAlpha(pixel);
                sumR += qRed(pixel);
                sumG += qGreen(pixel);
                sumB += qBlue(pixel);
            }
            for (int x = 0; x < width; ++x) {
                dst[x] = qRgba(sumR / diameter, sumG / diameter, sumB / diameter, sumA / diameter);
                const QRgb removed = src[qBound(0, x - radius, width - 1)];
                const QRgb added = src[qBound(0, x + radius + 1, width - 1)];
                sumA += qAlpha(added) - qAlpha(removed);
                sumR += qRed(added) - qRed(removed);
                sumG += qGreen(added) - qGreen(removed);
                sumB += qBlue(added) - qBlue(removed);
            }
        }
        image = output;
    } else {
        QImage output(width, height, QImage::Format_ARGB32);
        for (int x = 0; x < width; ++x) {
            int sumA = 0, sumR = 0, sumG = 0, sumB = 0;
            for (int y = -radius; y <= radius; ++y) {
                const QRgb pixel = reinterpret_cast<const QRgb *>(image.constScanLine(qBound(0, y, height - 1)))[x];
                sumA += qAlpha(pixel);
                sumR += qRed(pixel);
                sumG += qGreen(pixel);
                sumB += qBlue(pixel);
            }
            for (int y = 0; y < height; ++y) {
                reinterpret_cast<QRgb *>(output.scanLine(y))[x] =
                    qRgba(sumR / diameter, sumG / diameter, sumB / diameter, sumA / diameter);
                const QRgb removed =
                    reinterpret_cast<const QRgb *>(image.constScanLine(qBound(0, y - radius, height - 1)))[x];
                const QRgb added =
                    reinterpret_cast<const QRgb *>(image.constScanLine(qBound(0, y + radius + 1, height - 1)))[x];
                sumA += qAlpha(added) - qAlpha(removed);
                sumR += qRed(added) - qRed(removed);
                sumG += qGreen(added) - qGreen(removed);
                sumB += qBlue(added) - qBlue(removed);
            }
        }
        image = output;
    }
}

/**
 * 生成卡片 / 面板的模糊底图（纯函数，可在任意线程调用）。
 *
 * 网页端是 CSS `backdrop-filter: blur(Npx) saturate(140%)`，由 GPU 逐帧合成、
 * 主线程零开销；Qt Widgets 没有等价能力，所以用低分辨率采样近似：
 *   1. 把源图缩到设备尺寸的 1/4，只在小图上做盒式模糊，再放大；
 *   2. blur 是逻辑像素，按小图比例换算模糊半径；
 *   3. 统一做 saturate(140%)，然后放大到设备像素，供卡片 1:1 贴图。
 */
QImage buildCardBackdrop(const QImage &source, int blur, const QSize &deviceSize)
{
    if (source.isNull() || deviceSize.isEmpty() || blur <= 0) return QImage();

    // 用 1/4 分辨率小图做模糊，开销很低
    const int divisor = 4;
    const QSize work(qMax(2, deviceSize.width() / divisor),
                     qMax(2, deviceSize.height() / divisor));

    // 铺满 + 居中裁剪直接在工作尺寸上完成（KeepAspectRatioByExpanding 后再裁中心）
    QImage image = source.scaled(work, Qt::KeepAspectRatioByExpanding,
                                 Qt::FastTransformation);
    const int cropX = qMax(0, (image.width() - work.width()) / 2);
    const int cropY = qMax(0, (image.height() - work.height()) / 2);
    if (cropX > 0 || cropY > 0)
        image = image.copy(cropX, cropY, work.width(), work.height());
    if (image.format() != QImage::Format_ARGB32)
        image = image.convertToFormat(QImage::Format_ARGB32);

    // blur 是 px（0–20），换算到小图上的半径
    const int radius = qMax(1, qRound(double(blur) * work.width() / deviceSize.width()));
    boxBlurPass(image, radius, true);
    boxBlurPass(image, radius, false);
    boxBlurPass(image, radius, true);

    // saturate(140%)
    auto *bits = reinterpret_cast<QRgb *>(image.bits());
    const int count = image.width() * image.height();
    for (int i = 0; i < count; ++i) {
        const QRgb pixel = bits[i];
        const int r = qRed(pixel);
        const int g = qGreen(pixel);
        const int b = qBlue(pixel);
        const int luma = (r * 299 + g * 587 + b * 114) / 1000;
        const auto saturate = [luma](int channel) {
            return qBound(0, int(luma + (channel - luma) * 1.4), 255);
        };
        bits[i] = qRgba(saturate(r), saturate(g), saturate(b), qAlpha(pixel));
    }

    return image.scaled(deviceSize, Qt::IgnoreAspectRatio, Qt::FastTransformation);
}

} // namespace

/**
 * 首页快捷卡片的「毛玻璃」层：
 * 与网页 .glass 的 backdrop-filter: blur(20px) saturate(140%) 对齐。
 */
class CardBlurLayer : public QWidget
{
public:
    explicit CardBlurLayer(QWidget *parent)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_TranslucentBackground, true);
    }

    void setSource(const QPixmap &source)
    {
        m_source = source;
        m_cache = QPixmap();
        m_cacheSize = QSize();
        m_cacheRadius = -1;
        update();
    }

    void setRadius(int radius)
    {
        if (m_radius == radius) return;
        m_radius = radius;
        m_cache = QPixmap();
        update();
    }

    void setBodyRect(const QRect &body)
    {
        if (m_body == body) return;
        m_body = body;
        m_cache = QPixmap();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (m_source.isNull() || m_radius <= 0 || m_body.isEmpty()) return;
        const QPixmap backdrop = blurred(m_body.size());
        if (backdrop.isNull()) return;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        // 快捷入口整行作为一个毛玻璃带，避免逐卡片坐标误差
        QWidget *row = nullptr;
        for (QWidget *card : parentWidget()->findChildren<QWidget *>()) {
            if (card->objectName() != QLatin1String("quickCard")) continue;
            if (!card->isVisible() || card->window() != window()) continue;
            row = card->parentWidget();
            break;
        }
        if (!row) return;

        QRect rect = QRect(row->mapTo(this, QPoint(0, 0)), row->size());
        rect = rect.intersected(QRect(QPoint(0, 0), size()));
        if (rect.width() < 4 || rect.height() < 4) return;

        QPainterPath path;
        path.addRoundedRect(QRectF(rect), 20, 20);
        painter.save();
        painter.setClipPath(path);
        const QPoint sourceOrigin = rect.topLeft() - m_body.topLeft();
        painter.drawPixmap(rect.topLeft(), backdrop, QRectF(sourceOrigin, rect.size()));
        const int maskAlpha = int(AppSettings::instance().maskAlpha() / 100.0 * 255.0);
        if (maskAlpha > 0) painter.fillRect(rect, QColor(0, 0, 0, maskAlpha));
        painter.restore();
    }

private:
    QPixmap blurred(const QSize &size)
    {
        if (!m_cache.isNull() && m_cacheSize == size && m_cacheRadius == m_radius)
            return m_cache;

        QImage cover = m_source.toImage().convertToFormat(QImage::Format_ARGB32);
        cover = cover.scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const int cropX = qMax(0, (cover.width() - size.width()) / 2);
        const int cropY = qMax(0, (cover.height() - size.height()) / 2);
        cover = cover.copy(cropX, cropY, size.width(), size.height());

        const int workScale = 2;
        const QSize workSize(qMax(1, size.width() / workScale),
                             qMax(1, size.height() / workScale));
        QImage blurred = cover.scaled(workSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const int blurRadius = qMax(1, m_radius / 4);
        boxBlurPass(blurred, blurRadius, true);
        boxBlurPass(blurred, blurRadius, false);
        boxBlurPass(blurred, blurRadius, true);

        // saturate(140%)
        auto *bits = reinterpret_cast<QRgb *>(blurred.bits());
        const int count = blurred.width() * blurred.height();
        for (int i = 0; i < count; ++i) {
            const QRgb pixel = bits[i];
            const int r = qRed(pixel);
            const int g = qGreen(pixel);
            const int b = qBlue(pixel);
            const int luma = (r * 299 + g * 587 + b * 114) / 1000;
            const auto saturate = [luma](int channel) {
                return qBound(0, int(luma + (channel - luma) * 1.4), 255);
            };
            bits[i] = qRgba(saturate(r), saturate(g), saturate(b), qAlpha(pixel));
        }

        m_cache = QPixmap::fromImage(blurred.scaled(size, Qt::IgnoreAspectRatio,
                                                    Qt::SmoothTransformation));
        m_cacheSize = size;
        m_cacheRadius = m_radius;
        return m_cache;
    }

    QPixmap m_source;
    QPixmap m_cache;
    QSize m_cacheSize;
    int m_cacheRadius = -1;
    int m_radius = 20;
    QRect m_body;
};

/** 视频帧绘制层：直接画 QImage，省掉每帧 QPixmap 转换的开销 */
class VideoLayer : public QWidget
{
public:
    explicit VideoLayer(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_OpaquePaintEvent, true);
    }

    void setFrame(const QImage &frame)
    {
        m_frame = frame;
        // 帧已按窗口物理像素缩放好，标记 DPR 后绘制时是 1:1 直接拷贝，
        // 不会每帧再做一次 1.5 倍重采样（这是视频壁纸下滚动卡顿的主因）
        if (!m_frame.isNull()) m_frame.setDevicePixelRatio(devicePixelRatioF());
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (m_frame.isNull()) return;
        QPainter painter(this);
        painter.drawImage(QPoint(0, 0), m_frame);
    }

private:
    QImage m_frame;
};

class ShellWidget : public QWidget
{
public:
    explicit ShellWidget(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TranslucentBackground, true);
        setMouseTracking(true);
        reloadWallpaper();
    }

    ~ShellWidget() override { stopVideo(); }

    void reloadWallpaper()
    {
        stopVideo();
        clearImageLayer();
        if (m_cardBlurLayer) {
            m_cardBlurLayer->setSource(QPixmap());
            m_cardBlurLayer->hide();
        }
        Ui::Backdrop::wallpaper() = QPixmap();
        Ui::Backdrop::blurred() = QPixmap();
        Ui::notifyBackdropChanged();
        repaintGlassWidgets();
        m_cache = QPixmap();
        m_wallpaper = QPixmap();
        m_useColor = false;
        m_videoMode = false;
        clearImageLayer();
        m_cardBlurCache = QPixmap();
        m_cardBlurSize = QSize();
        m_cardBlurRadius = -1;
        const int request = ++m_wallpaperRequest;

        const QString mode = AppSettings::instance().wallpaperMode();
        if (mode == QLatin1String("color")) {
            const QColor color(AppSettings::instance().wallpaperColor());
            m_useColor = color.isValid();
            if (m_useColor) m_color = color;
            update();
            return;
        }

        if (mode == QLatin1String("video")) {
            m_videoMode = true;
            startVideo(AppSettings::instance().wallpaperSrc(), request);
            update();
            return;
        }

        if (mode == QLatin1String("image")) {
            const QString src = AppSettings::instance().wallpaperSrc();
            Ui::ImageCache::instance().load(Config::siteUrl(src),
                                            [this, request](const QPixmap &pixmap) {
                if (request != m_wallpaperRequest || pixmap.isNull()) return;

                if (!m_imageLayer) {
                    m_imageMask = new QWidget(this);
                    m_imageMask->setAttribute(Qt::WA_TransparentForMouseEvents, true);
                    m_imageMask->setAttribute(Qt::WA_StyledBackground, true);
                    m_imageMask->lower();

                    m_imageLayer = new QLabel(this);
                    m_imageLayer->setAttribute(Qt::WA_TransparentForMouseEvents, true);
                    m_imageLayer->setAlignment(Qt::AlignCenter);
                    m_imageLayer->lower();
                }
                m_wallpaper = pixmap;
                const QRect body = bodyRect();
                m_imageLayer->setPixmap(wallpaperPixmap(body.size(), pixmap));
                m_imageLayerActive = true;
                layoutLayers();
                refreshVideoMask();
                updateCardBackdrop();
                m_imageLayer->show();
                m_imageMask->show();
                update();
            });
            update();
            return;
        }

        m_wallpaper.load(QStringLiteral(":/bg.jpg"));
        updateCardBackdrop();
        update();
    }

    void updateCardBackdrop()
    {
        if (m_wallpaper.isNull()) {
            Ui::Backdrop::wallpaper() = QPixmap();
            Ui::Backdrop::blurred() = QPixmap();
            Ui::notifyBackdropChanged();
            repaintGlassWidgets();
            return;
        }
        applyCardBackdrop(m_wallpaper.toImage());
    }

    /**
     * 生成卡片 / 面板的模糊底图（图片壁纸 / 0px 切换等同步场景用）。
     *
     * 视频模式请走 requestVideoBackdrop()：底图重建放在后台线程，UI 线程不阻塞。
     */
    void applyCardBackdrop(const QImage &source)
    {
        const int blur = qBound(0, AppSettings::instance().cardBlur(), 20);
        if (blur <= 0) {
            // 0px 等价于不加滤镜：清掉底图，卡片透明直接透出壁纸/视频，也不做无效计算
            Ui::Backdrop::blurred() = QPixmap();
            Ui::notifyBackdropChanged();
            repaintGlassWidgets();
            return;
        }
        if (source.isNull()) return;
        const QRect body = bodyRect();
        if (body.isEmpty()) return;

        // 底图按屏幕物理像素生成，卡片绘制时与设备像素 1:1，避免每次重绘都做缩放
        const qreal dpr = devicePixelRatioF();
        const QSize deviceSize(qMax(1, qRound(body.width() * dpr)),
                               qMax(1, qRound(body.height() * dpr)));
        const QImage image = buildCardBackdrop(source, blur, deviceSize);
        if (image.isNull()) return;
        applyBackdrop(image, body);
    }

    /**
     * 视频模式：底图在后台线程重建。
     * 4K 帧的缩放 + 三次盒式模糊 + 提饱和如果放在 UI 线程，每刷新一次就会让
     * 界面停顿一下（实测 30~80ms），这是「卡片背景卡顿」的另一个来源。
     */
    void requestVideoBackdrop()
    {
        if (m_videoFrameImage.isNull()) return;
        const int blur = qBound(0, AppSettings::instance().cardBlur(), 20);
        if (blur <= 0) return;
        const QRect body = bodyRect();
        if (body.isEmpty()) return;
        // 上一次还没算完就直接丢弃本次请求，避免堆积
        if (m_backdropBusy.loadAcquire() == 1) return;

        const qreal dpr = devicePixelRatioF();
        const QSize deviceSize(qMax(1, qRound(body.width() * dpr)),
                               qMax(1, qRound(body.height() * dpr)));
        const QImage source = m_videoFrameImage; // 隐式共享，跨线程只读安全
        const int request = m_wallpaperRequest;

        m_backdropBusy.storeRelease(1);
        QThreadPool::globalInstance()->start(
            [this, source, blur, deviceSize, body, request]() {
                const QImage image = buildCardBackdrop(source, blur, deviceSize);
                QMetaObject::invokeMethod(this, [this, image, body, request]() {
                    m_backdropBusy.storeRelease(0);
                    // 窗口尺寸在计算期间又变了就丢弃，等下一轮按新尺寸重建
                    if (request != m_wallpaperRequest || image.isNull() || body != bodyRect()) return;
                    applyBackdrop(image, body);
                }, Qt::QueuedConnection);
            });
    }

    void applyBackdrop(const QImage &image, const QRect &body)
    {
        Ui::Backdrop::body() = body;
        Ui::Backdrop::blurred() = QPixmap::fromImage(image);
        Ui::notifyBackdropChanged();
        repaintGlassWidgets();
    }

    /** 底图更新后重绘所有玻璃控件（卡片自己在 paintEvent 里裁切绘制模糊） */
    void repaintGlassWidgets()
    {
        static const QStringList names = {
            QStringLiteral("glassCard"), QStringLiteral("quickCard"),
            QStringLiteral("searchBar"), QStringLiteral("navBar"), QStringLiteral("playerBar"),
            QStringLiteral("chip"), QStringLiteral("userChip"), QStringLiteral("shortcutBtn"),
        };
        const auto widgets = findChildren<QWidget *>();
        for (QWidget *widget : widgets) {
            if (names.contains(widget->objectName()))
                widget->update();
        }
    }

    void ensureCardBlurLayer()
    {
        if (m_cardBlurLayer) return;
        m_cardBlurLayer = new CardBlurLayer(this);
        if (auto *body = findChild<QWidget *>(QStringLiteral("shellBody")))
            m_cardBlurLayer->stackUnder(body);
        m_cardBlurLayer->setRadius(qMax(0, int(AppSettings::instance().cardBlur() * 0.5)));
        layoutLayers();
    }

    void forgetBackground() { m_cache = QPixmap(); }

    /** 按当前壁纸模式重建卡片模糊底图（视频模式用最近一帧） */
    void refreshBackdrop()
    {
        if (m_videoMode) {
            // 视频模式同样走后台线程，窗口缩放 / 拖拽时不会卡顿
            if (!m_videoFrameImage.isNull()) requestVideoBackdrop();
        } else {
            updateCardBackdrop();
        }
    }

    void refreshCardBlur()
    {
        // 视频模式下没有壁纸图，用最近一帧重新生成卡片模糊
        refreshBackdrop();
        if (m_cardBlurLayer) {
            m_cardBlurLayer->setRadius(qMax(0, int(AppSettings::instance().cardBlur() * 0.5)));
            m_cardBlurLayer->update();
        }
        update();
    }

    void refreshVideoMask()
    {
        const int alpha = int(AppSettings::instance().maskAlpha() / 100.0 * 255.0);
        if (m_videoMask) {
            m_videoMask->setStyleSheet(QStringLiteral("background: rgba(0, 0, 0, %1);").arg(alpha));
            m_videoMask->show();
        }
        if (m_imageMask) {
            m_imageMask->setStyleSheet(QStringLiteral("background: rgba(0, 0, 0, %1);").arg(alpha));
            m_imageMask->show();
        }
    }

    void invalidateCardBlur()
    {
        m_cardBlurCache = QPixmap();
        m_cardBlurSize = QSize();
        m_cardBlurRadius = -1;
        update();
    }

    void setMaximized(bool maximized)
    {
        const int margin = maximized ? 0 : 16;
        const int radius = maximized ? 0 : 18;
        if (m_margin == margin && m_radius == radius) return;
        m_margin = margin;
        m_radius = radius;
        m_cache = QPixmap();
        m_cardBlurCache = QPixmap();
        layoutVideo();
        if (m_imageLayer && m_imageLayerActive && !m_wallpaper.isNull())
            m_imageLayer->setPixmap(wallpaperPixmap(bodyRect().size(), m_wallpaper));
        refreshBackdrop();
        update();
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QWidget::resizeEvent(event);
        m_cache = QPixmap();
        m_cardBlurCache = QPixmap();
        layoutVideo();
        if (m_imageLayer && m_imageLayerActive && !m_wallpaper.isNull())
            m_imageLayer->setPixmap(wallpaperPixmap(bodyRect().size(), m_wallpaper));
        refreshBackdrop();
    }

    void paintEvent(QPaintEvent *event) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

        const int margin = m_margin;
        const int radius = m_radius;
        const QRectF body = margin > 0
            ? QRectF(rect()).adjusted(margin, margin - 2, -margin, -margin + 2)
            : QRectF(rect());

        // 主体被子层（视频 / 图片壁纸）铺满时，主体内的阴影和渐变永远看不见，
        // 直接裁掉：否则每次重绘都要对整块背景做十几次半透明圆角填充
        const bool bodyCovered = !m_useColor
            && ((m_videoMode && m_videoLayer && m_videoLayer->isVisible())
                || (m_imageLayerActive && m_imageLayer && m_imageLayer->isVisible()));

        // 柔和阴影（无额外特效，避免每帧离屏渲染），只画在主体外侧的窄边上
        if (margin > 0) {
            const QRegion ring = QRegion(rect()).subtracted(
                QRegion(body.toRect().adjusted(-1, -1, 1, 1)));
            const QRegion shadowArea = ring.intersected(event->region());
            if (!shadowArea.isEmpty()) {
                painter.save();
                painter.setClipRegion(shadowArea);
                painter.setPen(Qt::NoPen);
                for (int i = margin; i > 0; --i) {
                    const int alpha = 2 + (margin - i) / 3;
                    painter.setBrush(QColor(0, 0, 0, alpha));
                    painter.drawRoundedRect(body.adjusted(-i, -i + 2, i, i + 2), radius + i, radius + i);
                }
                painter.restore();
            }
        }

        QPainterPath clip;
        clip.addRoundedRect(body, radius, radius);
        painter.save();
        painter.setClipPath(clip);

        if (bodyCovered) {
            // 图片 / 视频由子层渲染且已铺满，父层不再重复填一遍背景
        } else {
            QLinearGradient fallback(body.topLeft(), body.bottomRight());
            fallback.setColorAt(0.0, QColor(0x14, 0x24, 0x2E));
            fallback.setColorAt(1.0, QColor(0x08, 0x10, 0x16));
            painter.fillRect(body, fallback);

            if (m_useColor) {
                painter.fillRect(body, m_color);
            } else {
                const QPixmap background = blurredBackground(body.size().toSize(), devicePixelRatioF());
                if (!background.isNull()) painter.drawPixmap(body.topLeft(), background);
            }

            const int maskAlpha = int(AppSettings::instance().maskAlpha() / 100.0 * 255.0);
            painter.fillRect(body, QColor(0, 0, 0, maskAlpha));
        }
        painter.restore();

        if (radius > 0) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(QColor(255, 255, 255, 38), 1));
            painter.drawRoundedRect(body.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
        }
    }

private:
    void stopVideo()
    {
        if (m_video) {
            m_video->stop();
            m_video->setVideoSink(nullptr);
            m_video->deleteLater();
            m_video = nullptr;
        }
        if (m_videoSink) {
            if (m_videoThread && m_videoThread->isRunning()) {
                // 在视频线程内同步销毁 sink，再结束线程
                QVideoSink *sink = m_videoSink;
                QMetaObject::invokeMethod(sink, [sink]() { delete sink; },
                                          Qt::BlockingQueuedConnection);
                m_videoThread->quit();
                m_videoThread->wait();
                m_videoThread->deleteLater();
                m_videoThread = nullptr;
            } else {
                delete m_videoSink;
            }
            m_videoSink = nullptr;
        }
        m_framePending.storeRelease(0);
        m_backdropBusy.storeRelease(0);
        if (m_videoLayer) {
            m_videoLayer->deleteLater();
            m_videoLayer = nullptr;
        }
        if (m_videoMask) {
            m_videoMask->deleteLater();
            m_videoMask = nullptr;
        }
        m_videoFrameImage = QImage();
    }

    void clearImageLayer()
    {
        m_imageLayerActive = false;
        if (m_imageLayer) {
            m_imageLayer->deleteLater();
            m_imageLayer = nullptr;
        }
        if (m_imageMask) {
            m_imageMask->deleteLater();
            m_imageMask = nullptr;
        }
    }

    QRect bodyRect() const
    {
        const int margin = m_margin;
        return margin > 0 ? rect().adjusted(margin, margin - 2, -margin, -margin + 2)
                          : rect();
    }

    void applyRoundedMask(QWidget *widget, const QRect &body)
    {
        if (!widget) return;
        if (m_radius > 0) {
            QPainterPath path;
            path.addRoundedRect(QRectF(0, 0, body.width(), body.height()), m_radius, m_radius);
            widget->setMask(QRegion(path.toFillPolygon().toPolygon()));
        } else {
            widget->clearMask();
        }
    }

    void layoutLayers()
    {
        const QRect body = bodyRect();
        if (m_videoLayer) m_videoLayer->setGeometry(body);
        if (m_videoMask) m_videoMask->setGeometry(body);
        if (m_imageLayer) m_imageLayer->setGeometry(body);
        if (m_imageMask) m_imageMask->setGeometry(body);
        if (m_cardBlurLayer) {
            m_cardBlurLayer->setGeometry(rect());
            m_cardBlurLayer->setBodyRect(body);
            m_cardBlurLayer->raise();
            if (auto *shellBody = findChild<QWidget *>(QStringLiteral("shellBody")))
                m_cardBlurLayer->stackUnder(shellBody);
        }

        applyRoundedMask(m_videoLayer, body);
        applyRoundedMask(m_videoMask, body);
        applyRoundedMask(m_imageLayer, body);
        applyRoundedMask(m_imageMask, body);

        // 视频帧同样按物理像素准备，绘制时 1:1，避免每帧做 1.5 倍平滑缩放
        const qreal dpr = devicePixelRatioF();
        m_videoTargetWidth.storeRelease(qMax(1, qRound(body.width() * dpr)));
        m_videoTargetHeight.storeRelease(qMax(1, qRound(body.height() * dpr)));

        if (m_videoLayer && !m_videoFrameImage.isNull())
            m_videoLayer->setFrame(m_videoFrameImage);
    }

    void layoutVideo() { layoutLayers(); }

    /** 图片壁纸按物理像素缩放，绘制时与设备像素 1:1 */
    QPixmap wallpaperPixmap(const QSize &logical, const QPixmap &source)
    {
        const qreal dpr = devicePixelRatioF();
        const QSize device(qMax(1, qRound(logical.width() * dpr)),
                           qMax(1, qRound(logical.height() * dpr)));
        QPixmap scaled = source.scaled(device, Qt::KeepAspectRatioByExpanding,
                                       Qt::SmoothTransformation);
        scaled.setDevicePixelRatio(dpr);
        return scaled;
    }

    void startVideo(const QString &src, int request)
    {
        if (src.isEmpty()) return;

        // 视频层放在最底部，用普通 QLabel 承载帧，避免原生视频窗口遮挡 UI
        m_videoMask = new QWidget(this);
        m_videoMask->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        m_videoMask->setAttribute(Qt::WA_StyledBackground, true);
        m_videoMask->lower();
        m_videoMask->show();

        m_videoLayer = new VideoLayer(this);
        m_videoLayer->hide();
        m_videoLayer->lower();

        m_videoSink = new QVideoSink();
        m_videoThread = new QThread(this);
        m_videoThread->setObjectName(QStringLiteral("heson-video"));
        m_videoSink->moveToThread(m_videoThread);
        m_videoThread->start();

        m_video = new QMediaPlayer(this);
        m_video->setVideoSink(m_videoSink);
        m_video->setLoops(QMediaPlayer::Infinite);
        m_videoDirect = false;
        m_backdropTick.invalidate();
        layoutVideo();
        refreshVideoMask();

        // 与网页端一致：优先走后端 `/api/wallpaper/video` 的 Range 视频流，
        // 服务器已把 /videos/ 里的同名文件转码压小，边下边播不卡顿
        m_video->setSource(Config::apiUrl(
            QStringLiteral("/api/wallpaper/video?src=%1")
                .arg(QString::fromUtf8(QUrl::toPercentEncoding(src)))));

        // 帧转换放在视频线程（sink 所在线程）里做：toImage + 缩放不再占用 UI 线程，
        // UI 只负责贴图，页面滚动 / 卡片绘制不会再被 4K 帧转换卡住
        connect(m_videoSink, &QVideoSink::videoFrameChanged, m_videoSink,
                [this, request](const QVideoFrame &frame) {
            // UI 还没画完上一帧时直接丢弃，避免队列堆积（GPU 帧不释放会显存溢出）
            if (m_framePending.loadAcquire() == 1) return;
            const QImage image = frame.toImage();
            if (image.isNull()) return;

            int targetWidth = m_videoTargetWidth.loadAcquire();
            int targetHeight = m_videoTargetHeight.loadAcquire();
            if (targetWidth <= 0 || targetHeight <= 0) {
                targetWidth = image.width();
                targetHeight = image.height();
            }
            const QImage scaled = image.scaled(QSize(targetWidth, targetHeight),
                                               Qt::KeepAspectRatioByExpanding,
                                               Qt::FastTransformation);
            m_framePending.storeRelease(1);
            QMetaObject::invokeMethod(this, [this, request, scaled]() {
                m_framePending.storeRelease(0);
                if (request != m_wallpaperRequest || !m_videoLayer || scaled.isNull()) return;
                m_videoFrameImage = scaled;
                m_videoLayer->setFrame(scaled);
                if (!m_videoLayer->isVisible()) m_videoLayer->show();
                // 卡片毛玻璃底图跟随视频刷新：重建放到后台线程，
                // UI 线程只做一次贴图，刷新时界面不会停顿
                if (!m_backdropTick.isValid() || m_backdropTick.elapsed() >= 400) {
                    m_backdropTick.restart();
                    requestVideoBackdrop();
                }
            }, Qt::QueuedConnection);
        }, Qt::DirectConnection);
        connect(m_video, &QMediaPlayer::errorOccurred, this,
                [this, src, request](QMediaPlayer::Error, const QString &) {
            if (request != m_wallpaperRequest) return;

            // 后端流不可用时回退到站点直链，再失败则用后端封面
            if (!m_videoDirect) {
                m_videoDirect = true;
                m_video->setSource(Config::siteUrl(src));
                m_video->play();
                return;
            }
            showVideoPoster(src, request);
        });

        // 起播前先用后端封面铺一层模糊底图，避免视频帧到达前搜索框 / 导航栏没有毛玻璃
        Ui::ImageCache::instance().load(
            Config::apiUrl(QStringLiteral("/api/wallpaper/thumb?src=%1&size=1600")
                               .arg(QString::fromUtf8(QUrl::toPercentEncoding(src)))),
            [this, request](const QPixmap &pixmap) {
                if (request != m_wallpaperRequest || pixmap.isNull()) return;
                if (!m_videoFrameImage.isNull()) return; // 已经有视频帧，等帧刷新
                applyCardBackdrop(pixmap.toImage());
            });

        // 8 秒内一帧都没解出来（网络 / 解码异常）就退回封面静态图
        QTimer::singleShot(8000, this, [this, src, request]() {
            if (request != m_wallpaperRequest || !m_videoMode || !m_videoFrameImage.isNull())
                return;
            showVideoPoster(src, request);
        });

        m_video->play();
    }

    /** 视频不可用时的兜底：换成后端封面静态壁纸 */
    void showVideoPoster(const QString &src, int request)
    {
        stopVideo();
        m_videoMode = false;
        Ui::ImageCache::instance().load(
            Config::apiUrl(QStringLiteral("/api/wallpaper/thumb?src=%1&size=1600")
                               .arg(QString::fromUtf8(QUrl::toPercentEncoding(src)))),
            [this, request](const QPixmap &pixmap) {
                if (request != m_wallpaperRequest || pixmap.isNull()) return;
                m_wallpaper = pixmap;
                m_cache = QPixmap();
                refreshBackdrop();
                update();
            });
    }

    QPixmap blurredBackground(const QSize &logicalSize, qreal dpr)
    {
        if (m_wallpaper.isNull() || logicalSize.isEmpty()) return QPixmap();

        const int blur = AppSettings::instance().blurStrength();
        if (m_cacheSize == logicalSize && qFuzzyCompare(m_cacheDpr, dpr)
            && m_cacheBlur == blur && !m_cache.isNull()) {
            return m_cache;
        }

        const QSize device(qMax(1, qRound(logicalSize.width() * dpr)),
                           qMax(1, qRound(logicalSize.height() * dpr)));

        // 先按“铺满窗口”裁剪，避免直接拉伸导致壁纸比例失真
        QImage source = m_wallpaper.toImage().convertToFormat(QImage::Format_ARGB32);
        const QSize scaledSize = source.size().scaled(device, Qt::KeepAspectRatioByExpanding);
        source = source.scaled(scaledSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

        const int cropX = qMax(0, (source.width() - device.width()) / 2);
        const int cropY = qMax(0, (source.height() - device.height()) / 2);
        QImage cover = source.copy(cropX, cropY, device.width(), device.height());

        // 背景不再做模糊处理：仅按窗口裁切铺满，保持壁纸清晰
        const QImage sharp = cover;

        QPixmap pixmap = QPixmap::fromImage(sharp);
        pixmap.setDevicePixelRatio(dpr);

        m_cache = pixmap;
        m_cacheSize = logicalSize;
        m_cacheDpr = dpr;
        m_cacheBlur = blur;
        return m_cache;
    }

    QPixmap cardBackdrop(const QSize &size)
    {
        const int radius = qBound(0, AppSettings::instance().cardBlur(), 100);
        if (radius <= 0 || m_wallpaper.isNull() || size.isEmpty()) return QPixmap();
        if (m_cardBlurSize == size && m_cardBlurRadius == radius && !m_cardBlurCache.isNull())
            return m_cardBlurCache;

        QImage cover = m_wallpaper.toImage().convertToFormat(QImage::Format_ARGB32);
        cover = cover.scaled(size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        const int cropX = qMax(0, (cover.width() - size.width()) / 2);
        const int cropY = qMax(0, (cover.height() - size.height()) / 2);
        cover = cover.copy(cropX, cropY, size.width(), size.height());

        const int workScale = 4;
        const QSize workSize(qMax(1, size.width() / workScale),
                             qMax(1, size.height() / workScale));
        QImage blurred = cover.scaled(workSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        const int blurRadius = qMax(1, radius / 3);
        boxBlurPass(blurred, blurRadius, true);
        boxBlurPass(blurred, blurRadius, false);
        boxBlurPass(blurred, blurRadius, true);
        blurred = blurred.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

        m_cardBlurCache = QPixmap::fromImage(blurred);
        m_cardBlurSize = size;
        m_cardBlurRadius = radius;
        return m_cardBlurCache;
    }

    void paintCardBackdrops(QPainter &painter, const QRectF &body)
    {
        if (AppSettings::instance().cardBlur() <= 0) return;

        const QPixmap backdrop = cardBackdrop(body.size().toSize());
        if (backdrop.isNull()) return;

        for (QWidget *widget : findChildren<QWidget *>()) {
            const QString name = widget->objectName();
            if (name != QLatin1String("glassCard") && name != QLatin1String("quickCard")
                && name != QLatin1String("statusCard"))
                continue;
            if (!widget->isVisible() || widget->window() != window()) continue;

            const QRegion visible = widget->visibleRegion();
            if (visible.isEmpty()) continue;
            QRect rect = visible.boundingRect().translated(widget->mapTo(this, QPoint(0, 0)));
            rect = rect.intersected(body.toRect());
            if (rect.width() < 4 || rect.height() < 4) continue;

            QPainterPath path;
            path.addRoundedRect(QRectF(rect), 16, 16);
            painter.save();
            painter.setClipPath(path);
            painter.drawPixmap(rect.topLeft(), backdrop,
                               QRectF(rect.x() - body.x(), rect.y() - body.y(),
                                      rect.width(), rect.height()));
            painter.restore();
        }
    }

    QPixmap m_wallpaper;
    QPixmap m_cache;
    QSize m_cacheSize;
    qreal m_cacheDpr = 0.0;
    int m_cacheBlur = -1;
    QPixmap m_cardBlurCache;
    QSize m_cardBlurSize;
    int m_cardBlurRadius = -1;
    int m_wallpaperRequest = 0;
    bool m_useColor = false;
    QColor m_color;
    bool m_videoMode = false;
    VideoLayer *m_videoLayer = nullptr;
    QWidget *m_videoMask = nullptr;
    QVideoSink *m_videoSink = nullptr;
    QThread *m_videoThread = nullptr;    // 视频帧转换线程
    QAtomicInt m_framePending{0};        // UI 是否还有未绘制的帧
    QAtomicInt m_videoTargetWidth{0};
    QAtomicInt m_videoTargetHeight{0};
    QImage m_videoFrameImage;
    QElapsedTimer m_backdropTick;
    QAtomicInt m_backdropBusy{0};   // 后台底图任务是否在跑
    QLabel *m_imageLayer = nullptr;
    QWidget *m_imageMask = nullptr;
    CardBlurLayer *m_cardBlurLayer = nullptr;
    bool m_imageLayerActive = false;
    QMediaPlayer *m_video = nullptr;
    bool m_videoDirect = false; // 已回退到站点直链（后端视频流失败后）
    int m_margin = 16;
    int m_radius = 18;
};

// ---------------------------------------------------------------------------
// 启动过渡：品牌 + 加载指示 + 淡出
// ---------------------------------------------------------------------------
class StartupOverlay : public QWidget
{
public:
    explicit StartupOverlay(QWidget *parent)
        : QWidget(parent)
    {
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(20, 20, 20, 20);
        layout->addStretch(1);

        auto *logo = new QLabel(QStringLiteral("Heson<span style=\"color:#5EC8D8\">.</span>"), this);
        logo->setObjectName(QStringLiteral("startupTitle"));
        logo->setTextFormat(Qt::RichText);
        logo->setAlignment(Qt::AlignCenter);
        logo->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        layout->addWidget(logo);

        layout->addSpacing(20);
        auto *spinner = new Ui::Spinner(30, this);
        layout->addWidget(spinner, 0, Qt::AlignHCenter);

        layout->addSpacing(14);
        auto *subtitle = new QLabel(QStringLiteral("正在连接服务…"), this);
        subtitle->setObjectName(QStringLiteral("startupSub"));
        subtitle->setAlignment(Qt::AlignCenter);
        subtitle->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        layout->addWidget(subtitle);
        layout->addStretch(1);
    }

    void fadeOut()
    {
        if (m_fading) return;
        m_fading = true;

        auto *effect = new QGraphicsOpacityEffect(this);
        setGraphicsEffect(effect);

        auto *animation = new QPropertyAnimation(effect, "opacity", this);
        animation->setDuration(260);
        animation->setStartValue(1.0);
        animation->setEndValue(0.0);
        animation->setEasingCurve(QEasingCurve::OutCubic);
        connect(animation, &QPropertyAnimation::finished, this, [this]() { hide(); });
        animation->start(QAbstractAnimation::DeleteWhenStopped);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath path;
        path.addRoundedRect(QRectF(rect()).adjusted(16, 14, 16, 18), 18, 18);
        painter.fillPath(path, QColor(9, 15, 20, 236));
    }

private:
    bool m_fading = false;
};

// ---------------------------------------------------------------------------
// 鼠标跟随粒子：透明覆盖层，绘制在窗口最上层（对应网页粒子特效开关）
// ---------------------------------------------------------------------------
class ParticleOverlay : public QWidget
{
public:
    explicit ParticleOverlay(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_TranslucentBackground, true);

        m_timer = new QTimer(this);
        m_timer->setInterval(16);
        connect(m_timer, &QTimer::timeout, this, &ParticleOverlay::tick);
    }

    void spawn(const QPointF &position)
    {
        if (!isVisible()) return;

        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastSpawn < 28) return;
        m_lastSpawn = now;

        static const QColor palette[] = {
            QColor(0x5E, 0xC8, 0xD8), QColor(0xF0, 0xA8, 0xC8),
            QColor(0xF2, 0xC1, 0x4E), QColor(0x7F, 0xB6, 0xF2),
        };
        for (int i = 0; i < 2; ++i) {
            Particle particle;
            particle.position = position;
            particle.vx = (QRandomGenerator::global()->generateDouble() - 0.5) * 1.1;
            particle.vy = -0.3 - QRandomGenerator::global()->generateDouble() * 0.7;
            particle.life = 1.0;
            particle.radius = 2.0 + QRandomGenerator::global()->generateDouble() * 2.0;
            particle.color = palette[QRandomGenerator::global()->bounded(4)];
            m_particles.append(particle);
        }
        while (m_particles.size() > 64) m_particles.removeFirst();

        if (!m_timer->isActive()) {
            m_clock.restart();
            m_timer->start();
        }
    }

    void clearParticles()
    {
        m_timer->stop();
        m_particles.clear();
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (m_particles.isEmpty()) return;

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        for (const Particle &particle : m_particles) {
            QColor color = particle.color;
            color.setAlphaF(qMax(0.0, particle.life) * 0.65);
            painter.setBrush(color);
            const qreal radius = particle.radius * qMax<qreal>(0.1, particle.life);
            painter.drawEllipse(particle.position, radius, radius);
        }
    }

private:
    struct Particle
    {
        QPointF position;
        qreal vx = 0;
        qreal vy = 0;
        qreal life = 1;
        qreal radius = 2;
        QColor color;
    };

    void tick()
    {
        const qreal steps = qMin<qreal>(3.0, m_clock.restart() / 16.67);

        // 只重绘粒子自身覆盖的小块区域（移动前后各算一次），
        // 避免每帧整窗重绘把视频和卡片全部重画一遍
        QRegion dirty;
        for (const Particle &particle : m_particles) dirty += particleRect(particle);

        for (Particle &particle : m_particles) {
            particle.life -= 0.022 * steps;
            particle.position += QPointF(particle.vx, particle.vy) * steps;
        }
        for (int i = m_particles.size() - 1; i >= 0; --i) {
            if (m_particles.at(i).life <= 0) m_particles.removeAt(i);
        }
        for (const Particle &particle : m_particles) dirty += particleRect(particle);

        if (!dirty.isEmpty()) update(dirty);
        if (m_particles.isEmpty()) m_timer->stop();
    }

    static QRect particleRect(const Particle &particle)
    {
        const qreal radius = particle.radius + 3;
        return QRectF(particle.position.x() - radius, particle.position.y() - radius,
                      radius * 2, radius * 2).toAlignedRect();
    }

    QVector<Particle> m_particles;
    QTimer *m_timer = nullptr;
    QElapsedTimer m_clock;
    qint64 m_lastSpawn = 0;
};

// ---------------------------------------------------------------------------
// 玻璃卡片高光：径向高光跟随鼠标（对应网页的玻璃辉光特效）
// ---------------------------------------------------------------------------
class GlowOverlay : public QWidget
{
public:
    explicit GlowOverlay(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_TranslucentBackground, true);
    }

    void setParameters(int radius, int brightness)
    {
        m_radius = qBound(120, radius, 400);
        m_brightness = qBound(0, brightness, 100);
        m_painted = QRegion();
        m_cursor = QPointF(-1000, -1000);
        update();
    }

    void track(const QPointF &position)
    {
        m_cursor = position;
        // 只重绘「上一处高光 ∪ 当前高光」覆盖的卡片区域：
        // 鼠标移动不再触发整窗重绘（视频壁纸下整窗重绘非常贵）
        const QVector<QRectF> rects = glassRects();
        const QRegion current = glowRegion(rects, m_cursor);
        const QRegion dirty = current.united(m_painted);
        m_painted = current;
        if (!dirty.isEmpty()) update(dirty);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        if (m_brightness <= 0 || !parentWidget()) return;

        const int centerAlpha = int(m_brightness / 100.0 * 104.0);
        const int midAlpha = int(m_brightness / 100.0 * 26.0);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);

        for (const QRectF &rect : glassRects()) {
            if (!rect.adjusted(-m_radius, -m_radius, m_radius, m_radius).contains(m_cursor))
                continue;

            QRadialGradient gradient(m_cursor, m_radius);
            gradient.setColorAt(0.0, QColor(255, 255, 255, centerAlpha));
            gradient.setColorAt(0.42, QColor(255, 255, 255, midAlpha));
            gradient.setColorAt(1.0, QColor(255, 255, 255, 0));

            QPainterPath path;
            path.addRoundedRect(rect, 16, 16);
            painter.save();
            painter.setClipPath(path);
            painter.fillRect(rect, gradient);
            painter.restore();
        }
    }

private:
    static const QSet<QString> &glassNames()
    {
        static const QSet<QString> names = {
            QStringLiteral("glassCard"), QStringLiteral("quickCard"), QStringLiteral("chip"),
            QStringLiteral("navBar"), QStringLiteral("searchBar"), QStringLiteral("playerBar"),
        };
        return names;
    }

    QVector<QRectF> glassRects() const
    {
        QVector<QRectF> rects;
        if (!parentWidget()) return rects;
        const QSet<QString> &names = glassNames();
        const auto widgets = parentWidget()->findChildren<QWidget *>();
        rects.reserve(widgets.size());
        for (QWidget *widget : widgets) {
            if (!widget->isVisible() || widget->width() < 20 || widget->height() < 20) continue;
            if (!names.contains(widget->objectName())) continue;
            rects.append(QRectF(widget->mapTo(parentWidget(), QPoint(0, 0)), widget->size()));
        }
        return rects;
    }

    QRegion glowRegion(const QVector<QRectF> &rects, const QPointF &cursor) const
    {
        QRegion region;
        if (m_brightness <= 0) return region;
        for (const QRectF &rect : rects) {
            if (rect.adjusted(-m_radius, -m_radius, m_radius, m_radius).contains(cursor))
                region += rect.toAlignedRect();
        }
        return region;
    }

    QPointF m_cursor{-1000, -1000};
    QRegion m_painted;
    int m_radius = 240;
    int m_brightness = 100;
};

// ===========================================================================

MainWindow::MainWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("Heson · 桌面客户端"));
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setMinimumSize(1000, 680);
    setWindowIcon(Icons::appIcon(256));

    buildUi();

    const QByteArray geometry = AppSettings::instance().windowGeometry();
    if (!geometry.isEmpty()) restoreGeometry(geometry);
    else {
        resize(1280, 830);
        centerOnScreen();
    }
    if (QGuiApplication::screenAt(frameGeometry().center()) == nullptr) centerOnScreen();
    if (AppSettings::instance().windowMaximized()) showMaximized();

    updateUserChip();
    switchPage(AppSettings::instance().lastPage(), true);

    m_startup = new StartupOverlay(m_shell);
    m_startup->setGeometry(m_shell->rect());
    m_startup->raise();
    m_startup->show();

    qApp->installEventFilter(this);
    applyGlow();
    applyParticles();

    // 已登录时启动即拉取账号个性化配置（壁纸 / 遮罩 / 卡片 / 高光）
    if (ApiService::instance().isLoggedIn()) {
        QTimer::singleShot(0, this, [this]() { loadCloudSettings(); });
    }

    // 全局邀请提醒：不在小游戏页时也能收到五子棋邀请提示（每 8 秒检查一次）
    auto *noticeTimer = new QTimer(this);
    noticeTimer->setInterval(8000);
    connect(noticeTimer, &QTimer::timeout, this, [this]() {
        if (!ApiService::instance().isLoggedIn() || m_currentPage == 4) return;
        ApiService::instance().inviteNotices(
            [this](const QVector<GomokuNotice> &list, const QString &error) {
                if (!error.isEmpty() || list.isEmpty()) return;
                if (list.first().id == m_lastNoticeId) return;
                m_lastNoticeId = list.first().id;
                showToast(QStringLiteral("%1 邀请你下五子棋，打开「小游戏」查看")
                              .arg(list.first().inviterName.isEmpty()
                                       ? QStringLiteral("有人")
                                       : list.first().inviterName));
            });
    });
    noticeTimer->start();

    // 会话变化：同步头像区域 / 音乐页 / 个人页 / 小游戏服务端最高分
    connect(&ApiService::instance(), &ApiService::sessionChanged, this, [this]() {
        updateUserChip();
        if (m_games) m_games->refreshAccount();
        if (m_countdown) m_countdown->refresh();
        if (m_home) m_home->refreshCountdown();
        if (m_currentPage == 1) m_music->ensureLoaded();
        if (m_currentPage == 3) m_profile->refresh();
        if (ApiService::instance().isLoggedIn()) {
            loadCloudSettings();
        } else {
            // 退出登录后重置标记，下次登录再回填一次云端设置
            m_cloudSettingsApplied = false;
        }
    });

    m_settingsSync = new QTimer(this);
    m_settingsSync->setSingleShot(true);
    m_settingsSync->setInterval(700);
    connect(m_settingsSync, &QTimer::timeout, this, &MainWindow::syncSettingsNow);
    connect(&ApiService::instance(), &ApiService::sessionExpired, this, [this]() {
        showToast(QStringLiteral("登录状态已失效，请重新登录"), true);
        updateUserChip();
    });

    connect(&PlayerEngine::instance(), &PlayerEngine::trackChanged, this, [this](const Song &) {
        updatePlayerVisibility();
    });
    connect(&PlayerEngine::instance(), &PlayerEngine::playingChanged, this, [this](bool) {
        updatePlayerVisibility();
    });
    connect(&PlayerEngine::instance(), &PlayerEngine::errorOccurred, this, [this](const QString &message) {
        showToast(message, true);
    });

    ApiService::instance().visitHome();
    checkWeather();

    QTimer::singleShot(500, this, &MainWindow::checkHealth);
    QTimer::singleShot(2800, this, [this]() {
        if (m_startup) m_startup->fadeOut();
    });

    m_healthTimer = new QTimer(this);
    m_healthTimer->setInterval(30000);
    connect(m_healthTimer, &QTimer::timeout, this, &MainWindow::checkHealth);
    m_healthTimer->start();
}

MainWindow::~MainWindow()
{
    delete m_miniPlayer;
}

void MainWindow::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    m_shell = new ShellWidget(this);
    outer->addWidget(m_shell);

    auto *shellLayout = new QVBoxLayout(m_shell);
    shellLayout->setContentsMargins(20, 18, 20, 22);
    shellLayout->setSpacing(0);

    auto *body = new QWidget(m_shell);
    body->setObjectName(QStringLiteral("shellBody"));
    body->setAttribute(Qt::WA_TranslucentBackground, true);
    shellLayout->addWidget(body);

    auto *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(18, 12, 18, 16);
    bodyLayout->setSpacing(10);

    buildHeader();
    bodyLayout->addWidget(m_topBar);

    m_stack = new QStackedWidget(body);
    bodyLayout->addWidget(m_stack, 1);

    m_playerBar = new PlayerBar(body);
    m_playerBar->hide();
    bodyLayout->addWidget(m_playerBar);

    buildPages();

    m_miniPlayer = new MiniPlayer(nullptr);

    m_glow = new GlowOverlay(m_shell);
    m_glow->setGeometry(m_shell->rect());
    m_glow->raise();

    m_particles = new ParticleOverlay(m_shell);
    m_particles->setGeometry(m_shell->rect());
    m_particles->raise();

    m_shell->installEventFilter(this);

    connect(m_playerBar, &PlayerBar::miniPlayerRequested, this, [this]() {
        m_miniPlayer->showAtCorner();
    });
    connect(m_playerBar, &PlayerBar::playRequestedWithoutTrack, this, [this]() {
        showToast(QStringLiteral("请先在音乐页选择一首歌曲"));
    });
}

void MainWindow::buildHeader()
{
    m_topBar = new QWidget;
    m_topBar->setObjectName(QStringLiteral("topBar"));
    m_topBar->setFixedHeight(56);
    m_topBar->setMouseTracking(true);
    m_topBar->installEventFilter(this);

    auto *layout = new QHBoxLayout(m_topBar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto *nav = Ui::glassPanel(QStringLiteral("navBar"), 16, m_topBar);
    nav->setFixedHeight(40);
    auto *navLayout = new QHBoxLayout(nav);
    navLayout->setContentsMargins(10, 3, 6, 3);
    navLayout->setSpacing(2);

    auto *brand = new QLabel(QStringLiteral("Heson<span style=\"color:#5EC8D8\">.</span>"), nav);
    brand->setObjectName(QStringLiteral("brandMark"));
    brand->setTextFormat(Qt::RichText);
    brand->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    navLayout->addWidget(brand);
    navLayout->addSpacing(8);

    struct NavItem
    {
        const char *icon;
        const char *text;
    };
    static const NavItem items[] = {
        {"home", "首页"},
        {"sparkles", "抽签"},
        {"tools", "工具"},
    };
    static const int pages[] = {0, 6, 2};

    for (int i = 0; i < 3; ++i) {
        auto *button = new QPushButton(QString::fromUtf8(items[i].text), nav);
        button->setObjectName(QStringLiteral("navBtn"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setIcon(Icons::get(QString::fromLatin1(items[i].icon), Config::Color::textMuted(), 15));
        button->setIconSize(QSize(15, 15));
        connect(button, &QPushButton::clicked, this, [this, i]() { switchPage(pages[i]); });
        navLayout->addWidget(button);
        m_navButtons[i] = button;
    }

    layout->addWidget(nav);
    layout->addStretch(1);

    // 天气
    auto *weatherChip = Ui::glassPanel(QStringLiteral("chip"), 16, m_topBar);
    weatherChip->setFixedHeight(38);
    auto *weatherLayout = new QHBoxLayout(weatherChip);
    weatherLayout->setContentsMargins(11, 0, 14, 0);
    weatherLayout->setSpacing(7);
    auto *weatherIcon = new QLabel(weatherChip);
    weatherIcon->setPixmap(Icons::get(QStringLiteral("cloudSun"), Config::Color::brand(), 20).pixmap(20, 20));
    weatherIcon->setFixedSize(20, 20);
    weatherIcon->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    weatherLayout->addWidget(weatherIcon);
    m_weatherLabel = Ui::label(QStringLiteral("北京 --°"), QStringLiteral("chipText"), weatherChip);
    m_weatherLabel->setMaximumWidth(150);
    weatherLayout->addWidget(m_weatherLabel);
    layout->addWidget(weatherChip);

    // 服务状态
    auto *statusChip = Ui::glassPanel(QStringLiteral("chip"), 16, m_topBar);
    statusChip->setFixedHeight(38);
    auto *statusLayout = new QHBoxLayout(statusChip);
    statusLayout->setContentsMargins(11, 0, 14, 0);
    statusLayout->setSpacing(7);
    m_statusDot = new QLabel(statusChip);
    m_statusDot->setObjectName(QStringLiteral("statusDot"));
    m_statusDot->setFixedSize(8, 8);
    m_statusDot->setProperty("online", false);
    statusLayout->addWidget(m_statusDot);
    m_statusText = Ui::label(QStringLiteral("检测中"), QStringLiteral("chipText"), statusChip);
    statusLayout->addWidget(m_statusText);
    layout->addWidget(statusChip);

    // 用户：头像 + 用户名，点击打开账号菜单（个人信息 / 注销登录）
    m_userChip = Ui::glassButton(QStringLiteral("userChip"), 16, m_topBar);
    m_userChip->setText(QStringLiteral("登录"));
    m_userChip->setCursor(Qt::PointingHandCursor);
    m_userChip->setIcon(Icons::get(QStringLiteral("user"), Config::Color::textMuted(), 18));
    m_userChip->setIconSize(QSize(18, 18));
    m_userChip->setFixedHeight(38);
    m_userChip->setMaximumWidth(190);
    connect(m_userChip, &QPushButton::clicked, this, [this]() {
        if (!ApiService::instance().isLoggedIn()) {
            openLogin();
            return;
        }

        QMenu menu(this);
        QAction *profileAction = menu.addAction(QStringLiteral("个人信息"));
        menu.addSeparator();
        QAction *logoutAction = menu.addAction(QStringLiteral("退出登录"));
        QAction *chosen = menu.exec(m_userChip->mapToGlobal(QPoint(0, m_userChip->height() + 8)));
        if (chosen == profileAction) {
            switchPage(3);
        } else if (chosen == logoutAction) {
            ApiService::instance().logout();
            switchPage(0);
            showToast(QStringLiteral("已退出登录"));
        }
    });
    layout->addWidget(m_userChip);

    // 设置
    auto *settingsButton = Ui::iconButton(QStringLiteral("settings"), QStringLiteral("iconBtn"), 18, m_topBar);
    settingsButton->setToolTip(QStringLiteral("设置"));
    connect(settingsButton, &QPushButton::clicked, this, [this, settingsButton]() {
        QMenu menu(settingsButton);
        menu.addAction(QStringLiteral("个性化设置…"), this, &MainWindow::openSettings);
        menu.addSeparator();
        menu.addAction(QStringLiteral("重新检测服务"), this, &MainWindow::checkHealth);
        menu.addAction(QStringLiteral("清空播放历史"), this, [this]() {
            AppSettings::instance().clearHistory();
            showToast(QStringLiteral("播放历史已清空"));
        });
        menu.addSeparator();
        menu.addAction(QStringLiteral("恢复默认个性化设置"), this, [this]() {
            AppSettings::instance().resetAppearance();
            Ui::applyAppTheme();
            m_shell->reloadWallpaper();
            m_home->setSectionsVisible(true);
            m_home->applyClockFont();
            applyGlow();
            applyParticles();
            scheduleSettingsSync();
            showToast(QStringLiteral("已恢复默认个性化设置"));
        });
        menu.addSeparator();
        menu.addAction(QStringLiteral("关于 Heson Desktop"), this, [this]() {
            showToast(QStringLiteral("Heson Desktop %1 · C++17 / Qt6 原生客户端").arg(Config::version()));
        });
        menu.exec(settingsButton->mapToGlobal(QPoint(0, settingsButton->height() + 6)));
    });
    layout->addWidget(settingsButton);

    layout->addSpacing(2);

    // 窗口控制
    auto *minimizeButton = Ui::iconButton(QStringLiteral("minimize"), QStringLiteral("winBtn"), 14, m_topBar);
    minimizeButton->setFixedSize(28, 28);
    minimizeButton->setToolTip(QStringLiteral("最小化"));
    connect(minimizeButton, &QPushButton::clicked, this, &QWidget::showMinimized);
    layout->addWidget(minimizeButton);

    m_maxButton = Ui::iconButton(QStringLiteral("maximize"), QStringLiteral("winBtn"), 14, m_topBar);
    m_maxButton->setFixedSize(28, 28);
    m_maxButton->setToolTip(QStringLiteral("最大化 / 还原"));
    connect(m_maxButton, &QPushButton::clicked, this, &MainWindow::toggleMaximize);
    layout->addWidget(m_maxButton);

    auto *closeButton = Ui::iconButton(QStringLiteral("close"), QStringLiteral("winClose"), 14, m_topBar);
    closeButton->setFixedSize(28, 28);
    closeButton->setToolTip(QStringLiteral("关闭"));
    connect(closeButton, &QPushButton::clicked, this, &QWidget::close);
    layout->addWidget(closeButton);
}

void MainWindow::buildPages()
{
    m_home = new HomePage(m_stack);
    m_music = new MusicPage(m_stack);
    m_profile = new ProfilePage(m_stack);
    m_tools = new ToolsPage(m_stack);
    m_games = new GamesPage(m_stack);
    m_wallpaper = new WallpaperPage(m_stack);
    m_lottery = new LotteryPage(m_stack);
    m_countdown = new CountdownPage(m_stack);
    m_changelog = new ChangelogPage(m_stack);

    m_stack->addWidget(m_home);
    m_stack->addWidget(m_music);
    m_stack->addWidget(m_tools);
    m_stack->addWidget(m_profile);
    m_stack->addWidget(m_games);
    m_stack->addWidget(m_wallpaper);
    m_stack->addWidget(m_lottery);
    m_stack->addWidget(m_countdown);
    m_stack->addWidget(m_changelog);

    connect(m_home, &HomePage::musicRequested, this, [this]() { switchPage(1); });
    connect(m_home, &HomePage::gamesRequested, this, [this]() { switchPage(4); });
    connect(m_home, &HomePage::wallpaperRequested, this, [this]() { switchPage(5); });
    connect(m_home, &HomePage::countdownRequested, this, [this]() { switchPage(7); });
    connect(m_home, &HomePage::aboutRequested, this, [this]() { switchPage(8); });
    connect(m_music, &MusicPage::loginRequested, this, &MainWindow::openLogin);
    connect(m_profile, &ProfilePage::loginRequested, this, &MainWindow::openLogin);
    connect(m_profile, &ProfilePage::notifyRequested, this, &MainWindow::showToast);
    connect(m_games, &GamesPage::loginRequested, this, &MainWindow::openLogin);
    connect(m_games, &GamesPage::notifyRequested, this, [this](const QString &message, bool error) {
        showToast(message, error);
    });
    connect(m_countdown, &CountdownPage::loginRequested, this, &MainWindow::openLogin);
    connect(m_countdown, &CountdownPage::notifyRequested, this, &MainWindow::showToast);
    connect(m_wallpaper, &WallpaperPage::previewChanged, this,
            [this]() { m_shell->reloadWallpaper(); });
    connect(m_wallpaper, &WallpaperPage::saveRequested, this, &MainWindow::syncSettingsNow);
}

void MainWindow::switchPage(int index, bool initial)
{
    if (index < 0 || index > 8) return;

    const bool changed = index != m_currentPage;
    m_currentPage = index;
    m_stack->setCurrentIndex(index);
    AppSettings::instance().setLastPage(index);
    updateNavIcons();

    if (index == 1) m_music->ensureLoaded();
    if (index == 3) m_profile->refresh();
    if (index == 7) m_countdown->refresh();

    updatePlayerVisibility();

    if (!initial && changed) {
        QWidget *page = m_stack->currentWidget();
        if (page) {
            auto *effect = new QGraphicsOpacityEffect(page);
            page->setGraphicsEffect(effect);
            auto *animation = new QPropertyAnimation(effect, "opacity", page);
            animation->setDuration(180);
            animation->setStartValue(0.0);
            animation->setEndValue(1.0);
            animation->setEasingCurve(QEasingCurve::OutCubic);
            connect(animation, &QPropertyAnimation::finished, page, [page]() {
                page->setGraphicsEffect(nullptr);
            });
            animation->start(QAbstractAnimation::DeleteWhenStopped);
        }
    }
}

void MainWindow::updateNavIcons()
{
    static const char *icons[] = {"home", "sparkles", "tools"};
    static const int pages[] = {0, 6, 2};
    for (int i = 0; i < 3; ++i) {
        if (!m_navButtons[i]) continue;
        const bool active = m_currentPage == pages[i];
        m_navButtons[i]->setChecked(active);
        m_navButtons[i]->setIcon(Icons::get(QString::fromLatin1(icons[i]),
                                            active ? Config::Color::brand()
                                                   : Config::Color::textMuted(),
                                            15));
    }
}

void MainWindow::updateUserChip()
{
    const bool loggedIn = ApiService::instance().isLoggedIn();
    const User user = AppSettings::instance().user();

    QString name = user.username;
    if (name.size() > 9) name = name.left(8) + QStringLiteral("…");
    m_userChip->setText(loggedIn ? name : QStringLiteral("登录"));
    m_userChip->setIconSize(QSize(20, 20));
    m_userChip->setIcon(Icons::get(QStringLiteral("user"),
                                   loggedIn ? Config::Color::brand() : Config::Color::textMuted(), 18));
    m_userChip->setToolTip(loggedIn ? QStringLiteral("账号设置") : QStringLiteral("登录账号"));

    if (loggedIn && !user.avatarPath.isEmpty()) {
        const QString username = user.username;
        Ui::ImageCache::instance().load(
            ApiService::instance().avatarUrl(user.avatarPath),
            [this, username](const QPixmap &pixmap) {
                if (pixmap.isNull() || !ApiService::instance().isLoggedIn()) return;
                if (AppSettings::instance().user().username != username) return;

                constexpr int side = 20;
                QPixmap square(side, side);
                square.fill(Qt::transparent);
                QPainter painter(&square);
                painter.setRenderHint(QPainter::Antialiasing, true);
                QPainterPath clip;
                clip.addEllipse(0, 0, side, side);
                painter.setClipPath(clip);
                const QPixmap cover = pixmap.scaled(side, side, Qt::KeepAspectRatioByExpanding,
                                                    Qt::SmoothTransformation);
                painter.drawPixmap((side - cover.width()) / 2, (side - cover.height()) / 2, cover);
                painter.end();
                m_userChip->setIcon(QIcon(square));
            });
    }
}

void MainWindow::updateConnection(bool online, const QString &message)
{
    const bool wasOnline = m_online;
    m_online = online;

    m_statusDot->setProperty("online", online);
    m_statusDot->style()->unpolish(m_statusDot);
    m_statusDot->style()->polish(m_statusDot);
    m_statusText->setText(online ? QStringLiteral("在线") : QStringLiteral("离线"));
    m_statusText->setToolTip(message);

    if (!online && (!m_healthChecked || wasOnline)) {
        const QString detail = message.isEmpty() ? QString() : QStringLiteral("：") + message;
        showToast(QStringLiteral("无法连接后端服务%1").arg(detail), true);
    }
    m_healthChecked = true;

    if (m_startup) m_startup->fadeOut();
}

void MainWindow::checkHealth()
{
    m_statusText->setText(QStringLiteral("检测中…"));
    QPointer<MainWindow> self(this);
    ApiService::instance().health([self](bool ok, const QString &message) {
        if (!self) return;
        self->updateConnection(ok, message);
    });
}

void MainWindow::checkWeather()
{
    QPointer<MainWindow> self(this);
    NetClient::instance().getRaw(QUrl(QStringLiteral("https://ipwho.is/")),
                                 [self](const QByteArray &body, const QString &error, int) {
        if (!self || !error.isEmpty()) return;

        const QJsonObject root = QJsonDocument::fromJson(body).object();
        if (root.value(QStringLiteral("success")).isBool()
            && !root.value(QStringLiteral("success")).toBool())
            return;

        const QString city = root.value(QStringLiteral("city")).toString();
        const double latitude = root.value(QStringLiteral("latitude")).toDouble();
        const double longitude = root.value(QStringLiteral("longitude")).toDouble();
        if (city.isEmpty()) return;

        QUrl url(QStringLiteral("https://api.open-meteo.com/v1/forecast"));
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("latitude"), QString::number(latitude, 'f', 4));
        query.addQueryItem(QStringLiteral("longitude"), QString::number(longitude, 'f', 4));
        query.addQueryItem(QStringLiteral("current"), QStringLiteral("temperature_2m"));
        url.setQuery(query);

        NetClient::instance().getRaw(url, [self, city](const QByteArray &weatherBody,
                                                       const QString &weatherError, int) {
            if (!self || !weatherError.isEmpty()) return;
            const QJsonObject object = QJsonDocument::fromJson(weatherBody).object();
            const QJsonObject current = object.value(QStringLiteral("current")).toObject();
            if (!current.contains(QStringLiteral("temperature_2m"))) return;
            const double temperature = current.value(QStringLiteral("temperature_2m")).toDouble();
            self->m_weatherLabel->setText(QStringLiteral("%1 %2°").arg(city).arg(qRound(temperature)));
        });
    });
}

void MainWindow::openLogin()
{
    LoginDialog dialog(this);
    connect(&dialog, &LoginDialog::loggedIn, this, [this]() {
        updateUserChip();
        m_profile->refresh();
        m_games->refreshAccount();
        if (m_currentPage == 1) m_music->ensureLoaded();
        showToast(QStringLiteral("登录成功"));
    });
    dialog.exec();
}

void MainWindow::openSettings()
{
    if (!m_settings) {
        m_settings = new SettingsDialog(this);
        connect(m_settings, &SettingsDialog::appearancePreview, this, [this]() {
            m_shell->refreshVideoMask();
            m_shell->update();
            scheduleSettingsSync();
        });
        connect(m_settings, &SettingsDialog::cardAlphaChanged, this, [this]() {
            m_shell->refreshCardBlur();
            Ui::applyAppTheme();
            m_shell->update();
            scheduleSettingsSync();
        });
        connect(m_settings, &SettingsDialog::glowChanged, this, [this]() {
            applyGlow();
            scheduleSettingsSync();
        });
        connect(m_settings, &SettingsDialog::clockFontChanged, this, [this]() {
            m_home->applyClockFont();
            scheduleSettingsSync();
        });
        connect(m_settings, &SettingsDialog::homeLayoutChanged, this, [this]() {
            m_home->setSectionsVisible(AppSettings::instance().homeSectionsVisible());
        });
        connect(m_settings, &SettingsDialog::particlesChanged, this, [this]() {
            applyParticles();
        });
    }
    m_settings->exec();
}

void MainWindow::applyParticles()
{
    if (!m_particles) return;

    m_particles->setGeometry(m_shell->rect());
    if (AppSettings::instance().particlesEnabled()) {
        m_particles->show();
        m_particles->raise();
    } else {
        m_particles->clearParticles();
        m_particles->hide();
    }
}

void MainWindow::applyGlow()
{
    if (!m_glow) return;

    m_glow->setGeometry(m_shell->rect());
    m_glow->setParameters(AppSettings::instance().glowSize(),
                          AppSettings::instance().glowBrightness());
    if (AppSettings::instance().glassGlow()) {
        m_glow->show();
        m_glow->raise();
        if (m_particles) m_particles->raise();
    } else {
        m_glow->hide();
    }
}

void MainWindow::loadCloudSettings()
{
    if (!ApiService::instance().isLoggedIn()) return;
    // 每次登录只回填一次，避免会话变化 / 重新拉取时把用户刚调好的模糊度改回去
    if (m_cloudSettingsApplied) return;

    ApiService::instance().cloudSettings([this](const CloudSettings &cloud, const QString &error) {
        if (!error.isEmpty()) return;
        m_cloudSettingsApplied = true;

        if (cloud.mask >= 0) AppSettings::instance().setMaskAlpha(cloud.mask);
        // 边界校验：模糊度只接受 0–20px；旧版 0–100 的历史值不合法，保持本地值不动
        if (cloud.cardBlur >= 0 && cloud.cardBlur <= 20)
            AppSettings::instance().setCardBlur(cloud.cardBlur);
        if (cloud.glowSize >= 0) AppSettings::instance().setGlowSize(cloud.glowSize);
        if (cloud.glowBrightness >= 0)
            AppSettings::instance().setGlowBrightness(cloud.glowBrightness);
        AppSettings::instance().setGlassGlow(cloud.glow);

        if (!cloud.wallpaper.isEmpty())
            AppSettings::instance().applyWallpaperJson(cloud.wallpaper);
        if (!cloud.clockFont.isEmpty())
            AppSettings::instance().setClockFont(cloud.clockFont);

        m_appliedCardAlpha = AppSettings::instance().cardAlpha();
        Ui::applyAppTheme();
        m_home->applyClockFont();
        m_shell->reloadWallpaper();
        applyGlow();
    });
}

void MainWindow::scheduleSettingsSync()
{
    if (m_settingsSync) m_settingsSync->start();
}

void MainWindow::syncSettingsNow()
{
    if (!ApiService::instance().isLoggedIn()) return;

    QJsonObject other;
    other.insert(QStringLiteral("mask"), int(AppSettings::instance().maskAlpha()));
    other.insert(QStringLiteral("card"), 3);
    other.insert(QStringLiteral("cardBlur"), AppSettings::instance().cardBlur());
    other.insert(QStringLiteral("glow"), AppSettings::instance().glassGlow());
    other.insert(QStringLiteral("glowSize"), AppSettings::instance().glowSize());
    other.insert(QStringLiteral("glowBrightness"), AppSettings::instance().glowBrightness());
    other.insert(QStringLiteral("clockFont"), AppSettings::instance().clockFont());

    QJsonObject body;
    body.insert(QStringLiteral("wallpaper"), AppSettings::instance().wallpaperJson());
    body.insert(QStringLiteral("theme"), QStringLiteral("dark"));
    body.insert(QStringLiteral("otherConfig"), other);

    ApiService::instance().saveCloudSettings(body, [this](const QString &error) {
        if (!error.isEmpty()) showToast(QStringLiteral("个性化设置同步失败：%1").arg(error), true);
    });
}

void MainWindow::updatePlayerVisibility()
{
    const bool musicPage = m_currentPage == 1;
    if (m_playerBar->isVisible() != musicPage) {
        m_playerBar->setVisible(musicPage);
        if (musicPage) m_playerBar->syncFromEngine();
    }

    auto &engine = PlayerEngine::instance();
    if (musicPage) {
        m_miniPlayer->hide();
        return;
    }

    if (AppSettings::instance().miniPlayerEnabled() && engine.hasTrack() && engine.isPlaying()
        && !m_miniPlayer->isVisible())
        m_miniPlayer->showAtCorner();
}

void MainWindow::toggleMaximize()
{
    if (isMaximized()) showNormal();
    else showMaximized();

    if (m_maxButton) {
        m_maxButton->setIcon(Icons::get(isMaximized() ? QStringLiteral("restore")
                                                      : QStringLiteral("maximize"),
                                        Config::Color::text(), 14));
    }
}

void MainWindow::centerOnScreen()
{
    if (QScreen *screen = QGuiApplication::primaryScreen())
        move(screen->availableGeometry().center() - QPoint(width() / 2, height() / 2));
}

void MainWindow::showToast(const QString &message, bool error)
{
    if (!m_toast) {
        m_toast = new QLabel(m_shell);
        m_toast->setObjectName(QStringLiteral("toast"));
        m_toast->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        m_toast->setGraphicsEffect(new QGraphicsOpacityEffect(m_toast));
        m_toast->hide();

        m_toastTimer = new QTimer(this);
        m_toastTimer->setSingleShot(true);
        connect(m_toastTimer, &QTimer::timeout, this, [this]() {
            if (!m_toast) return;
            auto *effect = qobject_cast<QGraphicsOpacityEffect *>(m_toast->graphicsEffect());
            if (!effect) {
                m_toast->hide();
                return;
            }
            auto *animation = new QPropertyAnimation(effect, "opacity", m_toast);
            animation->setDuration(240);
            animation->setStartValue(1.0);
            animation->setEndValue(0.0);
            connect(animation, &QPropertyAnimation::finished, m_toast, &QWidget::hide);
            animation->start(QAbstractAnimation::DeleteWhenStopped);
        });
    }

    m_toast->setText(message);
    m_toast->setProperty("error", error);
    m_toast->style()->unpolish(m_toast);
    m_toast->style()->polish(m_toast);
    m_toast->adjustSize();

    if (auto *effect = qobject_cast<QGraphicsOpacityEffect *>(m_toast->graphicsEffect()))
        effect->setOpacity(1.0);

    positionToast();
    m_toast->raise();
    m_toast->show();
    m_toastTimer->start(2400);
}

void MainWindow::positionToast()
{
    if (!m_toast) return;
    const int toastY = m_shell->height() - (m_playerBar && m_playerBar->isVisible()
                                                ? m_playerBar->height() + 56
                                                : 56);
    m_toast->move(qMax(0, (m_shell->width() - m_toast->width()) / 2), qMax(0, toastY));
}

Qt::Edges MainWindow::edgesAt(const QPoint &position) const
{
    constexpr int edge = 14;
    Qt::Edges edges;
    if (position.x() <= edge) edges |= Qt::LeftEdge;
    if (position.x() >= width() - edge) edges |= Qt::RightEdge;
    if (position.y() <= edge) edges |= Qt::TopEdge;
    if (position.y() >= height() - edge) edges |= Qt::BottomEdge;
    return edges;
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    if (m_shell) m_shell->setMaximized(isMaximized());
    if (m_startup && m_shell) m_startup->setGeometry(m_shell->rect());
    if (m_glow && m_shell) {
        m_glow->setGeometry(m_shell->rect());
        if (m_glow->isVisible()) m_glow->raise();
    }
    if (m_particles && m_shell) {
        m_particles->setGeometry(m_shell->rect());
        m_particles->raise();
    }
    if (m_startup && m_startup->isVisible()) m_startup->raise();
    positionToast();
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::MouseMove) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        const QPoint global = mouse->globalPosition().toPoint();
        const bool blocked = QApplication::activeModalWidget() || QApplication::activePopupWidget();

        if (!blocked && m_particles && m_particles->isVisible()) {
            const QPoint position = m_particles->mapFromGlobal(global);
            if (m_particles->rect().contains(position)) m_particles->spawn(position);
        }
        if (m_glow && m_glow->isVisible()) {
            const QPoint local = m_glow->mapFromGlobal(global);
            if (blocked || !m_shell->rect().contains(m_shell->mapFromGlobal(global)))
                m_glow->track(QPointF(-10000, -10000));
            else
                m_glow->track(local);
        }
    }

    if (watched == m_topBar) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton && windowHandle()) {
                windowHandle()->startSystemMove();
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonDblClick) {
            toggleMaximize();
            return true;
        }
    }

    if (watched == m_shell) {
        if (event->type() == QEvent::MouseMove) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            const Qt::Edges edges = edgesAt(mouse->position().toPoint());
            if ((edges.testFlag(Qt::LeftEdge) && edges.testFlag(Qt::TopEdge))
                || (edges.testFlag(Qt::RightEdge) && edges.testFlag(Qt::BottomEdge)))
                setCursor(Qt::SizeFDiagCursor);
            else if ((edges.testFlag(Qt::RightEdge) && edges.testFlag(Qt::TopEdge))
                     || (edges.testFlag(Qt::LeftEdge) && edges.testFlag(Qt::BottomEdge)))
                setCursor(Qt::SizeBDiagCursor);
            else if (edges.testFlag(Qt::LeftEdge) || edges.testFlag(Qt::RightEdge))
                setCursor(Qt::SizeHorCursor);
            else if (edges.testFlag(Qt::TopEdge) || edges.testFlag(Qt::BottomEdge))
                setCursor(Qt::SizeVerCursor);
            else
                unsetCursor();
        } else if (event->type() == QEvent::MouseButtonPress) {
            auto *mouse = static_cast<QMouseEvent *>(event);
            if (mouse->button() == Qt::LeftButton) {
                const Qt::Edges edges = edgesAt(mouse->position().toPoint());
                if (edges != Qt::Edges() && windowHandle()
                    && windowHandle()->startSystemResize(edges))
                    return true;
            }
        }
    }

    return QWidget::eventFilter(watched, event);
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    AppSettings::instance().setWindowGeometry(saveGeometry());
    AppSettings::instance().setWindowMaximized(isMaximized());
    if (ApiService::instance().isLoggedIn()) ApiService::instance().heartbeat(false);
    if (m_miniPlayer) m_miniPlayer->hide();
    QWidget::closeEvent(event);
}
