#pragma once

/**
 * 更新日志（客户端内嵌页面）：
 * 数据直接读取站点 /changelog/data.js，与网页 /changelog/ 保持同一份来源，
 * 不再跳转系统浏览器。
 */

#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>

class QLabel;
class QShowEvent;
class QVBoxLayout;

/** 一条版本记录，字段与 data.js 中一致 */
struct ChangelogEntry
{
    QString version;
    QString date;
    QString title;
    QStringList items;
};

class ChangelogPage : public QWidget
{
    Q_OBJECT
public:
    explicit ChangelogPage(QWidget *parent = nullptr);

    void refresh();

protected:
    void showEvent(QShowEvent *event) override;

private:
    void buildUi();
    void showMessage(const QString &text);
    void render(const QVector<ChangelogEntry> &entries);
    void clearList();

    QVBoxLayout *m_list = nullptr;
    QWidget *m_holder = nullptr;
    QLabel *m_status = nullptr;
    bool m_loaded = false;
};
