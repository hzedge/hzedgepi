# NOTICE

本目录源码派生自RKNN Model Zoo（https://github.com/airockchip/rknn_model_zoo）
的examples/yolo11/cpp/目录。

源版权/许可证信息：
- Copyright (c) 2021-2024 Rockchip Electronics Co., Ltd.
- 许可证：Apache License 2.0，全文见本目录LICENSE

## 本工程的修改

### 派生文件修改（对应 examples/yolo11/cpp）
- postprocess.cc：
  1. 删除顶部`#define LABEL_NALE_TXT_PATH "./model/coco_80_labels_list.txt"`；
  2. `init_post_process()`增加`const char* label_path`参数，标签路径改由外部传入；
  3. `loadLabelName()`增加资源释放以及对`readLines()`返回值的检查（失败返回-1）。
  4. 删除RV1106_1103/RKNPU1平台分支（process_i8_rv1106、process_u8及辅助函数
     qnt_f32_to_affine_u8/deqnt_affine_u8_to_f32），删除未使用的sigmoid/unsigmoid；
     post_process()简化为仅保留RKNPU2路径（i8 + fp32）。
- postprocess.h：
  1. `post_process(...)`声明用`#ifndef DISABLE_RKNN ... #endif`包裹，
     TFLite分支下不引用`rknn_app_context_t`；
  2. `init_post_process()`改为`init_post_process(const char* label_path)`。
- yolo11.h：
  1. 删除RV1106_1103与ZERO_COPY条件编译块（rknn_dma_buf/input_mems/output_mems等）；
  2. 其余仅将int调整为int32_t。
- rknpu2/yolo11.cc：
  1. 新增`#include "preprocess.h"`；
  2. 将`convert_image_with_letterbox(...)`替换为`preprocess_with_libyuv(...)`
     （摄像头输入走libyuv，替代RGA）；
  3. 注释掉`printf("rknn_run\n");`，避免每帧打印。

### 本工程自有扩展（非rknn_model_zoo代码）
- 检测结果类型object_detect_result/object_detect_result_list收敛至od_result.h；
- 新增V4L2摄像头采集（v4l2_camera.h/.cpp），替代 OpenCV；
- 新增libyuv预处理（preprocess.h/.cpp）；
- 新增TFLite(SSD MobileNet) 后端，DISABLE_RKNN=ON时启用；
- demo入口由app层替代，源main.cc不参与本工程编译。