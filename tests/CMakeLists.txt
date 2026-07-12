cmake_minimum_required(VERSION 3.20)

project(YcJokerCalendarTests VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Test Sql)

# 农历转换测试
add_executable(test_lunar
    test_lunar.cpp
    ${CMAKE_SOURCE_DIR}/src/lunar/LunarConverter.cpp
    ${CMAKE_SOURCE_DIR}/src/lunar/SolarTerms.cpp
    ${CMAKE_SOURCE_DIR}/src/lunar/Holidays.cpp
)
target_include_directories(test_lunar PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(test_lunar PRIVATE Qt6::Test Qt6::Sql)
add_test(NAME LunarTest COMMAND test_lunar)

# 数据库测试
add_executable(test_database
    test_database.cpp
    ${CMAKE_SOURCE_DIR}/src/database/DatabaseManager.cpp
    ${CMAKE_SOURCE_DIR}/src/database/EventDao.cpp
)
target_include_directories(test_database PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(test_database PRIVATE Qt6::Test Qt6::Sql)
add_test(NAME DatabaseTest COMMAND test_database)

# ICS 解析测试
add_executable(test_ics
    test_ics.cpp
    ${CMAKE_SOURCE_DIR}/src/sync/IcsParser.cpp
    ${CMAKE_SOURCE_DIR}/src/sync/IcsExporter.cpp
    ${CMAKE_SOURCE_DIR}/src/database/EventDao.cpp
    ${CMAKE_SOURCE_DIR}/src/database/DatabaseManager.cpp
)
target_include_directories(test_ics PRIVATE ${CMAKE_SOURCE_DIR}/include)
target_link_libraries(test_ics PRIVATE Qt6::Test Qt6::Sql Qt6::Network)
add_test(NAME IcsTest COMMAND test_ics)
