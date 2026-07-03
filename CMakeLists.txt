cmake_minimum_required(VERSION 3.20)

project(WinCal VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Qt6 模块
find_package(Qt6 REQUIRED COMPONENTS
    Widgets
    Network
    Sql
)

# 源文件
set(SOURCES
    src/main.cpp
    src/core/AppCore.cpp
    src/core/SettingsManager.cpp
    src/core/ReminderManager.cpp
    src/ui/MainWindow.cpp
    src/ui/CalendarWidget.cpp
    src/ui/DateTimeBar.cpp
    src/ui/EventDialog.cpp
    src/ui/EventListWidget.cpp
    src/ui/NoteWidget.cpp
    src/ui/SettingsDialog.cpp
    src/ui/TrayIcon.cpp
    src/models/CalendarModel.cpp
    src/database/DatabaseManager.cpp
    src/database/EventDao.cpp
    src/lunar/LunarConverter.cpp
    src/lunar/SolarTerms.cpp
    src/lunar/Holidays.cpp
    src/utils/GlobalHotkey.cpp
    src/utils/AutoStart.cpp
    src/sync/IcsParser.cpp
    src/sync/IcsExporter.cpp
    src/sync/SyncManager.cpp
)

# 头文件
set(HEADERS
    include/core/AppCore.h
    include/core/SettingsManager.h
    include/core/ReminderManager.h
    include/ui/MainWindow.h
    include/ui/CalendarWidget.h
    include/ui/DateTimeBar.h
    include/ui/EventDialog.h
    include/ui/EventListWidget.h
    include/ui/NoteWidget.h
    include/ui/SettingsDialog.h
    include/ui/TrayIcon.h
    include/models/CalendarModel.h
    include/models/Event.h
    include/database/DatabaseManager.h
    include/database/EventDao.h
    include/lunar/LunarConverter.h
    include/lunar/SolarTerms.h
    include/lunar/Holidays.h
    include/utils/GlobalHotkey.h
    include/utils/AutoStart.h
    include/sync/IcsParser.h
    include/sync/IcsExporter.h
    include/sync/SyncManager.h
)

# 资源文件
set(RESOURCES
    resources/resources.qrc
)

# 可执行文件
add_executable(WinCal WIN32
    ${SOURCES}
    ${HEADERS}
    ${RESOURCES}
)

target_include_directories(WinCal PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(WinCal PRIVATE
    Qt6::Widgets
    Qt6::Network
    Qt6::Sql
)

# Windows 特定设置
if(WIN32)
    target_compile_definitions(WinCal PRIVATE
        WIN32_LEAN_AND_MEAN
        UNICODE
        _UNICODE
    )

    # 嵌入版本信息
    configure_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/resources/version.h.in
        ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
    )
    target_include_directories(WinCal PRIVATE
        ${CMAKE_CURRENT_BINARY_DIR}/generated
    )
endif()

# 测试
option(BUILD_TESTS "Build tests" OFF)
if(BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()
