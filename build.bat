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
set APP_EXE=YcJokerCalendar.exe
set INJECTOR_EXE=%BUILD_DIR%\YcJokerInjector.exe
set SOURCE_DB=ycjoker.db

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

REM ========== Pre-build Cleanup ==========
echo.
echo [3/5] Stopping running app and unloading hook DLL...

taskkill /f /im %APP_EXE% >nul 2>&1

if exist "%INJECTOR_EXE%" (
    pushd %BUILD_DIR%
    set DLL_STILL_INJECTED=
    for /l %%i in (1,1,8) do (
        YcJokerInjector.exe uninstall >nul 2>&1
        set "DLL_STILL_INJECTED="
        for /f "delims=" %%s in ('YcJokerInjector.exe status ^| findstr /C:"DLL is injected"') do (
            set "DLL_STILL_INJECTED=1"
        )
        if not defined DLL_STILL_INJECTED goto :injector_done
        timeout /t 1 /nobreak >nul
    )
    :injector_done
    if defined DLL_STILL_INJECTED (
        echo [WARN] Hook DLL is still loaded; restarting explorer.exe...
        taskkill /f /im explorer.exe >nul 2>&1
        start "" explorer.exe
        timeout /t 3 /nobreak >nul
        set "DLL_STILL_INJECTED="
        for /f "delims=" %%s in ('YcJokerInjector.exe status ^| findstr /C:"DLL is injected"') do (
            set "DLL_STILL_INJECTED=1"
        )
    )
    popd
    if defined DLL_STILL_INJECTED (
        echo [ERROR] Hook DLL could not be unloaded from explorer.exe
        exit /b 1
    )
) else (
    echo [INFO] Injector not found yet, skipping DLL unload
)

echo [OK] Pre-build cleanup done

REM ========== CMake Configure ==========
echo.
echo [4/5] CMake configure...

if exist %BUILD_DIR% rmdir /s /q %BUILD_DIR%
if exist %BUILD_DIR% (
    echo [ERROR] Cannot clean %BUILD_DIR%; a build output file is still in use
    exit /b 1
)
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
echo [5/5] Building YcJokerCalendar...

cd %BUILD_DIR%
ninja -j 4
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
    if exist %SOURCE_DB% (
        copy /Y %SOURCE_DB% %BUILD_DIR%\ycjoker.db >nul
        if !ERRORLEVEL! neq 0 (
            echo [WARN] Failed to copy database to %BUILD_DIR%
        ) else (
            echo [OK] Copied database: %SOURCE_DB% -^> %BUILD_DIR%\ycjoker.db
        )
    ) else (
        echo [WARN] Database source not found: %SOURCE_DB%
    )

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
endlocal
