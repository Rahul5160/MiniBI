cmake_minimum_required(VERSION 3.21)
project(MiniBI VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_compile_options(-finput-charset=UTF-8 -fexec-charset=UTF-8 -Wall)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql Concurrent)

set(MINIBI_SOURCES
    src/main.cpp
    src/DataTable.h        src/DataTable.cpp
    src/CsvIO.h            src/CsvIO.cpp
    src/Stats.h            src/Stats.cpp
    src/Cleaning.h         src/Cleaning.cpp
    src/Analytics.h        src/Analytics.cpp
    src/AiInsights.h       src/AiInsights.cpp
    src/ChartWidget.h      src/ChartWidget.cpp
    src/MainWindow.h       src/MainWindow.cpp
)

qt_add_executable(MiniBI WIN32 ${MINIBI_SOURCES})
target_link_libraries(MiniBI PRIVATE Qt6::Widgets Qt6::Sql Qt6::Concurrent)

# sample data exe के पास copy
add_custom_command(TARGET MiniBI POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/sample_data $<TARGET_FILE_DIR:MiniBI>/sample_data)
