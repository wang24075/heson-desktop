#include "config.h"
#include "ui/Icons.h"
#include "ui/MainWindow.h"
#include "ui/Widgets.h"

#include <QApplication>
#include <QFont>
#include <QGuiApplication>
#include <QSettings>
#include <QStyleFactory>

int main(int argc, char *argv[])
{
    // 界面缩放：默认以 130% 为基准线，可在个性化设置中调整（重启后生效）。
    // 必须在 QApplication 创建前写入 QT_SCALE_FACTOR；以本地设置为准，
    // 这样从设置里「重启应用」时不会继承旧进程的缩放值。
    {
        QSettings boot(QStringLiteral("Heson"), QStringLiteral("HesonDesktop"));
        const double scale = qBound(0.85,
                                    boot.value(QStringLiteral("ui/scale"), 1.30).toDouble(),
                                    1.30);
        // 等差换算：在设置值基础上统一放大 20 个百分点
        // 130%→150%、120%→140%、110%→130%
        const double actual = qBound(0.55, scale + 0.20, 1.50);
        qputenv("QT_SCALE_FACTOR", QByteArray::number(actual, 'f', 4));
    }

    // 高 DPI：跟随系统缩放，避免 125% / 150% 下字体与布局比例失真
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("Heson"));
    QApplication::setOrganizationDomain(QStringLiteral("heson.top"));
    QApplication::setApplicationName(QStringLiteral("HesonDesktop"));
    QApplication::setApplicationDisplayName(QStringLiteral("Heson Desktop"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    // 与 .desktop 启动项（packaging/heson-desktop.desktop）关联：
    // Wayland 的 app_id / X11 的 WM_CLASS 对上了，坞站与任务栏才会取用同一枚图标
    QGuiApplication::setDesktopFileName(QStringLiteral("heson-desktop"));

    // Fusion 保证 Windows / Ubuntu 控件绘制一致，视觉由 QSS 统一接管
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QApplication::setWindowIcon(Icons::appIcon(256));

    QFont font = app.font();
    font.setFamilies({QStringLiteral("Noto Sans CJK SC"),
                      QStringLiteral("Source Han Sans SC"),
                      QStringLiteral("PingFang SC"),
                      QStringLiteral("Microsoft YaHei"),
                      QStringLiteral("Ubuntu"),
                      QStringLiteral("Segoe UI"),
                      QStringLiteral("DejaVu Sans")});
    font.setPointSize(10);
    app.setFont(font);

    // 基础 QSS + 个性化卡片透明度（设置变化时由 Ui::applyAppTheme 重新应用）
    Ui::applyAppTheme();

    MainWindow window;
    window.show();

    return app.exec();
}
