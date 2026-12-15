#pragma once

/**
 * 个性化设置弹窗（与网页首页右上角设置面板对应）：
 *   背景遮罩 / 卡片透明度 / 搜索联想 / 首页区块显隐 / 玻璃高光 / 鼠标跟随粒子
 * 配置会同步到后端账号（/api/settings），与网页保持一致。
 */

#include <QDialog>
#include <QPoint>

class QLabel;
class QPushButton;
class QSlider;
class QTimer;
class QVBoxLayout;

class SettingsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent = nullptr);

signals:
    void appearancePreview();  // 遮罩拖动：仅重绘，不重建样式
    void cardAlphaChanged();   // 卡片透明度提交：重建样式
    void glowChanged();        // 玻璃高光参数变化
    void clockFontChanged();   // 时钟字体变化
    void homeLayoutChanged();  // 首页区块显隐
    void particlesChanged();   // 粒子开关

protected:
    void showEvent(QShowEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void buildUi();
    QWidget *addSliderRow(QVBoxLayout *layout, const QString &title,
                          QSlider *&slider, QLabel *&valueLabel, int minimum, int maximum, int value);
    QWidget *addSwitchRow(QVBoxLayout *layout, const QString &title, bool checked,
                          const QString &hint, QPushButton *&button);

    QPoint m_dragOffset;
    bool m_dragging = false;
    QTimer *m_maskTimer = nullptr;
    QTimer *m_glowTimer = nullptr;
};
