# Modifications to libyuv

### I. CMakeLists.txt

1. Changed `target_compile_options(${ly_lib_name}_neon64 PRIVATE -march=armv8.2-a+dotprod+i8mm)` to `target_compile_options(${ly_lib_name}_neon64 PRIVATE -march=armv8.2-a+dotprod)`;

2. Commented out the following:

   ```bash
       # Enable AArch64 SVE kernels.
       add_library(${ly_lib_name}_sve OBJECT
         ${ly_src_dir}/rotate_sve.cc
         ${ly_src_dir}/row_sve.cc)
       target_compile_options(${ly_lib_name}_sve PRIVATE -march=armv8.5-a+i8mm+sve2)
       list(APPEND ly_lib_parts $<TARGET_OBJECTS:${ly_lib_name}_sve>)
   ```

3. Added `add_compile_definitions(LIBYUV_DISABLE_SVE)`;

4. Added `LIBYUV_BUILD_SHARED`, `LIBYUV_BUILD_TOOLS`, `LIBYUV_INSTALL` options and associated `if` guards.

### II. row_neon64.cc

1. Wrapped `ARGBToUV444MatrixRow_NEON_I8MM`, `ARGBToUVMatrixRow_NEON_I8MM_Impl`, `ARGBToUVMatrixRow_NEON_I8MM` , `ARGBColorMatrixRow_NEON_I8MM` with `#if defined(__ARM_FEATURE_MATMUL_INT8)` and `#endif`;

### III. row.h

1. Wrapped 

   ```bash
   #define HAS_ARGBCOLORMATRIXROW_NEON_I8MM
   #define HAS_ARGBTOUVMATRIXROW_NEON_I8MM
   #define HAS_ARGBTOUV444MATRIXROW_NEON_I8MM
   ```

   with `#if defined(__ARM_FEATURE_MATMUL_INT8)` and `#endif`;