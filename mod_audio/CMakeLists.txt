add_library(mod_audio STATIC
    source/audio_config.cpp
    source/audio_service.cpp
    source/audio_detector.cpp
)

target_include_directories(mod_audio PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

# TFLite / ALSA 路径由 cmake/rk3566-aarch64.toolchain.cmake 定义：
#   TENSORFLOW_DIR  : TFLite 头文件根目录
#   TFLITE_LIBS_DIR : libtensorflow-lite.so 所在目录
#   ALSA_INCLUDE_DIR / ALSA_LIB_DIR : board sysroot 中的 ALSA 头文件 / 库

# 校验关键依赖
if(NOT EXISTS "${TFLITE_LIBS_DIR}/libtensorflow-lite.so")
    message(FATAL_ERROR "libtensorflow-lite.so not found: ${TFLITE_LIBS_DIR}")
endif()
if(NOT EXISTS "${TENSORFLOW_DIR}/tensorflow/lite/interpreter.h")
    message(FATAL_ERROR "libtensorflow/lite/interpreter.h not found: ${TENSORFLOW_DIR}")
endif()
if(NOT EXISTS "${ALSA_INCLUDE_DIR}/alsa/asoundlib.h")
    message(FATAL_ERROR "ALSA header not found: ${ALSA_INCLUDE_DIR}/alsa/asoundlib.h")
endif()

# TFLite / ALSA 头文件仅 mod_audio 内部使用（PRIVATE，不泄漏给下游）
target_include_directories(mod_audio PRIVATE
    ${TENSORFLOW_DIR}
    ${TFLITE_LIBS_DIR}/flatbuffers/include
    ${ALSA_INCLUDE_DIR}
)

# ALSA 库目录需传递给下游（mod_audio 为静态库，链接 asound 时由下游解析）
target_link_directories(mod_audio INTERFACE ${ALSA_LIB_DIR})

target_link_libraries(mod_audio PUBLIC
    eda_kernel
    support
)

target_link_libraries(mod_audio PRIVATE
    ${TFLITE_LIBS_DIR}/libtensorflow-lite.so
    asound
    dl
    m
    pthread
)