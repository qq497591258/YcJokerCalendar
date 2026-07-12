@echo off
setlocal enabledelayedexpansion
chcp 65001 >nul
echo ============================================
echo    YC知岁日历 Build Script
echo    (duilib + SQLite3 + Win32 API)
echo ============================================
echo.

REM ========== Config ==========
set CMAKE_PATH=E:\Qt\Tools\CMake_64\bin\cmake.exe
set NINJA_PATH=E:\Qt\Tools\Ninja\ninja.exe
set BUILD_DIR=build-release

REM ========== Check Environment ==========
echo [1/4] Checking build environment...

"%CMAKE_PATH%" --version >nul 2>&1
if errorlevel 1 (
    where cmake >nul 2>&1
    if errorlevel 1 (
        echo [ERROR] CMake not found! Please install CMake or set CMAKE_PATH
        pause
        exit /b 1
    )
    set "CMAKE_PATH=cmake"
)
echo [OK] CMake ready

REM ========== Setup MSVC ==========
echo.
echo [2/4] Setting up MSVC environment...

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

call "!VSBAT!" >nul 2>&1
echo [OK] MSVC environment loaded

REM ========== CMake Configure ==========
echo.
echo [3/4] CMake configure...

if exist %BUILD_DIR% rmdir /s /q %BUILD_DIR%
mkdir %BUILD_DIR%

"%CMAKE_PATH%" -B %BUILD_DIR% -G "Ninja" -DCMAKE_BUILD_TYPE=Release
if !ERRORLEVEL! neq 0 goto :cmake_failed
echo [OK] CMake configure success
goto :cmake_done

:cmake_failed
echo.
echo [ERROR] CMake configure failed!
echo    Possible reasons:
echo    1. MSVC environment not loaded correctly
echo    2. Missing duilib or sqlite3 source files
echo    3. CMakeLists.txt has errors
pause
exit /b 1

:cmake_done

REM ========== Build ==========
echo.
echo [4/4] Building YcJokerCalendar...

cd %BUILD_DIR%
ninja
if !ERRORLEVEL! neq 0 goto :build_failed
cd ..
echo [OK] Build success
goto :build_done

:build_failed
cd ..
echo.
echo [ERROR] Build failed! Check error messages above
pause
exit /b 1

:build_done

if exist %BUILD_DIR%\YcJokerCalendar.exe (
    echo.
    echo ============================================
    echo    Build Complete!
    echo ============================================
    echo.
    echo    Executable: %CD%\%BUILD_DIR%\YcJokerCalendar.exe
    echo.
    echo    Dependencies: duilib statically linked, Win32 system libraries
    echo.
) else (
    echo.
    echo [ERROR] YcJokerCalendar.exe not found after build
)

pause
endlocal
