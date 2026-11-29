cmake_minimum_required(VERSION 3.9)
project(concurrentqueue VERSION 1.0.0 LANGUAGES CXX)

# moodycamel concurrentqueue：header-only，完全隔离在本目录下。
# 使用方 #include "blockingconcurrentqueue.h" 只会解析到本目录的同名头文件，
# 不会和项目里其他同名头文件冲突。
add_library(concurrentqueue INTERFACE)
add_library(concurrentqueue::concurrentqueue ALIAS concurrentqueue)

target_include_directories(
    concurrentqueue
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
)
