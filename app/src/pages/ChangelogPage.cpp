#include "pages/ChangelogPage.h"

#include "config.h"
#include "core/NetClient.h"
#include "ui/Widgets.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QRegularExpression>
#include <QShowEvent>
#include <QVBoxLayout>

namespace {

/**
 * data.js 是 JS 字面量（version: 'v1.2.4'），不是 JSON。
 * 按 version 出现的位置切段，再在每段内取 date / title / items，
 * 这样后续日志内容变化也不需要同步改解析逻辑。
 */
QVector<ChangelogEntry> parseChangelog(const QString &source)
{
    QVector<ChangelogEntry> entries;

    const QRegularExpression versionRe(QStringLiteral("version\\s*:\\s*'([^']*)'"));
    const QRegularExpression dateRe(QStringLiteral("date\\s*:\\s*'([^']*)'"));
    const QRegularExpression titleRe(QStringLiteral("title\\s*:\\s*'([^']*)'"));
    const QRegularExpression itemsRe(QStringLiteral("items\\s*:\\s*\\[([^\\]]*)\\]"),
                                     QRegularExpression::DotMatchesEverythingOption);
    const QRegularExpression stringRe(QStringLiteral("'([^']*)'"));

    QVector<QRegularExpressionMatch> starts;
    auto it = versionRe.globalMatch(source);
    while (it.hasNext()) starts.append(it.next());

    for (int i = 0; i < starts.size(); ++i) {
        const int begin = starts[i].capturedStart();
        const int end = i + 1 < starts.size() ? starts[i + 1].capturedStart() : source.size();
        const QString block = source.mid(begin, end - begin);

        ChangelogEntry entry;
        entry.version = starts[i].captured(1).trimmed();
        const auto date = dateRe.match(block);
        if (date.hasMatch()) entry.date = date.captured(1).trimmed();
        const auto title = titleRe.match(block);
        if (title.hasMatch()) entry.title = title.captured(1).trimmed();

        const auto items = itemsRe.match(block);
        if (items.hasMatch()) {
            auto strings = stringRe.globalMatch(items.captured(1));
            while (strings.hasNext()) {
                const QString line = strings.next().captured(1).trimmed();
                if (!line.isEmpty()) entry.items.append(line);
            }
        }

        if (!entry.version.isEmpty()) entries.append(entry);
    }
    return entries;
}

} // namespace

ChangelogPage::ChangelogPage(QWidget *parent)
    : QWidget(parent)
{
    buildUi();
}

void ChangelogPage::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto *page = new Ui::PageContainer(true, 760, 980, this);
    rootLayout->addWidget(page);

    auto *content = page->contentWidget();
    auto *layout = page->contentLayout();
    layout->setContentsMargins(0, 18, 0, 18);
    layout->setSpacing(8);

    layout->addWidget(Ui::label(QStringLiteral("HESON / CHANGELOG"),
                                QStringLiteral("pageOverline"), content));
    layout->addWidget(Ui::label(QStringLiteral("更新日志"), QStringLiteral("pageTitle"), content));

    m_status = Ui::label(QStringLiteral("正在加载更新日志…"), QStringLiteral("smallMuted"), content);
    layout->addWidget(m_status);

    m_holder = new QWidget(content);
    m_list = new QVBoxLayout(m_holder);
    m_list->setContentsMargins(0, 10, 0, 0);
    m_list->setSpacing(12);
    layout->addWidget(m_holder);
    layout->addStretch(1);
}

void ChangelogPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_loaded) return;
    m_loaded = true;
    refresh();
}

void ChangelogPage::refresh()
{
    showMessage(QStringLiteral("正在加载更新日志…"));
    NetClient::instance().getRaw(
        Config::siteUrl(QStringLiteral("/changelog/data.js")),
        [this](const QByteArray &body, const QString &error, int) {
            if (!error.isEmpty()) {
                showMessage(QStringLiteral("加载失败：%1").arg(error));
                return;
            }
            const QVector<ChangelogEntry> entries = parseChangelog(QString::fromUtf8(body));
            if (entries.isEmpty()) {
                showMessage(QStringLiteral("暂时没有更新日志"));
                return;
            }
            render(entries);
        });
}

void ChangelogPage::clearList()
{
    while (QLayoutItem *item = m_list->takeAt(0)) {
        if (QWidget *widget = item->widget()) widget->deleteLater();
        delete item;
    }
}

void ChangelogPage::showMessage(const QString &text)
{
    clearList();
    m_status->setText(text);
    m_status->setVisible(true);
}

void ChangelogPage::render(const QVector<ChangelogEntry> &entries)
{
    clearList();
    m_status->setVisible(false);

    for (const ChangelogEntry &entry : entries) {
        auto *card = Ui::card(m_holder);
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(22, 18, 22, 18);
        cardLayout->setSpacing(6);

        auto *header = new QHBoxLayout();
        header->setSpacing(10);
        header->addWidget(Ui::label(entry.version, QStringLiteral("versionLabel"), card));
        if (!entry.title.isEmpty())
            header->addWidget(Ui::label(entry.title, QStringLiteral("cardTitle"), card));
        header->addStretch(1);
        if (!entry.date.isEmpty())
            header->addWidget(Ui::label(entry.date, QStringLiteral("smallMuted"), card));
        cardLayout->addLayout(header);

        for (const QString &line : entry.items) {
            auto *item = Ui::label(QStringLiteral("· %1").arg(line), QStringLiteral("muted"), card);
            item->setWordWrap(true);
            cardLayout->addWidget(item);
        }

        m_list->addWidget(card);
    }
}
