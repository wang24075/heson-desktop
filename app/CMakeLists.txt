cmake_minimum_required(VERSION 3.21)

project(HesonDesktop VERSION 1.0.0 LANGUAGES CXX)

# ---------------------------------------------------------------------------
# 基础编译配置：C++17，Qt 元对象 / 资源自动处理
# Ubuntu 26.04 系统 Qt6 与 Windows 离线 Qt6 均可直接使用本脚本
# ---------------------------------------------------------------------------
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Widgets Network Multimedia MultimediaWidgets Svg)

qt_standard_project_setup()

qt_add_executable(heson-desktop
    src/main.cpp

    src/core/AppSettings.h
    src/core/AppSettings.cpp
    src/core/NetClient.h
    src/core/NetClient.cpp
    src/core/ApiService.h
    src/core/ApiService.cpp
    src/core/PlayerEngine.h
    src/core/PlayerEngine.cpp

    src/ui/Icons.h
    src/ui/Icons.cpp
    src/ui/Widgets.h
    src/ui/Widgets.cpp
    src/ui/PlayerBar.h
    src/ui/PlayerBar.cpp
    src/ui/MiniPlayer.h
    src/ui/MiniPlayer.cpp
    src/ui/LoginDialog.h
    src/ui/LoginDialog.cpp
    src/ui/SettingsDialog.h
    src/ui/SettingsDialog.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp

    src/pages/HomePage.h
    src/pages/HomePage.cpp
    src/pages/MusicPage.h
    src/pages/MusicPage.cpp
    src/pages/ProfilePage.h
    src/pages/ProfilePage.cpp
    src/pages/ToolsPage.h
    src/pages/ToolsPage.cpp

    src/pages/GamesPage.h
    src/pages/GamesPage.cpp
    src/pages/GomokuPanel.h
    src/pages/GomokuPanel.cpp
    src/pages/WallpaperPage.h
    src/pages/WallpaperPage.cpp
    src/pages/LotteryPage.h
    src/pages/LotteryPage.cpp
    src/pages/CountdownPage.h
    src/pages/CountdownPage.cpp
    src/pages/ChangelogPage.h
    src/pages/ChangelogPage.cpp
)

# 资源：样式表 + 内置壁纸 + 程序图标（对应 :/style.qss、:/bg.jpg、:/favicon.ico）
qt_add_resources(heson-desktop "app_assets"
    PREFIX "/"
    BASE "assets"
    FILES
        assets/style.qss
        assets/bg.jpg
        assets/favicon.ico
)

target_include_directories(heson-desktop PRIVATE src)

target_link_libraries(heson-desktop PRIVATE
    Qt6::Widgets
    Qt6::Network
    Qt6::Multimedia
    Qt6::MultimediaWidgets
    Qt6::Svg
)

set_target_properties(heson-desktop PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE FALSE
    OUTPUT_NAME "heson-desktop"
)

# Windows / MSVC：源码是 UTF-8 中文，必须显式声明，否则界面文字会乱码
if (MSVC)
    target_compile_options(heson-desktop PRIVATE /utf-8)
endif()

include(GNUInstallDirs)
install(TARGETS heson-desktop RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Linux：安装应用图标与 .desktop 启动项，应用菜单 / 坞站才会显示 favicon 图标
# （窗口与任务栏图标由 QApplication::setWindowIcon 在运行期设置）
if (UNIX AND NOT APPLE)
    install(FILES assets/favicon.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps
            RENAME heson-desktop.png)
    install(FILES packaging/heson-desktop.desktop
            DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
endif()
