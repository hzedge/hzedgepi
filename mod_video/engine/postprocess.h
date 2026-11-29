// Copyright (c) 2024 by Rockchip Electronics Co., Ltd. All Rights Reserved.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

// Modified by hzedge, modifications see mod_video/engine/NOTICE_CN.md or mod_video/engine/NOTICE_EN.md

#ifndef _RKNN_YOLO11_DEMO_POSTPROCESS_H_
#define _RKNN_YOLO11_DEMO_POSTPROCESS_H_

#include <stdint.h>
#include <vector>
#ifndef DISABLE_RKNN
#include "rknn_api.h"
#endif
#include "common.h"
#include "image_utils.h"
#include "od_result.h"

#define OBJ_NAME_MAX_SIZE 64
#define OBJ_CLASS_NUM 80
#define NMS_THRESH 0.45
#define BOX_THRESH 0.25


int32_t init_post_process(const char* label_path);
void deinit_post_process();
char *coco_cls_to_name(int32_t cls_id);
#ifndef DISABLE_RKNN
int32_t post_process(rknn_app_context_t *app_ctx, void *outputs, letterbox_t *letter_box, float conf_threshold, float nms_threshold, object_detect_result_list *od_results);
#endif

#endif //_RKNN_YOLO11_DEMO_POSTPROCESS_H_
