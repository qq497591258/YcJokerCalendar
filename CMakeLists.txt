cmake_minimum_required(VERSION 3.20)

project(YcJokerCalendar VERSION 0.1.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ============================================================
# duilib 静态库
# ============================================================
set(UILIB_STATIC ON)
add_subdirectory(3rdparty/duilib)

# ============================================================
# SQLite3 静态库
# ============================================================
add_library(sqlite3 STATIC
    3rdparty/sqlite3/sqlite-amalgamation-3470000/sqlite3.c
)
target_include_directories(sqlite3 PUBLIC
    3rdparty/sqlite3/sqlite-amalgamation-3470000
)
target_compile_definitions(sqlite3 PRIVATE
    SQLITE_ENABLE_FTS5
    SQLITE_ENABLE_JSON1
    SQLITE_ENABLE_COLUMN_METADATA
    SQLITE_THREADSAFE=1
    _UNICODE
    UNICODE
)

# ============================================================
# 节假日基础数据库（离线构建产物）
# ============================================================
set(HOLIDAY_DATA_DIR "${CMAKE_CURRENT_SOURCE_DIR}/resources/holiday_data")
set(HOLIDAY_SEED_DB "${CMAKE_BINARY_DIR}/ycjoker_seed.db")
file(GLOB HOLIDAY_DATA_FILES CONFIGURE_DEPENDS "${HOLIDAY_DATA_DIR}/*.json")

add_executable(YcJokerHolidayDbGenerator
    tools/HolidayDbGenerator.cpp
)
target_link_libraries(YcJokerHolidayDbGenerator PRIVATE sqlite3)
target_compile_options(YcJokerHolidayDbGenerator PRIVATE /source-charset:utf-8)
set_target_properties(YcJokerHolidayDbGenerator PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools"
)

add_custom_command(
    OUTPUT "${HOLIDAY_SEED_DB}"
    COMMAND $<TARGET_FILE:YcJokerHolidayDbGenerator>
        "${HOLIDAY_SEED_DB}"
        "${HOLIDAY_DATA_DIR}"
    DEPENDS YcJokerHolidayDbGenerator ${HOLIDAY_DATA_FILES}
    COMMENT "Generating offline statutory holiday database"
    VERBATIM
)
add_custom_target(YcJokerHolidayDatabase DEPENDS "${HOLIDAY_SEED_DB}")

# ============================================================
# 主程序源文件
# ============================================================

set(ALL_SOURCES
    src/main.cpp
    src/core/AppCore.cpp
    src/core/SettingsManager.cpp
    src/core/ReminderManager.cpp
    src/ui/MainWindow.cpp
    src/ui/CalendarControl.cpp
    src/ui/DateTimeBar.cpp
    src/ui/EventDialog.cpp
    src/ui/EventListControl.cpp
    src/ui/NoteWidget.cpp
    src/ui/SettingsDialog.cpp
    src/ui/TrayIcon.cpp
    src/ui/TaskbarClock.cpp
    src/database/DatabaseManager.cpp
    src/database/EventDao.cpp
    src/lunar/LunarConverter.cpp
    src/lunar/SolarTerms.cpp
    src/lunar/Holidays.cpp
    src/lunar/HolidayCache.cpp
    src/utils/GlobalHotkey.cpp
    src/utils/AutoStart.cpp
    src/utils/DateTimeFormatter.cpp
    src/utils/HookManager.cpp
    src/sync/IcsParser.cpp
    src/sync/IcsExporter.cpp
    src/sync/SyncManager.cpp
)

add_executable(YcJokerCalendar WIN32
    ${ALL_SOURCES}
    resources/app.rc
)
add_dependencies(YcJokerCalendar YcJokerHolidayDatabase)

target_include_directories(YcJokerCalendar PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/hook
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/duilib
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/duilib/DuiLib
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/duilib/DuiLib/Control
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/duilib/DuiLib/Core
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/duilib/DuiLib/Layout
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/duilib/DuiLib/Utils
)

target_link_libraries(YcJokerCalendar PRIVATE
    duilib
    sqlite3
    comctl32
    shell32
    advapi32
    user32
    gdi32
    msimg32
    ole32
    oleaut32
    uuid
    imm32
    winmm
    version
    uiautomationcore
    shlwapi
    wininet
    winhttp
    wtsapi32
)

target_compile_definitions(YcJokerCalendar PRIVATE
    WIN32_LEAN_AND_MEAN
    UNICODE
    _UNICODE
    UILIB_STATIC
    _HAS_STD_BYTE=0
    DUILIB_NO_ATL
)

# 嵌入版本信息
configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/resources/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
)
target_include_directories(YcJokerCalendar PRIVATE
    ${CMAKE_CURRENT_BINARY_DIR}/generated
)

target_compile_options(YcJokerCalendar PRIVATE /source-charset:utf-8)

set_target_properties(YcJokerCalendar PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

# 复制皮肤文件到构建目录
add_custom_command(TARGET YcJokerCalendar POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_SOURCE_DIR}/skin"
        "${CMAKE_BINARY_DIR}/skin"
    COMMENT "Copying skin files to build directory"
)

# 复制资源文件到构建目录
if(EXISTS "${CMAKE_SOURCE_DIR}/resources/icons")
    add_custom_command(TARGET YcJokerCalendar POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/resources/icons"
            "${CMAKE_BINARY_DIR}/skin/icons"
        COMMENT "Copying icon resources to build directory"
    )
endif()

if(EXISTS "${CMAKE_SOURCE_DIR}/resources/sounds")
    add_custom_command(TARGET YcJokerCalendar POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/resources/sounds"
            "${CMAKE_BINARY_DIR}/skin/sounds"
        COMMENT "Copying sound resources to build directory"
    )
endif()

if(EXISTS "${CMAKE_SOURCE_DIR}/resources/qss")
    add_custom_command(TARGET YcJokerCalendar POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/resources/qss"
            "${CMAKE_BINARY_DIR}/skin/qss"
        COMMENT "Copying QSS resources to build directory"
    )
endif()

# ============================================================
# Hook DLL (YcJokerHook.dll) - 纯 Win32 + MinHook
# ============================================================

add_subdirectory(3rdparty/minhook)

add_library(YcJokerHook SHARED
    hook/YcJokerHook.cpp
    hook/YcJokerHook.h
)

target_include_directories(YcJokerHook PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/hook
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/minhook/include
)

target_link_libraries(YcJokerHook PRIVATE
    minhook
    comctl32
    gdiplus
)

target_compile_definitions(YcJokerHook PRIVATE
    WIN32_LEAN_AND_MEAN
    UNICODE
    _UNICODE
    YCJOKERHOOK_EXPORTS
)

target_compile_options(YcJokerHook PRIVATE /utf-8)

set_target_properties(YcJokerHook PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

# ============================================================
# 注入器 (YcJokerInjector.exe)
# ============================================================

add_executable(YcJokerInjector
    hook/YcJokerInjector.cpp
)

target_compile_definitions(YcJokerInjector PRIVATE
    WIN32_LEAN_AND_MEAN
    UNICODE
    _UNICODE
)

target_compile_options(YcJokerInjector PRIVATE /utf-8)

set_target_properties(YcJokerInjector PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
)

option(BUILD_TESTING "Build native regression tests" OFF)
if(BUILD_TESTING)
    enable_testing()
    add_executable(test_clock_click tests/test_clock_click.cpp)
    target_compile_options(test_clock_click PRIVATE /utf-8)
    target_include_directories(test_clock_click PRIVATE include)
    target_link_libraries(test_clock_click PRIVATE user32)
    add_test(NAME ClockClick COMMAND test_clock_click)
endif()
