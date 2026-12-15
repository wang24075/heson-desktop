#pragma once

/**
 * 登录 / 注册弹窗（对齐网页 /login 的玻璃卡片风格）。
 */

#include <QDialog>
#include <QPoint>

class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;

class LoginDialog : public QDialog
{
    Q_OBJECT
public:
    explicit LoginDialog(QWidget *parent = nullptr);

signals:
    void loggedIn();

protected:
    void showEvent(QShowEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    void setMode(bool registerMode);
    void submit();
    void setBusy(bool busy);
    void showError(const QString &message);

    bool m_registerMode = false;
    QLabel *m_title = nullptr;
    QLabel *m_subtitle = nullptr;
    QLabel *m_accountLabel = nullptr;
    QLabel *m_passwordLabel = nullptr;
    QLabel *m_confirmLabel = nullptr;
    QLabel *m_error = nullptr;
    QLineEdit *m_account = nullptr;
    QLineEdit *m_password = nullptr;
    QLineEdit *m_confirm = nullptr;
    QPushButton *m_submit = nullptr;
    QPushButton *m_switch = nullptr;
    QPoint m_dragOffset;
    bool m_dragging = false;
};
