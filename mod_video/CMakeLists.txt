add_library(mod_video STATIC
    source/video_config.cpp
    source/video_service.cpp
    source/video_detector.cpp
    source/v4l2_camera.cpp
    source/preprocess.cpp
)
if(DISABLE_RKNN)
    target_sources(mod_video PRIVATE engine/tflite/ssd_mobilenet.cpp)
else()
    target_sources(mod_video PRIVATE engine/postprocess.cc engine/rknpu2/yolo11.cc)
endif()

target_include_directories(mod_video PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/engine>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/engine/tflite>
    $<BUILD_INTERFACE:${CMAKE_SOURCE_DIR}/third_party/rknn/rknpu2/include>
)

find_package(Threads REQUIRED)

target_link_libraries(mod_video PUBLIC
    eda_kernel
    support
    imageutils
    fileutils
    yuv            # libyuv静态库
    dl
    Threads::Threads
)

if(DISABLE_RKNN)
    target_compile_definitions(mod_video PUBLIC DISABLE_RKNN)
    target_include_directories(mod_video PUBLIC ${TENSORFLOW_DIR})
    target_link_libraries(mod_video PUBLIC ${TFLITE_LIBS_DIR}/libtensorflow-lite.so)
else()
    target_link_libraries(mod_video PUBLIC rknnrt)
endif()

target_link_options(mod_video INTERFACE -Wl,--allow-shlib-undefined)