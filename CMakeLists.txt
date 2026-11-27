# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.20)
project(TomlLint LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 정적 CRT(/MT): 대상 PC에 VC++ 재배포 패키지 설치 불필요
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(TomlLint SHARED
    src/TomlLint.cpp
    src/TomlLint.rc
)

target_include_directories(TomlLint PRIVATE
    src
    vendor/npp
    vendor/tomlplusplus
)

target_compile_definitions(TomlLint PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
target_link_libraries(TomlLint PRIVATE shlwapi)

if(MSVC)
    target_compile_options(TomlLint PRIVATE /utf-8 /W3 /permissive- /EHsc)
else()
    target_link_options(TomlLint PRIVATE -static -static-libgcc -static-libstdc++)
endif()

set_target_properties(TomlLint PROPERTIES PREFIX "" OUTPUT_NAME "TomlLint")
