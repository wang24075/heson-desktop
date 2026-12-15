#include "ui/SettingsDialog.h"

#include "config.h"
#include "core/AppSettings.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QProcess>
#include <QPushButton>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSlider>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace {

/**
 * 可点击跳转、也可拖动的水平滑块。
 * 原生 QSlider 只有 4px 高的轨道能接收点击，这里把整条控件高度都变成命中区域：
 * 点轨道任意位置直接跳到该值，并按住继续拖动。
 */
class ClickableSlider : public QSlider
{
public:
    explicit ClickableSlider(QWidget *parent = nullptr)
        : QSlider(Qt::Horizontal, parent)
    {
        setMinimumHeight(22);
        setCursor(Qt::PointingHandCursor);
        // 标记当前的值变化是否来自真实鼠标交互（点击 / 拖动）
        setProperty("userInteracting", false);
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton) {
            QSlider::mousePressEvent(event);
            return;
        }
        setProperty("userInteracting", true);
        // 点在手柄上：交给基类正常拖动
        if (handleRect().contains(event->position().toPoint())) {
            QSlider::mousePressEvent(event);
            return;
        }
        setValue(valueAt(event->position().toPoint()));
        setSliderDown(true); // 按下后继续拖动，松开时发出 sliderReleased
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent *event) override
    {
        if (!isSliderDown()) {
            QSlider::mouseMoveEvent(event);
            return;
        }
        setValue(valueAt(event->position().toPoint()));
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && isSliderDown()) {
            setSliderDown(false);
            event->accept();
            setProperty("userInteracting", false);
            return;
        }
        QSlider::mouseReleaseEvent(event);
        setProperty("userInteracting", false);
    }

    /**
     * 滚轮只在滑块已获得焦点时才改值。
     * 否则鼠标只是滑过滑块、滚轮想滚页面时会把模糊度改掉，看起来像“自动滑动”。
     */
    void wheelEvent(QWheelEvent *event) override
    {
        if (!hasFocus()) {
            event->ignore();
            return;
        }
        QSlider::wheelEvent(event);
    }

private:
    QRect handleRect() const
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        return style()->subControlRect(QStyle::CC_Slider, &option, QStyle::SC_SliderHandle, this);
    }

    /** 按手柄中心位置把 x 坐标映射成数值，两端不会出现偏移 */
    int valueAt(const QPoint &pos) const
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        const QRect groove = style()->subControlRect(QStyle::CC_Slider, &option,
                                                     QStyle::SC_SliderGroove, this);
        const int half = qMax(1, handleRect().width() / 2);
        const int span = qMax(1, groove.width() - half * 2);
        const int offset = qBound(0, pos.x() - groove.x() - half, span);
        return minimum() + qRound(double(offset) * (maximum() - minimum()) / span);
    }
};

} // namespace

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);
    buildUi();
}

QWidget *SettingsDialog::addSliderRow(QVBoxLayout *layout, const QString &title,
                                      QSlider *&slider, QLabel *&valueLabel,
                                      int minimum, int maximum, int value)
{
    auto *holder = new QWidget;
    auto *holderLayout = new QVBoxLayout(holder);
    holderLayout->setContentsMargins(0, 0, 0, 0);
    holderLayout->setSpacing(5);

    auto *header = new QHBoxLayout();
    header->setSpacing(8);
    header->addWidget(Ui::label(title, QStringLiteral("fieldLabel"), holder));
    header->addStretch(1);
    valueLabel = Ui::label(QString(), QStringLiteral("sliderValue"), holder);
    header->addWidget(valueLabel);
    holderLayout->addLayout(header);

    slider = new ClickableSlider(holder);
    slider->setRange(minimum, maximum);
    slider->setValue(value);
    holderLayout->addWidget(slider);

    layout->addWidget(holder);
    return holder;
}

QWidget *SettingsDialog::addSwitchRow(QVBoxLayout *layout, const QString &title, bool checked,
                                      const QString &hint, QPushButton *&button)
{
    auto *holder = new QWidget;
    auto *holderLayout = new QHBoxLayout(holder);
    holderLayout->setContentsMargins(0, 2, 0, 2);
    holderLayout->setSpacing(10);

    auto *texts = new QVBoxLayout();
    texts->setSpacing(2);
    texts->addWidget(Ui::label(title, QStringLiteral("fieldLabel"), holder));
    if (!hint.isEmpty()) texts->addWidget(Ui::label(hint, QStringLiteral("smallMuted"), holder));
    holderLayout->addLayout(texts, 1);

    button = new QPushButton(holder);
    button->setObjectName(QStringLiteral("switchBtn"));
    button->setCheckable(true);
    button->setChecked(checked);
    button->setCursor(Qt::PointingHandCursor);
    button->setText(checked ? QStringLiteral("开启") : QStringLiteral("关闭"));
    button->setFixedWidth(58);
    connect(button, &QPushButton::toggled, button, [button](bool on) {
        button->setText(on ? QStringLiteral("开启") : QStringLiteral("关闭"));
    });
    holderLayout->addWidget(button);

    layout->addWidget(holder);
    return holder;
}

void SettingsDialog::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(6, 6, 6, 6);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("dialogCard"));
    card->setFixedWidth(440);
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(14);

    auto *header = new QHBoxLayout();
    header->addWidget(Ui::label(QStringLiteral("个性化设置"), QStringLiteral("dialogTitle"), card));
    header->addStretch(1);
    auto *close = Ui::iconButton(QStringLiteral("close"), QStringLiteral("ghostIconBtn"), 15, card);
    close->setFixedSize(28, 28);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    header->addWidget(close);
    layout->addLayout(header);

    layout->addWidget(Ui::label(QStringLiteral("卡片透明度固定为 3%；卡片模糊度控制玻璃卡片的雾化程度。"),
                                QStringLiteral("smallMuted"), card));

    // 拖动期间 60ms 节流，避免每次 valueChanged 都重绘 / 重建样式造成卡顿
    m_maskTimer = new QTimer(this);
    m_maskTimer->setSingleShot(true);
    m_maskTimer->setInterval(60);
    connect(m_maskTimer, &QTimer::timeout, this, &SettingsDialog::appearancePreview);

    m_glowTimer = new QTimer(this);
    m_glowTimer->setSingleShot(true);
    m_glowTimer->setInterval(60);
    connect(m_glowTimer, &QTimer::timeout, this, &SettingsDialog::glowChanged);

    QSlider *maskSlider = nullptr;
    QLabel *maskValue = nullptr;
    addSliderRow(layout, QStringLiteral("背景遮罩"), maskSlider, maskValue, 0, 100,
                 int(AppSettings::instance().maskAlpha()));
    maskValue->setText(QStringLiteral("%1%").arg(maskSlider->value()));
    connect(maskSlider, &QSlider::valueChanged, this, [this, maskValue](int value) {
        AppSettings::instance().setMaskAlpha(value);
        maskValue->setText(QStringLiteral("%1%").arg(value));
        if (m_maskTimer && !m_maskTimer->isActive()) m_maskTimer->start();
    });

    QSlider *cardSlider = nullptr;
    QLabel *cardValue = nullptr;
    addSliderRow(layout, QStringLiteral("卡片模糊度"), cardSlider, cardValue, 0, 20,
                 AppSettings::instance().cardBlur());
    cardValue->setText(QStringLiteral("%1 px").arg(cardSlider->value()));
    // 只有用户按住滑块（点击 / 拖动）时才写入设置：
    // 代码里的 setValue（恢复默认、云同步回填）不会改动模糊值，避免“自动变化”
    connect(cardSlider, &QSlider::valueChanged, this, [this, cardSlider, cardValue](int value) {
        cardValue->setText(QStringLiteral("%1 px").arg(value));
        if (!cardSlider->property("userInteracting").toBool()) return;
        // 边界校验：0–20px，异常值一律忽略
        if (value < 0 || value > 20) return;
        AppSettings::instance().setCardBlur(value);
    });
    connect(cardSlider, &QSlider::sliderReleased, this, &SettingsDialog::cardAlphaChanged);

    QPushButton *glowButton = nullptr;
    addSwitchRow(layout, QStringLiteral("玻璃卡片高光"),
                 AppSettings::instance().glassGlow(),
                 QStringLiteral("卡片上的柔光跟随鼠标移动"), glowButton);

    QSlider *glowSizeSlider = nullptr;
    QLabel *glowSizeValue = nullptr;
    addSliderRow(layout, QStringLiteral("高光大小"), glowSizeSlider, glowSizeValue, 60, 400,
                 AppSettings::instance().glowSize());
    glowSizeValue->setText(QStringLiteral("%1 px").arg(glowSizeSlider->value()));

    QSlider *glowBrightnessSlider = nullptr;
    QLabel *glowBrightnessValue = nullptr;
    addSliderRow(layout, QStringLiteral("高光强度"), glowBrightnessSlider, glowBrightnessValue,
                 20, 200, AppSettings::instance().glowBrightness());
    glowBrightnessValue->setText(QStringLiteral("%1%").arg(glowBrightnessSlider->value()));

    glowSizeSlider->setEnabled(glowButton->isChecked());
    glowBrightnessSlider->setEnabled(glowButton->isChecked());

    connect(glowButton, &QPushButton::toggled, this,
            [this, glowSizeSlider, glowBrightnessSlider](bool on) {
        AppSettings::instance().setGlassGlow(on);
        glowSizeSlider->setEnabled(on);
        glowBrightnessSlider->setEnabled(on);
        emit glowChanged();
    });
    connect(glowSizeSlider, &QSlider::valueChanged, this, [this, glowSizeValue](int value) {
        AppSettings::instance().setGlowSize(value);
        glowSizeValue->setText(QStringLiteral("%1 px").arg(value));
        if (m_glowTimer && !m_glowTimer->isActive()) m_glowTimer->start();
    });
    connect(glowBrightnessSlider, &QSlider::valueChanged, this,
            [this, glowBrightnessValue](int value) {
        AppSettings::instance().setGlowBrightness(value);
        glowBrightnessValue->setText(QStringLiteral("%1%").arg(value));
        if (m_glowTimer && !m_glowTimer->isActive()) m_glowTimer->start();
    });

    // 界面缩放（写入 QSettings，重启后生效）
    auto *scaleRow = new QHBoxLayout();
    scaleRow->setSpacing(10);
    auto *scaleTexts = new QVBoxLayout();
    scaleTexts->setSpacing(2);
    scaleTexts->addWidget(Ui::label(QStringLiteral("界面缩放"), QStringLiteral("fieldLabel"), card));
    scaleTexts->addWidget(Ui::label(QStringLiteral("默认 130%（实际 150%），重启客户端后生效"),
                                    QStringLiteral("smallMuted"), card));
    scaleRow->addLayout(scaleTexts, 1);
    auto *scaleCombo = new QComboBox(card);
    scaleCombo->setObjectName(QStringLiteral("field"));
    const QList<int> scalePercents = {90, 100, 110, 120, 130};
    for (int percent : scalePercents)
        scaleCombo->addItem(QStringLiteral("%1%").arg(percent), percent);
    scaleCombo->setFixedWidth(96);
    const int currentPercent = qRound(AppSettings::instance().uiScale() * 100.0);
    const int currentIndex = scaleCombo->findData(currentPercent);
    scaleCombo->setCurrentIndex(currentIndex >= 0 ? currentIndex : 4);
    scaleRow->addWidget(scaleCombo);
    layout->addLayout(scaleRow);
    connect(scaleCombo, &QComboBox::currentIndexChanged, this, [scaleCombo](int index) {
        AppSettings::instance().setUiScale(scaleCombo->itemData(index).toInt() / 100.0);
    });

    // 时钟字体（随账号同步）
    auto *fontRow = new QHBoxLayout();
    fontRow->setSpacing(10);
    auto *fontTexts = new QVBoxLayout();
    fontTexts->setSpacing(2);
    fontTexts->addWidget(Ui::label(QStringLiteral("时钟字体"), QStringLiteral("fieldLabel"), card));
    fontTexts->addWidget(Ui::label(QStringLiteral("首页时钟的字体样式，随账号同步"),
                                   QStringLiteral("smallMuted"), card));
    fontRow->addLayout(fontTexts, 1);
    auto *fontCombo = new QComboBox(card);
    fontCombo->setObjectName(QStringLiteral("field"));
    fontCombo->addItem(QStringLiteral("默认"), QStringLiteral("auto"));
    fontCombo->addItem(QStringLiteral("无衬线"), QStringLiteral("sans"));
    fontCombo->addItem(QStringLiteral("衬线"), QStringLiteral("serif"));
    fontCombo->addItem(QStringLiteral("等宽"), QStringLiteral("mono"));
    fontCombo->addItem(QStringLiteral("楷体"), QStringLiteral("kai"));
    fontCombo->setFixedWidth(96);
    const int fontIndex = fontCombo->findData(AppSettings::instance().clockFont());
    fontCombo->setCurrentIndex(fontIndex >= 0 ? fontIndex : 0);
    fontRow->addWidget(fontCombo);
    layout->addLayout(fontRow);
    connect(fontCombo, &QComboBox::currentIndexChanged, this, [this, fontCombo](int index) {
        AppSettings::instance().setClockFont(fontCombo->itemData(index).toString());
        emit clockFontChanged();
    });

    auto *divider = new QFrame(card);
    divider->setObjectName(QStringLiteral("cardDivider"));
    divider->setFixedHeight(1);
    divider->setAttribute(Qt::WA_StyledBackground, true);
    layout->addWidget(divider);

    QPushButton *suggestButton = nullptr;
    addSwitchRow(layout, QStringLiteral("搜索联想"),
                 AppSettings::instance().searchSuggest(),
                 QStringLiteral("输入时展示 Bing 联想词与搜索历史"), suggestButton);
    connect(suggestButton, &QPushButton::toggled, this, [](bool on) {
        AppSettings::instance().setSearchSuggest(on);
    });

    QPushButton *sectionsButton = nullptr;
    addSwitchRow(layout, QStringLiteral("首页快捷入口与关于我"),
                 AppSettings::instance().homeSectionsVisible(),
                 QStringLiteral("关闭后首页只保留时钟、搜索与图标"), sectionsButton);
    connect(sectionsButton, &QPushButton::toggled, this, [this](bool on) {
        AppSettings::instance().setHomeSectionsVisible(on);
        emit homeLayoutChanged();
    });

    QPushButton *particlesButton = nullptr;
    addSwitchRow(layout, QStringLiteral("鼠标跟随粒子特效"),
                 AppSettings::instance().particlesEnabled(),
                 QStringLiteral("鼠标移动时洒出青蓝 / 玫红 / 金色光点"), particlesButton);
    connect(particlesButton, &QPushButton::toggled, this, [this](bool on) {
        AppSettings::instance().setParticlesEnabled(on);
        emit particlesChanged();
    });

    auto *footer = new QHBoxLayout();
    footer->setSpacing(8);
    auto *restore = Ui::button(QStringLiteral("恢复默认设置"), QStringLiteral("glassBtn"),
                               QStringLiteral("refresh"), Config::Color::text(), card);
    restore->setMinimumHeight(32);
    footer->addWidget(restore);
    auto *restart = Ui::button(QStringLiteral("重启应用"), QStringLiteral("glassBtn"),
                               QStringLiteral("refresh"), Config::Color::text(), card);
    restart->setMinimumHeight(32);
    restart->setToolTip(QStringLiteral("应用界面缩放等需要重启的设置"));
    footer->addWidget(restart);
    footer->addStretch(1);
    auto *done = Ui::button(QStringLiteral("完成"), QStringLiteral("brandBtn"), QString(),
                            Config::Color::onBrand(), card);
    done->setMinimumHeight(32);
    footer->addWidget(done);
    layout->addLayout(footer);

    connect(done, &QPushButton::clicked, this, &QDialog::accept);
    connect(restart, &QPushButton::clicked, this, []() {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {});
        QCoreApplication::quit();
    });
    connect(restore, &QPushButton::clicked, this, [this, maskSlider, cardSlider,
                                                   glowButton, glowSizeSlider, glowBrightnessSlider,
                                                   maskValue, cardValue,
                                                   glowSizeValue, glowBrightnessValue,
                                                   fontCombo,
                                                   suggestButton, sectionsButton, particlesButton]() {
        AppSettings::instance().resetAppearance();

        const QSignalBlocker blockMask(maskSlider);
        const QSignalBlocker blockCard(cardSlider);
        const QSignalBlocker blockGlow(glowButton);
        const QSignalBlocker blockGlowSize(glowSizeSlider);
        const QSignalBlocker blockGlowBrightness(glowBrightnessSlider);
        maskSlider->setValue(30);
        cardSlider->setValue(10);
        glowButton->setChecked(true);
        glowButton->setText(QStringLiteral("开启"));
        glowSizeSlider->setValue(240);
        glowBrightnessSlider->setValue(100);
        glowSizeSlider->setEnabled(true);
        glowBrightnessSlider->setEnabled(true);
        maskValue->setText(QStringLiteral("30%"));
        AppSettings::instance().setCardBlur(10);
        cardSlider->setValue(10);
        cardValue->setText(QStringLiteral("10 px"));
        glowSizeValue->setText(QStringLiteral("240 px"));
        glowBrightnessValue->setText(QStringLiteral("100%"));

        AppSettings::instance().setClockFont(QStringLiteral("auto"));
        const QSignalBlocker blockFont(fontCombo);
        fontCombo->setCurrentIndex(0);

        const QSignalBlocker blockSuggest(suggestButton);
        const QSignalBlocker blockSections(sectionsButton);
        const QSignalBlocker blockParticles(particlesButton);
        suggestButton->setChecked(true);
        sectionsButton->setChecked(true);
        particlesButton->setChecked(true);
        suggestButton->setText(QStringLiteral("开启"));
        sectionsButton->setText(QStringLiteral("开启"));
        particlesButton->setText(QStringLiteral("开启"));

        emit appearancePreview();
        emit cardAlphaChanged();
        emit glowChanged();
        emit clockFontChanged();
        emit homeLayoutChanged();
        emit particlesChanged();
    });
}

void SettingsDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    adjustSize();

    QWidget *anchor = parentWidget() ? parentWidget()->window() : nullptr;
    if (anchor) {
        const QPoint center = anchor->frameGeometry().center();
        move(center - QPoint(width() / 2, height() / 2));
    }
}

void SettingsDialog::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
        return;
    }
    QDialog::mousePressEvent(event);
}

void SettingsDialog::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && event->buttons().testFlag(Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - m_dragOffset);
        event->accept();
        return;
    }
    QDialog::mouseMoveEvent(event);
}

void SettingsDialog::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    QDialog::mouseReleaseEvent(event);
}
