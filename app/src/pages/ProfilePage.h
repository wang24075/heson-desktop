#pragma once

/**
 * 个人信息页：账号资料展示、编辑资料（用户名 / 手机号 / 邮箱 / 签名）、
 * 修改密码、退出登录、注销账号。注册时间只读，不允许编辑。
 */

#include "core/Models.h"

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;

namespace Ui {
class AvatarView;
}

class ProfilePage : public QWidget
{
    Q_OBJECT
public:
    explicit ProfilePage(QWidget *parent = nullptr);

    void refresh();

signals:
    void loginRequested();
    void notifyRequested(const QString &message, bool error);

private:
    void buildUi();
    void setUser(const User &user);
    void showHint(const QString &message, bool error = false);
    void editUsername();
    void editProfile();
    void editPassword();
    void saveSignature();
    void deleteAccount();
    void logout();

    QWidget *m_guestCard = nullptr;
    QWidget *m_content = nullptr;
    Ui::AvatarView *m_avatar = nullptr;
    QLabel *m_name = nullptr;
    QLabel *m_role = nullptr;
    QLabel *m_signature = nullptr;
    QLineEdit *m_signatureEdit = nullptr;
    QLabel *m_idValue = nullptr;
    QLabel *m_usernameValue = nullptr;
    QLabel *m_phoneValue = nullptr;
    QLabel *m_emailValue = nullptr;
    QLabel *m_createdValue = nullptr;
    QLabel *m_hint = nullptr;
    QPushButton *m_loginButton = nullptr;
};
