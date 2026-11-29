cmake_minimum_required(VERSION 3.20)
project(GRP VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(GRP_BUILD_HOST "Build the SDL2 host simulator" ON)
option(GRP_BUILD_ANDROID "Build the Android/NDK runtime" OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

add_subdirectory(core)
add_subdirectory(ui)

if(GRP_BUILD_HOST)
    add_subdirectory(platform/host)
endif()

if(GRP_BUILD_ANDROID)
    add_subdirectory(platform/android)
endif()
