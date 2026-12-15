@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul

rem ===========================================================================
rem  Windows 一键构建：生成 heson-desktop.exe，并用 windeployqt 打包成免安装目录
rem
rem  用法（在 Windows 上双击，或命令行执行）：
rem      build-windows.bat "C:\Qt\6.8.1\mingw_64"
rem      build-windows.bat "C:\Qt\6.8.1\msvc2022_64"
rem  也可以先设置环境变量 QT_DIR，再直接运行 build-windows.bat
rem
rem  依赖：
rem    - Qt 6.4+（官方在线安装器，需勾选 Qt Multimedia / Qt Svg 及对应编译器套件）
rem    - CMake 3.21+
rem    - MinGW 套件自带 mingw32-make；MSVC 套件需要 Visual Studio 生成工具
rem ===========================================================================

set "QTDIR=%~1"
if "%QTDIR%"=="" set "QTDIR=%QT_DIR%"
if "%QTDIR%"=="" (
    echo [ERROR] Qt kit path is required, for example:
    echo         build-windows.bat "C:\Qt\6.8.1\mingw_64"
    exit /b 1
)
if not exist "%QTDIR%\bin\windeployqt.exe" (
    echo [ERROR] windeployqt.exe not found under "%QTDIR%\bin"
    echo         Please pass the Qt kit directory, not the Qt root.
    exit /b 1
)

set "ROOT=%~dp0"
set "BUILDDIR=%ROOT%build-win"
set "DIST=%ROOT%dist-windows"

rem --- Detect kit type -------------------------------------------------------
set "IS_MSVC=0"
echo %QTDIR% | findstr /i "msvc" >nul && set "IS_MSVC=1"

if "%IS_MSVC%"=="1" (
    set "GEN=-G "Visual Studio 17 2022" -A x64"
) else (
    rem MinGW kit: add Qt bundled mingw toolchain to PATH (g++ / mingw32-make)
    for /d %%D in ("%QTDIR%\..\..\Tools\mingw*") do set "MINGW=%%~fD"
    if defined MINGW set "PATH=!MINGW!\bin;%PATH%"
    set "GEN=-G "MinGW Makefiles""
)

echo [1/4] Configure CMake ^(Qt: %QTDIR%^)
cmake -S "%ROOT%" -B "%BUILDDIR%" %GEN% -DCMAKE_PREFIX_PATH="%QTDIR%" -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 goto :fail

echo [2/4] Build
cmake --build "%BUILDDIR%" --config Release --parallel
if errorlevel 1 goto :fail

rem --- Locate exe (MSVC: Release subdir, MinGW: root) ------------------------
set "EXE="
if exist "%BUILDDIR%\Release\heson-desktop.exe" set "EXE=%BUILDDIR%\Release\heson-desktop.exe"
if exist "%BUILDDIR%\heson-desktop.exe" set "EXE=%BUILDDIR%\heson-desktop.exe"
if "%EXE%"=="" (
    echo [ERROR] Build finished but heson-desktop.exe was not found.
    goto :fail
)

echo [3/4] Deploy Qt runtime ^(windeployqt^)
if exist "%DIST%" rmdir /s /q "%DIST%"
mkdir "%DIST%"
copy /y "%EXE%" "%DIST%\" >nul
"%QTDIR%\bin\windeployqt.exe" --release --no-translations "%DIST%\heson-desktop.exe"
if errorlevel 1 goto :fail

echo [4/4] Package zip
if exist "%ROOT%heson-desktop-windows.zip" del /q "%ROOT%heson-desktop-windows.zip"
powershell -NoProfile -Command "Compress-Archive -Path '%DIST%\*' -DestinationPath '%ROOT%heson-desktop-windows.zip' -Force"
if errorlevel 1 goto :fail

echo.
echo Done:
echo   Portable folder: %DIST%
echo   Zip package    : %ROOT%heson-desktop-windows.zip
echo Copy the dist-windows folder to any Windows machine and run heson-desktop.exe (Qt not required).
exit /b 0

:fail
echo.
echo [FAILED] Build aborted, check the error messages above.
exit /b 1
