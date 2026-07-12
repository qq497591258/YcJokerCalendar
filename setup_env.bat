@echo off
chcp 65001 >nul
echo ============================================
echo    YC知岁日历 构建环境自动安装助手
echo    (duilib + SQLite3 + Win32 API)
echo ============================================
echo.
echo 本脚本将帮助你下载并安装以下工具：
echo.
echo   1. Visual Studio Build Tools 2022 (C++ 编译器)
echo   2. CMake (构建系统)
echo.
echo 依赖库已内置，无需额外安装：
echo   - duilib (DirectUI 界面库, 3rdparty/duilib/)
echo   - SQLite3 (数据库, 3rdparty/sqlite3/)
echo   - MinHook (API Hook, 3rdparty/minhook/)
echo.
echo ============================================

:MENU
echo.
echo 请选择操作：
echo   [1] 下载 Visual Studio Build Tools 2022
echo   [2] 下载 CMake
echo   [3] 检查已安装工具
echo   [4] 开始编译 YcJokerCalendar
echo   [0] 退出
echo.

set /p choice="请输入选项: "

if "%choice%"=="1" goto INSTALL_VS
if "%choice%"=="2" goto INSTALL_CMAKE
if "%choice%"=="3" goto CHECK
if "%choice%"=="4" goto BUILD
if "%choice%"=="0" exit /b 0
goto MENU

:INSTALL_VS
echo.
echo 正在打开 Visual Studio Build Tools 下载页面...
echo 请在浏览器中下载并安装，安装时勾选 "使用C++的桌面开发"
start https://visualstudio.microsoft.com/zh-hans/visual-cpp-build-tools/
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

echo.
echo ===== 检查内置依赖 =====

if exist "3rdparty\duilib\DuiLib\UIlib.h" (
    echo ✅ duilib: 已找到
) else (
    echo ❌ duilib: 未找到 (3rdparty\duilib\)
)

if exist "3rdparty\sqlite3\sqlite-amalgamation-3470000\sqlite3.h" (
    echo ✅ SQLite3: 已找到
) else (
    echo ❌ SQLite3: 未找到 (3rdparty\sqlite3\)
)

if exist "3rdparty\minhook\include\MinHook.h" (
    echo ✅ MinHook: 已找到
) else (
    echo ❌ MinHook: 未找到 (3rdparty\minhook\)
)

echo.
pause
goto MENU

:BUILD
echo.
echo 启动编译...
call build.bat
goto MENU
