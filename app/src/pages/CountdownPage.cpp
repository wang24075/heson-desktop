#include "pages/CountdownPage.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/AppSettings.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QString fontFamily(const QString &style)
{
    if (style == QLatin1String("serif"))
        return QStringLiteral("Noto Serif CJK SC, Songti SC, serif");
    if (style == QLatin1String("mono"))
        return QStringLiteral("JetBrains Mono, Ubuntu Mono, monospace");
    if (style == QLatin1String("cursive"))
        return QStringLiteral("Kaiti SC, STKaiti, serif");
    return QString();
}

} // namespace

CountdownPage::CountdownPage(QWidget *parent)
    : QWidget(parent)
{
    buildUi();

    m_tick = new QTimer(this);
    m_tick->setInterval(1000);
    connect(m_tick, &QTimer::timeout, this, [this]() {
        for (auto &entry : m_live) entry.first->setText(countdownText(entry.second));
    });
    m_tick->start();
}

void CountdownPage::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto *page = new Ui::PageContainer(true, 760, 980, this);
    rootLayout->addWidget(page);

    auto *content = page->contentWidget();
    auto *layout = page->contentLayout();
    layout->setContentsMargins(0, 18, 0, 18);
    layout->setSpacing(8);

    layout->addWidget(Ui::label(QStringLiteral("HESON / COUNTDOWN"), QStringLiteral("pageOverline"),
                                content));
    layout->addWidget(Ui::label(QStringLiteral("倒数日"), QStringLiteral("pageTitle"), content));
    layout->addWidget(Ui::label(QStringLiteral("记录重要日期，支持每月 / 每年重复与固定到首页。"),
                                QStringLiteral("muted"), content));

    m_stack = new QStackedWidget(content);

    auto *loginPage = new QWidget;
    auto *loginLayout = new QVBoxLayout(loginPage);
    loginLayout->setContentsMargins(0, 16, 0, 16);
    loginLayout->addStretch(1);
    auto *loginCard = Ui::card(loginPage);
    loginCard->setMaximumWidth(560);
    auto *loginCardLayout = new QVBoxLayout(loginCard);
    loginCardLayout->setContentsMargins(26, 24, 26, 24);
    loginCardLayout->setSpacing(10);
    loginCardLayout->addWidget(Ui::label(QStringLiteral("请先登录"), QStringLiteral("cardTitle"),
                                         loginCard));
    loginCardLayout->addWidget(Ui::label(QStringLiteral("倒数日保存在账号中，登录后可在网页与客户端同步查看。"),
                                         QStringLiteral("muted"), loginCard));
    auto *loginButton = Ui::button(QStringLiteral("去登录"), QStringLiteral("brandBtn"),
                                   QStringLiteral("user"), Config::Color::onBrand(), loginCard);
    loginButton->setMinimumHeight(34);
    connect(loginButton, &QPushButton::clicked, this, &CountdownPage::loginRequested);
    loginCardLayout->addWidget(loginButton);
    loginLayout->addWidget(loginCard, 0, Qt::AlignHCenter);
    loginLayout->addStretch(1);
    m_stack->addWidget(loginPage);

    m_content = new QWidget;
    auto *contentLayout = new QVBoxLayout(m_content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(10);

    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(8);
    m_hint = Ui::label(QString(), QStringLiteral("muted"), m_content);
    toolbar->addWidget(m_hint, 1);
    auto *addButton = Ui::button(QStringLiteral("新增倒数日"), QStringLiteral("brandBtn"),
                                 QStringLiteral("calendar"), Config::Color::onBrand(), m_content);
    addButton->setMinimumHeight(32);
    connect(addButton, &QPushButton::clicked, this, [this]() { openEditor(0); });
    toolbar->addWidget(addButton);
    contentLayout->addLayout(toolbar);

    m_form = new QWidget(m_content);
    m_form->hide();
    buildForm(m_form);
    contentLayout->addWidget(m_form);

    m_listLayout = new QVBoxLayout();
    m_listLayout->setContentsMargins(0, 0, 0, 0);
    m_listLayout->setSpacing(10);
    contentLayout->addLayout(m_listLayout);

    m_empty = Ui::label(QStringLiteral("还没有倒数日，点击右上角「新增倒数日」创建第一个"),
                        QStringLiteral("rankMessage"), m_content);
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setMinimumHeight(120);
    m_empty->hide();
    contentLayout->addWidget(m_empty);
    contentLayout->addStretch(1);

    m_stack->addWidget(m_content);
    layout->addWidget(m_stack, 1);
}

void CountdownPage::buildForm(QWidget *parent)
{
    auto *card = Ui::card(parent);
    auto *outer = new QVBoxLayout(parent);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(10);

    m_formTitle = Ui::label(QStringLiteral("新增倒数日"), QStringLiteral("cardTitle"), card);
    layout->addWidget(m_formTitle);

    auto *grid = new QGridLayout();
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(8);

    auto addField = [card, grid](int row, int column, const QString &caption, QWidget *field,
                                 int span = 1) {
        grid->addWidget(Ui::label(caption, QStringLiteral("fieldLabel"), card), row * 2, column,
                        1, span);
        grid->addWidget(field, row * 2 + 1, column, 1, span);
    };

    m_title = new QLineEdit(card);
    m_title->setObjectName(QStringLiteral("field"));
    m_title->setMaxLength(40);
    m_title->setPlaceholderText(QStringLiteral("例如：高考、生日、项目上线"));
    addField(0, 0, QStringLiteral("名称 *"), m_title, 4);

    m_remark = new QLineEdit(card);
    m_remark->setObjectName(QStringLiteral("field"));
    m_remark->setMaxLength(200);
    m_remark->setPlaceholderText(QStringLiteral("选填"));
    addField(1, 0, QStringLiteral("备注"), m_remark, 4);

    m_date = new QDateEdit(QDate::currentDate(), card);
    m_date->setObjectName(QStringLiteral("field"));
    m_date->setDisplayFormat(QStringLiteral("yyyy-MM-dd"));
    m_date->setCalendarPopup(true);
    addField(2, 0, QStringLiteral("目标日期"), m_date, 1);

    m_type = new QComboBox(card);
    m_type->setObjectName(QStringLiteral("field"));
    m_type->addItems({QStringLiteral("倒数日（还有多久）"), QStringLiteral("正数日（已过多久）")});
    addField(2, 1, QStringLiteral("类型"), m_type, 1);

    m_font = new QComboBox(card);
    m_font->setObjectName(QStringLiteral("field"));
    m_font->addItems({QStringLiteral("默认"), QStringLiteral("衬线"), QStringLiteral("等宽"),
                      QStringLiteral("手写")});
    addField(3, 0, QStringLiteral("艺术字"), m_font, 1);

    m_repeat = new QComboBox(card);
    m_repeat->setObjectName(QStringLiteral("field"));
    m_repeat->addItems({QStringLiteral("不重复"), QStringLiteral("每月重复"),
                        QStringLiteral("每年重复")});
    addField(3, 1, QStringLiteral("重复周期"), m_repeat, 1);

    layout->addLayout(grid);

    auto *buttons = new QHBoxLayout();
    buttons->addStretch(1);
    auto *cancel = Ui::button(QStringLiteral("取消"), QStringLiteral("glassBtn"), QString(),
                              Config::Color::text(), card);
    cancel->setMinimumHeight(30);
    auto *save = Ui::button(QStringLiteral("保存"), QStringLiteral("brandBtn"), QString(),
                            Config::Color::onBrand(), card);
    save->setMinimumHeight(30);
    buttons->addWidget(cancel);
    buttons->addWidget(save);
    layout->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, this, &CountdownPage::closeEditor);
    connect(save, &QPushButton::clicked, this, &CountdownPage::submit);
}

void CountdownPage::refresh()
{
    if (!ApiService::instance().isLoggedIn()) {
        m_stack->setCurrentIndex(0);
        return;
    }
    m_stack->setCurrentIndex(1);
    load();
}

void CountdownPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refresh();
}

void CountdownPage::load()
{
    if (m_loading) return;
    m_loading = true;
    m_hint->setText(QStringLiteral("加载中…"));

    ApiService::instance().countdownList(
        [this](const QVector<CountdownItem> &items, const QString &error) {
            m_loading = false;
            m_loaded = true;
            if (!error.isEmpty()) {
                m_hint->setText(QStringLiteral("加载失败：%1").arg(error));
                return;
            }
            m_items = items;
            m_hint->clear();
            render();
        });
}

void CountdownPage::render()
{
    for (auto &entry : m_live) {
        if (entry.first) entry.first->deleteLater();
    }
    m_live.clear();

    while (QLayoutItem *item = m_listLayout->takeAt(0)) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    m_empty->setVisible(m_items.isEmpty());
    if (m_items.isEmpty()) return;

    QVector<CountdownItem> sorted = m_items;
    const QDate today = QDate::currentDate();
    std::sort(sorted.begin(), sorted.end(), [today](const CountdownItem &a, const CountdownItem &b) {
        const bool aFuture = a.type == 0 && QDate::fromString(a.targetDate, QStringLiteral("yyyy-MM-dd")) >= today;
        const bool bFuture = b.type == 0 && QDate::fromString(b.targetDate, QStringLiteral("yyyy-MM-dd")) >= today;
        if (aFuture != bFuture) return aFuture;
        if (aFuture) return a.targetDate < b.targetDate;
        return a.targetDate > b.targetDate;
    });

    for (const CountdownItem &item : sorted) {
        auto *row = Ui::card(m_content);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(18, 14, 16, 14);
        layout->setSpacing(12);

        auto *texts = new QVBoxLayout();
        texts->setSpacing(3);

        auto *titleRow = new QHBoxLayout();
        titleRow->setSpacing(6);
        auto *title = Ui::label(item.title, QStringLiteral("cardTitle"), row);
        titleRow->addWidget(title);
        if (item.repeatType == 1)
            titleRow->addWidget(Ui::label(QStringLiteral("每月"), QStringLiteral("friendTag"), row));
        else if (item.repeatType == 2)
            titleRow->addWidget(Ui::label(QStringLiteral("每年"), QStringLiteral("friendTag"), row));
        if (item.pinned)
            titleRow->addWidget(Ui::label(QStringLiteral("首页"), QStringLiteral("friendTag"), row));
        titleRow->addStretch(1);
        texts->addLayout(titleRow);

        if (!item.remark.isEmpty()) {
            auto *remark = Ui::label(item.remark, QStringLiteral("muted"), row);
            remark->setWordWrap(false);
            texts->addWidget(remark);
        }

        auto *meta = Ui::label(QStringLiteral("%1 · 目标日期 %2")
                                   .arg(item.type == 1 ? QStringLiteral("正数日")
                                                       : QStringLiteral("倒数日"),
                                        item.targetDate),
                               QStringLiteral("smallMuted"), row);
        texts->addWidget(meta);

        auto *live = Ui::label(countdownText(item), QStringLiteral("countdownValue"), row);
        const QString family = fontFamily(item.fontStyle);
        if (!family.isEmpty()) live->setStyleSheet(QStringLiteral("font-family: %1;").arg(family));
        texts->addWidget(live);
        m_live.append(qMakePair(live, item));

        layout->addLayout(texts, 1);

        auto *actions = new QVBoxLayout();
        actions->setSpacing(5);

        auto *pinButton = Ui::button(item.pinned ? QStringLiteral("取消固定") : QStringLiteral("固定"),
                                     QStringLiteral("glassBtn"), QString(), Config::Color::text(), row);
        pinButton->setFixedHeight(26);
        connect(pinButton, &QPushButton::clicked, this, [this, item]() { pin(item.id, !item.pinned); });
        actions->addWidget(pinButton);

        auto *edit = Ui::button(QStringLiteral("编辑"), QStringLiteral("glassBtn"), QString(),
                                Config::Color::text(), row);
        edit->setFixedHeight(26);
        connect(edit, &QPushButton::clicked, this, [this, item]() { openEditor(item.id); });
        actions->addWidget(edit);

        auto *remove = Ui::button(QStringLiteral("删除"), QStringLiteral("glassBtn"), QString(),
                                  Config::Color::danger(), row);
        remove->setFixedHeight(26);
        connect(remove, &QPushButton::clicked, this, [this, item]() { this->remove(item.id); });
        actions->addWidget(remove);

        layout->addLayout(actions);
        m_listLayout->addWidget(row);
    }
}

void CountdownPage::openEditor(int id)
{
    m_editingId = id;
    m_formTitle->setText(id ? QStringLiteral("编辑倒数日") : QStringLiteral("新增倒数日"));

    if (id) {
        const auto it = std::find_if(m_items.cbegin(), m_items.cend(),
                                     [id](const CountdownItem &item) { return item.id == id; });
        if (it != m_items.cend()) {
            m_title->setText(it->title);
            m_remark->setText(it->remark);
            const QDate date = QDate::fromString(it->targetDate, QStringLiteral("yyyy-MM-dd"));
            if (date.isValid()) m_date->setDate(date);
            m_type->setCurrentIndex(it->type == 1 ? 1 : 0);
            m_font->setCurrentIndex(qBound(0, QStringList{QStringLiteral("default"),
                                                          QStringLiteral("serif"),
                                                          QStringLiteral("mono"),
                                                          QStringLiteral("cursive")}
                                                  .indexOf(it->fontStyle),
                                           3));
            m_repeat->setCurrentIndex(qBound(0, it->repeatType, 2));
        }
    } else {
        m_title->clear();
        m_remark->clear();
        m_date->setDate(QDate::currentDate());
        m_type->setCurrentIndex(0);
        m_font->setCurrentIndex(0);
        m_repeat->setCurrentIndex(0);
    }

    m_form->show();
    m_title->setFocus();
}

void CountdownPage::closeEditor()
{
    m_editingId = 0;
    m_form->hide();
}

QJsonObject CountdownPage::payload() const
{
    static const char *fonts[] = {"default", "serif", "mono", "cursive"};
    QJsonObject body;
    body.insert(QStringLiteral("title"), m_title->text().trimmed());
    body.insert(QStringLiteral("remark"), m_remark->text().trimmed());
    body.insert(QStringLiteral("targetDate"), m_date->date().toString(QStringLiteral("yyyy-MM-dd")));
    body.insert(QStringLiteral("type"), m_type->currentIndex() == 1 ? 1 : 0);
    body.insert(QStringLiteral("fontStyle"), QString::fromLatin1(fonts[qBound(0, m_font->currentIndex(), 3)]));
    body.insert(QStringLiteral("repeatType"), qBound(0, m_repeat->currentIndex(), 2));
    return body;
}

void CountdownPage::submit()
{
    if (m_title->text().trimmed().isEmpty()) {
        emit notifyRequested(QStringLiteral("请填写倒数日名称"), true);
        return;
    }

    const QJsonObject body = payload();
    const int editing = m_editingId;
    const QString message = editing ? QStringLiteral("已保存") : QStringLiteral("已添加");
    auto done = [this, message](const CountdownItem &, const QString &error) {
        if (!error.isEmpty()) {
            emit notifyRequested(error, true);
            return;
        }
        emit notifyRequested(message, false);
        closeEditor();
        load();
    };

    if (editing)
        ApiService::instance().countdownUpdate(editing, body, done);
    else
        ApiService::instance().countdownAdd(body, done);
}

void CountdownPage::pin(int id, bool pinned)
{
    ApiService::instance().countdownPin(id, pinned,
                                        [this, pinned](const CountdownItem &, const QString &error) {
        if (!error.isEmpty()) {
            emit notifyRequested(error, true);
            return;
        }
        emit notifyRequested(pinned ? QStringLiteral("已固定到首页")
                                    : QStringLiteral("已取消固定"), false);
        load();
    });
}

void CountdownPage::remove(int id)
{
    if (QMessageBox::question(this, QStringLiteral("删除倒数日"),
                              QStringLiteral("确认删除这条倒数日吗？删除后不可恢复。"))
        != QMessageBox::Yes)
        return;

    ApiService::instance().countdownDelete(id, [this](const QString &error) {
        if (!error.isEmpty()) {
            emit notifyRequested(error, true);
            return;
        }
        emit notifyRequested(QStringLiteral("已删除"), false);
        load();
    });
}
