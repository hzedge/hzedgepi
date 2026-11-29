cmake_minimum_required(VERSION 3.9)
project(rapidjson VERSION 1.1.0 LANGUAGES CXX)

# RapidJSON：header-only JSON 库，隔离在 third_party/rapidjson 下。
# 内部头文件全部使用相对包含（"reader.h"、"internal/meta.h"、"../rapidjson.h"），
# 只会在本目录内解析，不会与项目中的同名头文件冲突。
#
# 对外暴露 include 根为 third_party/（即本目录的上一级），
# 使用方以标准写法 #include <rapidjson/document.h> 引用。
add_library(rapidjson INTERFACE)
add_library(rapidjson::rapidjson ALIAS rapidjson)

target_include_directories(
    rapidjson
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/..>
)