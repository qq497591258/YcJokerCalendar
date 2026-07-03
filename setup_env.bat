@echo off
chcp 65001 >nul
echo ============================================
echo    WinCal 构建环境自动安装助手
echo ============================================
echo.
echo 本脚本将帮助你下载并安装以下工具：
echo.
echo   1. Visual Studio Build Tools 2022 (C++ 编译器)
echo   2. Qt 6 (GUI 框架)
echo   3. CMake (构建系统)
echo.
echo ============================================

:MENU
echo.
echo 请选择操作：
echo   [1] 下载 Visual Studio Build Tools 2022
echo   [2] 下载 Qt 在线安装器
echo   [3] 下载 CMake
echo   [4] 检查已安装工具
echo   [5] 开始编译 WinCal
echo   [0] 退出
echo.

set /p choice="请输入选项: "

if "%choice%"=="1" goto INSTALL_VS
if "%choice%"=="2" goto INSTALL_QT
if "%choice%"=="3" goto INSTALL_CMAKE
if "%choice%"=="4" goto CHECK
if "%choice%"=="5" goto BUILD
if "%choice%"=="0" exit /b 0
goto MENU

:INSTALL_VS
echo.
echo 正在打开 Visual Studio Build Tools 下载页面...
echo 请在浏览器中下载并安装，安装时勾选 "使用C++的桌面开发"
start https://visualstudio.microsoft.com/zh-hans/visual-cpp-build-tools/
goto MENU

:INSTALL_QT
echo.
echo 正在打开 Qt 下载页面...
echo 请下载 Qt 在线安装器，安装时选择:
echo   - Qt 6.x 最新LTS版本
echo   - 组件: MSVC 2019/2022 64-bit
start https://www.qt.io/download-qt-installer
goto MENU

:INSTALL_CMAKE
echo.
echo 正在打开 CMake 下载页面...
echo 下载 .msi 安装包，安装时勾选 "Add CMake to system PATH"
start https://cmake.org/download/
goto MENU

:CHECK
echo.
echo ===== 检查已安装工具 =====

where cl.exe >nul 2>&1
if not errorlevel 1 (
    echo ✅ MSVC 编译器: 已找到
    cl.exe 2>&1 | findstr "Microsoft"
) else (
    echo ❌ MSVC 编译器: 未找到 (需要先运行 vcvars64.bat)
)

where cmake >nul 2>&1
if not errorlevel 1 (
    echo ✅ CMake: 已找到
    cmake --version 2>&1 | findstr "cmake version"
) else (
    echo ❌ CMake: 未找到
)

where qmake >nul 2>&1
if not errorlevel 1 (
    echo ✅ Qt qmake: 已找到
    qmake --version 2>&1
) else (
    echo ❌ Qt qmake: 未找到
    echo    搜索常见路径...
    dir /b "C:\Qt\6*\msvc*\bin\qmake.exe" 2>nul
    dir /b "D:\Qt\6*\msvc*\bin\qmake.exe" 2>nul
)

echo.
pause
goto MENU

:BUILD
echo.
echo 启动编译...
call build.bat
goto MENU
