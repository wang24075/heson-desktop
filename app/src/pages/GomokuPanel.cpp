#include "pages/GomokuPanel.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/AppSettings.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QComboBox>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QRadialGradient>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

namespace {

constexpr int kBoardSize = 15;

struct BoardTheme
{
    QColor background;
    QColor line;
};

const BoardTheme kThemes[] = {
    {QColor(0xDC, 0xB8, 0x87), QColor(78, 50, 20, 140)},   // 木纹
    {QColor(0x1B, 0x1F, 0x26), QColor(255, 255, 255, 51)}, // 墨黑
    {QColor(0xE6, 0xE6, 0xD6), QColor(40, 72, 46, 115)},   // 竹青
    {QColor(0x16, 0x32, 0x4A), QColor(255, 255, 255, 46)}, // 深海
    {QColor(0xF0, 0xDC, 0xD8), QColor(120, 55, 50, 115)},  // 樱粉
};

} // namespace

/** 15×15 棋盘：线与棋子都落在交叉点上（与网页 .gm-board 一致） */
class GomokuBoard : public QWidget
{
public:
    explicit GomokuBoard(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMinimumSize(320, 320);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }

    void setMoves(const QVector<QPoint> &moves)
    {
        m_moves = moves;
        update();
    }

    void setTheme(int theme)
    {
        m_theme = qBound(0, theme, 4);
        update();
    }

    std::function<void(int, int)> cellClicked;

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const qreal side = qMin(width(), height()) - 12;
        if (side <= 0) return;
        const QRectF board((width() - side) / 2.0, (height() - side) / 2.0, side, side);
        const BoardTheme &theme = kThemes[m_theme];

        QPainterPath path;
        path.addRoundedRect(board, 16, 16);
        painter.fillPath(path, theme.background);
        painter.setPen(QPen(QColor(255, 255, 255, 40), 1));
        painter.drawPath(path);

        const qreal cell = side / kBoardSize;
        const qreal margin = side / (kBoardSize * 2.0);

        painter.setPen(QPen(theme.line, 1));
        for (int i = 0; i < kBoardSize; ++i) {
            const qreal offset = margin + i * cell;
            painter.drawLine(QPointF(board.left() + margin, board.top() + offset),
                             QPointF(board.right() - margin, board.top() + offset));
            painter.drawLine(QPointF(board.left() + offset, board.top() + margin),
                             QPointF(board.left() + offset, board.bottom() - margin));
        }

        const qreal radius = cell * 0.37;
        for (int i = 0; i < m_moves.size(); ++i) {
            const QPoint move = m_moves.at(i);
            if (move.x() < 0 || move.y() < 0 || move.x() >= kBoardSize || move.y() >= kBoardSize)
                continue;
            const QPointF center(board.left() + margin + move.x() * cell,
                                 board.top() + margin + move.y() * cell);

            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0, 0, 0, 60));
            painter.drawEllipse(center + QPointF(0, 1.5), radius, radius);

            if (i % 2 == 0) {
                QRadialGradient gradient(center + QPointF(-radius * 0.3, -radius * 0.35), radius * 1.5);
                gradient.setColorAt(0.0, QColor(0x4A, 0x52, 0x5C));
                gradient.setColorAt(1.0, QColor(0x14, 0x17, 0x1B));
                painter.setBrush(gradient);
            } else {
                QRadialGradient gradient(center + QPointF(-radius * 0.3, -radius * 0.35), radius * 1.5);
                gradient.setColorAt(0.0, QColor(0xFF, 0xFF, 0xFF));
                gradient.setColorAt(1.0, QColor(0xCF, 0xD6, 0xDD));
                painter.setBrush(gradient);
            }
            painter.drawEllipse(center, radius, radius);

            if (i == m_moves.size() - 1) {
                painter.setBrush(Qt::NoBrush);
                painter.setPen(QPen(Config::Color::brand(), 2));
                painter.drawEllipse(center, radius + 1.5, radius + 1.5);
            }
        }
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton || !cellClicked) return;

        const qreal side = qMin(width(), height()) - 12;
        if (side <= 0) return;
        const QRectF board((width() - side) / 2.0, (height() - side) / 2.0, side, side);
        if (!board.contains(event->position())) return;

        const qreal cell = side / kBoardSize;
        const qreal margin = side / (kBoardSize * 2.0);
        const int x = qRound((event->position().x() - board.left() - margin) / cell);
        const int y = qRound((event->position().y() - board.top() - margin) / cell);
        if (x < 0 || y < 0 || x >= kBoardSize || y >= kBoardSize) return;
        cellClicked(x, y);
    }

private:
    QVector<QPoint> m_moves;
    int m_theme = 0;
};

GomokuPanel::GomokuPanel(QWidget *parent)
    : QWidget(parent)
{
    buildUi();

    m_roomTimer = new QTimer(this);
    m_roomTimer->setInterval(1500);
    connect(m_roomTimer, &QTimer::timeout, this, &GomokuPanel::loadRoom);

    m_lobbyTimer = new QTimer(this);
    m_lobbyTimer->setInterval(5000);
    connect(m_lobbyTimer, &QTimer::timeout, this, [this]() { loadLobby(true); });

    m_waitTimer = new QTimer(this);
    m_waitTimer->setInterval(1000);
    connect(m_waitTimer, &QTimer::timeout, this, [this]() {
        if (m_waitStarted <= 0) return;
        const qint64 sec = qMax<qint64>(0, (QDateTime::currentMSecsSinceEpoch() - m_waitStarted) / 1000);
        if (sec < 60)
            m_waitTime->setText(QStringLiteral("已邀请 %1 秒").arg(sec));
        else
            m_waitTime->setText(QStringLiteral("已邀请 %1 分 %2 秒").arg(sec / 60).arg(sec % 60));
    });
}

void GomokuPanel::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(buildLogin());
    m_stack->addWidget(buildLobby());
    m_stack->addWidget(buildWaiting());
    m_stack->addWidget(buildRoom());
    outer->addWidget(m_stack);
}

QWidget *GomokuPanel::buildLogin()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 20, 0, 20);
    layout->addStretch(1);

    auto *card = Ui::card(page);
    card->setMaximumWidth(560);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(26, 24, 26, 24);
    cardLayout->setSpacing(10);

    cardLayout->addWidget(Ui::label(QStringLiteral("请先登录"), QStringLiteral("cardTitle"), card));
    cardLayout->addWidget(Ui::label(QStringLiteral("五子棋联机对战、邀请通知与胜率榜需要登录后使用。"),
                                    QStringLiteral("muted"), card));

    auto *loginButton = Ui::button(QStringLiteral("去登录"), QStringLiteral("brandBtn"),
                                   QStringLiteral("user"), Config::Color::onBrand(), card);
    loginButton->setMinimumHeight(34);
    connect(loginButton, &QPushButton::clicked, this, &GomokuPanel::loginRequested);
    cardLayout->addSpacing(4);
    cardLayout->addWidget(loginButton);

    layout->addWidget(card, 0, Qt::AlignHCenter);
    layout->addStretch(1);
    return page;
}

QWidget *GomokuPanel::buildLobby()
{
    auto *page = new QWidget;
    auto *row = new QHBoxLayout(page);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(16);

    // ---------------- 在线用户 ----------------
    auto *onlineCard = Ui::card(page);
    auto *onlineLayout = new QVBoxLayout(onlineCard);
    onlineLayout->setContentsMargins(20, 18, 20, 16);
    onlineLayout->setSpacing(10);

    auto *header = new QHBoxLayout();
    header->setSpacing(8);
    header->addWidget(Ui::label(QStringLiteral("在线用户"), QStringLiteral("cardTitle"), onlineCard));
    header->addStretch(1);
    m_refreshOnline = Ui::button(QStringLiteral("刷新"), QStringLiteral("glassBtn"),
                                 QStringLiteral("refresh"), Config::Color::text(), onlineCard);
    m_refreshOnline->setFixedHeight(28);
    header->addWidget(m_refreshOnline);
    onlineLayout->addLayout(header);

    m_noticeBox = new QFrame(onlineCard);
    m_noticeBox->setObjectName(QStringLiteral("noticeBox"));
    m_noticeBox->setAttribute(Qt::WA_StyledBackground, true);
    m_noticeBox->hide();
    auto *noticeLayout = new QHBoxLayout(m_noticeBox);
    noticeLayout->setContentsMargins(12, 8, 10, 8);
    noticeLayout->setSpacing(8);
    m_noticeText = Ui::label(QString(), QStringLiteral("noticeText"), m_noticeBox);
    m_noticeText->setWordWrap(true);
    noticeLayout->addWidget(m_noticeText, 1);
    m_noticeAccept = Ui::button(QStringLiteral("接受"), QStringLiteral("brandBtn"), QString(),
                                Config::Color::onBrand(), m_noticeBox);
    m_noticeAccept->setFixedHeight(26);
    m_noticeReject = Ui::button(QStringLiteral("拒绝"), QStringLiteral("glassBtn"), QString(),
                                Config::Color::text(), m_noticeBox);
    m_noticeReject->setFixedHeight(26);
    noticeLayout->addWidget(m_noticeAccept);
    noticeLayout->addWidget(m_noticeReject);
    onlineLayout->addWidget(m_noticeBox);

    m_onlineHint = Ui::label(QStringLiteral("加载中…"), QStringLiteral("muted"), onlineCard);
    m_onlineHint->setAlignment(Qt::AlignCenter);
    m_onlineHint->setMinimumHeight(48);
    onlineLayout->addWidget(m_onlineHint);

    auto *scroll = new QScrollArea(onlineCard);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setMaximumHeight(330);
    auto *listWidget = new QWidget;
    m_onlineLayout = new QVBoxLayout(listWidget);
    m_onlineLayout->setContentsMargins(0, 0, 0, 0);
    m_onlineLayout->setSpacing(2);
    m_onlineLayout->addStretch(1);
    scroll->setWidget(listWidget);
    onlineLayout->addWidget(scroll, 1);

    onlineLayout->addWidget(Ui::label(QStringLiteral("只能邀请在线用户；邀请 5 分钟内有效，超时自动失效。"),
                                      QStringLiteral("smallMuted"), onlineCard));
    row->addWidget(onlineCard, 1);

    // ---------------- 右侧 ----------------
    auto *side = new QWidget(page);
    side->setFixedWidth(300);
    auto *sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(12);

    auto *myCard = Ui::card(side);
    auto *myLayout = new QVBoxLayout(myCard);
    myLayout->setContentsMargins(18, 16, 18, 16);
    myLayout->setSpacing(8);
    myLayout->addWidget(Ui::label(QStringLiteral("我的对局"), QStringLiteral("cardTitle"), myCard));
    m_lobbyStatus = Ui::label(QStringLiteral("暂无进行中的对局"), QStringLiteral("muted"), myCard);
    m_lobbyStatus->setWordWrap(true);
    myLayout->addWidget(m_lobbyStatus);
    m_backToGame = Ui::button(QStringLiteral("回到对局"), QStringLiteral("brandBtn"), QString(),
                              Config::Color::onBrand(), myCard);
    m_backToGame->setMinimumHeight(32);
    m_backToGame->hide();
    myLayout->addWidget(m_backToGame);
    sideLayout->addWidget(myCard);

    auto *rankCard = Ui::card(side);
    auto *rankLayout = new QVBoxLayout(rankCard);
    rankLayout->setContentsMargins(16, 14, 16, 14);
    rankLayout->setSpacing(6);
    auto *rankHeader = new QHBoxLayout();
    rankHeader->addWidget(Ui::label(QStringLiteral("胜率榜 TOP10"), QStringLiteral("cardTitle"), rankCard));
    rankHeader->addStretch(1);
    rankHeader->addWidget(Ui::label(QStringLiteral("全站可见"), QStringLiteral("smallMuted"), rankCard));
    rankLayout->addLayout(rankHeader);
    m_rankList = new Ui::RankList(rankCard);
    rankLayout->addWidget(m_rankList);
    sideLayout->addWidget(rankCard);

    auto *rulesCard = Ui::card(side);
    auto *rulesLayout = new QVBoxLayout(rulesCard);
    rulesLayout->setContentsMargins(16, 14, 16, 14);
    rulesLayout->setSpacing(4);
    rulesLayout->addWidget(Ui::label(QStringLiteral("规则"), QStringLiteral("cardTitle"), rulesCard));
    for (const QString &text : {QStringLiteral("· 黑方先行，双方轮流落子"),
                                QStringLiteral("· 横、竖、斜任意方向连成五子获胜"),
                                QStringLiteral("· 棋盘下满未分胜负判平局"),
                                QStringLiteral("· 对局中可随时认输或求和")}) {
        auto *line = Ui::label(text, QStringLiteral("smallMuted"), rulesCard);
        line->setWordWrap(true);
        rulesLayout->addWidget(line);
    }
    sideLayout->addWidget(rulesCard);
    sideLayout->addStretch(1);
    row->addWidget(side);
    return page;
}

QWidget *GomokuPanel::buildWaiting()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 16, 0, 16);
    layout->addStretch(1);

    auto *card = Ui::card(page);
    card->setMaximumWidth(560);
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(28, 26, 28, 24);
    cardLayout->setSpacing(10);

    m_waitRoom = Ui::label(QString(), QStringLiteral("pageOverline"), card);
    m_waitRoom->setAlignment(Qt::AlignCenter);
    cardLayout->addWidget(m_waitRoom);

    m_waitName = Ui::label(QString(), QStringLiteral("sectionTitle"), card);
    m_waitName->setAlignment(Qt::AlignCenter);
    m_waitName->setTextFormat(Qt::RichText);
    m_waitName->setWordWrap(true);
    cardLayout->addWidget(m_waitName);

    m_waitTime = Ui::label(QStringLiteral("已邀请 0 秒"), QStringLiteral("muted"), card);
    m_waitTime->setAlignment(Qt::AlignCenter);
    cardLayout->addWidget(m_waitTime);

    m_waitStats = new QWidget(card);
    auto *statsLayout = new QVBoxLayout(m_waitStats);
    statsLayout->setContentsMargins(0, 8, 0, 0);
    statsLayout->setSpacing(10);

    auto *statsTitle = Ui::label(QStringLiteral("历史对战"), QStringLiteral("smallMuted"), m_waitStats);
    statsTitle->setAlignment(Qt::AlignCenter);
    statsLayout->addWidget(statsTitle);

    auto *winsRow = new QHBoxLayout();
    winsRow->setSpacing(18);
    winsRow->addStretch(1);
    auto *myWinBox = new QVBoxLayout();
    myWinBox->setSpacing(2);
    auto *myWinCaption = Ui::label(QStringLiteral("你 胜"), QStringLiteral("smallMuted"), m_waitStats);
    myWinCaption->setAlignment(Qt::AlignCenter);
    myWinBox->addWidget(myWinCaption);
    m_waitMyWins = Ui::label(QStringLiteral("—"), QStringLiteral("gomokuScoreBig"), m_waitStats);
    m_waitMyWins->setAlignment(Qt::AlignCenter);
    myWinBox->addWidget(m_waitMyWins);
    winsRow->addLayout(myWinBox);
    auto *vs = Ui::label(QStringLiteral("VS"), QStringLiteral("gomokuVs"), m_waitStats);
    winsRow->addWidget(vs, 0, Qt::AlignBottom);
    auto *oppWinBox = new QVBoxLayout();
    oppWinBox->setSpacing(2);
    auto *oppWinCaption = Ui::label(QStringLiteral("对方 胜"), QStringLiteral("smallMuted"), m_waitStats);
    oppWinCaption->setAlignment(Qt::AlignCenter);
    oppWinBox->addWidget(oppWinCaption);
    m_waitOppWins = Ui::label(QStringLiteral("—"), QStringLiteral("gomokuScoreBig"), m_waitStats);
    m_waitOppWins->setAlignment(Qt::AlignCenter);
    oppWinBox->addWidget(m_waitOppWins);
    winsRow->addLayout(oppWinBox);
    winsRow->addStretch(1);
    statsLayout->addLayout(winsRow);

    m_waitH2H = Ui::label(QStringLiteral("加载中…"), QStringLiteral("smallMuted"), m_waitStats);
    m_waitH2H->setAlignment(Qt::AlignCenter);
    statsLayout->addWidget(m_waitH2H);

    auto addStatRow = [this, statsLayout](QLabel *&rate, QLabel *&meta, const QString &name) {
        auto *frame = new QFrame(m_waitStats);
        frame->setObjectName(QStringLiteral("statRow"));
        frame->setAttribute(Qt::WA_StyledBackground, true);
        auto *rowLayout = new QHBoxLayout(frame);
        rowLayout->setContentsMargins(10, 7, 10, 7);
        rowLayout->setSpacing(10);
        auto *tag = Ui::label(name, QStringLiteral("smallMuted"), frame);
        tag->setFixedWidth(34);
        rowLayout->addWidget(tag);
        rate = Ui::label(QStringLiteral("—"), QStringLiteral("gomokuRate"), frame);
        rowLayout->addWidget(rate);
        meta = Ui::label(QString(), QStringLiteral("smallMuted"), frame);
        meta->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        rowLayout->addWidget(meta, 1);
        statsLayout->addWidget(frame);
    };
    addStatRow(m_waitMeRate, m_waitMeMeta, QStringLiteral("你"));
    addStatRow(m_waitOppRate, m_waitOppMeta, QStringLiteral("对方"));
    cardLayout->addWidget(m_waitStats);

    m_cancelInvite = Ui::button(QStringLiteral("取消邀请"), QStringLiteral("glassBtn"), QString(),
                                Config::Color::text(), card);
    m_cancelInvite->setMinimumHeight(34);
    cardLayout->addSpacing(6);
    cardLayout->addWidget(m_cancelInvite);
    cardLayout->addSpacing(4);
    auto *waitHint = Ui::label(QStringLiteral("对方接受后自动进入对局，邀请 5 分钟内有效。"),
                               QStringLiteral("smallMuted"), card);
    waitHint->setAlignment(Qt::AlignCenter);
    waitHint->setWordWrap(true);
    cardLayout->addWidget(waitHint);

    layout->addWidget(card, 0, Qt::AlignHCenter);
    layout->addStretch(1);
    return page;
}

QWidget *GomokuPanel::buildRoom()
{
    auto *page = new QWidget;
    auto *row = new QHBoxLayout(page);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(16);

    auto *stage = new QWidget(page);
    auto *stageLayout = new QVBoxLayout(stage);
    stageLayout->setContentsMargins(0, 0, 0, 0);
    stageLayout->setSpacing(10);

    auto *header = Ui::card(stage);
    auto *headerLayout = new QHBoxLayout(header);
    headerLayout->setContentsMargins(16, 10, 14, 10);
    headerLayout->setSpacing(10);
    m_roomCodeLabel = Ui::label(QString(), QStringLiteral("smallMuted"), header);
    headerLayout->addWidget(m_roomCodeLabel);
    headerLayout->addStretch(1);

    m_themeCombo = new QComboBox(header);
    m_themeCombo->setObjectName(QStringLiteral("field"));
    m_themeCombo->addItems({QStringLiteral("木纹"), QStringLiteral("墨黑"), QStringLiteral("竹青"),
                            QStringLiteral("深海"), QStringLiteral("樱粉")});
    m_themeCombo->setCurrentIndex(AppSettings::instance().gomokuTheme());
    m_themeCombo->setFixedWidth(84);
    m_themeCombo->setCursor(Qt::PointingHandCursor);
    headerLayout->addWidget(m_themeCombo);

    m_roomTurn = Ui::label(QString(), QStringLiteral("statusText"), header);
    headerLayout->addWidget(m_roomTurn);
    stageLayout->addWidget(header);

    m_board = new GomokuBoard(stage);
    m_board->setTheme(AppSettings::instance().gomokuTheme());
    stageLayout->addWidget(m_board, 1);

    m_roomHint = Ui::label(QStringLiteral("点击棋盘交叉点落子，最后一手有高亮标记。"),
                           QStringLiteral("smallMuted"), stage);
    m_roomHint->setWordWrap(true);
    stageLayout->addWidget(m_roomHint);
    row->addWidget(stage, 1);

    auto *side = new QWidget(page);
    side->setFixedWidth(300);
    auto *sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(12);

    auto *infoCard = Ui::card(side);
    auto *infoLayout = new QVBoxLayout(infoCard);
    infoLayout->setContentsMargins(18, 16, 18, 16);
    infoLayout->setSpacing(9);
    m_roomTitle = Ui::label(QStringLiteral("对局中"), QStringLiteral("cardTitle"), infoCard);
    infoLayout->addWidget(m_roomTitle);

    auto addNameRow = [infoCard, infoLayout](QLabel *&value, const QString &caption) {
        auto *frame = new QFrame(infoCard);
        frame->setObjectName(QStringLiteral("statRow"));
        frame->setAttribute(Qt::WA_StyledBackground, true);
        auto *rowLayout = new QHBoxLayout(frame);
        rowLayout->setContentsMargins(10, 7, 10, 7);
        auto *tag = Ui::label(caption, QStringLiteral("smallMuted"), frame);
        rowLayout->addWidget(tag);
        rowLayout->addStretch(1);
        value = Ui::label(QStringLiteral("—"), QStringLiteral("infoValue"), frame);
        rowLayout->addWidget(value);
        infoLayout->addWidget(frame);
    };
    addNameRow(m_blackName, QStringLiteral("黑方"));
    addNameRow(m_whiteName, QStringLiteral("白方"));

    m_roomResult = Ui::label(QString(), QStringLiteral("statusText"), infoCard);
    m_roomResult->setWordWrap(true);
    m_roomResult->hide();
    infoLayout->addWidget(m_roomResult);

    auto *buttonRow1 = new QHBoxLayout();
    buttonRow1->setSpacing(8);
    m_drawButton = Ui::button(QStringLiteral("求和"), QStringLiteral("glassBtn"), QString(),
                              Config::Color::text(), infoCard);
    m_surrenderButton = Ui::button(QStringLiteral("认输"), QStringLiteral("glassBtn"), QString(),
                                   Config::Color::text(), infoCard);
    buttonRow1->addWidget(m_drawButton);
    buttonRow1->addWidget(m_surrenderButton);
    infoLayout->addLayout(buttonRow1);

    auto *buttonRow2 = new QHBoxLayout();
    buttonRow2->setSpacing(8);
    m_againButton = Ui::button(QStringLiteral("再来一局"), QStringLiteral("brandBtn"), QString(),
                               Config::Color::onBrand(), infoCard);
    m_againButton->hide();
    m_leaveButton = Ui::button(QStringLiteral("返回大厅"), QStringLiteral("glassBtn"), QString(),
                               Config::Color::text(), infoCard);
    buttonRow2->addWidget(m_againButton);
    buttonRow2->addWidget(m_leaveButton);
    infoLayout->addLayout(buttonRow2);

    m_drawBox = new QFrame(infoCard);
    m_drawBox->setObjectName(QStringLiteral("statRow"));
    m_drawBox->setAttribute(Qt::WA_StyledBackground, true);
    m_drawBox->hide();
    auto *drawLayout = new QVBoxLayout(m_drawBox);
    drawLayout->setContentsMargins(10, 8, 10, 8);
    drawLayout->setSpacing(6);
    m_drawText = Ui::label(QString(), QStringLiteral("smallMuted"), m_drawBox);
    m_drawText->setWordWrap(true);
    drawLayout->addWidget(m_drawText);
    auto *drawButtons = new QHBoxLayout();
    drawButtons->setSpacing(8);
    m_drawAccept = Ui::button(QStringLiteral("同意和棋"), QStringLiteral("brandBtn"), QString(),
                              Config::Color::onBrand(), m_drawBox);
    m_drawReject = Ui::button(QStringLiteral("拒绝"), QStringLiteral("glassBtn"), QString(),
                              Config::Color::text(), m_drawBox);
    drawButtons->addWidget(m_drawAccept);
    drawButtons->addWidget(m_drawReject);
    drawLayout->addLayout(drawButtons);
    infoLayout->addWidget(m_drawBox);

    sideLayout->addWidget(infoCard);
    sideLayout->addWidget(Ui::label(QStringLiteral("每 1.5 秒同步一次棋盘；离开后重新进入会自动恢复当前对局。"),
                                    QStringLiteral("smallMuted"), side));
    sideLayout->addStretch(1);
    row->addWidget(side);

    // ---------------- 交互 ----------------
    connect(m_refreshOnline, &QPushButton::clicked, this, [this]() { loadLobby(false); });
    connect(m_backToGame, &QPushButton::clicked, this, [this]() {
        if (!m_roomCode.isEmpty()) enterRoom(m_roomCode);
    });
    connect(m_noticeAccept, &QPushButton::clicked, this, [this]() { acceptNotice(m_noticeId); });
    connect(m_noticeReject, &QPushButton::clicked, this, [this]() { rejectNotice(m_noticeId); });
    connect(m_cancelInvite, &QPushButton::clicked, this, [this]() {
        if (m_roomCode.isEmpty()) return;
        if (QMessageBox::question(this, QStringLiteral("取消邀请"), QStringLiteral("确定取消邀请？"))
            != QMessageBox::Yes)
            return;
        ApiService::instance().gomokuSurrender(
            m_roomCode, [this](const GomokuRoom &, const QString &error) {
                if (!error.isEmpty()) {
                    toast(error, true);
                    return;
                }
                leaveToLobby();
            });
    });
    connect(m_drawButton, &QPushButton::clicked, this, [this]() { drawAction(QStringLiteral("offer")); });
    connect(m_drawAccept, &QPushButton::clicked, this, [this]() { drawAction(QStringLiteral("accept")); });
    connect(m_drawReject, &QPushButton::clicked, this, [this]() {
        const bool mine = m_lastRoom.drawOfferBy == myId();
        drawAction(mine ? QStringLiteral("cancel") : QStringLiteral("reject"));
    });
    connect(m_surrenderButton, &QPushButton::clicked, this, [this]() {
        if (QMessageBox::question(this, QStringLiteral("认输"), QStringLiteral("确定认输？"))
            != QMessageBox::Yes)
            return;
        surrender();
    });
    connect(m_againButton, &QPushButton::clicked, this, [this]() {
        const int id = opponentId();
        if (!id) return;
        if (m_busy) return;
        setBusy(true);
        ApiService::instance().gomokuInvite(id, [this](const GomokuRoom &room, const QString &error) {
            setBusy(false);
            if (!error.isEmpty()) {
                toast(error, true);
                return;
            }
            enterRoom(room.roomCode);
        });
    });
    connect(m_leaveButton, &QPushButton::clicked, this, [this]() { leaveToLobby(); });
    connect(m_themeCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        m_board->setTheme(index);
        AppSettings::instance().setGomokuTheme(index);
    });
    m_board->cellClicked = [this](int x, int y) { onCellClicked(x, y); };
    return page;
}

void GomokuPanel::showPage(int index)
{
    m_stack->setCurrentIndex(qBound(0, index, 3));
}

void GomokuPanel::refresh()
{
    m_loggedIn = ApiService::instance().isLoggedIn();
    if (!m_loggedIn) {
        stop();
        m_roomCode.clear();
        m_lastRoom = GomokuRoom{};
        showPage(0);
        return;
    }

    if (!m_roomCode.isEmpty()
        && (m_lastRoom.isPlaying() || m_lastRoom.status == QLatin1String("waiting"))) {
        enterRoom(m_roomCode);
        return;
    }

    // 已结束 / 已作废的房间不再自动恢复，回到大厅以便查看新的邀请与排行
    m_roomCode.clear();
    showPage(1);
    loadLobby(false);
    startLobbyTimer();
}

void GomokuPanel::stop()
{
    m_roomTimer->stop();
    m_lobbyTimer->stop();
    m_waitTimer->stop();
}

void GomokuPanel::startRoomTimer()
{
    m_lobbyTimer->stop();
    m_roomTimer->start();
}

void GomokuPanel::startLobbyTimer()
{
    m_roomTimer->stop();
    m_lobbyTimer->start();
}

void GomokuPanel::loadLobby(bool silent)
{
    if (!silent) {
        m_onlineHint->setText(QStringLiteral("加载中…"));
        m_onlineHint->show();
        m_rankList->showMessage(QStringLiteral("加载中…"));
    }

    ApiService::instance().gomokuOnlineUsers(
        [this](const QVector<OnlineUser> &users, const QString &error) {
            if (!error.isEmpty()) {
                m_onlineHint->setText(error);
                m_onlineHint->show();
                return;
            }
            renderOnline(users);
        });

    ApiService::instance().gomokuActive([this](const GomokuRoom &room, const QString &) {
        if (room.valid && (room.status == QLatin1String("waiting")
                           || room.status == QLatin1String("playing"))) {
            m_lobbyStatus->setText(room.status == QLatin1String("waiting")
                                       ? QStringLiteral("已发出邀请，等待对方接受…")
                                       : QStringLiteral("有一局进行中的对局"));
            m_backToGame->show();
            if (m_roomCode.isEmpty()) m_roomCode = room.roomCode;
        } else {
            m_lobbyStatus->setText(QStringLiteral("暂无进行中的对局"));
            m_backToGame->hide();
            if (!m_roomCode.isEmpty()) m_roomCode.clear();
        }
    });

    loadRanking();
    loadNotices();
}

void GomokuPanel::loadRanking()
{
    ApiService::instance().gomokuRanking(
        10, [this](const QVector<GomokuRankItem> &list, int, const QString &error) {
            if (!error.isEmpty()) {
                m_rankList->showMessage(QStringLiteral("排行榜加载失败"));
                return;
            }
            QVector<Ui::RankRow> rows;
            rows.reserve(list.size());
            for (const GomokuRankItem &item : list) {
                Ui::RankRow row;
                row.rank = item.rank;
                row.name = item.username;
                row.value = QStringLiteral("%1%").arg(item.winRate);
                row.meta = QStringLiteral("%1 胜 / %2 场").arg(item.wins).arg(item.games);
                row.isSelf = item.userId == myId();
                rows.append(row);
            }
            if (rows.isEmpty()) m_rankList->showMessage(QStringLiteral("还没有已结束的对局"));
            else m_rankList->setRows(rows);
        });
}

void GomokuPanel::loadNotices()
{
    ApiService::instance().inviteNotices([this](const QVector<GomokuNotice> &list, const QString &) {
        if (list.isEmpty()) {
            m_noticeId = 0;
            m_noticeBox->hide();
            return;
        }
        const GomokuNotice &notice = list.first();
        m_noticeId = notice.id;
        m_noticeText->setText(QStringLiteral("%1 邀请你对局（房间 %2）")
                                  .arg(notice.inviterName.isEmpty()
                                           ? QStringLiteral("有人")
                                           : notice.inviterName,
                                       notice.roomCode));
        m_noticeBox->show();
    });
}

void GomokuPanel::renderOnline(const QVector<OnlineUser> &users)
{
    while (m_onlineLayout->count() > 1) {
        QLayoutItem *item = m_onlineLayout->takeAt(0);
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }

    m_onlineHint->setVisible(users.isEmpty());
    if (users.isEmpty()) {
        m_onlineHint->setText(QStringLiteral("暂时没有其他在线用户"));
        return;
    }

    for (const OnlineUser &user : users) {
        auto *row = new QFrame(this);
        row->setObjectName(QStringLiteral("onlineRow"));
        row->setAttribute(Qt::WA_StyledBackground, true);
        auto *layout = new QHBoxLayout(row);
        layout->setContentsMargins(8, 5, 6, 5);
        layout->setSpacing(8);

        auto *dot = new QLabel(row);
        dot->setObjectName(QStringLiteral("onlineDot"));
        dot->setFixedSize(6, 6);
        layout->addWidget(dot);

        auto *name = Ui::label(user.username, QStringLiteral("onlineName"), row);
        layout->addWidget(name);

        if (user.isFriend)
            layout->addWidget(Ui::label(QStringLiteral("好友"), QStringLiteral("friendTag"), row));

        layout->addStretch(1);
        auto *invite = Ui::button(QStringLiteral("邀请"), QStringLiteral("inviteBtn"), QString(),
                                  Config::Color::onBrand(), row);
        invite->setFixedHeight(26);
        invite->setMinimumWidth(58);
        connect(invite, &QPushButton::clicked, this, [this, user]() { inviteUser(user); });
        layout->addWidget(invite);

        m_onlineLayout->insertWidget(m_onlineLayout->count() - 1, row);
    }
}

void GomokuPanel::inviteUser(const OnlineUser &user)
{
    if (m_busy) return;
    setBusy(true);
    ApiService::instance().gomokuInvite(user.userId, [this](const GomokuRoom &room, const QString &error) {
        setBusy(false);
        if (!error.isEmpty()) {
            toast(error, true);
            return;
        }
        enterRoom(room.roomCode);
    });
}

void GomokuPanel::acceptNotice(int id)
{
    if (id <= 0 || m_busy) return;
    setBusy(true);
    ApiService::instance().inviteAccept(id, [this](const GomokuRoom &room, const QString &error) {
        setBusy(false);
        if (!error.isEmpty()) {
            toast(error, true);
            return;
        }
        m_noticeBox->hide();
        m_noticeId = 0;
        enterRoom(room.roomCode);
    });
}

void GomokuPanel::rejectNotice(int id)
{
    if (id <= 0) return;
    ApiService::instance().inviteReject(id, [this](const QString &error) {
        if (!error.isEmpty()) {
            toast(error, true);
            return;
        }
        m_noticeBox->hide();
        m_noticeId = 0;
        loadLobby(true);
    });
}

void GomokuPanel::enterRoom(const QString &code)
{
    const QString normalized = code.trimmed().toUpper();
    if (normalized.isEmpty()) return;

    m_roomCode = normalized;
    m_waitTimer->stop();
    m_versusKey = 0;
    showPage(3);
    loadRoom();
    startRoomTimer();
}

void GomokuPanel::loadRoom()
{
    if (m_roomCode.isEmpty()) return;
    ApiService::instance().gomokuRoom(m_roomCode, [this](const GomokuRoom &room, const QString &error) {
        if (!error.isEmpty()) {
            stop();
            m_roomCode.clear();
            m_lastRoom = GomokuRoom{};
            toast(error, true);
            showPage(1);
            loadLobby(false);
            startLobbyTimer();
            return;
        }
        applyRoom(room);
    });
}

void GomokuPanel::applyRoom(const GomokuRoom &room)
{
    const QString previous = m_lastRoom.valid ? m_lastRoom.status : QString();
    m_lastRoom = room;

    if (room.status == QLatin1String("waiting")) {
        showWaiting(room);
        return;
    }

    m_waitTimer->stop();
    showPage(3);
    m_board->setMoves(room.moves);
    m_roomCode = room.roomCode;
    m_roomCodeLabel->setText(QStringLiteral("房间 %1").arg(room.roomCode));
    m_blackName->setText(room.black.username
                         + (room.myColor == QLatin1String("black") ? QStringLiteral("（你）") : QString()));
    m_whiteName->setText(room.white.username
                         + (room.myColor == QLatin1String("white") ? QStringLiteral("（你）") : QString()));

    m_roomResult->hide();
    m_againButton->hide();
    m_surrenderButton->show();
    m_drawButton->hide();
    m_drawBox->hide();

    if (room.status == QLatin1String("playing")) {
        m_roomTitle->setText(QStringLiteral("对局中"));
        m_roomTurn->setText(room.turn == room.myColor ? QStringLiteral("轮到你落子")
                                                      : QStringLiteral("等待对方落子"));
        m_roomHint->setText(QStringLiteral("点击棋盘交叉点落子，最后一手有高亮标记。"));

        if (room.drawOfferBy && room.drawOfferBy != myId()) {
            m_drawBox->show();
            m_drawAccept->show();
            m_drawReject->show();
            m_drawReject->setText(QStringLiteral("拒绝"));
            m_drawText->setText(QStringLiteral("对方提议和棋，是否同意？"));
        } else if (room.drawOfferBy == myId()) {
            m_drawBox->show();
            m_drawAccept->hide();
            m_drawReject->show();
            m_drawReject->setText(QStringLiteral("撤回求和"));
            m_drawText->setText(QStringLiteral("已提议和棋，等待对方回应…"));
        } else {
            m_drawButton->show();
        }
        return;
    }

    m_roomTimer->stop();

    if (room.status == QLatin1String("finished")) {
        m_roomTitle->setText(QStringLiteral("对局结束"));
        m_surrenderButton->hide();
        m_roomTurn->setText(QStringLiteral("本局已结束"));
        m_roomResult->show();
        m_roomResult->setText(QStringLiteral("和棋"));
        m_roomResult->setProperty("state", QStringLiteral("draw"));

        if (!room.isDraw && room.winnerId == myId()) {
            m_roomResult->setText(QStringLiteral("你赢了！"));
            m_roomResult->setProperty("state", QStringLiteral("win"));
        } else if (!room.isDraw) {
            m_roomResult->setText(QStringLiteral("你输了。"));
            m_roomResult->setProperty("state", QStringLiteral("lose"));
        }
        m_roomResult->style()->unpolish(m_roomResult);
        m_roomResult->style()->polish(m_roomResult);

        m_againButton->show();
        m_roomHint->setText(QStringLiteral("可以「再来一局」重新邀请对手，或返回大厅。"));

        if (previous == QLatin1String("playing")) {
            if (room.isDraw) toast(QStringLiteral("和棋"));
            else if (room.winnerId == myId()) toast(QStringLiteral("你赢了！"));
            else toast(QStringLiteral("你输了"), true);
        }
        return;
    }

    m_roomTitle->setText(QStringLiteral("对局已结束"));
    m_surrenderButton->hide();
    m_roomTurn->clear();
    m_roomResult->show();
    m_roomResult->setText(QStringLiteral("该对局已取消或失效。"));
    m_roomResult->setProperty("state", QStringLiteral("draw"));
    m_roomResult->style()->unpolish(m_roomResult);
    m_roomResult->style()->polish(m_roomResult);
    m_roomHint->clear();
}

void GomokuPanel::showWaiting(const GomokuRoom &room)
{
    showPage(2);
    m_waitRoom->setText(QStringLiteral("房间 %1").arg(room.roomCode));
    const QString opponent = room.myColor == QLatin1String("black") ? room.white.username
                                                                    : room.black.username;
    m_waitName->setText(QStringLiteral("正在等待 <span style=\"color:%1\">%2</span> 接受邀请")
                            .arg(Config::Color::brand().name(),
                                 opponent.isEmpty() ? QStringLiteral("对方") : opponent));

    m_waitStarted = room.createdAt > 0 ? room.createdAt : QDateTime::currentMSecsSinceEpoch();
    if (!m_waitTimer->isActive()) m_waitTimer->start();
    const qint64 sec = qMax<qint64>(0, (QDateTime::currentMSecsSinceEpoch() - m_waitStarted) / 1000);
    m_waitTime->setText(QStringLiteral("已邀请 %1 秒").arg(sec));

    m_waitStats->show();
    loadVersus(opponentId());
}

void GomokuPanel::loadVersus(int opponent)
{
    if (opponent <= 0) return;
    const int key = m_roomCode.isEmpty() ? opponent : qHash(m_roomCode) ^ opponent;
    if (key == m_versusKey) return;
    m_versusKey = key;

    m_waitH2H->setText(QStringLiteral("正在加载战绩…"));
    m_waitMyWins->setText(QStringLiteral("0"));
    m_waitOppWins->setText(QStringLiteral("0"));
    m_waitMeRate->setText(QStringLiteral("—"));
    m_waitMeMeta->clear();
    m_waitOppRate->setText(QStringLiteral("—"));
    m_waitOppMeta->clear();

    ApiService::instance().gomokuVersus(opponent, [this, key](const GomokuVersus &versus, const QString &error) {
        if (key != m_versusKey) return;
        if (!error.isEmpty()) {
            m_waitH2H->setText(QStringLiteral("战绩加载失败"));
            return;
        }
        if (versus.games > 0) {
            m_waitMyWins->setText(QString::number(versus.myWins));
            m_waitOppWins->setText(QString::number(versus.oppWins));
            const QString lead = versus.myWins > versus.oppWins
                ? QStringLiteral("你占优")
                : versus.myWins < versus.oppWins ? QStringLiteral("对方占优") : QStringLiteral("平分秋色");
            QString text = QStringLiteral("交手 %1 局").arg(versus.games);
            if (versus.draws) text += QStringLiteral(" · 和棋 %1 局").arg(versus.draws);
            text += QStringLiteral(" · ") + lead;
            m_waitH2H->setText(text);
        } else {
            m_waitMyWins->setText(QStringLiteral("0"));
            m_waitOppWins->setText(QStringLiteral("0"));
            m_waitH2H->setText(QStringLiteral("你们还没有交过手"));
        }
        fillStat(m_waitMeRate, m_waitMeMeta, versus.me, versus.totalPlayers);
        fillStat(m_waitOppRate, m_waitOppMeta, versus.opponent, versus.totalPlayers);
    });
}

void GomokuPanel::fillStat(QLabel *rate, QLabel *meta, const GomokuStat &stat, int total)
{
    if (!stat.valid || stat.games <= 0) {
        rate->setText(QStringLiteral("—"));
        meta->setText(QStringLiteral("暂无对局记录（未上榜）"));
        return;
    }
    rate->setText(QStringLiteral("%1%").arg(stat.winRate));
    QString text = QStringLiteral("%1 场 · %2 胜 %3 负").arg(stat.games).arg(stat.wins).arg(stat.losses);
    if (stat.draws) text += QStringLiteral(" %1 和").arg(stat.draws);
    text += QStringLiteral(" · 第 %1 名 / 共 %2 人").arg(stat.rank).arg(total);
    meta->setText(text);
}

void GomokuPanel::onCellClicked(int x, int y)
{
    if (!m_lastRoom.isPlaying()) return;
    if (m_lastRoom.turn != m_lastRoom.myColor) {
        toast(QStringLiteral("还没轮到你落子"));
        return;
    }
    if (m_busy) return;
    setBusy(true);
    ApiService::instance().gomokuMove(m_roomCode, x, y,
                                      [this](const GomokuRoom &room, const QString &error) {
        setBusy(false);
        if (!error.isEmpty()) {
            toast(error, true);
            return;
        }
        applyRoom(room);
    });
}

void GomokuPanel::drawAction(const QString &action)
{
    if (m_roomCode.isEmpty()) return;
    ApiService::instance().gomokuDraw(m_roomCode, action,
                                      [this](const GomokuRoom &room, const QString &error) {
        if (!error.isEmpty()) {
            toast(error, true);
            return;
        }
        applyRoom(room);
    });
}

void GomokuPanel::surrender()
{
    if (m_roomCode.isEmpty()) return;
    ApiService::instance().gomokuSurrender(m_roomCode,
                                           [this](const GomokuRoom &room, const QString &error) {
        if (!error.isEmpty()) {
            toast(error, true);
            return;
        }
        applyRoom(room);
    });
}

void GomokuPanel::leaveToLobby()
{
    m_roomCode.clear();
    m_lastRoom = GomokuRoom{};
    m_waitTimer->stop();
    m_versusKey = 0;
    showPage(1);
    loadLobby(false);
    startLobbyTimer();
}

void GomokuPanel::setBusy(bool busy)
{
    m_busy = busy;
}

void GomokuPanel::toast(const QString &message, bool error)
{
    emit notifyRequested(message, error);
}

int GomokuPanel::opponentId() const
{
    if (!m_lastRoom.valid) return 0;
    return m_lastRoom.myColor == QLatin1String("black") ? m_lastRoom.white.id : m_lastRoom.black.id;
}

int GomokuPanel::myId() const
{
    return AppSettings::instance().user().id;
}
