#include "pages/ProfilePage.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/AppSettings.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QDateTime>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

ProfilePage::ProfilePage(QWidget *parent)
    : QWidget(parent)
{
    buildUi();

    connect(&ApiService::instance(), &ApiService::sessionChanged, this, &ProfilePage::refresh);
    connect(&ApiService::instance(), &ApiService::userUpdated, this, [this](const User &user) {
        if (user.isValid()) setUser(user);
    });
}

void ProfilePage::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto *page = new Ui::PageContainer(true, 620, 980, this);
    rootLayout->addWidget(page);

    auto *content = page->contentWidget();
    auto *layout = page->contentLayout();
    layout->setContentsMargins(0, 24, 0, 30);
    layout->setSpacing(14);

    layout->addWidget(Ui::label(QStringLiteral("HESON / PROFILE"), QStringLiteral("pageOverline"), content));
    layout->addWidget(Ui::label(QStringLiteral("个人信息"), QStringLiteral("pageTitle"), content));
    layout->addSpacing(6);

    // ---------------- 未登录 ----------------
    m_guestCard = Ui::card(content);
    auto *guestLayout = new QVBoxLayout(m_guestCard);
    guestLayout->setContentsMargins(40, 44, 40, 44);
    guestLayout->setSpacing(10);

    auto *guestIcon = new QLabel(m_guestCard);
    guestIcon->setPixmap(Icons::get(QStringLiteral("user"), Config::Color::brand(), 40).pixmap(40, 40));
    guestIcon->setAlignment(Qt::AlignCenter);
    guestIcon->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    guestLayout->addWidget(guestIcon, 0, Qt::AlignHCenter);

    auto *guestTitle = Ui::label(QStringLiteral("还没有登录"), QStringLiteral("sectionTitle"), m_guestCard);
    guestTitle->setAlignment(Qt::AlignCenter);
    guestLayout->addWidget(guestTitle);

    auto *guestSubtitle = Ui::label(QStringLiteral("登录后可查看并管理你的账号资料"),
                                    QStringLiteral("muted"), m_guestCard);
    guestSubtitle->setAlignment(Qt::AlignCenter);
    guestLayout->addWidget(guestSubtitle);

    m_loginButton = Ui::button(QStringLiteral("登录"), QStringLiteral("brandBtn"), QString(), QColor(),
                               m_guestCard);
    m_loginButton->setMinimumWidth(120);
    guestLayout->addSpacing(8);
    guestLayout->addWidget(m_loginButton, 0, Qt::AlignHCenter);
    connect(m_loginButton, &QPushButton::clicked, this, [this]() { emit loginRequested(); });

    layout->addWidget(m_guestCard);

    // ---------------- 已登录 ----------------
    m_content = new QWidget(content);
    auto *contentLayout = new QVBoxLayout(m_content);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->setSpacing(20);

    auto *columns = new QHBoxLayout();
    columns->setSpacing(20);

    // 左：头像卡
    auto *identityCard = Ui::card(m_content);
    identityCard->setFixedWidth(300);
    auto *identityLayout = new QVBoxLayout(identityCard);
    identityLayout->setContentsMargins(24, 30, 24, 26);
    identityLayout->setSpacing(8);

    m_avatar = new Ui::AvatarView(88, identityCard);
    identityLayout->addWidget(m_avatar, 0, Qt::AlignHCenter);

    m_name = Ui::label(QString(), QStringLiteral("profileName"), identityCard);
    m_name->setAlignment(Qt::AlignCenter);
    identityLayout->addWidget(m_name);

    auto *roleRow = new QHBoxLayout();
    roleRow->addStretch(1);
    m_role = Ui::label(QString(), QStringLiteral("roleBadge"), identityCard);
    roleRow->addWidget(m_role);
    roleRow->addStretch(1);
    identityLayout->addLayout(roleRow);
    identityLayout->addSpacing(8);

    m_signature = Ui::label(QString(), QStringLiteral("signatureText"), identityCard);
    m_signature->setAlignment(Qt::AlignCenter);
    m_signature->setWordWrap(true);
    identityLayout->addWidget(m_signature);
    identityLayout->addStretch(1);

    columns->addWidget(identityCard);

    // 右：资料卡
    auto *detailCard = Ui::card(m_content);
    auto *detailLayout = new QVBoxLayout(detailCard);
    detailLayout->setContentsMargins(26, 24, 26, 22);
    detailLayout->setSpacing(0);

    auto *grid = new QGridLayout();
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(14);
    grid->setColumnStretch(1, 1);

    auto addRow = [this, detailCard, grid](int row, const QString &key, QLabel *&value) {
        auto *keyLabel = Ui::label(key, QStringLiteral("infoKey"), detailCard);
        value = Ui::label(QStringLiteral("—"), QStringLiteral("infoValue"), detailCard);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        value->setWordWrap(true);
        grid->addWidget(keyLabel, row, 0, Qt::AlignTop);
        grid->addWidget(value, row, 1);
    };

    addRow(0, QStringLiteral("用户 ID"), m_idValue);
    addRow(1, QStringLiteral("用户名"), m_usernameValue);
    addRow(2, QStringLiteral("手机号"), m_phoneValue);
    addRow(3, QStringLiteral("邮箱"), m_emailValue);
    addRow(4, QStringLiteral("注册时间"), m_createdValue);

    detailLayout->addLayout(grid);
    detailLayout->addSpacing(18);

    auto *divider = new QFrame(detailCard);
    divider->setObjectName(QStringLiteral("cardDivider"));
    divider->setFixedHeight(1);
    divider->setAttribute(Qt::WA_StyledBackground, true);
    detailLayout->addWidget(divider);
    detailLayout->addSpacing(16);

    detailLayout->addWidget(Ui::label(QStringLiteral("个性签名"), QStringLiteral("toolLabel"), detailCard));
    auto *signatureRow = new QHBoxLayout();
    signatureRow->setSpacing(10);
    m_signatureEdit = new QLineEdit(detailCard);
    m_signatureEdit->setObjectName(QStringLiteral("field"));
    m_signatureEdit->setPlaceholderText(QStringLiteral("留空则不展示"));
    m_signatureEdit->setMaxLength(100);
    m_signatureEdit->setMinimumHeight(38);
    signatureRow->addWidget(m_signatureEdit, 1);
    auto *saveButton = Ui::button(QStringLiteral("保存"), QStringLiteral("glassBtn"), QString(), QColor(),
                                  detailCard);
    signatureRow->addWidget(saveButton);
    detailLayout->addLayout(signatureRow);
    connect(saveButton, &QPushButton::clicked, this, &ProfilePage::saveSignature);
    connect(m_signatureEdit, &QLineEdit::returnPressed, this, &ProfilePage::saveSignature);

    m_hint = Ui::label(QString(), QStringLiteral("toolError"), detailCard);
    m_hint->setMinimumHeight(16);
    detailLayout->addWidget(m_hint);
    detailLayout->addSpacing(10);

    auto *actions = new QHBoxLayout();
    actions->setSpacing(10);
    auto *editButton = Ui::button(QStringLiteral("编辑资料"), QStringLiteral("glassBtn"),
                                  QStringLiteral("edit"), Config::Color::text(), detailCard);
    auto *passwordButton = Ui::button(QStringLiteral("修改密码"), QStringLiteral("glassBtn"),
                                      QStringLiteral("key"), Config::Color::text(), detailCard);
    auto *deleteButton = Ui::button(QStringLiteral("注销账号"), QStringLiteral("glassBtn"),
                                    QStringLiteral("close"), Config::Color::danger(), detailCard);
    auto *logoutButton = Ui::button(QStringLiteral("退出登录"), QStringLiteral("glassBtn"),
                                    QStringLiteral("logout"), Config::Color::text(), detailCard);
    actions->addWidget(editButton);
    actions->addWidget(passwordButton);
    actions->addStretch(1);
    actions->addWidget(deleteButton);
    actions->addWidget(logoutButton);
    detailLayout->addLayout(actions);

    connect(editButton, &QPushButton::clicked, this, &ProfilePage::editProfile);
    connect(passwordButton, &QPushButton::clicked, this, &ProfilePage::editPassword);
    connect(deleteButton, &QPushButton::clicked, this, &ProfilePage::deleteAccount);
    connect(logoutButton, &QPushButton::clicked, this, &ProfilePage::logout);

    columns->addWidget(detailCard, 1);
    contentLayout->addLayout(columns);
    layout->addWidget(m_content);

    m_content->hide();
    refresh();
}

void ProfilePage::refresh()
{
    const bool loggedIn = ApiService::instance().isLoggedIn();
    m_guestCard->setVisible(!loggedIn);
    m_content->setVisible(loggedIn);
    m_hint->clear();

    if (!loggedIn) {
        setUser(User{});
        return;
    }

    setUser(AppSettings::instance().user());
    QPointer<ProfilePage> self(this);
    ApiService::instance().me([self](const User &user, const QString &error) {
        if (!self) return;
        if (!error.isEmpty()) {
            self->showHint(error, true);
            return;
        }
        if (user.isValid()) self->setUser(user);
    });
}

void ProfilePage::setUser(const User &user)
{
    if (!user.isValid()) {
        m_name->clear();
        m_usernameValue->setText(QStringLiteral("—"));
        return;
    }

    m_avatar->setUser(user);
    m_name->setText(user.username);
    m_role->setText(user.roleLabel());
    m_role->setVisible(true);

    const QString signature = user.signature.trimmed();
    m_signature->setText(signature.isEmpty() ? QStringLiteral("这个人很懒，什么也没留下")
                                             : signature);
    if (!m_signatureEdit->hasFocus()) m_signatureEdit->setText(signature);

    m_idValue->setText(QString::number(user.id));
    m_usernameValue->setText(user.username);
    m_phoneValue->setText(user.phone.isEmpty() ? QStringLiteral("未填写") : user.phone);
    m_emailValue->setText(user.email.isEmpty() ? QStringLiteral("未填写") : user.email);
    m_createdValue->setText(user.createdAt > 0
                                ? QDateTime::fromMSecsSinceEpoch(user.createdAt)
                                      .toString(QStringLiteral("yyyy-MM-dd"))
                                : QStringLiteral("—"));
}

void ProfilePage::showHint(const QString &message, bool error)
{
    m_hint->setText(message);
    m_hint->setProperty("error", error);
    m_hint->style()->unpolish(m_hint);
    m_hint->style()->polish(m_hint);
}

void ProfilePage::saveSignature()
{
    const QString text = m_signatureEdit->text().trimmed();
    if (text.size() > 100) {
        showHint(QStringLiteral("个性签名不能超过 100 个字符"), true);
        return;
    }

    QPointer<ProfilePage> self(this);
    ApiService::instance().updateSignature(text, [self](const User &user, const QString &error) {
        if (!self) return;
        if (!error.isEmpty()) {
            self->showHint(error, true);
            return;
        }
        self->setUser(user);
        self->showHint(QStringLiteral("个性签名已更新"));
    });
}

void ProfilePage::editUsername()
{
    Ui::CardDialog dialog(QStringLiteral("修改用户名"), this);
    auto *input = dialog.addInput(QStringLiteral("新用户名"), QStringLiteral("输入新的用户名"));
    input->setText(AppSettings::instance().user().username);
    dialog.setSubmitText(QStringLiteral("保存"));

    QPointer<Ui::CardDialog> guard(&dialog);
    QPointer<QLineEdit> inputGuard(input);
    dialog.onSubmit([guard, inputGuard]() {
        if (!guard || !inputGuard) return;
        const QString name = inputGuard->text().trimmed();
        if (name.isEmpty()) {
            guard->showError(QStringLiteral("请输入用户名"));
            return;
        }
        guard->setBusy(true);
        ApiService::instance().updateUsername(name, [guard](const User &, const QString &error) {
            if (!guard) return;
            if (!error.isEmpty()) {
                guard->setBusy(false);
                guard->showError(error);
                return;
            }
            guard->accept();
        });
    });

    if (dialog.exec() == QDialog::Accepted) {
        setUser(AppSettings::instance().user());
        showHint(QStringLiteral("用户名已更新"));
        emit notifyRequested(QStringLiteral("用户名已更新"), false);
    }
}

void ProfilePage::editProfile()
{
    Ui::CardDialog dialog(QStringLiteral("编辑资料"), this);
    auto *nameInput = dialog.addInput(QStringLiteral("用户名"), QStringLiteral("2 - 20 位"));
    auto *phoneInput = dialog.addInput(QStringLiteral("手机号"), QStringLiteral("选填"));
    auto *emailInput = dialog.addInput(QStringLiteral("邮箱"), QStringLiteral("选填"));
    dialog.setSubmitText(QStringLiteral("保存并同步"));

    const User current = AppSettings::instance().user();
    nameInput->setText(current.username);
    phoneInput->setText(current.phone);
    emailInput->setText(current.email);

    QPointer<Ui::CardDialog> guard(&dialog);
    QPointer<QLineEdit> nameGuard(nameInput);
    QPointer<QLineEdit> phoneGuard(phoneInput);
    QPointer<QLineEdit> emailGuard(emailInput);

    dialog.onSubmit([guard, nameGuard, phoneGuard, emailGuard, current]() {
        if (!guard || !nameGuard || !phoneGuard || !emailGuard) return;

        const QString name = nameGuard->text().trimmed();
        const QString phone = phoneGuard->text().trimmed();
        const QString email = emailGuard->text().trimmed();
        if (name.isEmpty()) {
            guard->showError(QStringLiteral("请输入用户名"));
            return;
        }
        if (phone.size() > 64 || email.size() > 64) {
            guard->showError(QStringLiteral("手机号 / 邮箱过长"));
            return;
        }

        guard->setBusy(true);
        auto saveContact = [guard, phone, email]() {
            if (!guard) return;
            ApiService::instance().updateProfile(
                phone, email, [guard](const User &, const QString &error) {
                    if (!guard) return;
                    if (!error.isEmpty()) {
                        guard->setBusy(false);
                        guard->showError(error);
                        return;
                    }
                    guard->accept();
                });
        };

        if (name != current.username) {
            ApiService::instance().updateUsername(
                name, [guard, saveContact](const User &, const QString &error) {
                    if (!guard) return;
                    if (!error.isEmpty()) {
                        guard->setBusy(false);
                        guard->showError(error);
                        return;
                    }
                    saveContact();
                });
        } else {
            saveContact();
        }
    });

    if (dialog.exec() == QDialog::Accepted) {
        setUser(AppSettings::instance().user());
        showHint(QStringLiteral("资料已更新并同步到服务器"));
        emit notifyRequested(QStringLiteral("资料已同步"), false);
    }
}

void ProfilePage::deleteAccount()
{
    Ui::CardDialog dialog(QStringLiteral("注销账号"), this);
    auto *passwordInput = dialog.addInput(QStringLiteral("登录密码"),
                                           QStringLiteral("输入密码确认注销"), true);
    dialog.setSubmitText(QStringLiteral("确认注销"));

    QPointer<Ui::CardDialog> guard(&dialog);
    QPointer<QLineEdit> passwordGuard(passwordInput);
    dialog.onSubmit([guard, passwordGuard]() {
        if (!guard || !passwordGuard) return;
        if (passwordGuard->text().isEmpty()) {
            guard->showError(QStringLiteral("请输入登录密码"));
            return;
        }
        guard->setBusy(true);
        ApiService::instance().cancelAccount(
            passwordGuard->text(), [guard](const QString &error) {
                if (!guard) return;
                if (!error.isEmpty()) {
                    guard->setBusy(false);
                    guard->showError(error);
                    return;
                }
                guard->accept();
            });
    });

    if (dialog.exec() == QDialog::Accepted) {
        refresh();
        emit notifyRequested(QStringLiteral("账号已注销"), false);
    }
}

void ProfilePage::editPassword()
{
    Ui::CardDialog dialog(QStringLiteral("修改密码"), this);
    auto *oldInput = dialog.addInput(QStringLiteral("原密码"), QStringLiteral("输入当前密码"), true);
    auto *newInput = dialog.addInput(QStringLiteral("新密码"), QStringLiteral("6 - 128 位"), true);
    auto *confirmInput = dialog.addInput(QStringLiteral("确认新密码"), QStringLiteral("再次输入新密码"), true);
    dialog.setSubmitText(QStringLiteral("保存"));

    QPointer<Ui::CardDialog> guard(&dialog);
    QPointer<QLineEdit> oldGuard(oldInput);
    QPointer<QLineEdit> newGuard(newInput);
    QPointer<QLineEdit> confirmGuard(confirmInput);

    dialog.onSubmit([guard, oldGuard, newGuard, confirmGuard]() {
        if (!guard || !oldGuard || !newGuard || !confirmGuard) return;

        if (oldGuard->text().isEmpty()) {
            guard->showError(QStringLiteral("请输入原密码"));
            return;
        }
        if (newGuard->text().size() < 6) {
            guard->showError(QStringLiteral("新密码至少 6 位"));
            return;
        }
        if (newGuard->text() != confirmGuard->text()) {
            guard->showError(QStringLiteral("两次输入的新密码不一致"));
            return;
        }

        guard->setBusy(true);
        ApiService::instance().updatePassword(
            oldGuard->text(), newGuard->text(), [guard](const QString &error) {
                if (!guard) return;
                if (!error.isEmpty()) {
                    guard->setBusy(false);
                    guard->showError(error);
                    return;
                }
                guard->accept();
            });
    });

    if (dialog.exec() == QDialog::Accepted) {
        emit notifyRequested(QStringLiteral("密码已修改，请重新登录"), false);
        refresh();
    }
}

void ProfilePage::logout()
{
    ApiService::instance().logout();
    refresh();
    emit notifyRequested(QStringLiteral("已退出登录"), false);
}
