# support_log: 日志适配器
# 使用方#include "support/logger/logger.h"
# 对外只暴露support/logger/logger.h；内部封装spdlog。
add_library(support_log INTERFACE)

target_include_directories(
    support_log
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}>
)

# logger.h 内部include <spdlog/...>，这里把spdlog的头文件目录和链接
# 通过INTERFACE传播给使用方（spdlog编译为共享库）。
target_link_libraries(support_log INTERFACE spdlog::spdlog)


# support_json: JSON适配器
# 使用方 #include "support/json/json.h"
# 对外只暴露 support/json/json.h；内部封装 RapidJSON。
add_library(support_json INTERFACE)

target_include_directories(
    support_json
    INTERFACE
        $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}>
)

target_link_libraries(support_json INTERFACE rapidjson::rapidjson)


# support: 聚合目标，未来加新组件时在这里追加
add_library(support INTERFACE)
target_link_libraries(
    support INTERFACE
    support_log
    support_json
)