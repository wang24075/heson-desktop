#include "ui/LoginDialog.h"

#include "config.h"
#include "core/ApiService.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QVBoxLayout>

LoginDialog::LoginDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground, true);
    setModal(true);
    setMinimumWidth(410);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(18, 18, 18, 18);

    auto *card = new QFrame(this);
    card->setObjectName(QStringLiteral("dialogCard"));
    card->setAttribute(Qt::WA_StyledBackground, true);
    outer->addWidget(card);

    auto *layout = new QVBoxLayout(card);
    layout->setContentsMargins(26, 22, 26, 24);
    layout->setSpacing(9);

    auto *header = new QHBoxLayout();
    header->addStretch(1);
    auto *closeButton = Ui::iconButton(QStringLiteral("close"), QStringLiteral("ghostIconBtn"), 16, card);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    header->addWidget(closeButton);
    layout->addLayout(header);

    auto *logo = new QLabel(card);
    logo->setPixmap(Icons::appIcon(52).pixmap(52, 52));
    logo->setAlignment(Qt::AlignCenter);
    logo->setAttribute(Qt::WA_TransparentForMouseEvents, true);
    layout->addWidget(logo);

    m_title = Ui::label(QStringLiteral("欢迎回来"), QStringLiteral("dialogTitle"), card);
    m_title->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_title);

    m_subtitle = Ui::label(QStringLiteral("登录后同步壁纸、主题与好友消息"),
                           QStringLiteral("smallMuted"), card);
    m_subtitle->setAlignment(Qt::AlignCenter);
    layout->addWidget(m_subtitle);
    layout->addSpacing(8);

    m_accountLabel = Ui::label(QStringLiteral("用户名 / 手机号 / 邮箱"), QStringLiteral("fieldLabel"), card);
    layout->addWidget(m_accountLabel);
    m_account = new QLineEdit(card);
    m_account->setObjectName(QStringLiteral("field"));
    m_account->setPlaceholderText(QStringLiteral("输入登录账号"));
    m_account->setMinimumHeight(38);
    layout->addWidget(m_account);

    m_passwordLabel = Ui::label(QStringLiteral("密码"), QStringLiteral("fieldLabel"), card);
    layout->addWidget(m_passwordLabel);
    m_password = new QLineEdit(card);
    m_password->setObjectName(QStringLiteral("field"));
    m_password->setPlaceholderText(QStringLiteral("输入密码"));
    m_password->setEchoMode(QLineEdit::Password);
    m_password->setMinimumHeight(38);
    layout->addWidget(m_password);

    m_confirmLabel = Ui::label(QStringLiteral("确认密码"), QStringLiteral("fieldLabel"), card);
    layout->addWidget(m_confirmLabel);
    m_confirm = new QLineEdit(card);
    m_confirm->setObjectName(QStringLiteral("field"));
    m_confirm->setPlaceholderText(QStringLiteral("再次输入密码"));
    m_confirm->setEchoMode(QLineEdit::Password);
    m_confirm->setMinimumHeight(38);
    layout->addWidget(m_confirm);

    m_error = new QLabel(card);
    m_error->setObjectName(QStringLiteral("errorLabel"));
    m_error->setWordWrap(true);
    m_error->hide();
    layout->addWidget(m_error);

    layout->addSpacing(4);

    m_submit = Ui::button(QStringLiteral("登录"), QStringLiteral("brandBtn"), QString(), QColor(), card);
    m_submit->setMinimumHeight(40);
    layout->addWidget(m_submit);

    m_switch = new QPushButton(card);
    m_switch->setObjectName(QStringLiteral("linkBtn"));
    m_switch->setCursor(Qt::PointingHandCursor);
    layout->addWidget(m_switch, 0, Qt::AlignHCenter);

    connect(m_submit, &QPushButton::clicked, this, &LoginDialog::submit);
    connect(m_switch, &QPushButton::clicked, this, [this]() { setMode(!m_registerMode); });
    connect(m_password, &QLineEdit::returnPressed, this, &LoginDialog::submit);
    connect(m_confirm, &QLineEdit::returnPressed, this, &LoginDialog::submit);
    connect(m_account, &QLineEdit::returnPressed, this, &LoginDialog::submit);

    setMode(false);
}

void LoginDialog::setMode(bool registerMode)
{
    m_registerMode = registerMode;

    m_title->setText(registerMode ? QStringLiteral("创建账号") : QStringLiteral("欢迎回来"));
    m_subtitle->setText(registerMode ? QStringLiteral("注册后可同步个人配置与消息")
                                     : QStringLiteral("登录后同步壁纸、主题与好友消息"));
    m_accountLabel->setText(registerMode ? QStringLiteral("用户名") : QStringLiteral("用户名 / 手机号 / 邮箱"));
    m_account->setPlaceholderText(registerMode ? QStringLiteral("设置用户名") : QStringLiteral("输入登录账号"));
    m_submit->setText(registerMode ? QStringLiteral("注册并登录") : QStringLiteral("登录"));
    m_switch->setText(registerMode ? QStringLiteral("已有账号？去登录") : QStringLiteral("还没有账号？去注册"));

    m_confirmLabel->setVisible(registerMode);
    m_confirm->setVisible(registerMode);
    m_confirm->clear();
    m_error->hide();

    if (registerMode) m_account->setFocus();
    else m_account->setFocus();
    adjustSize();
}

void LoginDialog::showError(const QString &message)
{
    m_error->setText(message);
    m_error->setVisible(!message.isEmpty());
}

void LoginDialog::setBusy(bool busy)
{
    m_submit->setEnabled(!busy);
    m_submit->setText(busy ? QStringLiteral("请稍候…")
                            : (m_registerMode ? QStringLiteral("注册并登录") : QStringLiteral("登录")));
    if (busy) m_error->hide();
}

void LoginDialog::submit()
{
    const QString account = m_account->text().trimmed();
    const QString password = m_password->text();
    if (account.isEmpty()) {
        showError(QStringLiteral("请输入账号"));
        return;
    }
    if (password.isEmpty()) {
        showError(QStringLiteral("请输入密码"));
        return;
    }

    if (m_registerMode) {
        if (password.size() < 6) {
            showError(QStringLiteral("密码至少 6 位"));
            return;
        }
        if (password != m_confirm->text()) {
            showError(QStringLiteral("两次输入的密码不一致"));
            return;
        }
    }

    setBusy(true);

    auto handle = [this](const QString &, const User &, const QString &error) {
        if (!error.isEmpty()) {
            setBusy(false);
            showError(error);
            return;
        }
        accept();
        emit loggedIn();
    };

    if (m_registerMode) ApiService::instance().registerAccount(account, password, handle);
    else ApiService::instance().login(account, password, handle);
}

void LoginDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    adjustSize();
    QWidget *anchor = parentWidget() ? parentWidget()->window() : nullptr;
    if (anchor) move(anchor->frameGeometry().center() - QPoint(width() / 2, height() / 2));
    else if (QScreen *s = screen()) move(s->availableGeometry().center() - QPoint(width() / 2, height() / 2));
}

void LoginDialog::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_dragging = true;
        m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();
        return;
    }
    QDialog::mousePressEvent(event);
}

void LoginDialog::mouseMoveEvent(QMouseEvent *event)
{
    if (m_dragging && event->buttons().testFlag(Qt::LeftButton)) {
        move(event->globalPosition().toPoint() - m_dragOffset);
        event->accept();
        return;
    }
    QDialog::mouseMoveEvent(event);
}

void LoginDialog::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    QDialog::mouseReleaseEvent(event);
}
