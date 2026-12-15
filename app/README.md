# Heson Desktop（C++17 + Qt6 Widgets）

纯原生桌面客户端，无 WebEngine / WebView / 任何网页套壳。UI 对齐现有网页：固定深色、青蓝主色（`#5EC8D8`）、玻璃拟态卡片、圆角与分层阴影；业务全部复用现有后端接口。

## 目录结构

```
app/
├── CMakeLists.txt
├── assets/
│   ├── style.qss        # 全部视觉样式（顶部集中标注配色 / 圆角令牌）
│   └── bg.jpg           # 内置壁纸（运行期降采样模糊 + 遮罩）
└── src/
    ├── main.cpp         # 应用入口：高 DPI、字体、QSS
    ├── config.h         # 后端地址、接口路径、配色令牌、版本号
    ├── core/
    │   ├── Models.h         # Song / User 数据模型
    │   ├── AppSettings.*    # 本地配置缓存（窗口、页面、音量、会话、播放历史）
    │   ├── NetClient.*      # 网络单例：token、超时、统一信封解析
    │   ├── ApiService.*     # 业务接口层：账号 / 音乐 / 统计
    │   └── PlayerEngine.*   # 全局播放核心：队列、随机 / 循环、音量
    ├── ui/
    │   ├── Icons.*          # 内置 SVG 图标（双端一致）
    │   ├── Widgets.*        # 玻璃卡片、异步图片、头像、排行榜、提示、磨砂弹窗
    │   ├── MainWindow.*     # 无边框圆角窗口、导航、页面栈、粒子特效、提示
    │   ├── PlayerBar.*      # 音乐页底部播放条
    │   ├── MiniPlayer.*     # 迷你悬浮播放器
    │   ├── SettingsDialog.* # 个性化设置（遮罩 / 卡片透明度 / 玻璃高光 / 搜索联想 / 粒子）
    │   └── LoginDialog.*    # 登录 / 注册弹窗
    └── pages/
        ├── HomePage.*       # 时钟、固定倒数日、快捷入口、搜索（联想 + 历史）、关于我
        ├── MusicPage.*      # 曲库 / 搜索 / 加载更多 / 播放
        ├── ProfilePage.*    # 个人信息、签名、改名、改密、退出
        ├── ToolsPage.*      # 计算器、进制、日期、BMI、单位换算
        ├── GamesPage.*      # 贪吃蛇 / 2048 / Dino Run + 服务端排行榜
        ├── GomokuPanel.*    # 联机五子棋：大厅 / 邀请 / 等待 / 棋盘 / 胜率榜
        ├── LotteryPage.*    # 抽签 / 随机摇号
        ├── CountdownPage.*  # 倒数日 / 正数日（新增、编辑、固定、删除）
        └── WallpaperPage.*  # 与网页同步的壁纸切换（默认 / 图片 / 视频 / 纯色）
```

## Ubuntu 26.04 构建

```bash
sudo apt update
sudo apt install -y build-essential cmake \
    qt6-base-dev qt6-multimedia-dev qt6-svg-dev \
    libgl1-mesa-dev fonts-noto-cjk

cd app
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/heson-desktop
```

说明：

- Qt 6.4+（Ubuntu 26.04 系统 Qt6 可直接编译）。
- 音乐播放依赖 Qt6 Multimedia 后端（Ubuntu 上通常是 GStreamer / FFmpeg 插件）。若无声，安装 `gstreamer1.0-plugins-good gstreamer1.0-plugins-bad gstreamer1.0-libav`。
- 中文显示依赖系统 CJK 字体（`fonts-noto-cjk`），缺失时自动回退到其他候选字体。

## Windows 构建

1. 安装 Qt 6.4+（MSVC 或 MinGW）与 CMake。
2. 直接运行一键脚本（自动判断 MinGW / MSVC 套件，编译 + windeployqt + 打包 zip）：

```bat
build-windows.bat "C:\Qt\6.8.1\mingw_64"
build-windows.bat "C:\Qt\6.8.1\msvc2022_64"
```

产出 `dist-windows\`（可直接拷到任意 Windows 机器运行，无需安装 Qt）和 `heson-desktop-windows.zip`。

3. 手动方式：

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="C:/Qt/6.x.x/msvc2019_64"
cmake --build build --config Release
windeployqt build/Release/heson-desktop.exe
```

4. MSVC 已通过 CMake 自动加 `/utf-8`（源码为 UTF-8 中文），不需要额外设置。

## 运行配置

后端地址默认与站点同源 `https://heson.top`（`/api/**` 由 nginx 转发到后端），头像等静态资源同样走 `https://heson.top`，需要直连其他地址时用环境变量覆盖：

```bash
HESON_API_BASE=https://heson.top \
HESON_SITE_BASE=https://heson.top \
./build/heson-desktop
```

- 本地调试可临时覆盖为 `HESON_API_BASE=http://127.0.0.1:3001`（需重启客户端生效）。

- 首页、工具页可匿名浏览；音乐库与个人信息需要登录（与网页鉴权规则一致）。
- 本地缓存使用 `QSettings`：窗口尺寸 / 最大化、上次页面、音量、播放模式、播放历史、登录会话。
- 头像 / 封面按需异步加载并缓存，失败不重复请求，自动回退为渐变首字头像 / 音符占位。

## 视觉与 Wayland 说明

- 窗口为无边框圆角窗体，阴影与壁纸由 `ShellWidget` 自绘；卡片使用三层白色渐变 + 内侧高光描边实现玻璃感，不依赖合成器的 blur-behind。
- 壁纸先按窗口比例裁切，再在 1/4 分辨率下做三次盒式模糊、提高饱和度并轻微压暗，接近网页毛玻璃质感；壁纸来源、遮罩与卡片透明度均与后端账号同步。视频壁纸使用 Qt6 Multimedia 解码播放（跟随源帧率，解码失败自动回退封面图）。
- 如特定合成器对窗口 alpha 支持不完整，可设置 `HESON_SOLID_BG=1` 强制回退为深色纯色背景（阴影保留）。
- 高 DPI 使用 `PassThrough` 缩放策略，Windows 125% / 150% 与 Ubuntu 分数缩放均保持比例。
- 窗口拖动使用 `startSystemMove()`，边缘缩放使用 `startSystemResize()`，同时兼容 X11 与 Wayland。

## 已实现功能

- 启动加载动画、后端连通性检测（30 秒轮询）、请求失败 / 重试 / 空状态。
- 顶部导航：首页 / 抽签 / 工具；右上角为天气、服务状态与「头像 + 用户名」账号菜单（个人信息 / 注销登录）。
- 首页：实时时钟与日期（含农历）、固定型倒数日、四种搜索引擎、搜索联想与搜索历史、快捷入口、关于我与版本号；布局与 heson.top 一致；点击「关于我」在客户端内打开更新日志页（读取站点 `/changelog/data.js`，不跳浏览器）。
- 小游戏：客户端内原生贪吃蛇、2048、Dino Run 与联机五子棋；成绩提交与排行榜对接 `/api/game/score/*`，规则与网页 `/games/` 一致；仅使用键盘操作，不显示方向键面板。
- 五子棋：在线用户、邀请 / 接受 / 拒绝、15×15 棋盘（5 种棋盘主题）、求和 / 认输 / 再来一局、胜率榜与历史交手，1.5 秒轮询同步。
- 抽签：名单随机抽签（自动保存名单）与指定范围随机摇号（允许 / 不重复、记录与清空），与网页 `/lottery/` 行为一致。
- 倒数日：新增、编辑、删除、固定到首页（最多 3 个），支持每月 / 每年重复、正数日与艺术字，数据全部来自 `/api/countdown/*`。
- 个性化设置：背景遮罩、卡片模糊度（卡片透明度固定 3%）、玻璃高光（大小 / 强度）、时钟字体、搜索联想、首页区块显隐、鼠标跟随粒子；滑块支持点击轨道直接跳转并继续拖动；登录后与后端 `/api/settings` 双向同步。
- 统一毛玻璃：首页卡片、搜索框、左上导航栏、右上状态 chip、首页四个快捷图标与底部播放条共用 `Ui::paintGlass`（背景模糊 + 3% 白底 + 1px 描边）；模糊度 0–20px，底图按窗口 1/4 的低分辨率采样后放大（对齐网页 `backdrop-filter: blur(Npx) saturate(140%)` 的观感），视频壁纸下每秒用当前帧刷新一次。
- 界面缩放：默认 130%（实际显示 150%），按等差换算——设置值统一放大 20 个百分点（130%→150%、120%→140%、110%→130%），可切换 90%–130%，重启客户端后生效；设置内提供「重启应用」按钮。
- 壁纸切换：默认 / 站点图片 / 站点视频 / 纯色，列表与缩略图来自站点与后端；视频壁纸用 QVideoSink 解码到自绘视频层（不使用原生视频窗口，避免遮挡 UI），帧转换（4K `toImage` + 缩放）在独立的 `heson-video` 线程完成，UI 忙时丢弃未绘制帧，既不降帧也不会让 4K 帧转换卡住界面；播放与网页端一致走后端 `GET /api/wallpaper/video?src=...` 的 HTTP Range 流（服务器已把 `/videos/` 同名文件转码压小），失败时回退站点直链，再失败回退后端封面；保存后写入 `/api/settings`。
- 个人信息：支持编辑用户名 / 手机号 / 邮箱并同步服务器；注册时间只读；提供修改密码、退出登录与注销账号（需密码确认）。
- 音乐：登录后加载曲库、防抖搜索、分页加载、封面懒加载、点击播放、进度拖拽、音量、上一首 / 下一首、随机 / 列表循环 / 单曲循环、播放历史、迷你悬浮播放器。
- 个人信息：头像、角色徽章、签名、用户 ID / 用户名 / 手机号 / 邮箱 / 注册时间；资料可编辑并同步服务器（注册时间只读），支持修改密码、退出登录与注销账号。
- 工具：四则运算计算器、任意精度进制转换、日期差与日期推算、BMI、长度 / 重量 / 字节换算。
- 登录 / 注册弹窗，会话失效自动清理并提示。

## 扩展方式

- 新页面：在 `src/pages` 增加 Page 类，`config.h` 补接口常量，`ApiService` 补语义化方法，`MainWindow::buildPages()` 注册并加导航项即可。
- 改配色 / 圆角：只改 `assets/style.qss` 顶部注释对应的数值；`config.h` 的 `Color` 命名空间供自绘控件与图标使用。
- 接口地址、接口路径统一在 `config.h`，不在页面里写死。
