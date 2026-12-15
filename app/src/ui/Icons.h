#pragma once

/**
 * 图标工厂：内置 lucide 风格线性 SVG，运行期按主题色渲染成 QIcon。
 * 不依赖系统图标主题，Windows / Ubuntu 视觉完全一致。
 */

#include <QColor>
#include <QIcon>
#include <QString>

namespace Icons {

QIcon get(const QString &name,
          const QColor &color = QColor(0xF2, 0xF5, 0xF7),
          int size = 20,
          qreal strokeWidth = 2.0);

/** 应用图标：优先使用资源里的站点图标（:/favicon.ico），失败时回退为自绘字母 H */
QIcon appIcon(int size = 256);

} // namespace Icons
