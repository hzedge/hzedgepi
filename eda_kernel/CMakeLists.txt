add_library(
    eda_kernel STATIC
    source/delivery_bus.cpp
    source/handler_registry.cpp 
    source/system_registration.cpp
    source/work_executor.cpp
    source/timer_backend_epoll.cpp
    source/thread_pool.cpp
)

# 对外公开自己的include目录，使用者可以 #include "workable.h"
target_include_directories(
    eda_kernel PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_link_libraries(
    eda_kernel
    PUBLIC
        concurrentqueue
        support_log
)