#include "pages/GamesPage.h"

#include "config.h"
#include "core/ApiService.h"
#include "core/AppSettings.h"
#include "pages/GomokuPanel.h"
#include "ui/Icons.h"
#include "ui/Widgets.h"

#include <QButtonGroup>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPoint>
#include <QPushButton>
#include <QRandomGenerator>
#include <QShowEvent>
#include <QStackedWidget>
#include <QStringList>
#include <QTimer>
#include <QVBoxLayout>
#include <QVector>

#include <cmath>
#include <functional>

// ---------------------------------------------------------------------------
// 街机棋盘：贪吃蛇 / 2048 / Dino Run 共用，全部本地运算
// 规则、尺寸、速度与网页 /games/ 保持一致
// ---------------------------------------------------------------------------
class ArcadeBoard : public QWidget
{
public:
    enum Mode { ModeSnake, Mode2048, ModeDino };

    explicit ArcadeBoard(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFocusPolicy(Qt::StrongFocus);
        setMouseTracking(true);
        setMinimumSize(320, 320);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

        m_snakeTimer = new QTimer(this);
        m_snakeTimer->setInterval(150);
        connect(m_snakeTimer, &QTimer::timeout, this, &ArcadeBoard::tickSnake);

        m_dinoTimer = new QTimer(this);
        m_dinoTimer->setInterval(16);
        connect(m_dinoTimer, &QTimer::timeout, this, &ArcadeBoard::tickDino);

        newSnake();
    }

    void setMode(Mode mode)
    {
        m_mode = mode;
        m_snakeTimer->stop();
        m_dinoTimer->stop();
        m_score = 0;

        if (mode == ModeSnake) newSnake();
        else if (mode == Mode2048) new2048();
        else newDino();
        setFocus(Qt::OtherFocusReason);
    }

    Mode mode() const { return m_mode; }
    int score() const { return m_score; }

    QString gameKey() const
    {
        if (m_mode == ModeSnake) return QStringLiteral("snake");
        if (m_mode == Mode2048) return QStringLiteral("2048");
        return QStringLiteral("dino_run");
    }

    std::function<void(int)> scoreChanged;
    std::function<void(const QString &)> statusChanged;
    std::function<void(int)> gameOver;

    void restart()
    {
        if (m_mode == ModeSnake) {
            newSnake();
            startSnake();
        } else if (m_mode == Mode2048) {
            new2048();
            m_started = true;
            if (statusChanged) statusChanged(QString());
        } else {
            newDino();
            startDino();
        }
        setFocus(Qt::OtherFocusReason);
    }

    /** 侧边方向键 / 触控点击 */
    void press(int dx, int dy)
    {
        if (m_mode == ModeSnake || m_mode == Mode2048) {
            handleDirection(dx, dy);
            return;
        }
        if (m_mode == ModeDino && dy < 0) jumpDino();
    }

    /** 暂停 / 继续（仅贪吃蛇有效） */
    void togglePause()
    {
        if (m_mode != ModeSnake) return;
        if (m_over) restart();
        else if (!m_started) startSnake();
        else togglePauseSnake();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const qreal side = qMin(width(), height());
        const QRectF board((width() - side) / 2.0, (height() - side) / 2.0, side, side);

        if (m_mode == ModeDino) {
            drawDino(painter);
            return;
        }

        QPainterPath path;
        path.addRoundedRect(board, 18, 18);
        painter.fillPath(path, QColor(255, 255, 255, 10));
        painter.setPen(QPen(QColor(255, 255, 255, 38), 1));
        painter.drawPath(path);

        if (m_mode == Mode2048) draw2048(painter, board);
        else drawSnake(painter, board);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        const int key = event->key();

        if (m_mode == ModeDino) {
            if (key == Qt::Key_R) {
                restart();
                return;
            }
            if (key == Qt::Key_Space || key == Qt::Key_Up || key == Qt::Key_W
                || key == Qt::Key_Return || key == Qt::Key_Enter) {
                if (m_dinoOver || !m_started) {
                    if (m_dinoOver) restart();
                    else startDino();
                } else {
                    jumpDino();
                }
                return;
            }
            QWidget::keyPressEvent(event);
            return;
        }

        int dx = 0, dy = 0;
        switch (key) {
        case Qt::Key_Left: case Qt::Key_A: dx = -1; break;
        case Qt::Key_Right: case Qt::Key_D: dx = 1; break;
        case Qt::Key_Up: case Qt::Key_W: dy = -1; break;
        case Qt::Key_Down: case Qt::Key_S: dy = 1; break;
        case Qt::Key_R: restart(); return;
        case Qt::Key_Space:
            if (m_mode == ModeSnake) {
                if (m_over) restart();
                else if (!m_started) startSnake();
                else togglePauseSnake();
                return;
            }
            QWidget::keyPressEvent(event);
            return;
        default:
            QWidget::keyPressEvent(event);
            return;
        }
        handleDirection(dx, dy);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        setFocus(Qt::MouseFocusReason);
        if (m_mode == ModeDino && event->button() == Qt::LeftButton) jumpDino();
        update();
    }

private:
    void handleDirection(int dx, int dy)
    {
        if (m_mode == ModeSnake) {
            if (m_over) return;
            if (!m_started) startSnake();
            if (m_paused) return;
            if (dx == -m_dirX && dy == -m_dirY) return; // 不能直接反向
            if (dx != 0 || dy != 0) {
                m_dirX = dx;
                m_dirY = dy;
            }
            return;
        }

        if (m_mode == Mode2048) {
            if (m_finished) return;
            if (dx == 0 && dy == 0) return;
            if (!m_started) {
                m_started = true;
                if (statusChanged) statusChanged(QString());
            }
            move2048(dx, dy);
        }
    }

    // ---------------- 2048 ----------------
    void new2048()
    {
        for (auto &row : m_grid)
            for (int &cell : row) cell = 0;
        m_score = 0;
        m_finished = false;
        m_started = false;
        m_reported = false;
        spawn2048();
        spawn2048();
        if (scoreChanged) scoreChanged(m_score);
        if (statusChanged) statusChanged(QStringLiteral("准备就绪 · 按方向键开始"));
        update();
    }

    void spawn2048()
    {
        QVector<QPoint> empty;
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
                if (m_grid[y][x] == 0) empty.append(QPoint(x, y));
        if (empty.isEmpty()) return;

        const QPoint spot = empty.at(int(QRandomGenerator::global()->bounded(int(empty.size()))));
        m_grid[spot.y()][spot.x()] = QRandomGenerator::global()->bounded(10) < 9 ? 2 : 4;
    }

    void move2048(int dx, int dy)
    {
        bool moved = false;

        for (int line = 0; line < 4; ++line) {
            QVector<int> values;
            for (int i = 0; i < 4; ++i) {
                int x = 0, y = 0;
                if (dx != 0) {
                    y = line;
                    x = dx > 0 ? 3 - i : i;
                } else {
                    x = line;
                    y = dy > 0 ? 3 - i : i;
                }
                if (m_grid[y][x] != 0) values.append(m_grid[y][x]);
            }

            QVector<int> merged;
            for (int i = 0; i < values.size(); ++i) {
                if (i + 1 < values.size() && values.at(i) == values.at(i + 1)) {
                    const int value = values.at(i) * 2;
                    merged.append(value);
                    m_score += value;
                    ++i;
                } else {
                    merged.append(values.at(i));
                }
            }
            while (merged.size() < 4) merged.append(0);

            for (int i = 0; i < 4; ++i) {
                int x = 0, y = 0;
                if (dx != 0) {
                    y = line;
                    x = dx > 0 ? 3 - i : i;
                } else {
                    x = line;
                    y = dy > 0 ? 3 - i : i;
                }
                if (m_grid[y][x] != merged.at(i)) moved = true;
                m_grid[y][x] = merged.at(i);
            }
        }

        if (!moved) return;

        spawn2048();
        if (!canMove2048()) {
            m_finished = true;
            if (statusChanged) statusChanged(QStringLiteral("游戏结束 · 按 R 重新开始"));
        }
        if (scoreChanged) scoreChanged(m_score);
        update();

        if (m_finished && !m_reported) {
            m_reported = true;
            if (gameOver) gameOver(m_score);
        }
    }

    bool canMove2048() const
    {
        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                if (m_grid[y][x] == 0) return true;
                if (x + 1 < 4 && m_grid[y][x] == m_grid[y][x + 1]) return true;
                if (y + 1 < 4 && m_grid[y][x] == m_grid[y + 1][x]) return true;
            }
        }
        return false;
    }

    QColor tileColor(int value) const
    {
        switch (value) {
        case 0: return QColor(255, 255, 255, 12);
        case 2: return QColor(255, 255, 255, 28);
        case 4: return QColor(255, 255, 255, 42);
        case 8: return QColor(94, 200, 216, 70);
        case 16: return QColor(94, 200, 216, 92);
        case 32: return QColor(94, 200, 216, 116);
        case 64: return QColor(94, 200, 216, 140);
        case 128: return QColor(94, 200, 216, 165);
        case 256: return QColor(94, 200, 216, 188);
        case 512: return QColor(94, 200, 216, 214);
        case 1024: return QColor(94, 200, 216, 236);
        default: return QColor(94, 200, 216);
        }
    }

    void draw2048(QPainter &painter, const QRectF &board)
    {
        const qreal pad = board.width() * 0.032;
        const qreal gap = board.width() * 0.022;
        const qreal cell = (board.width() - pad * 2 - gap * 3) / 4.0;

        for (int y = 0; y < 4; ++y) {
            for (int x = 0; x < 4; ++x) {
                const QRectF tile(board.left() + pad + x * (cell + gap),
                                  board.top() + pad + y * (cell + gap), cell, cell);
                painter.setPen(Qt::NoPen);
                painter.setBrush(tileColor(m_grid[y][x]));
                painter.drawRoundedRect(tile, cell * 0.1, cell * 0.1);

                if (m_grid[y][x] == 0) continue;
                const int value = m_grid[y][x];
                QFont font = painter.font();
                font.setBold(true);
                font.setPixelSize(int(cell * (value >= 1000 ? 0.26 : (value >= 100 ? 0.3 : 0.36))));
                painter.setFont(font);
                painter.setPen(value >= 512 ? Config::Color::onBrand() : Config::Color::text());
                painter.drawText(tile, Qt::AlignCenter, QString::number(value));
            }
        }

        if (!m_started || m_finished) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(6, 12, 16, 196));
            painter.drawRoundedRect(board.adjusted(1, 1, -1, -1), 18, 18);

            QFont font = painter.font();
            font.setBold(true);
            font.setPixelSize(int(board.width() * 0.055));
            painter.setFont(font);
            painter.setPen(Config::Color::text());
            painter.drawText(board, Qt::AlignCenter,
                             m_finished ? QStringLiteral("游戏结束\n按 R 重新开始")
                                        : QStringLiteral("2048\n按方向键开始"));
        }
    }

    // ---------------- 贪吃蛇 ----------------
    void newSnake()
    {
        m_snakeTimer->stop();
        m_snake.clear();
        const int center = kSnakeCells / 2;
        m_snake.append(QPoint(center, center));
        m_snake.append(QPoint(center - 1, center));
        m_snake.append(QPoint(center - 2, center));
        m_dirX = 1;
        m_dirY = 0;
        m_paused = false;
        m_over = false;
        m_started = false;
        m_reported = false;
        m_score = 0;
        spawnFood();
        if (scoreChanged) scoreChanged(m_score);
        if (statusChanged) statusChanged(QStringLiteral("准备就绪 · 按方向键开始"));
        update();
    }

    void startSnake()
    {
        if (m_over) {
            newSnake();
        }
        m_started = true;
        m_paused = false;
        if (statusChanged) statusChanged(QString());
        m_snakeTimer->start();
        update();
    }

    void togglePauseSnake()
    {
        if (m_over) return;
        m_paused = !m_paused;
        if (m_paused) m_snakeTimer->stop();
        else m_snakeTimer->start();
        if (statusChanged) statusChanged(m_paused ? QStringLiteral("已暂停") : QString());
        update();
    }

    void spawnFood()
    {
        QVector<QPoint> free;
        for (int y = 0; y < kSnakeCells; ++y) {
            for (int x = 0; x < kSnakeCells; ++x) {
                const QPoint point(x, y);
                if (!m_snake.contains(point)) free.append(point);
            }
        }
        if (free.isEmpty()) {
            m_over = true;
            m_snakeTimer->stop();
            if (statusChanged) statusChanged(QStringLiteral("通关 · 按 R 再来一局"));
            if (!m_reported) {
                m_reported = true;
                if (gameOver) gameOver(m_score);
            }
            return;
        }
        m_food = free.at(int(QRandomGenerator::global()->bounded(int(free.size()))));
    }

    void tickSnake()
    {
        if (m_mode != ModeSnake || m_paused || m_over) return;

        const QPoint head = m_snake.first() + QPoint(m_dirX, m_dirY);
        if (head.x() < 0 || head.y() < 0 || head.x() >= kSnakeCells || head.y() >= kSnakeCells) {
            endSnake();
            return;
        }
        if (head != m_snake.last() && m_snake.contains(head)) {
            endSnake();
            return;
        }

        const bool ate = head == m_food;
        m_snake.prepend(head);
        if (ate) {
            m_score += 1;
            if (scoreChanged) scoreChanged(m_score);
            spawnFood();
        } else {
            m_snake.removeLast();
        }
        update();
    }

    void endSnake()
    {
        m_over = true;
        m_snakeTimer->stop();
        if (statusChanged) statusChanged(QStringLiteral("游戏结束 · 按 R 重新开始"));
        update();
        if (!m_reported) {
            m_reported = true;
            if (gameOver) gameOver(m_score);
        }
    }

    void drawSnake(QPainter &painter, const QRectF &board)
    {
        const qreal pad = board.width() * 0.025;
        const qreal cell = (board.width() - pad * 2) / kSnakeCells;
        const QRectF field(board.left() + pad, board.top() + pad, cell * kSnakeCells, cell * kSnakeCells);

        painter.setPen(QPen(QColor(255, 255, 255, 12), 1));
        for (int i = 1; i < kSnakeCells; ++i) {
            const qreal x = field.left() + i * cell;
            const qreal y = field.top() + i * cell;
            painter.drawLine(QPointF(x, field.top()), QPointF(x, field.bottom()));
            painter.drawLine(QPointF(field.left(), y), QPointF(field.right(), y));
        }

        const QRectF foodRect(field.left() + m_food.x() * cell + cell * 0.2,
                              field.top() + m_food.y() * cell + cell * 0.2,
                              cell * 0.6, cell * 0.6);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Config::Color::brand());
        painter.drawEllipse(foodRect);

        for (int i = m_snake.size() - 1; i >= 0; --i) {
            const QPoint point = m_snake.at(i);
            const QRectF rect(field.left() + point.x() * cell + cell * 0.08,
                              field.top() + point.y() * cell + cell * 0.08,
                              cell * 0.84, cell * 0.84);
            painter.setBrush(i == 0 ? Config::Color::brand() : QColor(94, 200, 216, 110));
            painter.drawRoundedRect(rect, cell * 0.22, cell * 0.22);
        }

        if (!m_started || m_paused || m_over) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(6, 12, 16, 178));
            painter.drawRoundedRect(field, 14, 14);

            QFont font = painter.font();
            font.setBold(true);
            font.setPixelSize(int(board.width() * 0.05));
            painter.setFont(font);
            painter.setPen(Config::Color::text());
            painter.drawText(field, Qt::AlignCenter,
                             m_over ? QStringLiteral("游戏结束\n按 R 重新开始")
                                    : m_paused ? QStringLiteral("已暂停\n按空格继续")
                                               : QStringLiteral("贪吃蛇\n按方向键开始"));
        }
    }

    // ---------------- Dino Run ----------------
    struct DinoObstacle
    {
        qreal x = 0;
        qreal w = 0;
        qreal h = 0;
    };

    void newDino()
    {
        m_dinoTimer->stop();
        m_started = false;
        m_dinoOver = false;
        m_dinoY = 0;
        m_dinoVy = 0;
        m_dinoOnGround = true;
        m_dinoDistance = 0;
        m_dinoSpeed = 260;
        m_dinoElapsed = 0;
        m_dinoObstacles.clear();
        m_dinoNextSpawn = 420;
        m_reported = false;
        m_score = 0;
        m_dinoLastTick = 0;
        if (scoreChanged) scoreChanged(m_score);
        if (statusChanged) statusChanged(QStringLiteral("准备就绪 · 空格 / ↑ 跳过障碍"));
        update();
    }

    void startDino()
    {
        if (m_dinoOver) newDino();
        m_started = true;
        m_dinoOver = false;
        m_dinoLastTick = 0;
        m_dinoClock.restart();
        m_dinoTimer->start();
        if (statusChanged) statusChanged(QString());
        update();
    }

    void jumpDino()
    {
        if (m_dinoOver) {
            restart();
            return;
        }
        if (!m_started) {
            startDino();
            return;
        }
        if (m_dinoOnGround) {
            m_dinoVy = kDinoJumpV;
            m_dinoOnGround = false;
        }
    }

    void tickDino()
    {
        if (!m_started || m_dinoOver) return;

        const qint64 now = m_dinoClock.elapsed();
        const qreal dt = m_dinoLastTick == 0 ? 0.016 : qMin(0.033, (now - m_dinoLastTick) / 1000.0);
        m_dinoLastTick = now;

        m_dinoElapsed += dt;
        m_dinoSpeed = qMin<qreal>(720, 260 + m_dinoElapsed * 8);
        m_dinoDistance += m_dinoSpeed * dt;
        const int nextScore = int(m_dinoDistance / 10);
        const bool scoreGrew = nextScore != m_score;
        m_score = nextScore;

        if (!m_dinoOnGround) {
            m_dinoVy -= kDinoGravity * dt;
            m_dinoY += m_dinoVy * dt;
            if (m_dinoY <= 0) {
                m_dinoY = 0;
                m_dinoVy = 0;
                m_dinoOnGround = true;
            }
        }

        for (DinoObstacle &obstacle : m_dinoObstacles) obstacle.x -= m_dinoSpeed * dt;
        for (int i = m_dinoObstacles.size() - 1; i >= 0; --i) {
            if (m_dinoObstacles.at(i).x + m_dinoObstacles.at(i).w <= -10)
                m_dinoObstacles.removeAt(i);
        }
        if (m_dinoDistance >= m_dinoNextSpawn) {
            DinoObstacle obstacle;
            obstacle.w = 16 + QRandomGenerator::global()->bounded(10);
            obstacle.h = 26 + QRandomGenerator::global()->bounded(20);
            obstacle.x = kDinoWidth + obstacle.w;
            m_dinoObstacles.append(obstacle);
            m_dinoNextSpawn = m_dinoDistance + 260 + m_dinoSpeed * 0.55
                + QRandomGenerator::global()->bounded(260);
        }

        const qreal dx = kDinoX + 2;
        const qreal dy = kDinoGround - kDinoH - m_dinoY + 2;
        const qreal dw = kDinoW - 4;
        const qreal dh = kDinoH - 4;
        for (const DinoObstacle &obstacle : m_dinoObstacles) {
            if (dx < obstacle.x + obstacle.w && dx + dw > obstacle.x && dy < kDinoGround
                && dy + dh > kDinoGround - obstacle.h) {
                endDino();
                return;
            }
        }

        if (scoreGrew && scoreChanged) scoreChanged(m_score);
        update();
    }

    void endDino()
    {
        m_dinoOver = true;
        m_started = false;
        m_dinoTimer->stop();
        if (statusChanged) statusChanged(QStringLiteral("游戏结束 · 空格再来一局"));
        update();
        if (!m_reported) {
            m_reported = true;
            if (gameOver) gameOver(m_score);
        }
    }

    void drawDino(QPainter &painter)
    {
        const qreal width = qMin<qreal>(this->width(), this->height() * 3.0);
        if (width <= 0) return;
        const qreal height = width / 3.0;
        const QRectF view((this->width() - width) / 2.0, (this->height() - height) / 2.0,
                          width, height);

        QPainterPath path;
        path.addRoundedRect(view, 18, 18);
        painter.fillPath(path, QColor(255, 255, 255, 10));
        painter.setPen(QPen(QColor(255, 255, 255, 38), 1));
        painter.drawPath(path);

        painter.save();
        painter.setClipPath(path);
        const qreal scale = width / kDinoWidth;
        painter.translate(view.topLeft());
        painter.scale(scale, scale);

        const QColor muted = Config::Color::textMuted();
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(muted.red(), muted.green(), muted.blue(), 150));
        painter.drawRect(QRectF(0, kDinoGround, kDinoWidth, 2));

        const qreal offset = std::fmod(m_dinoDistance, 28.0);
        for (qreal x = -offset; x < kDinoWidth; x += 28)
            painter.drawRect(QRectF(x, kDinoGround + 7, 10, 2));

        painter.setBrush(Config::Color::brand());
        for (const DinoObstacle &obstacle : m_dinoObstacles) {
            const qreal stem = qMax<qreal>(4, obstacle.w * 0.34);
            const qreal top = kDinoGround - obstacle.h;
            painter.drawRect(QRectF(obstacle.x + (obstacle.w - stem) / 2.0, top, stem, obstacle.h));
            painter.drawRect(QRectF(obstacle.x, top + obstacle.h * 0.35,
                                    obstacle.w * 0.42, obstacle.h * 0.22));
            painter.drawRect(QRectF(obstacle.x + obstacle.w * 0.58, top + obstacle.h * 0.5,
                                    obstacle.w * 0.42, obstacle.h * 0.22));
        }

        const qreal bottom = kDinoGround - m_dinoY;
        const qreal top = bottom - kDinoH;
        const int legPhase = int(m_dinoDistance / 12) % 2;
        painter.setBrush(Config::Color::brand());
        painter.drawRect(QRectF(kDinoX, top + 8, 24, 20));
        painter.drawRect(QRectF(kDinoX + 16, top, 14, 14));
        painter.drawRect(QRectF(kDinoX - 6, top + 12, 8, 6));
        painter.drawRect(QRectF(kDinoX + 3, bottom - 9, 7, legPhase ? 9 : 5));
        painter.drawRect(QRectF(kDinoX + 15, bottom - 9, 7, legPhase ? 5 : 9));

        painter.setBrush(muted);
        painter.drawRect(QRectF(kDinoX + 25, top + 4, 3, 3));
        painter.restore();

        if (!m_started || m_dinoOver) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(6, 12, 16, 190));
            painter.drawRoundedRect(view.adjusted(1, 1, -1, -1), 18, 18);

            QFont font = painter.font();
            font.setBold(true);
            font.setPixelSize(int(qMax<qreal>(16, height * 0.16)));
            painter.setFont(font);
            painter.setPen(Config::Color::text());
            painter.drawText(view, Qt::AlignCenter,
                             m_dinoOver ? QStringLiteral("游戏结束\n空格再来一局")
                                        : QStringLiteral("Dino Run\n空格 / ↑ 开始"));
        }
    }

    static constexpr int kSnakeCells = 20;
    static constexpr qreal kDinoWidth = 600;
    static constexpr qreal kDinoHeight = 200;
    static constexpr qreal kDinoGround = 170;
    static constexpr qreal kDinoX = 54;
    static constexpr qreal kDinoW = 30;
    static constexpr qreal kDinoH = 36;
    static constexpr qreal kDinoGravity = 1700;
    static constexpr qreal kDinoJumpV = 520;

    Mode m_mode = ModeSnake;
    int m_score = 0;
    bool m_started = false;
    bool m_reported = false;

    int m_grid[4][4] = {};
    bool m_finished = false;

    QVector<QPoint> m_snake;
    QPoint m_food;
    int m_dirX = 1;
    int m_dirY = 0;
    bool m_paused = false;
    bool m_over = false;
    QTimer *m_snakeTimer = nullptr;

    QTimer *m_dinoTimer = nullptr;
    QElapsedTimer m_dinoClock;
    qreal m_dinoY = 0;
    qreal m_dinoVy = 0;
    bool m_dinoOnGround = true;
    qreal m_dinoDistance = 0;
    qreal m_dinoSpeed = 260;
    qreal m_dinoElapsed = 0;
    qreal m_dinoNextSpawn = 420;
    qint64 m_dinoLastTick = 0;
    bool m_dinoOver = false;
    QVector<DinoObstacle> m_dinoObstacles;
};

// ---------------------------------------------------------------------------
// GamesPage
// ---------------------------------------------------------------------------
GamesPage::GamesPage(QWidget *parent)
    : QWidget(parent)
{
    buildUi();
}

void GamesPage::buildUi()
{
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);

    auto *page = new Ui::PageContainer(false, 760, 1100, this);
    rootLayout->addWidget(page);

    auto *content = page->contentWidget();
    auto *layout = page->contentLayout();
    layout->setContentsMargins(0, 18, 0, 14);
    layout->setSpacing(8);

    layout->addWidget(Ui::label(QStringLiteral("HESON / ARCADE"), QStringLiteral("pageOverline"), content));
    layout->addWidget(Ui::label(QStringLiteral("小游戏"), QStringLiteral("pageTitle"), content));

    auto *tabRow = new QHBoxLayout();
    tabRow->setSpacing(6);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    const QStringList names = {QStringLiteral("贪吃蛇"), QStringLiteral("2048"),
                               QStringLiteral("Dino Run"), QStringLiteral("五子棋")};
    for (int i = 0; i < 4; ++i) {
        m_tabs[i] = new QPushButton(names.at(i), content);
        m_tabs[i]->setObjectName(QStringLiteral("gameTab"));
        m_tabs[i]->setCheckable(true);
        m_tabs[i]->setCursor(Qt::PointingHandCursor);
        m_tabs[i]->setFocusPolicy(Qt::NoFocus);
        group->addButton(m_tabs[i], i);
        tabRow->addWidget(m_tabs[i]);
    }
    m_tabs[0]->setChecked(true);
    tabRow->addStretch(1);
    layout->addLayout(tabRow);

    m_stack = new QStackedWidget(content);
    m_stack->addWidget(buildArcade());

    m_gomoku = new GomokuPanel(m_stack);
    connect(m_gomoku, &GomokuPanel::loginRequested, this, &GamesPage::loginRequested);
    connect(m_gomoku, &GomokuPanel::notifyRequested, this, &GamesPage::notifyRequested);
    m_stack->addWidget(m_gomoku);
    layout->addWidget(m_stack, 1);

    connect(group, &QButtonGroup::idClicked, this, &GamesPage::selectTab);

    m_activeTab = 0;
    applyGameMode();
}

QWidget *GamesPage::buildArcade()
{
    auto *page = new QWidget;
    auto *row = new QHBoxLayout(page);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(16);

    auto *boardCard = Ui::card(page);
    auto *boardLayout = new QVBoxLayout(boardCard);
    boardLayout->setContentsMargins(18, 14, 18, 12);
    boardLayout->setSpacing(8);

    auto *header = new QHBoxLayout();
    header->setSpacing(10);
    m_boardTitle = Ui::label(QStringLiteral("贪吃蛇"), QStringLiteral("cardTitle"), boardCard);
    header->addWidget(m_boardTitle);
    header->addStretch(1);
    m_stateLabel = Ui::label(QStringLiteral("准备就绪"), QStringLiteral("gameHint"), boardCard);
    header->addWidget(m_stateLabel);

    auto *restartButton = Ui::button(QStringLiteral("重新开始"), QStringLiteral("glassBtn"),
                                     QStringLiteral("refresh"), Config::Color::text(), boardCard);
    restartButton->setFixedHeight(28);
    header->addWidget(restartButton);
    boardLayout->addLayout(header);

    m_board = new ArcadeBoard(boardCard);
    boardLayout->addWidget(m_board, 1);
    row->addWidget(boardCard, 1);

    auto *side = new QWidget(page);
    side->setFixedWidth(286);
    auto *sideLayout = new QVBoxLayout(side);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(12);

    auto *statsRow = new QHBoxLayout();
    statsRow->setSpacing(12);
    auto *scoreCard = Ui::card(side);
    auto *scoreLayout = new QVBoxLayout(scoreCard);
    scoreLayout->setContentsMargins(14, 12, 14, 12);
    scoreLayout->setSpacing(3);
    scoreLayout->addWidget(Ui::label(QStringLiteral("当前得分"), QStringLiteral("countLabel"), scoreCard));
    m_scoreValue = Ui::label(QStringLiteral("0"), QStringLiteral("gameScore"), scoreCard);
    scoreLayout->addWidget(m_scoreValue);
    statsRow->addWidget(scoreCard);

    auto *bestCard = Ui::card(side);
    auto *bestLayout = new QVBoxLayout(bestCard);
    bestLayout->setContentsMargins(14, 12, 14, 12);
    bestLayout->setSpacing(3);
    bestLayout->addWidget(Ui::label(QStringLiteral("最高分"), QStringLiteral("countLabel"), bestCard));
    m_bestValue = Ui::label(QStringLiteral("0"), QStringLiteral("gameBest"), bestCard);
    bestLayout->addWidget(m_bestValue);
    statsRow->addWidget(bestCard);
    sideLayout->addLayout(statsRow);

    auto *controls = new QHBoxLayout();
    controls->setSpacing(8);
    auto *sideRestart = Ui::button(QStringLiteral("重新开始"), QStringLiteral("brandBtn"), QString(),
                                   Config::Color::onBrand(), side);
    sideRestart->setMinimumHeight(32);
    controls->addWidget(sideRestart, 1);
    m_pauseButton = Ui::button(QStringLiteral("暂停"), QStringLiteral("glassBtn"), QString(),
                               Config::Color::text(), side);
    m_pauseButton->setMinimumHeight(32);
    controls->addWidget(m_pauseButton);
    sideLayout->addLayout(controls);

    // 键盘操作即可，不再显示鼠标点击方向键面板
    auto *rankCard = Ui::card(side);
    auto *rankLayout = new QVBoxLayout(rankCard);
    rankLayout->setContentsMargins(14, 12, 14, 12);
    rankLayout->setSpacing(6);
    auto *rankHeader = new QHBoxLayout();
    m_rankTitle = Ui::label(QStringLiteral("贪吃蛇排行榜"), QStringLiteral("cardTitle"), rankCard);
    rankHeader->addWidget(m_rankTitle);
    rankHeader->addStretch(1);
    m_rankCount = Ui::label(QStringLiteral("Top 10"), QStringLiteral("smallMuted"), rankCard);
    rankHeader->addWidget(m_rankCount);
    rankLayout->addLayout(rankHeader);
    m_rankList = new Ui::RankList(rankCard);
    rankLayout->addWidget(m_rankList, 1);
    sideLayout->addWidget(rankCard, 1);

    row->addWidget(side);

    connect(restartButton, &QPushButton::clicked, this, [this]() { m_board->restart(); });
    connect(sideRestart, &QPushButton::clicked, this, [this]() { m_board->restart(); });
    connect(m_pauseButton, &QPushButton::clicked, this, [this]() { m_board->togglePause(); });

    m_board->scoreChanged = [this](int score) {
        updateScore(score);
        const QString game = m_board->gameKey();
        if (score > AppSettings::instance().gameBest(game)) {
            AppSettings::instance().setGameBest(game, score);
            updateBest();
        }
    };
    m_board->statusChanged = [this](const QString &status) {
        m_stateLabel->setText(status.isEmpty() ? QStringLiteral("进行中") : status);
        if (m_pauseButton)
            m_pauseButton->setText(status == QLatin1String("已暂停") ? QStringLiteral("继续")
                                                                     : QStringLiteral("暂停"));
    };
    m_board->gameOver = [this](int score) { submitScore(score); };

    return page;
}

void GamesPage::selectTab(int index)
{
    if (index < 0 || index > 3) return;
    if (index == m_activeTab && m_stack->currentIndex() == (index == 3 ? 1 : 0)) return;
    m_activeTab = index;
    applyGameMode();
}

void GamesPage::applyGameMode()
{
    if (m_activeTab == 3) {
        m_stack->setCurrentIndex(1);
        m_gomoku->refresh();
        return;
    }

    m_gomoku->stop();
    m_stack->setCurrentIndex(0);

    if (m_activeTab == 0) {
        m_board->setMode(ArcadeBoard::ModeSnake);
        m_boardTitle->setText(QStringLiteral("贪吃蛇"));
        m_rankTitle->setText(QStringLiteral("贪吃蛇排行榜"));
        m_pauseButton->show();
    } else if (m_activeTab == 1) {
        m_board->setMode(ArcadeBoard::Mode2048);
        m_boardTitle->setText(QStringLiteral("2048"));
        m_rankTitle->setText(QStringLiteral("2048 排行榜"));
        m_pauseButton->hide();
    } else {
        m_board->setMode(ArcadeBoard::ModeDino);
        m_boardTitle->setText(QStringLiteral("Dino Run"));
        m_rankTitle->setText(QStringLiteral("Dino Run 排行榜"));
        m_pauseButton->hide();
    }

    const bool dino = m_activeTab == 2;
    if (m_padUp) {
        m_padUp->setEnabled(true);
        m_padLeft->setEnabled(!dino);
        m_padRight->setEnabled(!dino);
        m_padDown->setEnabled(!dino);
        m_padUp->setToolTip(dino ? QStringLiteral("跳跃") : QStringLiteral("向上"));
    }

    updateScore(0);
    updateBest();
    loadRanking();
}

QString GamesPage::gameType() const
{
    return m_board->gameKey();
}

QString GamesPage::gameTitle(const QString &type) const
{
    if (type == QLatin1String("snake")) return QStringLiteral("贪吃蛇");
    if (type == QLatin1String("2048")) return QStringLiteral("2048");
    return QStringLiteral("Dino Run");
}

void GamesPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (!m_bestLoaded) refreshAccount();
    if (m_activeTab == 3) {
        m_gomoku->refresh();
    } else if (m_board) {
        m_board->setFocus(Qt::OtherFocusReason);
    }
}

void GamesPage::refreshAccount()
{
    m_bestLoaded = true;
    if (ApiService::instance().isLoggedIn()) {
        ApiService::instance().gameMyBest(
            [this](const QHash<QString, int> &scores, const QString &error) {
                if (!error.isEmpty()) return;
                m_serverBest = scores;
                updateBest();
            });
    } else {
        m_serverBest.clear();
        updateBest();
    }

    if (m_activeTab == 3) m_gomoku->refresh();
}

void GamesPage::updateScore(int score)
{
    if (m_scoreValue) m_scoreValue->setText(QString::number(score));
}

void GamesPage::updateBest()
{
    const QString type = gameType();
    const int local = AppSettings::instance().gameBest(type);
    const int remote = m_serverBest.value(type, 0);
    if (m_bestValue) m_bestValue->setText(QString::number(qMax(local, remote)));
}

void GamesPage::loadRanking()
{
    const QString type = gameType();
    const int seq = ++m_rankSeq;
    if (m_rankTitle) m_rankTitle->setText(gameTitle(type) + QStringLiteral("排行榜"));
    m_rankList->showMessage(QStringLiteral("加载中…"));

    ApiService::instance().gameRanking(
        type, 10, [this, seq](const QVector<GameRankItem> &list, const QString &error) {
            if (seq != m_rankSeq) return;
            if (!error.isEmpty()) {
                m_rankList->showMessage(QStringLiteral("排行榜加载失败，请稍后刷新"));
                return;
            }
            QVector<Ui::RankRow> rows;
            rows.reserve(list.size());
            for (const GameRankItem &item : list) {
                Ui::RankRow row;
                row.rank = item.rank;
                row.name = item.username.isEmpty()
                    ? QStringLiteral("用户%1").arg(item.userId)
                    : item.username;
                row.value = QString::number(item.score);
                if (item.achievedAt > 0) {
                    row.meta = QDateTime::fromMSecsSinceEpoch(item.achievedAt)
                                   .toString(QStringLiteral("MM-dd"));
                }
                row.isSelf = item.isSelf;
                rows.append(row);
            }
            m_rankList->setRows(rows);
        });
}

void GamesPage::submitScore(int score)
{
    const QString type = gameType();
    if (ApiService::instance().isLoggedIn()) {
        if (score > m_serverBest.value(type, 0)) m_serverBest.insert(type, score);
        updateBest();

        ApiService::instance().gameSubmitScore(
            type, score, [this, type](int bestScore, bool, const QString &error) {
                if (!error.isEmpty()) return;
                m_serverBest.insert(type, bestScore);
                updateBest();
                if (gameType() == type) loadRanking();
            });
    } else {
        updateBest();
    }
}
