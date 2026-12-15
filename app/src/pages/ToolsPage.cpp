#include "pages/ToolsPage.h"

#include "config.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStringList>
#include <QVBoxLayout>

#include <cmath>

namespace {

// ---------------------------------------------------------------------------
// 算式求值：四则运算 + 括号，递归下降
// ---------------------------------------------------------------------------
class ExprParser
{
public:
    explicit ExprParser(const QString &source)
        : m_source(source)
    {
    }

    double evaluate(QString &error)
    {
        const double value = parseAdd();
        if (m_ok && m_pos != m_source.size()) fail(QStringLiteral("算式无效或结果超出范围"));
        if (!m_ok) {
            error = m_error;
            return 0.0;
        }
        if (!std::isfinite(value)) {
            error = QStringLiteral("算式无效或结果超出范围");
            return 0.0;
        }
        return value;
    }

private:
    void fail(const QString &message)
    {
        if (m_ok) m_error = message;
        m_ok = false;
    }

    QChar peek() const { return m_pos < m_source.size() ? m_source.at(m_pos) : QChar(); }

    double parsePrimary()
    {
        if (!m_ok) return 0.0;

        if (peek() == QLatin1Char('+')) {
            ++m_pos;
            return parsePrimary();
        }
        if (peek() == QLatin1Char('-')) {
            ++m_pos;
            return -parsePrimary();
        }
        if (peek() == QLatin1Char('(')) {
            ++m_pos;
            const double value = parseAdd();
            if (peek() != QLatin1Char(')')) {
                fail(QStringLiteral("括号不完整"));
                return 0.0;
            }
            ++m_pos;
            return value;
        }

        const int start = m_pos;
        bool hasDot = false;
        while (m_pos < m_source.size()) {
            const QChar ch = m_source.at(m_pos);
            if (ch.isDigit()) {
                ++m_pos;
            } else if (ch == QLatin1Char('.') && !hasDot) {
                hasDot = true;
                ++m_pos;
            } else {
                break;
            }
        }
        if (start == m_pos) {
            fail(QStringLiteral("算式不完整"));
            return 0.0;
        }

        bool ok = false;
        const double value = m_source.mid(start, m_pos - start).toDouble(&ok);
        if (!ok) fail(QStringLiteral("算式无效"));
        return value;
    }

    double parseMul()
    {
        double value = parsePrimary();
        while (m_ok) {
            const QChar op = peek();
            if (op != QLatin1Char('*') && op != QLatin1Char('/')) break;
            ++m_pos;
            const double right = parsePrimary();
            if (!m_ok) return 0.0;
            if (op == QLatin1Char('/')) {
                if (qFuzzyIsNull(right)) {
                    fail(QStringLiteral("不能除以零"));
                    return 0.0;
                }
                value /= right;
            } else {
                value *= right;
            }
        }
        return value;
    }

    double parseAdd()
    {
        double value = parseMul();
        while (m_ok) {
            const QChar op = peek();
            if (op != QLatin1Char('+') && op != QLatin1Char('-')) break;
            ++m_pos;
            const double right = parseMul();
            if (!m_ok) return 0.0;
            value = (op == QLatin1Char('+')) ? value + right : value - right;
        }
        return value;
    }

    QString m_source;
    int m_pos = 0;
    bool m_ok = true;
    QString m_error;
};

QString evaluateExpression(const QString &raw, QString &error)
{
    QString source = raw;
    source.remove(QLatin1Char(' '));
    source.replace(QStringLiteral("×"), QStringLiteral("*"));
    source.replace(QStringLiteral("÷"), QStringLiteral("/"));
    source.replace(QStringLiteral("−"), QStringLiteral("-"));

    if (source.isEmpty()) {
        error = QStringLiteral("请输入算式");
        return QString();
    }
    if (source.size() > 160) {
        error = QStringLiteral("算式过长");
        return QString();
    }
    for (const QChar ch : source) {
        if (!ch.isDigit() && !QStringLiteral(".+*/()-").contains(ch)) {
            error = QStringLiteral("请输入有效算式");
            return QString();
        }
    }

    ExprParser parser(source);
    const double value = parser.evaluate(error);
    if (!error.isEmpty()) return QString();

    return QString::number(value, 'g', 12);
}

// ---------------------------------------------------------------------------
// 任意精度进制转换（不依赖第三方大数库）
// ---------------------------------------------------------------------------
QString convertBase(const QString &input, int from, int to, QString &error)
{
    static const QString digits = QStringLiteral("0123456789abcdef");
    QString text = input.trimmed().toLower();

    const bool negative = text.startsWith(QLatin1Char('-'));
    if (negative) text = text.mid(1);

    QString prefix;
    if (from == 2) prefix = QStringLiteral("0b");
    else if (from == 8) prefix = QStringLiteral("0o");
    else if (from == 16) prefix = QStringLiteral("0x");
    if (!prefix.isEmpty() && text.startsWith(prefix)) text = text.mid(prefix.size());

    if (text.isEmpty()) {
        error = QStringLiteral("请输入要转换的数值");
        return QString();
    }

    QVector<int> value;
    value.reserve(text.size());
    for (const QChar ch : text) {
        const int digit = digits.indexOf(ch);
        if (digit < 0 || digit >= from) {
            error = QStringLiteral("“%1” 不是合法的 %2 进制数字").arg(ch).arg(from);
            return QString();
        }
        value.append(digit);
    }

    QString result;
    while (!value.isEmpty()) {
        QVector<int> quotient;
        quotient.reserve(value.size());
        int remainder = 0;
        for (int digit : value) {
            const int current = remainder * from + digit;
            const int q = current / to;
            remainder = current % to;
            if (!quotient.isEmpty() || q != 0) quotient.append(q);
        }
        result.prepend(QStringLiteral("0123456789ABCDEF").at(remainder));
        value = quotient;
    }

    if (result.isEmpty()) result = QStringLiteral("0");
    while (result.size() > 1 && result.startsWith(QLatin1Char('0'))) result.remove(0, 1);

    return negative && result != QLatin1String("0") ? QStringLiteral("-") + result : result;
}

// ---------------------------------------------------------------------------
// 单位换算数据（与网页 /tools 保持一致）
// ---------------------------------------------------------------------------
struct UnitDef
{
    QString key;
    QString label;
    double factor;
};

struct UnitCategory
{
    QString key;
    QString label;
    QVector<UnitDef> units;
};

const QVector<UnitCategory> &unitCategories()
{
    static const QVector<UnitCategory> categories = {
        {QStringLiteral("length"), QStringLiteral("长度"),
         {{QStringLiteral("mm"), QStringLiteral("毫米 mm"), 0.001},
          {QStringLiteral("cm"), QStringLiteral("厘米 cm"), 0.01},
          {QStringLiteral("m"), QStringLiteral("米 m"), 1.0},
          {QStringLiteral("km"), QStringLiteral("千米 km"), 1000.0},
          {QStringLiteral("in"), QStringLiteral("英寸 in"), 0.0254},
          {QStringLiteral("ft"), QStringLiteral("英尺 ft"), 0.3048},
          {QStringLiteral("mi"), QStringLiteral("英里 mi"), 1609.344}}},
        {QStringLiteral("weight"), QStringLiteral("重量"),
         {{QStringLiteral("mg"), QStringLiteral("毫克 mg"), 1e-6},
          {QStringLiteral("g"), QStringLiteral("克 g"), 0.001},
          {QStringLiteral("kg"), QStringLiteral("千克 kg"), 1.0},
          {QStringLiteral("t"), QStringLiteral("吨 t"), 1000.0},
          {QStringLiteral("lb"), QStringLiteral("磅 lb"), 0.45359237},
          {QStringLiteral("oz"), QStringLiteral("盎司 oz"), 0.028349523125}}},
        {QStringLiteral("bytes"), QStringLiteral("字节"),
         {{QStringLiteral("B"), QStringLiteral("字节 B"), 1.0},
          {QStringLiteral("KB"), QStringLiteral("KB"), 1024.0},
          {QStringLiteral("MB"), QStringLiteral("MB"), 1048576.0},
          {QStringLiteral("GB"), QStringLiteral("GB"), 1073741824.0},
          {QStringLiteral("TB"), QStringLiteral("TB"), 1099511627776.0}}},
    };
    return categories;
}

const UnitCategory *findCategory(const QString &key)
{
    for (const UnitCategory &category : unitCategories()) {
        if (category.key == key) return &category;
    }
    return &unitCategories().first();
}

QWidget *cardTitle(const QString &iconName, const QString &text, QWidget *parent)
{
    auto *row = new QWidget(parent);
    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto *icon = new QLabel(row);
    icon->setPixmap(Icons::get(iconName, Config::Color::brand(), 20).pixmap(20, 20));
    icon->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    layout->addWidget(icon);
    layout->addWidget(Ui::label(text, QStringLiteral("cardTitle"), row));
    layout->addStretch(1);
    return row;
}

QLabel *errorLabel(QWidget *parent)
{
    auto *label = new QLabel(parent);
    label->setObjectName(QStringLiteral("toolError"));
    label->setWordWrap(true);
    label->setMinimumHeight(16);
    label->setText(QString());
    return label;
}

QComboBox *baseCombo(QWidget *parent, int selected)
{
    auto *combo = new QComboBox(parent);
    combo->setObjectName(QStringLiteral("field"));
    combo->addItem(QStringLiteral("2 进制"), 2);
    combo->addItem(QStringLiteral("8 进制"), 8);
    combo->addItem(QStringLiteral("10 进制"), 10);
    combo->addItem(QStringLiteral("16 进制"), 16);
    combo->setCurrentIndex(combo->findData(selected));
    combo->setCursor(Qt::PointingHandCursor);
    return combo;
}

} // namespace

ToolsPage::ToolsPage(QWidget *parent)
    : QWidget(parent)
{
    buildUi();
}

void ToolsPage::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto *page = new Ui::PageContainer(true, 640, 980, this);
    rootLayout->addWidget(page);

    auto *content = page->contentWidget();
    auto *contentLayout = page->contentLayout();
    contentLayout->setContentsMargins(0, 26, 0, 40);
    contentLayout->setSpacing(10);

    contentLayout->addWidget(Ui::label(QStringLiteral("HESON / WORKSPACE"),
                                       QStringLiteral("pageOverline"), content));
    contentLayout->addWidget(Ui::label(QStringLiteral("在线工具"), QStringLiteral("pageTitle"), content));
    auto *subtitle = Ui::label(QStringLiteral("日期与数字，简单处理。"), QStringLiteral("pageSubtitle"), content);
    contentLayout->addWidget(subtitle);
    contentLayout->addSpacing(16);

    auto *grid = new QGridLayout();
    grid->setHorizontalSpacing(20);
    grid->setVerticalSpacing(20);
    grid->setColumnStretch(0, 1);
    grid->setColumnStretch(1, 1);
    grid->addWidget(buildCalculator(content), 0, 0);
    grid->addWidget(buildBaseConverter(content), 0, 1);
    grid->addWidget(buildDateCalculator(content), 1, 0);
    grid->addWidget(buildBmi(content), 1, 1);
    grid->addWidget(buildUnits(content), 2, 0, 1, 2);

    contentLayout->addLayout(grid);
}

QWidget *ToolsPage::buildCalculator(QWidget *parent)
{
    auto *card = Ui::card(parent);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(10);

    layout->addWidget(cardTitle(QStringLiteral("calculator"), QStringLiteral("简易计算器"), card));

    m_calcDisplay = new QLineEdit(card);
    m_calcDisplay->setObjectName(QStringLiteral("calcDisplay"));
    m_calcDisplay->setAlignment(Qt::AlignRight);
    m_calcDisplay->setPlaceholderText(QStringLiteral("0"));
    m_calcDisplay->setMinimumHeight(66);
    m_calcDisplay->setMaxLength(160);
    layout->addWidget(m_calcDisplay);

    m_calcMessage = errorLabel(card);
    layout->addWidget(m_calcMessage);

    auto *pad = new QGridLayout();
    pad->setSpacing(8);

    const QStringList keys = {
        QStringLiteral("C"), QStringLiteral("⌫"), QStringLiteral("÷"), QStringLiteral("×"),
        QStringLiteral("7"), QStringLiteral("8"), QStringLiteral("9"), QStringLiteral("−"),
        QStringLiteral("4"), QStringLiteral("5"), QStringLiteral("6"), QStringLiteral("+"),
        QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("="),
        QStringLiteral("0"), QStringLiteral(".")};
    const QString accents = QStringLiteral("=+−×÷");

    auto press = [this](const QString &key) {
        m_calcMessage->clear();

        if (key == QLatin1String("C")) {
            m_calcDisplay->clear();
            m_calcDone = false;
            return;
        }
        if (key == QStringLiteral("⌫")) {
            QString text = m_calcDisplay->text();
            if (!text.isEmpty()) text.chop(1);
            m_calcDisplay->setText(text);
            m_calcDone = false;
            return;
        }
        if (key == QLatin1String("=")) {
            QString error;
            const QString value = evaluateExpression(m_calcDisplay->text(), error);
            if (!error.isEmpty()) {
                m_calcMessage->setText(error);
            } else {
                m_calcDisplay->setText(value);
                m_calcDone = true;
            }
            return;
        }

        const bool digitOrDot = key.size() == 1
            && (key.at(0).isDigit() || key.at(0) == QLatin1Char('.'));
        QString text = m_calcDisplay->text();
        if (m_calcDone && digitOrDot) text.clear();
        if (text.size() >= 160) return;
        text += key;
        m_calcDone = false;
        m_calcDisplay->setText(text);
    };

    for (int i = 0; i < keys.size(); ++i) {
        const QString key = keys.at(i);
        auto *button = new QPushButton(card);
        button->setObjectName(accents.contains(key) ? QStringLiteral("toolKeyAccent")
                                                    : QStringLiteral("toolKey"));
        button->setCursor(Qt::PointingHandCursor);
        if (key == QStringLiteral("⌫"))
            button->setIcon(Icons::get(QStringLiteral("backspace"), Config::Color::text(), 17));
        else
            button->setText(key);
        button->setMinimumHeight(38);
        connect(button, &QPushButton::clicked, this, [press, key]() { press(key); });
        pad->addWidget(button, i / 4, i % 4);
    }

    layout->addLayout(pad);

    connect(m_calcDisplay, &QLineEdit::returnPressed, this, [press]() { press(QStringLiteral("=")); });
    connect(m_calcDisplay, &QLineEdit::textEdited, this, [this](const QString &) {
        m_calcMessage->clear();
        m_calcDone = false;
    });

    return card;
}

QWidget *ToolsPage::buildBaseConverter(QWidget *parent)
{
    auto *card = Ui::card(parent);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(10);

    layout->addWidget(cardTitle(QStringLiteral("baseConvert"), QStringLiteral("进制转换"), card));

    auto *combos = new QHBoxLayout();
    combos->setSpacing(12);

    auto *fromColumn = new QVBoxLayout();
    fromColumn->setSpacing(6);
    fromColumn->addWidget(Ui::label(QStringLiteral("来源进制"), QStringLiteral("toolLabel"), card));
    m_baseFrom = baseCombo(card, 10);
    fromColumn->addWidget(m_baseFrom);
    combos->addLayout(fromColumn, 1);

    auto *toColumn = new QVBoxLayout();
    toColumn->setSpacing(6);
    toColumn->addWidget(Ui::label(QStringLiteral("目标进制"), QStringLiteral("toolLabel"), card));
    m_baseTo = baseCombo(card, 16);
    toColumn->addWidget(m_baseTo);
    combos->addLayout(toColumn, 1);

    layout->addLayout(combos);
    layout->addSpacing(6);
    layout->addWidget(Ui::label(QStringLiteral("数值"), QStringLiteral("toolLabel"), card));

    m_baseValue = new QLineEdit(card);
    m_baseValue->setObjectName(QStringLiteral("field"));
    m_baseValue->setPlaceholderText(QStringLiteral("例如 255 或 FF"));
    m_baseValue->setMinimumHeight(38);
    layout->addWidget(m_baseValue);

    layout->addWidget(Ui::label(QStringLiteral("转换结果"), QStringLiteral("toolLabel"), card));
    m_baseResult = Ui::label(QStringLiteral("—"), QStringLiteral("toolResult"), card);
    m_baseResult->setWordWrap(true);
    layout->addWidget(m_baseResult);

    m_baseError = errorLabel(card);
    layout->addWidget(m_baseError);

    auto update = [this]() {
        m_baseError->clear();
        if (m_baseValue->text().trimmed().isEmpty()) {
            m_baseResult->setText(QStringLiteral("—"));
            return;
        }
        QString error;
        const QString value = convertBase(m_baseValue->text(),
                                          m_baseFrom->currentData().toInt(),
                                          m_baseTo->currentData().toInt(), error);
        m_baseResult->setText(error.isEmpty() ? value : QStringLiteral("—"));
        m_baseError->setText(error);
    };

    connect(m_baseValue, &QLineEdit::textChanged, this, update);
    connect(m_baseFrom, &QComboBox::currentIndexChanged, this, update);
    connect(m_baseTo, &QComboBox::currentIndexChanged, this, update);

    return card;
}

QWidget *ToolsPage::buildDateCalculator(QWidget *parent)
{
    auto *card = Ui::card(parent);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(10);

    layout->addWidget(cardTitle(QStringLiteral("calendar"), QStringLiteral("日期计算器"), card));

    auto makeDateEdit = [this, card]() {
        auto *edit = new QDateEdit(card);
        edit->setObjectName(QStringLiteral("field"));
        edit->setCalendarPopup(true);
        edit->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
        edit->setDate(QDate::currentDate());
        edit->setMinimumHeight(38);
        return edit;
    };

    auto *dates = new QHBoxLayout();
    dates->setSpacing(12);

    auto *startColumn = new QVBoxLayout();
    startColumn->setSpacing(6);
    startColumn->addWidget(Ui::label(QStringLiteral("开始日期"), QStringLiteral("toolLabel"), card));
    m_dateStart = makeDateEdit();
    startColumn->addWidget(m_dateStart);
    dates->addLayout(startColumn, 1);

    auto *endColumn = new QVBoxLayout();
    endColumn->setSpacing(6);
    endColumn->addWidget(Ui::label(QStringLiteral("结束日期"), QStringLiteral("toolLabel"), card));
    m_dateEnd = makeDateEdit();
    endColumn->addWidget(m_dateEnd);
    dates->addLayout(endColumn, 1);

    layout->addLayout(dates);
    layout->addSpacing(4);
    auto *diffRow = new QHBoxLayout();
    diffRow->setSpacing(6);
    diffRow->addWidget(Ui::label(QStringLiteral("间隔："), QStringLiteral("toolLabel"), card));
    m_dateDiff = Ui::label(QStringLiteral("同一天"), QStringLiteral("toolResult"), card);
    diffRow->addWidget(m_dateDiff);
    diffRow->addStretch(1);
    layout->addLayout(diffRow);

    auto *divider = new QFrame(card);
    divider->setObjectName(QStringLiteral("cardDivider"));
    divider->setFixedHeight(1);
    divider->setAttribute(Qt::WA_StyledBackground, true);
    layout->addWidget(divider);
    layout->addSpacing(6);

    auto *baseRow = new QHBoxLayout();
    baseRow->setSpacing(12);

    auto *baseColumn = new QVBoxLayout();
    baseColumn->setSpacing(6);
    baseColumn->addWidget(Ui::label(QStringLiteral("起始日期"), QStringLiteral("toolLabel"), card));
    m_dateBase = makeDateEdit();
    baseColumn->addWidget(m_dateBase);
    baseRow->addLayout(baseColumn, 1);

    auto *offsetColumn = new QVBoxLayout();
    offsetColumn->setSpacing(6);
    offsetColumn->addWidget(Ui::label(QStringLiteral("往后推（天）"), QStringLiteral("toolLabel"), card));
    m_dateOffset = new QSpinBox(card);
    m_dateOffset->setObjectName(QStringLiteral("field"));
    m_dateOffset->setRange(0, 36500);
    m_dateOffset->setValue(30);
    m_dateOffset->setMinimumHeight(38);
    offsetColumn->addWidget(m_dateOffset);
    baseRow->addLayout(offsetColumn, 1);

    layout->addLayout(baseRow);
    layout->addSpacing(4);

    auto *addRow = new QHBoxLayout();
    addRow->setSpacing(6);
    addRow->addWidget(Ui::label(QStringLiteral("结果日期："), QStringLiteral("toolLabel"), card));
    m_dateAdd = Ui::label(QStringLiteral("—"), QStringLiteral("toolResult"), card);
    addRow->addWidget(m_dateAdd);
    addRow->addStretch(1);
    layout->addLayout(addRow);

    auto updateDiff = [this]() {
        const qint64 days = m_dateStart->date().daysTo(m_dateEnd->date());
        if (days == 0)
            m_dateDiff->setText(QStringLiteral("同一天"));
        else if (days > 0)
            m_dateDiff->setText(QStringLiteral("相隔 %1 天").arg(days));
        else
            m_dateDiff->setText(QStringLiteral("相隔 %1 天（结束日期更早）").arg(-days));
    };

    auto updateAdd = [this]() {
        const QDate result = m_dateBase->date().addDays(m_dateOffset->value());
        m_dateAdd->setText(result.toString(QStringLiteral("yyyy-MM-dd")));
    };

    connect(m_dateStart, &QDateEdit::dateChanged, this, updateDiff);
    connect(m_dateEnd, &QDateEdit::dateChanged, this, updateDiff);
    connect(m_dateBase, &QDateEdit::dateChanged, this, updateAdd);
    connect(m_dateOffset, &QSpinBox::valueChanged, this, updateAdd);

    updateDiff();
    updateAdd();
    return card;
}

QWidget *ToolsPage::buildBmi(QWidget *parent)
{
    auto *card = Ui::card(parent);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(10);

    layout->addWidget(cardTitle(QStringLiteral("activity"), QStringLiteral("BMI 计算器"), card));

    auto *inputs = new QHBoxLayout();
    inputs->setSpacing(12);

    auto *weightColumn = new QVBoxLayout();
    weightColumn->setSpacing(6);
    weightColumn->addWidget(Ui::label(QStringLiteral("体重（kg）"), QStringLiteral("toolLabel"), card));
    m_bmiWeight = new QLineEdit(card);
    m_bmiWeight->setObjectName(QStringLiteral("field"));
    m_bmiWeight->setPlaceholderText(QStringLiteral("例如 65"));
    m_bmiWeight->setMinimumHeight(38);
    weightColumn->addWidget(m_bmiWeight);
    inputs->addLayout(weightColumn, 1);

    auto *heightColumn = new QVBoxLayout();
    heightColumn->setSpacing(6);
    heightColumn->addWidget(Ui::label(QStringLiteral("身高（cm）"), QStringLiteral("toolLabel"), card));
    m_bmiHeight = new QLineEdit(card);
    m_bmiHeight->setObjectName(QStringLiteral("field"));
    m_bmiHeight->setPlaceholderText(QStringLiteral("例如 170"));
    m_bmiHeight->setMinimumHeight(38);
    heightColumn->addWidget(m_bmiHeight);
    inputs->addLayout(heightColumn, 1);

    layout->addLayout(inputs);
    layout->addSpacing(8);
    layout->addWidget(Ui::label(QStringLiteral("BMI 结果"), QStringLiteral("toolLabel"), card));
    m_bmiResult = Ui::label(QStringLiteral("—"), QStringLiteral("toolResult"), card);
    layout->addWidget(m_bmiResult);

    m_bmiError = errorLabel(card);
    layout->addWidget(m_bmiError);

    auto update = [this]() {
        m_bmiError->clear();

        if (m_bmiWeight->text().trimmed().isEmpty() || m_bmiHeight->text().trimmed().isEmpty()) {
            m_bmiResult->setText(QStringLiteral("—"));
            return;
        }

        bool weightOk = false;
        bool heightOk = false;
        const double weight = m_bmiWeight->text().toDouble(&weightOk);
        const double height = m_bmiHeight->text().toDouble(&heightOk);

        if (!weightOk || weight <= 0) {
            m_bmiResult->setText(QStringLiteral("—"));
            m_bmiError->setText(QStringLiteral("请输入有效体重（kg）"));
            return;
        }
        if (!heightOk || height <= 0) {
            m_bmiResult->setText(QStringLiteral("—"));
            m_bmiError->setText(QStringLiteral("请输入有效身高（cm）"));
            return;
        }
        if (height < 50 || height > 280) {
            m_bmiResult->setText(QStringLiteral("—"));
            m_bmiError->setText(QStringLiteral("身高请填写 50 ~ 280 cm"));
            return;
        }

        const double meters = height / 100.0;
        const double bmi = weight / (meters * meters);
        const QString label = bmi < 18.5 ? QStringLiteral("偏瘦")
            : bmi < 24 ? QStringLiteral("正常")
            : bmi < 28 ? QStringLiteral("超重")
                       : QStringLiteral("肥胖");
        m_bmiResult->setText(QStringLiteral("%1 · %2").arg(QString::number(bmi, 'f', 1), label));
    };

    connect(m_bmiWeight, &QLineEdit::textChanged, this, update);
    connect(m_bmiHeight, &QLineEdit::textChanged, this, update);

    return card;
}

QWidget *ToolsPage::buildUnits(QWidget *parent)
{
    auto *card = Ui::card(parent);
    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(22, 20, 22, 20);
    layout->setSpacing(10);

    layout->addWidget(cardTitle(QStringLiteral("units"), QStringLiteral("单位换算"), card));

    auto *categories = new QHBoxLayout();
    categories->setSpacing(8);
    m_unitCategory = new QButtonGroup(this);
    m_unitCategory->setExclusive(true);

    for (const UnitCategory &category : unitCategories()) {
        auto *button = new QPushButton(category.label, card);
        button->setObjectName(QStringLiteral("unitCat"));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setChecked(category.key == m_unitCategoryKey);
        m_unitCategory->addButton(button);
        button->setProperty("categoryKey", category.key);
        categories->addWidget(button);
    }
    categories->addStretch(1);
    layout->addLayout(categories);
    layout->addSpacing(4);

    layout->addWidget(Ui::label(QStringLiteral("数值"), QStringLiteral("toolLabel"), card));
    m_unitValue = new QLineEdit(card);
    m_unitValue->setObjectName(QStringLiteral("field"));
    m_unitValue->setPlaceholderText(QStringLiteral("例如 1"));
    m_unitValue->setMinimumHeight(38);
    layout->addWidget(m_unitValue);

    auto *combos = new QHBoxLayout();
    combos->setSpacing(12);

    auto *fromColumn = new QVBoxLayout();
    fromColumn->setSpacing(6);
    fromColumn->addWidget(Ui::label(QStringLiteral("从"), QStringLiteral("toolLabel"), card));
    m_unitFrom = new QComboBox(card);
    m_unitFrom->setObjectName(QStringLiteral("field"));
    m_unitFrom->setMinimumHeight(38);
    fromColumn->addWidget(m_unitFrom);
    combos->addLayout(fromColumn, 1);

    auto *toColumn = new QVBoxLayout();
    toColumn->setSpacing(6);
    toColumn->addWidget(Ui::label(QStringLiteral("到"), QStringLiteral("toolLabel"), card));
    m_unitTo = new QComboBox(card);
    m_unitTo->setObjectName(QStringLiteral("field"));
    m_unitTo->setMinimumHeight(38);
    toColumn->addWidget(m_unitTo);
    combos->addLayout(toColumn, 1);

    layout->addLayout(combos);
    layout->addSpacing(8);
    layout->addWidget(Ui::label(QStringLiteral("换算结果"), QStringLiteral("toolLabel"), card));
    m_unitResult = Ui::label(QStringLiteral("—"), QStringLiteral("toolResult"), card);
    m_unitResult->setWordWrap(true);
    layout->addWidget(m_unitResult);

    m_unitError = errorLabel(card);
    layout->addWidget(m_unitError);

    auto fillUnits = [this](const UnitCategory *category, const QString &fromKey = QString(),
                            const QString &toKey = QString()) {
        m_unitFrom->blockSignals(true);
        m_unitTo->blockSignals(true);
        m_unitFrom->clear();
        m_unitTo->clear();
        for (const UnitDef &unit : category->units) {
            m_unitFrom->addItem(unit.label, unit.key);
            m_unitTo->addItem(unit.label, unit.key);
        }
        int fromIndex = m_unitFrom->findData(fromKey);
        int toIndex = m_unitTo->findData(toKey);
        if (fromIndex < 0) fromIndex = 0;
        if (toIndex < 0) toIndex = category->units.size() > 1 ? 1 : 0;
        m_unitFrom->setCurrentIndex(fromIndex);
        m_unitTo->setCurrentIndex(toIndex);
        m_unitFrom->blockSignals(false);
        m_unitTo->blockSignals(false);
    };

    auto update = [this]() {
        m_unitError->clear();
        if (m_unitValue->text().trimmed().isEmpty()) {
            m_unitResult->setText(QStringLiteral("—"));
            return;
        }

        bool ok = false;
        const double value = m_unitValue->text().toDouble(&ok);
        if (!ok) {
            m_unitResult->setText(QStringLiteral("—"));
            m_unitError->setText(QStringLiteral("请输入有效数值"));
            return;
        }

        const UnitCategory *category = findCategory(m_unitCategoryKey);
        const QString fromKey = m_unitFrom->currentData().toString();
        const QString toKey = m_unitTo->currentData().toString();
        const UnitDef *from = nullptr;
        const UnitDef *to = nullptr;
        for (const UnitDef &unit : category->units) {
            if (unit.key == fromKey) from = &unit;
            if (unit.key == toKey) to = &unit;
        }
        if (!from || !to) {
            m_unitResult->setText(QStringLiteral("—"));
            m_unitError->setText(QStringLiteral("请选择要换算的单位"));
            return;
        }

        const double out = (value * from->factor) / to->factor;
        if (!std::isfinite(out)) {
            m_unitResult->setText(QStringLiteral("—"));
            m_unitError->setText(QStringLiteral("换算结果超出范围"));
            return;
        }
        m_unitResult->setText(QStringLiteral("%1 %2").arg(QString::number(out, 'g', 15), toKey));
    };

    connect(m_unitValue, &QLineEdit::textChanged, this, update);
    connect(m_unitFrom, &QComboBox::currentIndexChanged, this, update);
    connect(m_unitTo, &QComboBox::currentIndexChanged, this, update);

    connect(m_unitCategory, &QButtonGroup::buttonClicked, this, [this, fillUnits, update](QAbstractButton *button) {
        m_unitCategoryKey = button->property("categoryKey").toString();
        const UnitCategory *category = findCategory(m_unitCategoryKey);
        fillUnits(category);
        update();
    });

    fillUnits(findCategory(m_unitCategoryKey), QStringLiteral("m"), QStringLiteral("cm"));

    return card;
}
