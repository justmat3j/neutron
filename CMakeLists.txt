cmake_minimum_required(VERSION 3.20)
project(NeutronLauncher VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.2 REQUIRED COMPONENTS Widgets Network Xml)

add_executable(neutron
    src/main.cpp
    src/auth/authclient.cpp
    src/auth/authclient.h
    src/core/gameconfig.cpp
    src/core/gameconfig.h
    src/core/instance.cpp
    src/core/instance.h
    src/runtime/gdkrunner.cpp
    src/runtime/gdkrunner.h
    src/ui/mainwindow.cpp
    src/ui/mainwindow.h
    src/ui/dialogs.cpp
    src/ui/dialogs.h
)
target_link_libraries(neutron PRIVATE Qt6::Widgets Qt6::Network Qt6::Xml)
if(MSVC)
    target_compile_options(neutron PRIVATE /W4 /permissive-)
else()
    target_compile_options(neutron PRIVATE -Wall -Wextra -Wpedantic)
endif()

install(TARGETS neutron RUNTIME DESTINATION bin)
