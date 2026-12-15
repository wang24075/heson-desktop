#pragma once

/**
 * 倒数日 / 正数日（与网页 /countdown.html 一致）：
 * 列表、新增、编辑、固定到首页（最多 3 个）、删除，全部对接 /api/countdown/*。
 */

#include "core/Models.h"

#include <QJsonObject>
#include <QPair>
#include <QWidget>

class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class QTimer;
class QVBoxLayout;

class CountdownPage : public QWidget
{
    Q_OBJECT
public:
    explicit CountdownPage(QWidget *parent = nullptr);

    void refresh();

signals:
    void loginRequested();
    void notifyRequested(const QString &message, bool error);

protected:
    void showEvent(QShowEvent *event) override;

private:
    void buildUi();
    void buildForm(QWidget *parent);
    void openEditor(int id);
    void closeEditor();
    void submit();
    QJsonObject payload() const;
    void load();
    void render();
    void pin(int id, bool pinned);
    void remove(int id);

    QStackedWidget *m_stack = nullptr;
    QWidget *m_content = nullptr;

    QLabel *m_formTitle = nullptr;
    QLineEdit *m_title = nullptr;
    QLineEdit *m_remark = nullptr;
    QDateEdit *m_date = nullptr;
    QComboBox *m_type = nullptr;
    QComboBox *m_font = nullptr;
    QComboBox *m_repeat = nullptr;
    QWidget *m_form = nullptr;

    QVBoxLayout *m_listLayout = nullptr;
    QLabel *m_empty = nullptr;
    QLabel *m_hint = nullptr;

    QVector<CountdownItem> m_items;
    QVector<QPair<QLabel *, CountdownItem>> m_live;
    QTimer *m_tick = nullptr;
    int m_editingId = 0;
    bool m_loading = false;
    bool m_loaded = false;
};
