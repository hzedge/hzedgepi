#ifndef MOD_VIDEO_OD_RESULT_H
#define MOD_VIDEO_OD_RESULT_H

#include <cstdint>
#include "common.h"
#define OBJ_NUMB_MAX_SIZE 128

typedef struct
{
    image_rect_t box;
    float prop;
    std::int32_t cls_id;
} object_detect_result;

typedef struct
{
    std::int32_t id;
    std::int32_t count;
    object_detect_result results[OBJ_NUMB_MAX_SIZE];
} object_detect_result_list;

#endif // MOD_VIDEO_OD_RESULT_H