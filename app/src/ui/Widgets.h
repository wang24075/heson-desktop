#pragma once

/**
 * 通用复用控件与工具函数：玻璃卡片、标题、圆角图片、异步图片缓存、
 * 加载指示器、圆形头像、磨砂弹窗基类。
 */

#include "core/Models.h"

#include <QColor>
#include <QDialog>
#include <QFrame>
#include <QHash>
#include <QLabel>
#include <QPixmap>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QSet>
#include <QUrl>
#include <QVector>
#include <QWidget>

#include <functional>

class QLineEdit;
class QPushButton;
class QVBoxLayout;
class QNetworkAccessManager;
class QMouseEvent;
class QShowEvent;
class QScrollArea;
class QResizeEvent;

namespace Ui {

/** 当前壁纸的模糊快照，供首页快捷卡片做毛玻璃背景 */
struct Backdrop
{
    static QPixmap &wallpaper(); // 窗口内容区大小的清晰壁纸
    static QPixmap &blurred();   // 20px + saturate(140%) 的模糊壁纸
    static QRect &body();        // 壁纸在窗口中的位置
};

/** 页面容器：内容列最大 980px、自动居中，可选整页滚动 */
class PageContainer : public QWidget
{
    Q_OBJECT
public:
    explicit PageContainer(bool scrollable, int minWidth = 620, int maxWidth = 980,
                           QWidget *parent = nullptr);

    QVBoxLayout *contentLayout() const { return m_contentLayout; }
    QWidget *contentWidget() const { return m_content; }

protected:
    void resizeEvent(QResizeEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void applyWidth(int availableWidth);

    bool m_scrollable;
    int m_minWidth;
    int m_maxWidth;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_content = nullptr;
    QVBoxLayout *m_contentLayout = nullptr;
};

QFrame *card(QWidget *parent = nullptr);

/**
 * 玻璃面板：绘制 Ui::Backdrop 的模糊快照 + 3% 白底 + 细边框，
 * 用于搜索框、导航栏、播放条等，视觉与首页卡片保持一致。
 */
class GlassPanel : public QFrame
{
    Q_OBJECT
public:
    explicit GlassPanel(int radius, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_radius;
};

QFrame *glassPanel(const QString &objectName, int radius, QWidget *parent = nullptr);

/** 通知所有玻璃控件：模糊底图已更新，缓存的玻璃效果需要重绘 */
void notifyBackdropChanged();

/** 玻璃按钮：模糊底图 + 3% 白底 + 描边，用于右上角 chip 与首页快捷图标按钮 */
class GlassButton : public QPushButton
{
    Q_OBJECT
public:
    explicit GlassButton(int radius, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_radius;
};

QPushButton *glassButton(const QString &objectName, int radius, QWidget *parent = nullptr);

/** 在控件内绘制玻璃底：模糊背景 + 背景遮罩 + 白色 tint + 边框（圆角 radius） */
void paintGlass(QWidget *widget, qreal radius, int tint = 8, int border = 40);
QLabel *label(const QString &text, const QString &objectName = QString(), QWidget *parent = nullptr);
QPushButton *button(const QString &text, const QString &objectName, const QString &iconName = QString(),
                    const QColor &iconColor = QColor(0xF2, 0xF5, 0xF7), QWidget *parent = nullptr);
QPushButton *iconButton(const QString &iconName, const QString &objectName = QStringLiteral("iconBtn"),
                        int size = 18, QWidget *parent = nullptr);
QWidget *sectionTitle(const QString &title, const QString &subtitle = QString(), QWidget *parent = nullptr);

/** 排行榜行：名次 / 用户名 / 数值（分数或胜率）/ 附加说明，支持本人高亮与前三名奖牌色 */
struct RankRow
{
    int rank = 0;
    QString name;
    QString value;
    QString meta;
    bool isSelf = false;
};

/** 通用排行榜列表：负责加载中 / 空 / 失败 / 数据四种状态 */
class RankList : public QWidget
{
    Q_OBJECT
public:
    explicit RankList(QWidget *parent = nullptr);
    void setRows(const QVector<RankRow> &rows);
    void showMessage(const QString &text);

private:
    void clearRows();

    QVBoxLayout *m_layout = nullptr;
    QLabel *m_message = nullptr;
    QVector<QWidget *> m_rows;
};

/**
 * 应用整体样式：读取 :/style.qss，并按「卡片透明度」设置生成覆盖段后应用到 QApplication。
 * 设置变化时再次调用即可实时生效，无需重启。
 */
void applyAppTheme();

QPixmap roundedPixmap(const QPixmap &source, int radius, const QSize &target = QSize());
QString formatDuration(int seconds);
QString formatTimestamp(qint64 milliseconds);

/** 内存级异步图片缓存（头像、封面），失败后不再重复请求 */
class ImageCache : public QObject
{
    Q_OBJECT
public:
    static ImageCache &instance();
    void load(const QUrl &url, std::function<void(const QPixmap &)> callback);

private:
    explicit ImageCache(QObject *parent = nullptr);
    QNetworkAccessManager *m_manager = nullptr;
    QHash<QString, QPixmap> m_cache;
    QHash<QString, QVector<std::function<void(const QPixmap &)>>> m_waiters;
    QSet<QString> m_pending;
};

/** 旋转加载指示器 */
class Spinner : public QWidget
{
    Q_OBJECT
public:
    explicit Spinner(int size = 28, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_angle = 0;
};

/** 圆形头像：有图显示图片，无图显示首字渐变圆 */
class AvatarView : public QWidget
{
    Q_OBJECT
public:
    explicit AvatarView(int size, QWidget *parent = nullptr);
    void setUser(const User &user);
    void setAvatarPath(const QString &path);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_size;
    QPixmap m_pixmap;
    QString m_initial = QStringLiteral("H");
};

/** 磨砂弹窗基类：自定义标题、输入框、提交按钮、错误提示，可拖动 */
class CardDialog : public QDialog
{
    Q_OBJECT
public:
    explicit CardDialog(const QString &title, QWidget *parent = nullptr);

    QVBoxLayout *body() const { return m_body; }
    QLineEdit *addInput(const QString &labelText, const QString &placeholder, bool password = false);
    void setSubmitText(const QString &text);
    void onSubmit(std::function<void()> handler);
    void showError(const QString &error);
    void clearError();
    void setBusy(bool busy);

protected:
    void showEvent(QShowEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QFrame *m_card = nullptr;
    QVBoxLayout *m_body = nullptr;
    QPushButton *m_submit = nullptr;
    QLabel *m_error = nullptr;
    std::function<void()> m_handler;
    QPoint m_dragOffset;
    bool m_dragging = false;
    QString m_submitText = QStringLiteral("确定");
};

} // namespace Ui
