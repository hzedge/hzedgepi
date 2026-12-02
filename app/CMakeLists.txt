add_library(app INTERFACE)
target_include_directories(app INTERFACE $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/app_base>)
target_link_libraries(app INTERFACE eda_kernel)

add_executable(app_led   test_led/led_main.cpp)
target_link_libraries(app_led PRIVATE app mod_led)

add_executable(app_video test_video/video_main.cpp)
target_link_libraries(app_video PRIVATE app mod_video)

add_executable(app_audio test_audio/audio_main.cpp)
target_link_libraries(app_audio PRIVATE app mod_audio)

add_executable(app_full  test_full/full_main.cpp)
target_link_libraries(app_full PRIVATE app mod_led mod_video mod_audio)