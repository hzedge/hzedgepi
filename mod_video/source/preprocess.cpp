#include "preprocess.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libyuv/convert.h"       // YUY2ToI420
#include "libyuv/convert_argb.h"  // NV12ToRGB24 / NV21ToRGB24 / I420ToRGB24
#include "libyuv/scale_rgb.h"     // RGBScale

namespace
{

// 与 utils/image_utils.c 的 convert_image_with_letterbox 计算逻辑完全一致，
// 保证 letterbox->scale/x_pad/y_pad 与 post_process 的反变换匹配
void compute_letterbox(int32_t src_w, int32_t src_h, int32_t dst_w, int32_t dst_h,
                       int32_t* resize_w, int32_t* resize_h,
                       float* scale, int32_t* x_pad, int32_t* y_pad)
{
    int32_t rw = dst_w, rh = dst_h;
    float sw = (float)dst_w / src_w;
    float sh = (float)dst_h / src_h;

    if (sw < sh)
    {
        *scale = sw; rh = (int32_t)(src_h * sw);
    }
    else
    {
        *scale = sh; rw = (int32_t)(src_w * sh);
    }

    rw -= rw % 4;   // 对齐
    rh -= rh % 2;

    int32_t pw = dst_w - rw;
    int32_t ph = dst_h - rh;
    int32_t xp = 0, yp = 0;
    if (sw < sh)
    {                 // 宽度铺满，垂直居中
        yp = ph / 2;
        yp -= yp % 2;
        if (yp < 0) yp = 0;
    }
    else
    {                       // 高度铺满，水平居中
        xp = pw / 2;
        xp -= xp % 2;
        if (xp < 0) xp = 0;
    }

    *resize_w = rw;
    *resize_h = rh;
    *x_pad = xp;
    *y_pad = yp;
}

} // namespace

int32_t preprocess_with_libyuv(const image_buffer_t* src,
                           image_buffer_t* dst_rgb,
                           letterbox_t* letterbox,
                           int32_t bg_color)
{
    if (!src || !src->virt_addr || !dst_rgb || !dst_rgb->virt_addr)
        return -1;

    const int32_t src_w = src->width;
    const int32_t src_h = src->height;
    const int32_t dst_w = dst_rgb->width;
    const int32_t dst_h = dst_rgb->height;
    const int32_t stride_y = (src->width_stride > 0) ? src->width_stride : src_w;

    int32_t resize_w, resize_h, x_pad, y_pad;
    float scale;
    compute_letterbox(src_w, src_h, dst_w, dst_h,
                      &resize_w, &resize_h, &scale, &x_pad, &y_pad);

    if (letterbox)
    {
        letterbox->scale = scale;
        letterbox->x_pad = x_pad;
        letterbox->y_pad = y_pad;
    }

    uint8_t* dst = dst_rgb->virt_addr;
    memset(dst, bg_color, dst_w * dst_h * 3);               // 背景填色
    uint8_t* roi = dst + y_pad * dst_w * 3 + x_pad * 3;     // 居中矩形

    // 第一步：源格式 -> 全幅 RGB24
    uint8_t* rgb_full = (uint8_t*)malloc(src_w * src_h * 3);
    if (!rgb_full) return -1;

    int32_t ret = 0;
    switch (src->format)
    {
    case IMAGE_FORMAT_YUV420SP_NV12:
    {
        const int32_t stride_uv = (src->width_stride_uv > 0) ? src->width_stride_uv : stride_y;
        const uint8_t* src_uv = src->virt_addr_uv
                                ? src->virt_addr_uv                      // 两平面：直接用
                                : src->virt_addr + stride_y * src_h;      // 单平面：按连续算
        ret = libyuv::NV12ToRGB24(src->virt_addr, stride_y, src_uv, stride_uv,
                                  rgb_full, src_w * 3, src_w, src_h);
        break;
    }
    case IMAGE_FORMAT_YUV420SP_NV21:
    {
        const int32_t stride_uv = (src->width_stride_uv > 0) ? src->width_stride_uv : stride_y;
        const uint8_t* src_vu = src->virt_addr_uv
                                ? src->virt_addr_uv
                                : src->virt_addr + stride_y * src_h;
        ret = libyuv::NV21ToRGB24(src->virt_addr, stride_y, src_vu, stride_uv,
                                  rgb_full, src_w * 3, src_w, src_h);
        break;
    }
    case IMAGE_FORMAT_YUYV:
    {
        uint8_t* i420 = (uint8_t*)malloc(src_w * src_h * 3 / 2);
        if (!i420)
        {
            free(rgb_full);
            return -1;
        }
        uint8_t* y = i420;
        uint8_t* u = i420 + src_w * src_h;
        uint8_t* v = u + (src_w / 2) * (src_h / 2);
        ret = libyuv::YUY2ToI420(src->virt_addr, stride_y,
                                 y, src_w, u, src_w / 2, v, src_w / 2,
                                 src_w, src_h);
        if (ret == 0)
            ret = libyuv::I420ToRGB24(y, src_w, u, src_w / 2, v, src_w / 2,
                                      rgb_full, src_w * 3, src_w, src_h);
        free(i420);
        break;
    }
    default:
        printf("preprocess: unsupported src format %d\n", src->format);
        free(rgb_full);
        return -1;
    }

    if (ret != 0)
    {
        printf("preprocess: convert fail ret=%d\n", ret);
        free(rgb_full);
        return -1;
    }

    // 第二步：缩放到 letterbox ROI（直接写入目标缓冲的居中矩形）
    ret = libyuv::RGBScale(rgb_full, src_w * 3, src_w, src_h,
                           roi, dst_w * 3, resize_w, resize_h,
                           libyuv::kFilterBilinear);
    free(rgb_full);
    if (ret != 0)
    {
        printf("preprocess: RGBScale fail ret=%d\n", ret);
        return -1;
    }
    return 0;
}