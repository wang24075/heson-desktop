#pragma once

/**
 * 壁纸切换（与网页 /wallpaper/ 同步）：
 *   默认背景 / 静态图片 / 动态视频 / 纯色
 * 列表来自站点 /images/list.json、/videos/list.json，缩略图走后端 /api/wallpaper/thumb，
 * 保存后写入 /api/settings，网页与客户端共用同一份配置。
 */

#include <QVector>
#include <QWidget>

class QGridLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QToolButton;

class WallpaperPage : public QWidget
{
    Q_OBJECT
public:
    explicit WallpaperPage(QWidget *parent = nullptr);

    void refresh();

signals:
    /** 仅本地预览变化，需要重新加载背景 */
    void previewChanged();
    /** 用户点击保存，需要把配置同步到后端 */
    void saveRequested();

protected:
    void showEvent(QShowEvent *event) override;

private:
    void buildUi();
    QWidget *buildDefaultPage();
    QWidget *buildImagePage();
    QWidget *buildVideoPage();
    QWidget *buildColorPage();
    void showMode(const QString &mode);
    void loadLists();
    void loadImageGrid(QGridLayout *grid, const QString &type);
    void select(const QString &mode, const QString &src, const QString &color, bool preview);
    void updateSelectionButtons();
    void save();
    void setStatus(const QString &text, bool error = false);

    QPushButton *m_tabs[4] = {nullptr, nullptr, nullptr, nullptr};
    QStackedWidget *m_stack = nullptr;

    QGridLayout *m_imageGrid = nullptr;
    QGridLayout *m_videoGrid = nullptr;
    QLabel *m_imageStatus = nullptr;
    QLabel *m_videoStatus = nullptr;
    QLineEdit *m_colorEdit = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_saveButton = nullptr;

    QVector<QToolButton *> m_tiles;
    QString m_mode = QStringLiteral("default");
    QString m_src;
    QString m_color = QStringLiteral("#0b1220");
    bool m_loaded = false;
};
