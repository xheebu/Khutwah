cmake_minimum_required(VERSION 3.21)

project(Khutwah VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Sql Network)

qt_add_executable(Khutwah
    src/main.cpp
    src/database.h
    src/database.cpp
    src/authwindow.h
    src/authwindow.cpp
)

target_link_libraries(Khutwah PRIVATE
    Qt6::Widgets
    Qt6::Sql
    Qt6::Network
)

# On Windows, use the Qt deployment tool when packaging a release build.
