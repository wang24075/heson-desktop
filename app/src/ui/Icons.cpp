#include "ui/Icons.h"

#include <QFont>
#include <QGuiApplication>
#include <QHash>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <QSvgRenderer>

namespace {

struct IconDef
{
    QString paths;
    bool filled = false;
};

const QHash<QString, IconDef> &definitions()
{
    static const QHash<QString, IconDef> defs = {
        {QStringLiteral("home"),
         {QStringLiteral("<path d=\"M15 21v-8a1 1 0 0 0-1-1h-4a1 1 0 0 0-1 1v8\"/>"
                         "<path d=\"M3 10a2 2 0 0 1 .709-1.528l7-6a2 2 0 0 1 2.582 0l7 6A2 2 0 0 1 21 10v9a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z\"/>")}},
        {QStringLiteral("music"),
         {QStringLiteral("<path d=\"M9 18V5l12-2v13\"/><circle cx=\"6\" cy=\"18\" r=\"3\"/>"
                         "<circle cx=\"18\" cy=\"16\" r=\"3\"/>")}},
        {QStringLiteral("sparkles"),
         {QStringLiteral("<path d=\"M9.937 15.5A2 2 0 0 0 8.5 14.063l-6.135-1.582a.5.5 0 0 1 0-.962L8.5 9.936A2 2 0 0 0 9.937 8.5l1.582-6.135a.5.5 0 0 1 .963 0L14.063 8.5A2 2 0 0 0 15.5 9.937l6.135 1.581a.5.5 0 0 1 0 .964L15.5 14.063a2 2 0 0 0-1.437 1.437l-1.582 6.135a.5.5 0 0 1-.963 0z\"/>"
                         "<path d=\"M20 3v4\"/><path d=\"M22 5h-4\"/>")}},
        {QStringLiteral("calendar"),
         {QStringLiteral("<path d=\"M8 2v4\"/><path d=\"M16 2v4\"/>"
                         "<rect width=\"18\" height=\"18\" x=\"3\" y=\"4\" rx=\"2\"/>"
                         "<path d=\"M3 10h18\"/>")}},
        {QStringLiteral("tools"),
         {QStringLiteral("<path d=\"M14.7 6.3a1 1 0 0 0 0 1.4l1.6 1.6a1 1 0 0 0 1.4 0l3.77-3.77a6 6 0 0 1-7.94 7.94l-6.91 6.91a2.12 2.12 0 0 1-3-3l6.91-6.91a6 6 0 0 1 7.94-7.94l-3.76 3.76z\"/>")}},
        {QStringLiteral("user"),
         {QStringLiteral("<path d=\"M19 21v-2a4 4 0 0 0-4-4H9a4 4 0 0 0-4 4v2\"/><circle cx=\"12\" cy=\"7\" r=\"4\"/>")}},
        {QStringLiteral("settings"),
         {QStringLiteral("<path d=\"M9.671 4.136a2.34 2.34 0 0 1 4.659 0 2.34 2.34 0 0 0 3.319 1.915 2.34 2.34 0 0 1 2.33 4.033 2.34 2.34 0 0 0 0 3.831 2.34 2.34 0 0 1-2.33 4.033 2.34 2.34 0 0 0-3.319 1.915 2.34 2.34 0 0 1-4.659 0 2.34 2.34 0 0 0-3.32-1.915 2.34 2.34 0 0 1-2.33-4.033 2.34 2.34 0 0 0 0-3.831A2.34 2.34 0 0 1 6.35 6.051a2.34 2.34 0 0 0 3.319-1.915\"/>"
                         "<circle cx=\"12\" cy=\"12\" r=\"3\"/>")}},
        {QStringLiteral("search"),
         {QStringLiteral("<circle cx=\"11\" cy=\"11\" r=\"8\"/><path d=\"m21 21-4.34-4.34\"/>")}},
        {QStringLiteral("play"),
         {QStringLiteral("<path d=\"M7 4.5v15l13-7.5z\"/>"), true}},
        {QStringLiteral("pause"),
         {QStringLiteral("<rect x=\"7\" y=\"4\" width=\"4\" height=\"16\" rx=\"1.2\"/>"
                         "<rect x=\"13\" y=\"4\" width=\"4\" height=\"16\" rx=\"1.2\"/>"), true}},
        {QStringLiteral("next"),
         {QStringLiteral("<path d=\"M5 4.5v15l10-7.5z\"/><rect x=\"17\" y=\"4\" width=\"3\" height=\"16\" rx=\"1.2\"/>"), true}},
        {QStringLiteral("prev"),
         {QStringLiteral("<path d=\"M19 4.5v15L9 12z\"/><rect x=\"4\" y=\"4\" width=\"3\" height=\"16\" rx=\"1.2\"/>"), true}},
        {QStringLiteral("shuffle"),
         {QStringLiteral("<path d=\"m18 14 4 4-4 4\"/><path d=\"m18 2 4 4-4 4\"/>"
                         "<path d=\"M2 18h1.973a4 4 0 0 0 3.3-1.7l5.454-8.6a4 4 0 0 1 3.3-1.7H22\"/>"
                         "<path d=\"M2 6h1.972a4 4 0 0 1 3.6 2.2\"/>"
                         "<path d=\"M22 18h-6.041a4 4 0 0 1-3.3-1.8l-.359-.45\"/>")}},
        {QStringLiteral("repeat"),
         {QStringLiteral("<path d=\"m17 2 4 4-4 4\"/><path d=\"M3 11v-1a4 4 0 0 1 4-4h14\"/>"
                         "<path d=\"m7 22-4-4 4-4\"/><path d=\"M21 13v1a4 4 0 0 1-4 4H3\"/>")}},
        {QStringLiteral("repeatOne"),
         {QStringLiteral("<path d=\"m17 2 4 4-4 4\"/><path d=\"M3 11v-1a4 4 0 0 1 4-4h14\"/>"
                         "<path d=\"m7 22-4-4 4-4\"/><path d=\"M21 13v1a4 4 0 0 1-4 4H3\"/>"
                         "<path d=\"M11 10h1v4\"/>")}},
        {QStringLiteral("volume"),
         {QStringLiteral("<path d=\"M11 5 6 9H2v6h4l5 4z\"/><path d=\"M15.5 8.5a5 5 0 0 1 0 7\"/>"
                         "<path d=\"M18.5 5.5a9 9 0 0 1 0 13\"/>")}},
        {QStringLiteral("history"),
         {QStringLiteral("<path d=\"M3 12a9 9 0 1 0 9-9 9.75 9.75 0 0 0-6.74 2.74L3 8\"/>"
                         "<path d=\"M3 3v5h5\"/><path d=\"M12 7v5l4 2\"/>")}},
        {QStringLiteral("external"),
         {QStringLiteral("<path d=\"M15 3h6v6\"/><path d=\"M10 14 21 3\"/>"
                         "<path d=\"M18 13v6a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2V8a2 2 0 0 1 2-2h6\"/>")}},
        {QStringLiteral("refresh"),
         {QStringLiteral("<path d=\"M21 12a9 9 0 1 1-2.64-6.36\"/><path d=\"M21 3v6h-6\"/>")}},
        {QStringLiteral("close"),
         {QStringLiteral("<path d=\"M18 6 6 18\"/><path d=\"m6 6 12 12\"/>")}},
        {QStringLiteral("minimize"),
         {QStringLiteral("<path d=\"M4 12h16\"/>")}},
        {QStringLiteral("maximize"),
         {QStringLiteral("<rect x=\"5\" y=\"5\" width=\"14\" height=\"14\" rx=\"2\"/>")}},
        {QStringLiteral("restore"),
         {QStringLiteral("<rect x=\"8\" y=\"8\" width=\"12\" height=\"12\" rx=\"2\"/>"
                         "<path d=\"M4 16V5a1 1 0 0 1 1-1h11\"/>")}},
        {QStringLiteral("list"),
         {QStringLiteral("<path d=\"M8 6h13\"/><path d=\"M8 12h13\"/><path d=\"M8 18h13\"/>"
                         "<path d=\"M3 6h.01\"/><path d=\"M3 12h.01\"/><path d=\"M3 18h.01\"/>")}},
        {QStringLiteral("phone"),
         {QStringLiteral("<path d=\"M13.832 16.568a1 1 0 0 0 1.213-.303l.355-.465A2 2 0 0 1 17 15h3a2 2 0 0 1 2 2v3a2 2 0 0 1-2 2A18 18 0 0 1 2 4a2 2 0 0 1 2-2h3a2 2 0 0 1 2 2v3a2 2 0 0 1-.8 1.6l-.468.351a1 1 0 0 0-.292 1.233 14 14 0 0 0 6.392 6.384\"/>")}},
        {QStringLiteral("mail"),
         {QStringLiteral("<path d=\"m22 7-8.991 5.727a2 2 0 0 1-2.009 0L2 7\"/>"
                         "<rect x=\"2\" y=\"4\" width=\"20\" height=\"16\" rx=\"2\"/>")}},
        {QStringLiteral("gamepad"),
         {QStringLiteral("<line x1=\"6\" x2=\"10\" y1=\"11\" y2=\"11\"/><line x1=\"8\" x2=\"8\" y1=\"9\" y2=\"13\"/>"
                         "<line x1=\"15\" x2=\"15.01\" y1=\"12\" y2=\"12\"/><line x1=\"18\" x2=\"18.01\" y1=\"10\" y2=\"10\"/>"
                         "<path d=\"M17.32 5H6.68a4 4 0 0 0-3.978 3.59c-.006.052-.01.101-.017.152C2.604 9.416 2 14.456 2 16a3 3 0 0 0 3 3c1 0 1.5-.5 2-1l1.414-1.414A2 2 0 0 1 9.828 16h4.344a2 2 0 0 1 1.414.586L17 18c.5.5 1 1 2 1a3 3 0 0 0 3-3c0-1.545-.604-6.584-.685-7.258-.007-.05-.011-.1-.017-.151A4 4 0 0 0 17.32 5\"/>")}},
        {QStringLiteral("image"),
         {QStringLiteral("<rect width=\"18\" height=\"18\" x=\"3\" y=\"3\" rx=\"2\" ry=\"2\"/>"
                         "<circle cx=\"9\" cy=\"9\" r=\"2\"/>"
                         "<path d=\"m21 15-3.086-3.086a2 2 0 0 0-2.828 0L6 21\"/>")}},
        {QStringLiteral("message"),
         {QStringLiteral("<path d=\"M7.9 20A9 9 0 1 0 4 16.1L2 22Z\"/>")}},
        {QStringLiteral("bilibili"),
         {QStringLiteral("<path d=\"m17 2-5 5-5-5\"/><rect width=\"20\" height=\"15\" x=\"2\" y=\"7\" rx=\"2\"/>")}},
        {QStringLiteral("github"),
         {QStringLiteral("<path d=\"M15 22v-4a4.8 4.8 0 0 0-1-3.5c3 0 6-2 6-5.5.08-1.25-.27-2.48-1-3.5.28-1.15.28-2.35 0-3.5 0 0-1 0-3 1.5-2.64-.5-5.36-.5-8 0C6 2 5 2 5 2c-.3 1.15-.3 2.35 0 3.5A5.403 5.403 0 0 0 4 9c0 3.5 3 5.5 6 5.5-.39.49-.68 1.05-.85 1.65-.17.6-.22 1.23-.15 1.85v4\"/>"
                         "<path d=\"M9 18c-4.51 2-5-2-7-2\"/>")}},
        {QStringLiteral("douyin"),
         {QStringLiteral("<path d=\"m16 13 5.223 3.482a.5.5 0 0 0 .777-.416V7.87a.5.5 0 0 0-.752-.432L16 10.5\"/>"
                         "<rect x=\"2\" y=\"6\" width=\"14\" height=\"12\" rx=\"2\"/>")}},
        {QStringLiteral("code"),
         {QStringLiteral("<path d=\"m16 18 6-6-6-6\"/><path d=\"m8 6-6 6 6 6\"/>")}},
        {QStringLiteral("cloudSun"),
         {QStringLiteral("<path d=\"M12 2v2\"/><path d=\"m4.93 4.93 1.41 1.41\"/><path d=\"M20 12h2\"/>"
                         "<path d=\"m19.07 4.93-1.41 1.41\"/>"
                         "<path d=\"M15.947 12.65a4 4 0 0 0-5.925-4.128\"/>"
                         "<path d=\"M13 22H7a5 5 0 1 1 4.9-6H13a3 3 0 0 1 0 6Z\"/>")}},
        {QStringLiteral("logout"),
         {QStringLiteral("<path d=\"M9 21H5a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h4\"/>"
                         "<path d=\"m16 17 5-5-5-5\"/><path d=\"M21 12H9\"/>")}},
        {QStringLiteral("edit"),
         {QStringLiteral("<path d=\"M12 20h9\"/>"
                         "<path d=\"M16.376 3.622a1 1 0 0 1 3.002 3.002L7.368 18.635a2 2 0 0 1-.855.506l-2.872.838a.5.5 0 0 1-.62-.62l.838-2.872a2 2 0 0 1 .506-.854z\"/>")}},
        {QStringLiteral("key"),
         {QStringLiteral("<path d=\"M2.586 17.414A2 2 0 0 0 2 18.828V21a1 1 0 0 0 1 1h3a1 1 0 0 0 1-1v-1a1 1 0 0 1 1-1h1a1 1 0 0 0 1-1v-1a1 1 0 0 1 1-1h.172a2 2 0 0 0 1.414-.586l.814-.814a6.5 6.5 0 1 0-4-4z\"/>"
                         "<circle cx=\"16.5\" cy=\"7.5\" r=\".5\"/>")}},
        {QStringLiteral("check"),
         {QStringLiteral("<path d=\"M20 6 9 17l-5-5\"/>")}},
        {QStringLiteral("trash"),
         {QStringLiteral("<path d=\"M10 11v6\"/><path d=\"M14 11v6\"/>"
                         "<path d=\"M19 6v14a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2V6\"/>"
                         "<path d=\"M3 6h18\"/><path d=\"M8 6V4a2 2 0 0 1 2-2h4a2 2 0 0 1 2 2v2\"/>")}},
        {QStringLiteral("info"),
         {QStringLiteral("<circle cx=\"12\" cy=\"12\" r=\"10\"/><path d=\"M12 16v-4\"/><path d=\"M12 8h.01\"/>")}},
        {QStringLiteral("float"),
         {QStringLiteral("<rect x=\"3\" y=\"5\" width=\"18\" height=\"14\" rx=\"2\"/>"
                         "<rect x=\"12\" y=\"11\" width=\"7\" height=\"6\" rx=\"1\"/>")}},
        {QStringLiteral("calendar"),
         {QStringLiteral("<path d=\"M8 2v4\"/><path d=\"M16 2v4\"/>"
                         "<rect width=\"18\" height=\"18\" x=\"3\" y=\"4\" rx=\"2\"/><path d=\"M3 10h18\"/>")}},
        {QStringLiteral("calculator"),
         {QStringLiteral("<rect width=\"16\" height=\"20\" x=\"4\" y=\"2\" rx=\"2\"/>"
                         "<line x1=\"8\" x2=\"16\" y1=\"6\" y2=\"6\"/><line x1=\"16\" x2=\"16\" y1=\"14\" y2=\"18\"/>"
                         "<path d=\"M16 10h.01\"/><path d=\"M12 10h.01\"/><path d=\"M8 10h.01\"/>"
                         "<path d=\"M12 14h.01\"/><path d=\"M8 14h.01\"/><path d=\"M12 18h.01\"/><path d=\"M8 18h.01\"/>")}},
        {QStringLiteral("baseConvert"),
         {QStringLiteral("<rect x=\"14\" y=\"14\" width=\"4\" height=\"6\" rx=\"2\"/>"
                         "<rect x=\"6\" y=\"4\" width=\"4\" height=\"6\" rx=\"2\"/>"
                         "<path d=\"M6 20h4\"/><path d=\"M14 10h4\"/><path d=\"M6 14h2v6\"/><path d=\"M14 4h2v6\"/>")}},
        {QStringLiteral("activity"),
         {QStringLiteral("<path d=\"M22 12h-2.48a2 2 0 0 0-1.93 1.46l-2.35 8.36a.25.25 0 0 1-.48 0L9.24 2.18a.25.25 0 0 0-.48 0l-2.35 8.36A2 2 0 0 1 4.49 12H2\"/>")}},
        {QStringLiteral("units"),
         {QStringLiteral("<path d=\"M21.3 15.3a2.4 2.4 0 0 1 0 3.4l-2.6 2.6a2.4 2.4 0 0 1-3.4 0L2.7 8.7a2.41 2.41 0 0 1 0-3.4l2.6-2.6a2.41 2.41 0 0 1 3.4 0Z\"/>"
                         "<path d=\"m14.5 12.5 2-2\"/><path d=\"m11.5 9.5 2-2\"/>"
                         "<path d=\"m8.5 6.5 2-2\"/><path d=\"m17.5 15.5 2-2\"/>")}},
        {QStringLiteral("backspace"),
         {QStringLiteral("<path d=\"M10 5a2 2 0 0 0-1.344.519l-6.328 5.74a1 1 0 0 0 0 1.481l6.328 5.741A2 2 0 0 0 10 19h10a2 2 0 0 0 2-2V7a2 2 0 0 0-2-2z\"/>"
                         "<path d=\"m12 9 6 6\"/><path d=\"m18 9-6 6\"/>")}},
    };
    return defs;
}

QString buildSvg(const IconDef &def, const QColor &color, qreal strokeWidth)
{
    const QString hex = color.name(QColor::HexRgb);
    const QString opacity = color.alpha() < 255
        ? QStringLiteral(" stroke-opacity=\"%1\"").arg(color.alphaF(), 0, 'f', 3)
        : QString();

    QString body = def.paths;
    if (def.filled) body.replace(QStringLiteral("<path"), QStringLiteral("<path fill=\"%1\"").arg(hex));
    if (def.filled) body.replace(QStringLiteral("<rect"), QStringLiteral("<rect fill=\"%1\"").arg(hex));

    return QStringLiteral(
               "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 24 24\" "
               "fill=\"none\" stroke=\"%1\" stroke-width=\"%2\"%3 "
               "stroke-linecap=\"round\" stroke-linejoin=\"round\">%4</svg>")
        .arg(hex)
        .arg(strokeWidth, 0, 'f', 2)
        .arg(opacity)
        .arg(body);
}

} // namespace

namespace Icons {

QIcon get(const QString &name, const QColor &color, int size, qreal strokeWidth)
{
    const QColor actual = color.isValid() ? color : QColor(0xF2, 0xF5, 0xF7);
    const qreal dpr = qApp && qApp->primaryScreen() ? qApp->primaryScreen()->devicePixelRatio() : 1.0;
    const QString key = name + QLatin1Char('|') + actual.name(QColor::HexArgb) + QLatin1Char('|')
        + QString::number(size) + QLatin1Char('|') + QString::number(strokeWidth) + QLatin1Char('|')
        + QString::number(dpr);

    static QHash<QString, QIcon> cache;
    const auto hit = cache.constFind(key);
    if (hit != cache.constEnd()) return hit.value();

    const auto def = definitions().constFind(name);
    if (def == definitions().constEnd()) return QIcon();

    QSvgRenderer renderer(buildSvg(def.value(), actual, strokeWidth).toUtf8());
    const int pixels = qMax(1, qRound(size * dpr));

    QPixmap pixmap(pixels, pixels);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    // 按物理像素显式指定渲染区域，避免高 DPI 下 SVG 只绘制左上角导致图标残缺
    renderer.render(&painter, QRectF(0, 0, pixels, pixels));
    painter.end();

    pixmap.setDevicePixelRatio(dpr);
    const QIcon icon(pixmap);
    cache.insert(key, icon);
    return icon;
}

QIcon appIcon(int size)
{
    // 优先用站点图标（assets/favicon.ico，编译进资源 :/favicon.ico）；
    // 资源缺失或格式不支持时再回退到自绘的占位图标
    const QPixmap brand = QIcon(QStringLiteral(":/favicon.ico")).pixmap(size, size);
    if (!brand.isNull()) return QIcon(brand);

    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF body(2, 2, size - 4, size - 4);
    QLinearGradient gradient(body.topLeft(), body.bottomRight());
    gradient.setColorAt(0.0, QColor(0x7F, 0xE0, 0xEE));
    gradient.setColorAt(1.0, QColor(0x2E, 0x8E, 0x9E));
    painter.setPen(Qt::NoPen);
    painter.setBrush(gradient);
    painter.drawRoundedRect(body, size * 0.24, size * 0.24);

    QFont font;
    font.setBold(true);
    font.setPixelSize(int(size * 0.52));
    painter.setFont(font);
    painter.setPen(QColor(0x08, 0x20, 0x26));
    painter.drawText(body, Qt::AlignCenter, QStringLiteral("H"));
    painter.end();

    return QIcon(pixmap);
}

} // namespace Icons
