@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul
echo ============================================
echo    WinCal Build Script
echo ============================================
echo.

REM ========== Config ==========
set QT_PATH=E:\Qt\6.11.1\msvc2022_64
set CMAKE_PATH=E:\Qt\Tools\CMake_64\bin\cmake.exe
set NINJA_PATH=E:\Qt\Tools\Ninja\ninja.exe

REM ========== Check Environment ==========
echo [1/5] Checking build environment...

if not exist "%QT_PATH%\bin\qmake.exe" (
    echo [ERROR] Qt not found! Please set QT_PATH
    echo    Current: %QT_PATH%
    pause
    exit /b 1
)
echo [OK] Qt path: %QT_PATH%

"%CMAKE_PATH%" --version >nul 2>&1
if errorlevel 1 (
    echo [ERROR] CMake not found! Please set CMAKE_PATH
    pause
    exit /b 1
)
echo [OK] CMake ready

REM ========== Setup MSVC ==========
echo.
echo [2/5] Setting up MSVC environment...

set VSBAT=D:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat
if not exist "!VSBAT!" set "VSBAT=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "!VSBAT!" set "VSBAT=C:\Program Files\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not exist "!VSBAT!" set "VSBAT=C:\Program Files (x86)\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "!VSBAT!" set "VSBAT=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"

if not exist "!VSBAT!" (
    echo [ERROR] vcvars64.bat not found! Please install Visual Studio Build Tools
    pause
    exit /b 1
)

call "!VSBAT!"
echo [OK] MSVC environment loaded

REM ========== CMake Configure ==========
echo.
echo [3/5] CMake configure...

if exist build rmdir /s /q build
mkdir build

"%CMAKE_PATH%" -B build -DCMAKE_PREFIX_PATH=%QT_PATH% -G "Ninja" -DCMAKE_MAKE_PROGRAM=%NINJA_PATH% -DCMAKE_BUILD_TYPE=Release
if !ERRORLEVEL! neq 0 goto :cmake_failed
echo [OK] CMake configure success
goto :cmake_done

:cmake_failed
echo.
echo [ERROR] CMake configure failed!
echo    Possible reasons:
echo    1. Qt path is incorrect (current: %QT_PATH%)
echo    2. MSVC environment not loaded correctly
echo    3. Missing required Qt modules
pause
exit /b 1

:cmake_done

REM ========== Build ==========
echo.
echo [4/5] Building WinCal...

"%CMAKE_PATH%" --build build --config Release
if !ERRORLEVEL! neq 0 goto :build_failed
echo [OK] Build success
goto :build_done

:build_failed
echo.
echo [ERROR] Build failed! Check error messages above
pause
exit /b 1

:build_done

REM ========== Deploy Qt Dependencies ==========
echo.
echo [5/5] Deploying Qt runtime dependencies...

set PATH=%QT_PATH%\bin;%PATH%

cd build
windeployqt --release --no-translations --no-opengl-sw WinCal.exe
cd ..

if exist build\WinCal.exe (
    echo.
    echo ============================================
    echo    Build Complete!
    echo ============================================
    echo.
    echo    Executable: %CD%\build\WinCal.exe
    echo.
    echo    You can copy all files in the build directory
    echo    to any location and run WinCal.exe
    echo.
) else (
    echo.
    echo [ERROR] WinCal.exe not found after build
)

pause
endlocal
