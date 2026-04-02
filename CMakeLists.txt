cmake_minimum_required(VERSION 3.16)
project(iptv_pro)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql Network)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED mpv)

add_executable(iptv_pro main.cpp)

target_link_libraries(iptv_pro 
    Qt6::Widgets 
    Qt6::Sql 
    Qt6::Network
    ${MPV_LIBRARIES}
)
target_include_directories(iptv_pro PRIVATE ${MPV_INCLUDE_DIRS})

