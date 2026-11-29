# mod_led：LED业务模块静态库
add_library(mod_led STATIC
    source/led_config.cpp
    source/led_service.cpp
    source/led_control_listener.cpp
)

# 对外暴露include/
target_include_directories(
    mod_led PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

# PUBLIC：让app层也能看到这些公开头文件及其依赖
#   eda_kernel -> SubscriberBase/system_control_service.h/workable.h
#   support    -> support_json/support_log
target_link_libraries(
    mod_led PUBLIC
        eda_kernel
        support
)