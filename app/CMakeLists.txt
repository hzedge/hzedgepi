# app_base
add_library(app INTERFACE)

target_include_directories(
    app INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/app_base>
)

target_link_libraries(app INTERFACE eda_kernel)

# video
add_executable(app_video_test
    test_video/video_main.cpp
)
target_link_libraries(app_video_test PRIVATE app mod_led mod_video)

# stress
add_executable(app_stress_test
    test_stress/stress_main.cpp
)
target_link_libraries(app_stress_test PRIVATE app mod_led mod_video)

# wakeword
add_executable(app_wakeword_demo
    test_audio/wakeword_main.cpp
)
target_link_libraries(app_wakeword_demo PRIVATE app mod_led mod_video mod_audio)