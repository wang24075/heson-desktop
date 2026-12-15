#include "pages/LotteryPage.h"

#include "config.h"
#include "core/AppSettings.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSet>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace {
int randomIndex(int count)
{
    return int(QRandomGenerator::global()->bounded(count));
}
} // namespace

LotteryPage::LotteryPage(QWidget *parent)
    : QWidget(parent)
{
    buildUi();
    showTab(AppSettings::instance().lotteryTab());
}

void LotteryPage::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto *page = new Ui::PageContainer(true, 760, 980, this);
    rootLayout->addWidget(page);

    auto *content = page->contentWidget();
    auto *layout = page->contentLayout();
    layout->setContentsMargins(0, 18, 0, 18);
    layout->setSpacing(8);

    layout->addWidget(Ui::label(QStringLiteral("HESON / LOTTERY"), QStringLiteral("pageOverline"), content));
    layout->addWidget(Ui::label(QStringLiteral("抽签 & 随机摇号"), QStringLiteral("pageTitle"), content));
    layout->addWidget(Ui::label(QStringLiteral("输入名单随机抽签，或在指定范围内随机摇号。"),
                                QStringLiteral("muted"), content));

    auto *tabRow = new QHBoxLayout();
    tabRow->setSpacing(6);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    const QStringList names = {QStringLiteral("随机抽签"), QStringLiteral("随机摇号")};
    for (int i = 0; i < 2; ++i) {
        m_tabs[i] = new QPushButton(names.at(i), content);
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
    m_stack->addWidget(buildDrawPanel());
    m_stack->addWidget(buildNumberPanel());
    layout->addWidget(m_stack);
    layout->addStretch(1);

    connect(group, &QButtonGroup::idClicked, this, [this](int id) {
        showTab(id == 1 ? QStringLiteral("number") : QStringLiteral("draw"));
    });

    updateNameCount();
    updateHistory();
}

QWidget *LotteryPage::buildDrawPanel()
{
    auto *panel = new QWidget;
    auto *card = Ui::card(panel);
    auto *outer = new QVBoxLayout(panel);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(12);

    layout->addWidget(Ui::label(QStringLiteral("名单（一行一个，自动保存）"),
                                QStringLiteral("fieldLabel"), card));

    m_names = new QPlainTextEdit(card);
    m_names->setObjectName(QStringLiteral("namesInput"));
    m_names->setPlaceholderText(QStringLiteral("张三\n李四\n王五"));
    m_names->setFixedHeight(168);
    m_names->setPlainText(AppSettings::instance().lotteryNames());
    layout->addWidget(m_names);

    auto *readout = new QFrame(card);
    readout->setObjectName(QStringLiteral("readoutBox"));
    readout->setAttribute(Qt::WA_StyledBackground, true);
    readout->setFixedHeight(112);
    auto *readoutLayout = new QVBoxLayout(readout);
    readoutLayout->setContentsMargins(0, 0, 0, 0);
    m_drawResult = Ui::label(QStringLiteral("?"), QStringLiteral("lotteryResult"), readout);
    m_drawResult->setAlignment(Qt::AlignCenter);
    readoutLayout->addWidget(m_drawResult);
    layout->addWidget(readout);

    auto *bottom = new QHBoxLayout();
    bottom->setSpacing(10);
    m_drawTip = Ui::label(QString(), QStringLiteral("muted"), card);
    bottom->addWidget(m_drawTip, 1);
    m_drawButton = Ui::button(QStringLiteral("开始抽签"), QStringLiteral("brandBtn"), QString(),
                              Config::Color::onBrand(), card);
    m_drawButton->setMinimumHeight(34);
    bottom->addWidget(m_drawButton);
    layout->addLayout(bottom);

    connect(m_names, &QPlainTextEdit::textChanged, this, [this]() {
        AppSettings::instance().setLotteryNames(m_names->toPlainText());
        updateNameCount();
    });
    connect(m_drawButton, &QPushButton::clicked, this, &LotteryPage::startDraw);
    return panel;
}

QWidget *LotteryPage::buildNumberPanel()
{
    auto *panel = new QWidget;
    auto *card = Ui::card(panel);
    auto *outer = new QVBoxLayout(panel);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(12);

    auto *range = new QHBoxLayout();
    range->setSpacing(12);
    auto addRange = [this, card, range](const QString &caption, QLineEdit *&edit, int value) {
        auto *box = new QVBoxLayout();
        box->setSpacing(4);
        box->addWidget(Ui::label(caption, QStringLiteral("fieldLabel"), card));
        edit = new QLineEdit(QString::number(value), card);
        edit->setObjectName(QStringLiteral("field"));
        edit->setValidator(new QIntValidator(-1000000000, 1000000000, edit));
        edit->setAlignment(Qt::AlignCenter);
        box->addWidget(edit);
        range->addLayout(box, 1);
    };
    addRange(QStringLiteral("最小值"), m_min, AppSettings::instance().lotteryMin());
    addRange(QStringLiteral("最大值"), m_max, AppSettings::instance().lotteryMax());
    layout->addLayout(range);

    m_repeat = new QPushButton(card);
    m_repeat->setObjectName(QStringLiteral("switchBtn"));
    m_repeat->setCheckable(true);
    m_repeat->setChecked(AppSettings::instance().lotteryRepeat());
    m_repeat->setCursor(Qt::PointingHandCursor);
    m_repeat->setText(m_repeat->isChecked() ? QStringLiteral("允许重复抽取")
                                            : QStringLiteral("不重复抽取"));
    m_repeat->setFixedWidth(112);
    layout->addWidget(m_repeat, 0, Qt::AlignLeft);

    auto *readout = new QFrame(card);
    readout->setObjectName(QStringLiteral("readoutBox"));
    readout->setAttribute(Qt::WA_StyledBackground, true);
    readout->setFixedHeight(112);
    auto *readoutLayout = new QVBoxLayout(readout);
    readoutLayout->setContentsMargins(0, 0, 0, 0);
    m_numResult = Ui::label(QStringLiteral("?"), QStringLiteral("lotteryNumber"), readout);
    m_numResult->setAlignment(Qt::AlignCenter);
    readoutLayout->addWidget(m_numResult);
    layout->addWidget(readout);

    auto *bottom = new QHBoxLayout();
    bottom->setSpacing(8);
    m_numTip = Ui::label(QString(), QStringLiteral("muted"), card);
    bottom->addWidget(m_numTip, 1);
    m_resetButton = Ui::button(QStringLiteral("清空记录"), QStringLiteral("glassBtn"), QString(),
                                Config::Color::text(), card);
    m_resetButton->setMinimumHeight(34);
    bottom->addWidget(m_resetButton);
    m_numButton = Ui::button(QStringLiteral("开始摇号"), QStringLiteral("brandBtn"), QString(),
                              Config::Color::onBrand(), card);
    m_numButton->setMinimumHeight(34);
    bottom->addWidget(m_numButton);
    layout->addLayout(bottom);

    m_history = Ui::label(QString(), QStringLiteral("smallMuted"), card);
    m_history->setWordWrap(true);
    layout->addWidget(m_history);

    connect(m_min, &QLineEdit::textChanged, this, [](const QString &text) {
        bool ok = false;
        const int value = text.toInt(&ok);
        if (ok) AppSettings::instance().setLotteryMin(value);
    });
    connect(m_max, &QLineEdit::textChanged, this, [](const QString &text) {
        bool ok = false;
        const int value = text.toInt(&ok);
        if (ok) AppSettings::instance().setLotteryMax(value);
    });
    connect(m_repeat, &QPushButton::toggled, this, [this](bool on) {
        AppSettings::instance().setLotteryRepeat(on);
        m_repeat->setText(on ? QStringLiteral("允许重复抽取") : QStringLiteral("不重复抽取"));
    });
    connect(m_resetButton, &QPushButton::clicked, this, [this]() {
        AppSettings::instance().setLotteryDrawn({});
        m_numResult->setText(QStringLiteral("?"));
        m_numTip->setText(QStringLiteral("记录已清空"));
        m_numTip->setStyleSheet(QString());
        updateHistory();
    });
    connect(m_numButton, &QPushButton::clicked, this, &LotteryPage::startNumber);
    return panel;
}

void LotteryPage::showTab(const QString &tab)
{
    const bool number = tab == QLatin1String("number");
    m_stack->setCurrentIndex(number ? 1 : 0);
    m_tabs[0]->setChecked(!number);
    m_tabs[1]->setChecked(number);
    AppSettings::instance().setLotteryTab(number ? QStringLiteral("number") : QStringLiteral("draw"));
}

void LotteryPage::updateNameCount()
{
    if (!m_drawTip || !m_names) return;
    const QStringList list = m_names->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    int count = 0;
    for (const QString &line : list)
        if (!line.trimmed().isEmpty()) ++count;
    m_drawTip->setStyleSheet(QString());
    m_drawTip->setText(QStringLiteral("共 %1 人").arg(count));
}

void LotteryPage::updateHistory()
{
    const QStringList drawn = AppSettings::instance().lotteryDrawn();
    m_history->setText(drawn.isEmpty()
                           ? QString()
                           : QStringLiteral("已抽出：%1").arg(drawn.join(QStringLiteral("、"))));
}

void LotteryPage::roll(QLabel *label, const std::function<QString()> &pick, const QString &final,
                       const std::function<void()> &done)
{
    auto *timer = new QTimer(this);
    timer->setSingleShot(true);
    auto *delay = new int(40);

    connect(timer, &QTimer::timeout, this, [timer, delay, label, pick, final, done]() {
        label->setText(pick());
        *delay = int(*delay * 1.12);
        if (*delay < 320) {
            timer->start(*delay);
            return;
        }
        label->setText(final);
        timer->deleteLater();
        delete delay;
        done();
    });
    timer->start(*delay);
}

void LotteryPage::startDraw()
{
    QStringList names;
    for (const QString &line : m_names->toPlainText().split(QLatin1Char('\n')))
        if (!line.trimmed().isEmpty()) names.append(line.trimmed());

    if (names.size() < 2) {
        m_drawTip->setStyleSheet(QStringLiteral("color:%1").arg(Config::Color::danger().name()));
        m_drawTip->setText(QStringLiteral("请至少输入 2 个名字"));
        return;
    }

    updateNameCount();
    m_drawButton->setEnabled(false);

    const QString final = names.at(randomIndex(int(names.size())));
    roll(m_drawResult,
         [names]() { return names.at(randomIndex(int(names.size()))); },
         final,
         [this]() { m_drawButton->setEnabled(true); });
}

void LotteryPage::startNumber()
{
    const QString minText = m_min->text().trimmed();
    const QString maxText = m_max->text().trimmed();
    bool okMin = false, okMax = false;
    const int minimum = minText.toInt(&okMin);
    const int maximum = maxText.toInt(&okMax);

    auto fail = [this](const QString &message) {
        m_numTip->setStyleSheet(QStringLiteral("color:%1").arg(Config::Color::danger().name()));
        m_numTip->setText(message);
    };

    if (minText.isEmpty() || maxText.isEmpty() || !okMin || !okMax) {
        fail(QStringLiteral("请输入整数的最小值和最大值"));
        return;
    }
    if (minimum > maximum) {
        fail(QStringLiteral("最小值不能大于最大值"));
        return;
    }
    const qint64 span = qint64(maximum) - minimum + 1;
    if (span > 10000000) {
        fail(QStringLiteral("范围太大，请控制在一千万以内"));
        return;
    }

    QStringList drawn = AppSettings::instance().lotteryDrawn();
    const bool repeat = m_repeat->isChecked();

    int final = minimum + randomIndex(int(span));
    if (!repeat) {
        QSet<int> used;
        for (const QString &text : drawn) {
            bool ok = false;
            const int value = text.toInt(&ok);
            if (ok && value >= minimum && value <= maximum) used.insert(value);
        }
        if (used.size() >= span) {
            fail(QStringLiteral("该范围内的号码已全部抽完，可清空记录"));
            return;
        }
        while (used.contains(final)) final = minimum + randomIndex(int(span));
    }

    m_numTip->setStyleSheet(QString());
    m_numTip->setText(QString());
    m_numButton->setEnabled(false);

    const int pickupMinimum = minimum;
    const int pickupSpan = int(span);
    roll(m_numResult,
         [pickupMinimum, pickupSpan]() {
             return QString::number(pickupMinimum + randomIndex(pickupSpan));
         },
         QString::number(final),
         [this, final]() {
             QStringList drawnNow = AppSettings::instance().lotteryDrawn();
             drawnNow.append(QString::number(final));
             AppSettings::instance().setLotteryDrawn(drawnNow);
             updateHistory();
             m_numButton->setEnabled(true);
         });
}
