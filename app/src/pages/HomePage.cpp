#include "pages/HomePage.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/AppSettings.h"
#include "core/NetClient.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QComboBox>
#include <QDateTime>
#include <QDesktopServices>
#include <QEnterEvent>
#include <QEvent>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>

namespace {

// 1900-2049 农历年数据（每年一个 16 进制数：闰月 + 12/13 个月大小）
const int kLunarInfo[150] = {
    0x04bd8, 0x04ae0, 0x0a570, 0x054d5, 0x0d260, 0x0d950, 0x16554, 0x056a0, 0x09ad0, 0x055d2, // 1900-1909
    0x04ae0, 0x0a5b6, 0x0a4d0, 0x0d250, 0x1d255, 0x0b540, 0x0d6a0, 0x0ada2, 0x095b0, 0x14977, // 1910-1919
    0x04970, 0x0a4b0, 0x0b4b5, 0x06a50, 0x06d40, 0x1ab54, 0x02b60, 0x09570, 0x052f2, 0x04970, // 1920-1929
    0x06566, 0x0d4a0, 0x0ea50, 0x06e95, 0x05ad0, 0x02b60, 0x186e3, 0x092e0, 0x1c8d7, 0x0c950, // 1930-1939
    0x0d4a0, 0x1d8a6, 0x0b550, 0x056a0, 0x1a5b4, 0x025d0, 0x092d0, 0x0d2b2, 0x0a950, 0x0b557, // 1940-1949
    0x06ca0, 0x0b550, 0x15355, 0x04da0, 0x0a5b0, 0x14573, 0x052b0, 0x0a9a8, 0x0e950, 0x06aa0, // 1950-1959
    0x0aea6, 0x0ab50, 0x04b60, 0x0aae4, 0x0a570, 0x05260, 0x0f263, 0x0d950, 0x05b57, 0x056a0, // 1960-1969
    0x096d0, 0x04dd5, 0x04ad0, 0x0a4d0, 0x0d4d4, 0x0d250, 0x0d558, 0x0b540, 0x0b6a0, 0x195a6, // 1970-1979
    0x095b0, 0x049b0, 0x0a974, 0x0a4b0, 0x0b27a, 0x06a50, 0x06d40, 0x0af46, 0x0ab60, 0x09570, // 1980-1989
    0x04af5, 0x04970, 0x064b0, 0x074a3, 0x0ea50, 0x06b58, 0x055c0, 0x0ab60, 0x096d5, 0x092e0, // 1990-1999
    0x0c960, 0x0d954, 0x0d4a0, 0x0da50, 0x07552, 0x056a0, 0x0abb7, 0x025d0, 0x092d0, 0x0cab5, // 2000-2009
    0x0a950, 0x0b4a0, 0x0baa4, 0x0ad50, 0x055d9, 0x04ba0, 0x0a5b0, 0x15176, 0x052b0, 0x0a930, // 2010-2019
    0x07954, 0x06aa0, 0x0ad50, 0x05b52, 0x04b60, 0x0a6e6, 0x0a4e0, 0x0d260, 0x0ea65, 0x0d530, // 2020-2029
    0x05aa0, 0x076a3, 0x096d0, 0x04afb, 0x04ad0, 0x0a4d0, 0x1d0b6, 0x0d250, 0x0d520, 0x0dd45, // 2030-2039
    0x0b5a0, 0x056d0, 0x055b2, 0x049b0, 0x0a577, 0x0a4b0, 0x0aa50, 0x1b255, 0x06d20, 0x0ada0, // 2040-2049
};

int lunarLeapMonth(int year)
{
    return kLunarInfo[year - 1900] & 0xf;
}

int lunarLeapDays(int year)
{
    if (lunarLeapMonth(year) == 0) return 0;
    return (kLunarInfo[year - 1900] & 0x10000) ? 30 : 29;
}

int lunarMonthDays(int year, int month)
{
    return (kLunarInfo[year - 1900] & (0x10000 >> month)) ? 30 : 29;
}

int lunarYearDays(int year)
{
    int days = 348;
    for (int bit = 0x8000; bit > 0x8; bit >>= 1) {
        if (kLunarInfo[year - 1900] & bit) days += 1;
    }
    return days + lunarLeapDays(year);
}

QString lunarText(const QDate &date)
{
    if (!date.isValid() || date.year() < 1900 || date.year() > 2049) return QString();

    static const QString months[] = {QStringLiteral("正"), QStringLiteral("二"),
                                     QStringLiteral("三"), QStringLiteral("四"),
                                     QStringLiteral("五"), QStringLiteral("六"),
                                     QStringLiteral("七"), QStringLiteral("八"),
                                     QStringLiteral("九"), QStringLiteral("十"),
                                     QStringLiteral("冬"), QStringLiteral("腊")};
    static const QString digits[] = {QStringLiteral("一"), QStringLiteral("二"),
                                     QStringLiteral("三"), QStringLiteral("四"),
                                     QStringLiteral("五"), QStringLiteral("六"),
                                     QStringLiteral("七"), QStringLiteral("八"),
                                     QStringLiteral("九"), QStringLiteral("十")};

    int offset = QDate(1900, 1, 31).daysTo(date);
    int year = 1900;
    while (year <= 2049 && offset >= lunarYearDays(year)) {
        offset -= lunarYearDays(year);
        ++year;
    }
    if (year > 2049) return QString();

    const int leap = lunarLeapMonth(year);
    bool isLeap = false;
    int month = 1;
    while (month <= 12) {
        const int days = isLeap ? lunarLeapDays(year) : lunarMonthDays(year, month);
        if (offset < days) break;
        offset -= days;
        if (leap == month && !isLeap) {
            isLeap = true;
        } else {
            if (isLeap) isLeap = false;
            ++month;
        }
    }

    const int day = offset + 1;
    QString dayName;
    if (day == 10) dayName = QStringLiteral("初十");
    else if (day == 20) dayName = QStringLiteral("二十");
    else if (day == 30) dayName = QStringLiteral("三十");
    else {
        const QString prefix = day < 11 ? QStringLiteral("初")
                              : day < 20 ? QStringLiteral("十")
                              : day < 30 ? QStringLiteral("廿")
                                         : QStringLiteral("三");
        dayName = prefix + digits[(day - 1) % 10];
    }

    return QStringLiteral("农历%1%2月%3")
        .arg(isLeap ? QStringLiteral("闰") : QString())
        .arg(months[month - 1])
        .arg(dayName);
}

class EngineCombo : public QComboBox
{
public:
    using QComboBox::QComboBox;

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QComboBox::paintEvent(event);

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(QPen(Config::Color::brand(), 1.6));
        const qreal x = width() - 12.0;
        const qreal y = height() / 2.0;
        QPainterPath arrow;
        arrow.moveTo(x - 3.5, y - 2.0);
        arrow.lineTo(x, y + 2.0);
        arrow.lineTo(x + 3.5, y - 2.0);
        painter.drawPath(arrow);
    }
};

class QuickCard : public QFrame
{
public:
    QuickCard(const QString &iconName, const QString &title, const QString &subtitle,
              const QString &keyHint, std::function<void()> onClick, QWidget *parent = nullptr)
        : QFrame(parent)
        , m_onClick(std::move(onClick))
    {
        setObjectName(QStringLiteral("quickCard"));
        setAttribute(Qt::WA_StyledBackground, true);
        setAttribute(Qt::WA_Hover, true);
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(138);

        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(18, 16, 18, 14);
        layout->setSpacing(2);

        auto *iconLabel = new QLabel(this);
        iconLabel->setPixmap(Icons::get(iconName, Config::Color::brand(), 26).pixmap(26, 26));
        iconLabel->setAttribute(Qt::WA_TransparentForMouseEvents, true);
        layout->addWidget(iconLabel);
        layout->addSpacing(8);
        layout->addWidget(Ui::label(title, QStringLiteral("quickTitle"), this));
        layout->addWidget(Ui::label(subtitle, QStringLiteral("quickSub"), this));
        layout->addStretch(1);

        auto *key = Ui::label(keyHint, QStringLiteral("quickKey"), this);
        key->setAlignment(Qt::AlignRight);
        layout->addWidget(key);
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QFrame::paintEvent(event);
        Ui::paintGlass(this, 16, underMouse() ? 18 : 8, underMouse() ? 58 : 40);
    }

    void enterEvent(QEnterEvent *event) override
    {
        setHoverLift(true);
        QFrame::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override
    {
        setHoverLift(false);
        QFrame::leaveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()) && m_onClick)
            m_onClick();
        QFrame::mouseReleaseEvent(event);
    }

private:
    void setHoverLift(bool lifted)
    {
        if (!m_shadow) {
            m_shadow = new QGraphicsDropShadowEffect(this);
            m_shadow->setColor(QColor(0, 0, 0, 110));
            m_shadow->setOffset(0, 9);
            m_shadow->setBlurRadius(0);
            setGraphicsEffect(m_shadow);
        }

        m_shadow->setEnabled(true);
        auto *animation = new QPropertyAnimation(m_shadow, "blurRadius", this);
        animation->setDuration(150);
        animation->setStartValue(m_shadow->blurRadius());
        animation->setEndValue(lifted ? 26.0 : 0.0);
        animation->setEasingCurve(lifted ? QEasingCurve::OutCubic : QEasingCurve::InCubic);
        if (!lifted) {
            connect(animation, &QPropertyAnimation::finished, this, [this]() {
                if (m_shadow) m_shadow->setEnabled(false);
            });
        }
        animation->start(QAbstractAnimation::DeleteWhenStopped);
    }

    std::function<void()> m_onClick;
    QGraphicsDropShadowEffect *m_shadow = nullptr;
};

QPushButton *shortcutButton(const QString &iconName, const QString &tip, const QString &url, QWidget *parent)
{
    auto *button = Ui::glassButton(QStringLiteral("shortcutBtn"), 12, parent);
    button->setCursor(Qt::PointingHandCursor);
    button->setFixedSize(40, 40);
    button->setIcon(Icons::get(iconName, Config::Color::textMuted(), 18));
    button->setIconSize(QSize(18, 18));
    button->setToolTip(tip);
    QObject::connect(button, &QPushButton::clicked, button, [url]() {
        QDesktopServices::openUrl(QUrl(url));
    });
    return button;
}

QPushButton *contactButton(const QString &iconName, const QString &text, const QUrl &url, QWidget *parent)
{
    auto *button = new QPushButton(text, parent);
    button->setObjectName(QStringLiteral("contactBtn"));
    button->setCursor(Qt::PointingHandCursor);
    button->setIcon(Icons::get(iconName, Config::Color::brand(), 15));
    button->setIconSize(QSize(15, 15));
    QObject::connect(button, &QPushButton::clicked, button, [url]() {
        QDesktopServices::openUrl(url);
    });
    return button;
}

} // namespace

HomePage::HomePage(QWidget *parent)
    : QWidget(parent)
{
    buildUi();
    applyClockFont();
    updateClock();
    updateDate();

    auto *timer = new QTimer(this);
    timer->setInterval(1000);
    connect(timer, &QTimer::timeout, this, [this]() {
        updateClock();
        updateDate();
    });
    timer->start();
}

void HomePage::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto *page = new Ui::PageContainer(true, 620, 980, this);
    rootLayout->addWidget(page);

    auto *content = page->contentWidget();
    auto *contentLayout = page->contentLayout();
    contentLayout->setContentsMargins(0, 26, 0, 40);
    contentLayout->setSpacing(28);

    // ---------------- Hero：时钟 / 快捷图标 / 搜索 ----------------
    auto *hero = new QWidget(content);
    hero->setMinimumHeight(360);
    auto *heroLayout = new QVBoxLayout(hero);
    heroLayout->setContentsMargins(0, 20, 0, 0);
    heroLayout->setSpacing(0);

    m_clock = Ui::label(QStringLiteral("--:--:--"), QStringLiteral("clock"), hero);
    m_clock->setAlignment(Qt::AlignCenter);
    heroLayout->addWidget(m_clock);

    m_date = Ui::label(QString(), QStringLiteral("dateLabel"), hero);
    m_date->setAlignment(Qt::AlignCenter);
    heroLayout->addWidget(m_date);
    heroLayout->addSpacing(24);

    auto *shortcuts = new QHBoxLayout();
    shortcuts->setSpacing(12);
    shortcuts->addStretch(1);
    shortcuts->addWidget(shortcutButton(QStringLiteral("bilibili"), QStringLiteral("Bilibili"),
                                        QStringLiteral("https://www.bilibili.com"), hero));
    shortcuts->addWidget(shortcutButton(QStringLiteral("github"), QStringLiteral("GitHub"),
                                        QStringLiteral("https://github.com"), hero));
    shortcuts->addWidget(shortcutButton(QStringLiteral("douyin"), QStringLiteral("抖音"),
                                        QStringLiteral("https://www.douyin.com"), hero));
    shortcuts->addWidget(shortcutButton(QStringLiteral("code"), QStringLiteral("洛谷"),
                                        QStringLiteral("https://www.luogu.com.cn"), hero));
    shortcuts->addStretch(1);
    heroLayout->addLayout(shortcuts);
    heroLayout->addSpacing(22);

    auto *searchRow = new QHBoxLayout();
    searchRow->addStretch(1);
    auto *searchBar = Ui::glassPanel(QStringLiteral("searchBar"), 23, hero);
    searchBar->setMaximumWidth(640);
    searchBar->setMinimumWidth(520);
    m_searchBar = searchBar;
    auto *searchLayout = new QHBoxLayout(searchBar);
    searchLayout->setContentsMargins(10, 4, 6, 4);
    searchLayout->setSpacing(4);

    m_engine = new EngineCombo(searchBar);
    m_engine->setObjectName(QStringLiteral("engineCombo"));
    m_engine->addItems({QStringLiteral("百度"), QStringLiteral("Bing"), QStringLiteral("Google"),
                        QStringLiteral("GitHub")});
    m_engine->setCurrentIndex(AppSettings::instance().searchEngine());
    m_engine->setFixedWidth(86);
    m_engine->setCursor(Qt::PointingHandCursor);
    searchLayout->addWidget(m_engine);

    m_search = new QLineEdit(searchBar);
    m_search->setObjectName(QStringLiteral("searchInput"));
    m_search->setPlaceholderText(QStringLiteral("输入搜索内容"));
    searchLayout->addWidget(m_search, 1);

    auto *searchButton = Ui::iconButton(QStringLiteral("search"), QStringLiteral("iconBtn"), 18, searchBar);
    searchButton->setToolTip(QStringLiteral("搜索"));
    searchLayout->addWidget(searchButton);

    searchRow->addWidget(searchBar);
    searchRow->addStretch(1);
    heroLayout->addLayout(searchRow);
    heroLayout->addStretch(1);

    contentLayout->addWidget(hero);

    connect(searchButton, &QPushButton::clicked, this, &HomePage::runSearch);
    connect(m_search, &QLineEdit::returnPressed, this, &HomePage::runSearch);
    connect(m_engine, &QComboBox::currentIndexChanged, this, [](int index) {
        AppSettings::instance().setSearchEngine(index);
    });

    // ---------------- 快捷入口 ----------------
    m_shortcutSection = new QWidget(content);
    auto *shortcutLayout = new QVBoxLayout(m_shortcutSection);
    shortcutLayout->setContentsMargins(0, 0, 0, 0);
    shortcutLayout->setSpacing(16);
    shortcutLayout->addWidget(Ui::sectionTitle(QStringLiteral("快捷入口"),
                                               QStringLiteral("/ QUICK ACCESS"), m_shortcutSection));

    auto *quickGrid = new QHBoxLayout();
    quickGrid->setSpacing(16);
    quickGrid->addWidget(new QuickCard(QStringLiteral("gamepad"), QStringLiteral("小游戏"),
                                       QStringLiteral("贪吃蛇、2048、Dino 与五子棋"), QStringLiteral("1"),
                                       [this]() { emit gamesRequested(); }));
    quickGrid->addWidget(new QuickCard(QStringLiteral("image"), QStringLiteral("壁纸切换"),
                                       QStringLiteral("更换壁纸与主题"), QStringLiteral("2"),
                                       [this]() { emit wallpaperRequested(); }));
    quickGrid->addWidget(new QuickCard(QStringLiteral("music"), QStringLiteral("音乐"),
                                       QStringLiteral("在线音乐播放"), QStringLiteral("3"),
                                       [this]() { emit musicRequested(); }));
    quickGrid->addWidget(new QuickCard(QStringLiteral("message"), QStringLiteral("聊天"),
                                       QStringLiteral("好友、群聊与公共聊天室"), QStringLiteral("4"),
                                       [this]() { openSite(QStringLiteral("/chat/")); }));
    shortcutLayout->addLayout(quickGrid);
    contentLayout->addWidget(m_shortcutSection);

    // ---------------- 首页固定倒数日（与网页一致的整卡 + 左侧竖排标题） ----------------
    m_countdownSection = new QWidget(content);
    auto *countdownLayout = new QVBoxLayout(m_countdownSection);
    countdownLayout->setContentsMargins(0, 0, 0, 0);
    countdownLayout->setSpacing(0);

    auto *countdownCard = Ui::card(m_countdownSection);
    countdownLayout->addWidget(countdownCard);
    auto *countdownCardLayout = new QHBoxLayout(countdownCard);
    countdownCardLayout->setContentsMargins(16, 14, 22, 14);
    countdownCardLayout->setSpacing(18);

    auto *sideButton = new QPushButton(QStringLiteral("倒\n数\n日"), countdownCard);
    sideButton->setObjectName(QStringLiteral("countdownSide"));
    sideButton->setCursor(Qt::PointingHandCursor);
    sideButton->setToolTip(QStringLiteral("管理倒数日"));
    sideButton->setFixedWidth(42);
    sideButton->setFocusPolicy(Qt::NoFocus);
    connect(sideButton, &QPushButton::clicked, this, &HomePage::countdownRequested);
    countdownCardLayout->addWidget(sideButton);

    m_countdownRows = new QVBoxLayout();
    m_countdownRows->setContentsMargins(0, 0, 0, 0);
    m_countdownRows->setSpacing(12);
    countdownCardLayout->addLayout(m_countdownRows, 1);

    m_countdownSection->hide();
    contentLayout->addWidget(m_countdownSection);

    m_countdownTimer = new QTimer(this);
    m_countdownTimer->setInterval(1000);
    connect(m_countdownTimer, &QTimer::timeout, this, [this]() {
        for (auto &entry : m_countdownLive) entry.first->setText(countdownText(entry.second));
    });
    m_countdownTimer->start();

    // ---------------- 关于我 ----------------
    m_aboutSection = new QWidget(content);
    auto *aboutSectionLayout = new QVBoxLayout(m_aboutSection);
    aboutSectionLayout->setContentsMargins(0, 0, 0, 0);
    aboutSectionLayout->setSpacing(16);
    aboutSectionLayout->addWidget(Ui::sectionTitle(QStringLiteral("关于我"),
                                                   QStringLiteral("/ ABOUT"), m_aboutSection));

    auto *about = Ui::card(m_aboutSection);
    m_aboutCard = about;
    about->setCursor(Qt::PointingHandCursor);
    about->setToolTip(QStringLiteral("查看更新日志"));
    about->installEventFilter(this);
    auto *aboutLayout = new QVBoxLayout(about);
    aboutLayout->setContentsMargins(24, 20, 24, 18);
    aboutLayout->setSpacing(0);

    auto *aboutText = Ui::label(
        QStringLiteral("沉浸于数字世界的构建者，偏爱秩序感与轻量化设计。以代码为尺，丈量每一处私有角落。"),
        QStringLiteral("aboutText"), about);
    aboutText->setWordWrap(true);
    aboutLayout->addWidget(aboutText);
    aboutLayout->addSpacing(14);

    auto *contacts = new QHBoxLayout();
    contacts->setSpacing(28);
    contacts->addWidget(contactButton(QStringLiteral("phone"), QStringLiteral("+86 13552374921"),
                                      QUrl(QStringLiteral("tel:+8613552374921")), about));
    contacts->addWidget(contactButton(QStringLiteral("mail"), QStringLiteral("wang2407579791@gmail.com"),
                                      QUrl(QStringLiteral("mailto:wang2407579791@gmail.com")), about));
    contacts->addStretch(1);
    aboutLayout->addLayout(contacts);
    aboutLayout->addSpacing(18);

    auto *divider = new QFrame(about);
    divider->setObjectName(QStringLiteral("cardDivider"));
    divider->setFixedHeight(1);
    divider->setAttribute(Qt::WA_StyledBackground, true);
    aboutLayout->addWidget(divider);
    aboutLayout->addSpacing(14);

    auto *footer = new QHBoxLayout();
    footer->setSpacing(8);
    auto *dot = new QLabel(about);
    dot->setObjectName(QStringLiteral("brandDot"));
    dot->setFixedSize(6, 6);
    footer->addWidget(dot);
    auto *copyright = new QLabel(
        QStringLiteral("<span style=\"color:#A9B6BF\">© 2026 </span>"
                       "<span style=\"color:#F2F5F7\">王鹤松</span>"),
        about);
    copyright->setTextFormat(Qt::RichText);
    footer->addWidget(copyright);
    footer->addStretch(1);
    footer->addWidget(Ui::label(Config::version(), QStringLiteral("versionLabel"), about));
    footer->addSpacing(14);
    auto *brand = new QLabel(QStringLiteral("HESON<span style=\"color:#5EC8D8\">.</span>"), about);
    brand->setObjectName(QStringLiteral("footerBrand"));
    brand->setTextFormat(Qt::RichText);
    footer->addWidget(brand);
    aboutLayout->addLayout(footer);

    aboutSectionLayout->addWidget(about);

    // 整张「关于我」卡片可点击，在客户端内打开更新日志
    for (QLabel *label : about->findChildren<QLabel *>())
        label->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    contentLayout->addWidget(m_aboutSection);

    // ---------------- 搜索联想 / 搜索历史 ----------------
    m_suggestPanel = new QFrame(this);
    m_suggestPanel->setObjectName(QStringLiteral("suggestPanel"));
    m_suggestPanel->setAttribute(Qt::WA_StyledBackground, true);
    m_suggestPanel->hide();
    m_suggestLayout = new QVBoxLayout(m_suggestPanel);
    m_suggestLayout->setContentsMargins(6, 6, 6, 6);
    m_suggestLayout->setSpacing(2);

    m_suggestTimer = new QTimer(this);
    m_suggestTimer->setSingleShot(true);
    m_suggestTimer->setInterval(180);
    connect(m_suggestTimer, &QTimer::timeout, this, [this]() {
        requestSuggestions(m_search->text().trimmed());
    });

    m_search->installEventFilter(this);
    connect(m_search, &QLineEdit::textEdited, this, [this](const QString &text) {
        scheduleSuggestions(text);
    });
    connect(m_search, &QLineEdit::returnPressed, this, [this]() {
        hideSuggestions();
    });

    setSectionsVisible(AppSettings::instance().homeSectionsVisible());
}

void HomePage::applyClockFont()
{
    if (!m_clock) return;

    const QString key = AppSettings::instance().clockFont();
    QFont font = m_clock->font();
    if (key == QLatin1String("serif")) {
        font.setFamilies({QStringLiteral("Noto Serif CJK SC"), QStringLiteral("Songti SC"),
                          QStringLiteral("SimSun"), QStringLiteral("serif")});
    } else if (key == QLatin1String("mono")) {
        font.setFamilies({QStringLiteral("JetBrains Mono"), QStringLiteral("Ubuntu Mono"),
                          QStringLiteral("DejaVu Sans Mono"), QStringLiteral("monospace")});
    } else if (key == QLatin1String("kai")) {
        font.setFamilies({QStringLiteral("Kaiti SC"), QStringLiteral("STKaiti"),
                          QStringLiteral("KaiTi"), QStringLiteral("serif")});
    } else {
        font.setFamilies({QStringLiteral("Noto Sans CJK SC"), QStringLiteral("Source Han Sans SC"),
                          QStringLiteral("PingFang SC"), QStringLiteral("Ubuntu"),
                          QStringLiteral("sans-serif")});
    }
    m_clock->setFont(font);
}

void HomePage::updateClock()
{
    m_clock->setText(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")));
}

void HomePage::updateDate()
{
    const QLocale locale(QLocale::Chinese, QLocale::China);
    const QDateTime now = QDateTime::currentDateTime();
    const QString solar = locale.toString(now, QStringLiteral("yyyy年M月d日 dddd"));
    const QString lunar = lunarText(now.date());
    m_date->setText(lunar.isEmpty() ? solar
                                    : QStringLiteral("%1 · %2").arg(solar, lunar));
}

void HomePage::runSearch()
{
    const QString text = m_search->text().trimmed();
    if (text.isEmpty()) return;

    AppSettings::instance().pushSearchHistory(text);
    hideSuggestions();

    struct EngineInfo
    {
        const char *host;
        const char *key;
    };
    static const EngineInfo engines[] = {
        {"https://www.baidu.com/s", "wd"},
        {"https://www.bing.com/search", "q"},
        {"https://www.google.com/search", "q"},
        {"https://github.com/search", "q"},
    };

    const int index = qBound(0, m_engine->currentIndex(), 3);
    QUrl url(QString::fromLatin1(engines[index].host));
    QUrlQuery query;
    query.addQueryItem(QString::fromLatin1(engines[index].key), text);
    url.setQuery(query);
    QDesktopServices::openUrl(url);
}

void HomePage::openSite(const QString &path)
{
    QDesktopServices::openUrl(QUrl(Config::siteBase() + path));
}

void HomePage::focusSearch()
{
    m_search->setFocus();
    m_search->selectAll();
}

void HomePage::setSectionsVisible(bool visible)
{
    m_sectionsVisible = visible;
    if (m_shortcutSection) m_shortcutSection->setVisible(visible);
    if (m_aboutSection) m_aboutSection->setVisible(visible);
    if (m_countdownSection)
        m_countdownSection->setVisible(visible && !m_countdownLive.isEmpty());
}

void HomePage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refreshCountdown();
}

void HomePage::refreshCountdown()
{
    if (!m_countdownSection) return;

    if (!ApiService::instance().isLoggedIn()) {
        m_countdownLive.clear();
        while (QLayoutItem *item = m_countdownRows->takeAt(0)) {
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }
        m_countdownSection->hide();
        return;
    }

    ApiService::instance().countdownList([this](const QVector<CountdownItem> &items,
                                                const QString &error) {
        if (!error.isEmpty()) return;

        m_countdownLive.clear();
        while (QLayoutItem *item = m_countdownRows->takeAt(0)) {
            if (item->widget()) item->widget()->deleteLater();
            delete item;
        }

        QVector<CountdownItem> pinned;
        for (const CountdownItem &item : items) {
            if (!item.pinned) continue;
            pinned.append(item);
            if (pinned.size() >= 3) break;
        }

        for (const CountdownItem &item : pinned) {
            auto *row = new QPushButton(m_countdownSection);
            row->setObjectName(QStringLiteral("countdownEntry"));
            row->setCursor(Qt::PointingHandCursor);
            row->setMinimumHeight(50);
            row->setFocusPolicy(Qt::NoFocus);
            auto *layout = new QHBoxLayout(row);
            layout->setContentsMargins(0, 4, 0, 4);
            layout->setSpacing(16);

            auto *texts = new QVBoxLayout();
            texts->setContentsMargins(0, 0, 0, 0);
            texts->setSpacing(3);

            auto *titleRow = new QHBoxLayout();
            titleRow->setSpacing(8);
            auto *title = Ui::label(item.title, QStringLiteral("countdownTitle"), row);
            title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
            titleRow->addWidget(title);
            if (item.repeatType == 1 || item.repeatType == 2) {
                auto *tag = Ui::label(item.repeatType == 1 ? QStringLiteral("每月")
                                                            : QStringLiteral("每年"),
                                      QStringLiteral("countdownTag"), row);
                tag->setAttribute(Qt::WA_TransparentForMouseEvents, true);
                titleRow->addWidget(tag);
            }
            titleRow->addStretch(1);
            texts->addLayout(titleRow);

            auto *date = Ui::label(item.targetDate, QStringLiteral("smallMuted"), row);
            date->setAttribute(Qt::WA_TransparentForMouseEvents, true);
            texts->addWidget(date);
            layout->addLayout(texts, 1);

            auto *live = Ui::label(countdownText(item), QStringLiteral("countdownHomeRight"), row);
            live->setAttribute(Qt::WA_TransparentForMouseEvents, true);
            layout->addWidget(live, 0, Qt::AlignVCenter);

            connect(row, &QPushButton::clicked, this, &HomePage::countdownRequested);
            m_countdownRows->addWidget(row);
            m_countdownLive.append(qMakePair(live, item));
        }

        m_countdownSection->setVisible(m_sectionsVisible && !pinned.isEmpty());
    });
}

bool HomePage::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_aboutCard && event->type() == QEvent::MouseButtonRelease) {
        emit aboutRequested();
        return true;
    }

    if (watched == m_search) {
        if (event->type() == QEvent::KeyPress) {
            auto *key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Escape) {
                hideSuggestions();
            }
        } else if (event->type() == QEvent::FocusIn) {
            if (m_search->text().trimmed().isEmpty() && AppSettings::instance().searchSuggest())
                showHistory();
        } else if (event->type() == QEvent::FocusOut) {
            QTimer::singleShot(160, this, [this]() {
                if (!m_search->hasFocus()) hideSuggestions();
            });
        }
    }
    return QWidget::eventFilter(watched, event);
}

void HomePage::scheduleSuggestions(const QString &text)
{
    const QString trimmed = text.trimmed();
    if (!AppSettings::instance().searchSuggest()) {
        hideSuggestions();
        return;
    }
    if (trimmed.isEmpty()) {
        showHistory();
        return;
    }
    m_suggestQuery = trimmed;
    m_suggestTimer->start();
}

void HomePage::requestSuggestions(const QString &text)
{
    if (text.isEmpty()) {
        showHistory();
        return;
    }
    if (!AppSettings::instance().searchSuggest()) {
        hideSuggestions();
        return;
    }

    QUrl url(QStringLiteral("https://api.bing.com/osjson.aspx"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("query"), text);
    url.setQuery(query);

    NetClient::instance().getRaw(url, [this, text](const QByteArray &body, const QString &error, int) {
        if (error.isEmpty()) {
            const QJsonDocument doc = QJsonDocument::fromJson(body);
            const QJsonArray root = doc.array();
            if (root.size() > 1) {
                const QJsonArray raw = root.at(1).toArray();
                QStringList items;
                for (const QJsonValue &value : raw) {
                    const QString suggestion = value.toString().trimmed();
                    if (!suggestion.isEmpty()) items.append(suggestion);
                    if (items.size() >= 8) break;
                }
                if (text == m_search->text().trimmed() && !items.isEmpty()) {
                    showSuggestions(items, false);
                    return;
                }
            }
        }
        if (text == m_search->text().trimmed()) hideSuggestions();
    });
}

void HomePage::showHistory()
{
    const QStringList history = AppSettings::instance().searchHistory();
    if (history.isEmpty()) {
        hideSuggestions();
        return;
    }
    showSuggestions(history, true);
}

void HomePage::showSuggestions(const QStringList &items, bool historyMode)
{
    if (!m_suggestPanel || items.isEmpty()) {
        hideSuggestions();
        return;
    }

    while (QLayoutItem *item = m_suggestLayout->takeAt(0)) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    for (const QString &text : items) {
        auto *button = new QPushButton(text, m_suggestPanel);
        button->setObjectName(QStringLiteral("suggestItem"));
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::NoFocus);
        button->setToolTip(text);
        connect(button, &QPushButton::clicked, this, [this, text]() {
            m_search->setText(text);
            hideSuggestions();
            runSearch();
        });
        m_suggestLayout->addWidget(button);
    }

    if (historyMode) {
        auto *clear = new QPushButton(QStringLiteral("清空历史"), m_suggestPanel);
        clear->setObjectName(QStringLiteral("suggestClear"));
        clear->setCursor(Qt::PointingHandCursor);
        clear->setFocusPolicy(Qt::NoFocus);
        connect(clear, &QPushButton::clicked, this, [this]() {
            AppSettings::instance().clearSearchHistory();
            hideSuggestions();
        });
        m_suggestLayout->addWidget(clear);
    }

    m_suggestPanel->adjustSize();
    const int panelWidth = m_searchBar->width();
    const int panelHeight = qMin(320, m_suggestPanel->sizeHint().height());
    const QPoint origin = m_searchBar->mapTo(this, QPoint(0, m_searchBar->height() + 6));
    const int y = qMin(origin.y(), height() - panelHeight - 8);
    m_suggestPanel->setGeometry(origin.x(), qMax(0, y), panelWidth, panelHeight);
    m_suggestPanel->raise();
    m_suggestPanel->show();
}

void HomePage::hideSuggestions()
{
    if (m_suggestPanel) m_suggestPanel->hide();
}
