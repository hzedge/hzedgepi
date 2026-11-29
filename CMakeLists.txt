cmake_minimum_required(VERSION 3.16)
project(edge_computing LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(SPDLOG_BUILD_SHARED   OFF CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_EXAMPLE  OFF CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_BENCH    OFF CACHE BOOL "" FORCE)
set(SPDLOG_BUILD_PIC      ON  CACHE BOOL "" FORCE)
set(SPDLOG_INSTALL        OFF CACHE BOOL "" FORCE)

option(DISABLE_RKNN "Disable librknnrt, use TensorFlow Lite backend" OFF)

# 这些路径必须由cmake/rk3566-aarch64.toolchain.cmake定义
foreach(_var TENSORFLOW_DIR TFLITE_LIBS_DIR ALSA_INCLUDE_DIR ALSA_LIB_DIR)
    if(NOT DEFINED ${_var} OR "${${_var}}" STREQUAL "")
        message(FATAL_ERROR "${_var} not defined, please set it in cmake/rk3566-aarch64.toolchain.cmake")
    endif()
endforeach()

add_subdirectory(third_party/spdlog)
add_subdirectory(third_party/moodycamel)
add_subdirectory(third_party/rapidjson)
add_subdirectory(third_party/rknn/rknpu2)
add_subdirectory(third_party/rknn/rknn_zoo_utils)
add_subdirectory(third_party/libyuv)

add_subdirectory(support)
add_subdirectory(eda_kernel)
add_subdirectory(mod_led)
add_subdirectory(mod_video)
add_subdirectory(mod_audio)
add_subdirectory(app)