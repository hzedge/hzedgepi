set(CMAKE_SYSTEM_NAME      Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

# ---- 交叉工具链 ----
set(TOOLCHAIN_ROOT $ENV{HOME}/rk3566/gcc-arm-9.2-2019.12-x86_64-aarch64-none-linux-gnu)
set(CMAKE_C_COMPILER   ${TOOLCHAIN_ROOT}/bin/aarch64-none-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER ${TOOLCHAIN_ROOT}/bin/aarch64-none-linux-gnu-g++)

# ---- sysroot（工具链自带 libc）----
set(CMAKE_SYSROOT ${TOOLCHAIN_ROOT}/aarch64-none-linux-gnu/libc)

set(CMAKE_FIND_ROOT_PATH ${CMAKE_SYSROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)

# ---- TFLite 路径 ----
set(TENSORFLOW_DIR  $ENV{HOME}/tflite_offline/tensorflow-2.15.0-git CACHE PATH "TFLite头文件目录")
set(TFLITE_LIBS_DIR $ENV{HOME}/tflite_offline/build_aarch64         CACHE PATH "libtensorflow-lite.so所在目录")

# ---- ALSA 路径（board sysroot）----
set(ALSA_INCLUDE_DIR $ENV{HOME}/rk3566/board-sysroot/usr/include               CACHE PATH "ALSA头文件目录")
set(ALSA_LIB_DIR     $ENV{HOME}/rk3566/board-sysroot/usr/lib/aarch64-linux-gnu CACHE PATH "ALSA库目录")