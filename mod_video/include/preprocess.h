#ifndef VIDEO_PREPROCESS_H
#define VIDEO_PREPROCESS_H

#include <stdint.h>
#include "common.h"
#include "image_utils.h"

int32_t preprocess_with_libyuv(const image_buffer_t* src,
                           image_buffer_t* dst_rgb,
                           letterbox_t* letterbox,
                           int32_t bg_color);

#endif // VIDEO_PREPROCESS_H