# NOTICE

本目录源码派生自RKNN Model Zoo（https://github.com/airockchip/rknn_model_zoo）的`utils/`目录。

源版权/许可证信息：
- Copyright (c) 2021 Rockchip Electronics Co., Ltd.
- 许可证：Apache License 2.0, 见本目录LICENSE

## 本工程的修改
- common.h：`image_format_t`新增`IMAGE_FORMAT_YUYV`、`IMAGE_FORMAT_MJPEG`；
  `image_buffer_t`新增`width_stride_uv`、`virt_addr_uv`字段（零拷贝/双平面支持）；
- image_utils.h：裁剪，仅保留`letterbox_t`与`get_image_size`声明；
- image_utils.c：裁剪，仅保留`get_image_size`实现，新增YUYV尺寸分支；
  同时移除了stb_image/stb_image_write依赖及JPEG/PNG加载相关代码；
- file_utils.h/file_utils.c：无修改（原样）。