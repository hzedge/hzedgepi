# NOTICE

Codes of the current directory are derived from the `utils/` directory of RKNN Model Zoo
(https://github.com/airockchip/rknn_model_zoo).

Original copyright/license info:
- Copyright (c) 2021 Rockchip Electronics Co., Ltd.
- License: Apache License 2.0 , see LICENSE under the current directory

## Modifications by this project
- common.h: added `IMAGE_FORMAT_YUYV` and `IMAGE_FORMAT_MJPEG` to `image_format_t`;
  added `width_stride_uv` and `virt_addr_uv` to `image_buffer_t` (zero-copy / two-plane support);
- image_utils.h: trimmed, keeping only `letterbox_t` and `get_image_size` declaration;
- image_utils.c: trimmed, keeping only `get_image_size` implementation, added YUYV size branch;
  also removed stb_image/stb_image_write dependencies and JPEG/PNG loading codes;
- file_utils.h / file_utils.c: no modification (copied as-is).