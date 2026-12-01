# NOTICE

Codes of the current directory are derived from the examples/yolo11/cpp/ directory
of RKNN Model Zoo (https://github.com/airockchip/rknn_model_zoo).

Original copyright/license info:
- Copyright (c) 2021-2024 Rockchip Electronics Co., Ltd.
- License: Apache License 2.0, full text in LICENSE under the current directory

## Modifications by the current project

### Modifications to derived files (from examples/yolo11/cpp)
- postprocess.cc:
  1. removed `#define LABEL_NALE_TXT_PATH "./model/coco_80_labels_list.txt"` at top;
  2. added `const char* label_path` param to `init_post_process()`, label path is passed in from outside;
  3. added resource releasing and return-value check of `readLines()` in `loadLabelName()` (returns -1 on failure).
  4. removed the RV1106_1103 / RKNPU1 platform branches (process_i8_rv1106,
     process_u8 and their helpers qnt_f32_to_affine_u8 / deqnt_affine_u8_to_f32),
     removed unused sigmoid/unsigmoid;
     simplified post_process() to keep only the RKNPU2 path (i8 + fp32).
- postprocess.h:
  1. wrapped `post_process(...)` declaration with `#ifndef DISABLE_RKNN ... #endif`,
     so `rknn_app_context_t` is not referenced under the TFLite branch;
  2. changed `init_post_process()` to `init_post_process(const char* label_path)`.
- yolo11.h:
  1. removed the RV1106_1103 and ZERO_COPY conditional blocks (rknn_dma_buf / input_mems / output_mems, etc.);
  2. otherwise only int → int32_t.
- rknpu2/yolo11.cc:
  1. added `#include "preprocess.h"`;
  2. replaced `convert_image_with_letterbox(...)` with `preprocess_with_libyuv(...)`
     (camera input via libyuv, replacing RGA);
  3. commented out `printf("rknn_run\n");` to avoid per-frame printing.

### Project-owned extensions (NOT rknn_model_zoo code)
- unified object_detect_result / object_detect_result_list into od_result.h;
- added V4L2 camera capture (v4l2_camera.h/.cpp), replacing OpenCV;
- added libyuv preprocessing (preprocess.h/.cpp);
- added TFLite (SSD MobileNet) backend, enabled when DISABLE_RKNN=ON;
- demo entry moved to the app layer; the original main.cc is not part of this project's build.