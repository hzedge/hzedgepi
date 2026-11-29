#ifndef V4L2_CAMERA_H
#define V4L2_CAMERA_H

#include <stdint.h>
#include <stddef.h>
#include <string>
#include "common.h"

#define V4L2_CAM_MAX_BUFS 4

class V4l2Camera
{
public:
    V4l2Camera();
    ~V4l2Camera();

    int32_t open(const std::string& device, int32_t req_w, int32_t req_h);  // 自动判型 + 格式协商
    int32_t get_frame(image_buffer_t* img);                         // 阻塞取一帧，失败返回 -1
    void release_frame();                                        // 归还当前帧 buffer
    void close();

    int32_t width()  const
    {
        return width_;
    }

    int32_t height() const
    {
        return height_;
    }

    bool is_opened() const
    {
        return fd_ >= 0;
    }

private:
    bool try_format(uint32_t fourcc, int32_t w, int32_t h);
    bool enumerate_and_pick(uint32_t* out_fourcc, int32_t* out_w, int32_t* out_h);
    int32_t  request_buffers();
    int32_t  start_streaming();

    int32_t fd_ = -1;
    bool mplane_ = false;
    bool streaming_ = false;
    uint32_t buf_type_ = 0;
    uint32_t pixfmt_ = 0;
    int32_t width_ = 0;
    int32_t height_ = 0;
    int32_t stride_y_ = 0;   // Y平面bytesperline
    int32_t stride_uv_ = 0;  // UV平面bytesperline（多平面时可能不同）

    struct V4l2Buf
    {
        void*  start[2];   // 最多2个plane（Y/UV）
        size_t length[2];
        int32_t    nplane;
    } bufs_[V4L2_CAM_MAX_BUFS];

    int32_t nbuf_ = 0;
    int32_t dq_index_ = -1;
};

#endif // V4L2_CAMERA_H