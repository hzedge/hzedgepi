#include "v4l2_camera.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <linux/videodev2.h>

V4l2Camera::V4l2Camera() {}

V4l2Camera::~V4l2Camera()
{
    close();
}

void V4l2Camera::close()
{
    if (fd_ >= 0)
    {
        if (streaming_)
        {
            enum v4l2_buf_type type = (enum v4l2_buf_type)buf_type_;
            ioctl(fd_, VIDIOC_STREAMOFF, &type);
            streaming_ = false;
        }
        for (int32_t i = 0; i < nbuf_; i++)
        {
            for (int32_t p = 0; p < bufs_[i].nplane; p++)
            {
                if (bufs_[i].start[p] && bufs_[i].start[p] != MAP_FAILED)
                {
                    munmap(bufs_[i].start[p], bufs_[i].length[p]);
                    bufs_[i].start[p]  = nullptr;
                    bufs_[i].length[p] = 0;
                }
            }
        }
        ::close(fd_);
    }
    fd_ = -1;
    nbuf_ = 0;
    dq_index_ = -1;
}

int32_t V4l2Camera::open(const std::string& device, int32_t req_w, int32_t req_h)
{
    close();

    fd_ = ::open(device.c_str(), O_RDWR | O_NONBLOCK, 0);
    if (fd_ < 0)
    {
        printf("[v4l2] open %s fail: %s\n", device.c_str(), strerror(errno));
        return -1;
    }

    // (1) 判型：单平面/多平面、IO方式、驱动类型
    struct v4l2_capability cap;
    memset(&cap, 0, sizeof(cap));
    if (ioctl(fd_, VIDIOC_QUERYCAP, &cap) < 0)
    {
        printf("[v4l2] QUERYCAP fail: %s\n", strerror(errno));
        close();
        return -1;
    }
    printf("[v4l2] driver=%s card=%s bus=%s caps=0x%08x\n",
           cap.driver, cap.card, cap.bus_info, cap.capabilities);

    bool is_mp = cap.capabilities & V4L2_CAP_VIDEO_CAPTURE_MPLANE;
    bool is_sp = cap.capabilities & V4L2_CAP_VIDEO_CAPTURE;
    streaming_ = cap.capabilities & V4L2_CAP_STREAMING;
    if (!is_mp && !is_sp)
    {
        printf("[v4l2] not a capture device\n");
        close();
        return -1;
    }

    if (!streaming_)
    {
        printf("[v4l2] no streaming(mmap) support\n");
        close();
        return -1;
    }

    mplane_ = is_mp;
    buf_type_ = mplane_ ? V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE
                        : V4L2_BUF_TYPE_VIDEO_CAPTURE;

    // (2) 依据摄像头类型选择优先像素格式
    const char* card = (const char*)cap.card;
    bool is_rkisp = strstr(card, "rkisp") != nullptr;
    bool is_uvc   = strstr(card, "uvcvideo") != nullptr;

    uint32_t want;
    if (is_rkisp)    want = mplane_ ? V4L2_PIX_FMT_NV12M : V4L2_PIX_FMT_NV12;
    else if (is_uvc) want = V4L2_PIX_FMT_YUYV;
    else             want = mplane_ ? V4L2_PIX_FMT_NV12M : V4L2_PIX_FMT_NV12;

    // (3) 优先格式失败时，枚举兜底
    if (!try_format(want, req_w, req_h))
    {
        uint32_t f; int32_t w, h;
        if (!enumerate_and_pick(&f, &w, &h))
        {
            printf("[v4l2] no usable format\n");
            close();
            return -1;
        }
        if (!try_format(f, w, h))
        {
            close();
            return -1;
        }
    }

    if (request_buffers() != 0) 
    {
        close();
        return -1;
    }

    if (start_streaming() != 0)
    {
        close();
        return -1;
    }

    printf("[v4l2] opened %s: %dx%d fmt=0x%08x %s stride_y=%d stride_uv=%d\n",
           device.c_str(), width_, height_, pixfmt_,
           mplane_ ? "mplane" : "single", stride_y_, stride_uv_);
    return 0;
}

bool V4l2Camera::try_format(uint32_t fourcc, int32_t w, int32_t h)
{
    struct v4l2_format fmt;
    memset(&fmt, 0, sizeof(fmt));
    fmt.type = buf_type_;

    if (mplane_)
    {
        fmt.fmt.pix_mp.width       = w;
        fmt.fmt.pix_mp.height      = h;
        fmt.fmt.pix_mp.pixelformat = fourcc;
        fmt.fmt.pix_mp.num_planes  = 2;   // NV12M: Y + 交错 UV
        if (ioctl(fd_, VIDIOC_S_FMT, &fmt) < 0) return false;
        width_    = fmt.fmt.pix_mp.width;
        height_   = fmt.fmt.pix_mp.height;
        pixfmt_   = fmt.fmt.pix_mp.pixelformat;
        stride_y_  = fmt.fmt.pix_mp.plane_fmt[0].bytesperline;
        stride_uv_ = fmt.fmt.pix_mp.plane_fmt[1].bytesperline;
    }
    else
    {
        fmt.fmt.pix.width       = w;
        fmt.fmt.pix.height      = h;
        fmt.fmt.pix.pixelformat = fourcc;
        fmt.fmt.pix.field       = V4L2_FIELD_NONE;
        if (ioctl(fd_, VIDIOC_S_FMT, &fmt) < 0) return false;
        width_    = fmt.fmt.pix.width;
        height_   = fmt.fmt.pix.height;
        pixfmt_   = fmt.fmt.pix.pixelformat;
        stride_y_ = fmt.fmt.pix.bytesperline;
        stride_uv_ = stride_y_;
    }
    if (stride_y_ <= 0)  stride_y_  = width_;
    if (stride_uv_ <= 0) stride_uv_ = width_;
    return true;
}

bool V4l2Camera::enumerate_and_pick(uint32_t* out_fourcc, int32_t* out_w, int32_t* out_h)
{
    struct v4l2_fmtdesc f;
    memset(&f, 0, sizeof(f));
    f.type = buf_type_;

    for (f.index = 0; ioctl(fd_, VIDIOC_ENUM_FMT, &f) == 0; f.index++)
    {
        struct v4l2_frmsizeenum fs;
        memset(&fs, 0, sizeof(fs));
        fs.index        = 0;
        fs.pixel_format = f.pixelformat;
        if (ioctl(fd_, VIDIOC_ENUM_FRAMESIZES, &fs) != 0) continue;

        if (fs.type == V4L2_FRMSIZE_TYPE_DISCRETE)
        {
            *out_fourcc = f.pixelformat;
            *out_w = fs.discrete.width;
            *out_h = fs.discrete.height;
            return true;
        }
        else if (fs.type == V4L2_FRMSIZE_TYPE_STEPWISE ||
                   fs.type == V4L2_FRMSIZE_TYPE_CONTINUOUS)
        {
            *out_fourcc = f.pixelformat;
            *out_w = fs.stepwise.max_width;
            *out_h = fs.stepwise.max_height;
            return true;
        }
    }
    return false;
}

int32_t V4l2Camera::request_buffers()
{
    struct v4l2_requestbuffers req;
    memset(&req, 0, sizeof(req));
    req.count  = V4L2_CAM_MAX_BUFS;
    req.type   = buf_type_;
    req.memory = V4L2_MEMORY_MMAP;
    if (ioctl(fd_, VIDIOC_REQBUFS, &req) < 0)
    {
        printf("[v4l2] REQBUFS fail: %s\n", strerror(errno));
        return -1;
    }
    nbuf_ = req.count;
    if (nbuf_ < 2)
    {
        printf("[v4l2] too few buffers\n");
        return -1;
    }

    for (int32_t i = 0; i < nbuf_; i++)
    {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type   = buf_type_;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index  = i;

        if (mplane_)
        {
            struct v4l2_plane planes[2];
            memset(planes, 0, sizeof(planes));
            buf.m.planes = planes;
            buf.length   = 2;
            if (ioctl(fd_, VIDIOC_QUERYBUF, &buf) < 0)
            {
                printf("[v4l2] QUERYBUF fail: %s\n", strerror(errno));
                return -1;
            }
            bufs_[i].nplane = buf.length;
            for (uint32_t p = 0; p < buf.length && p < 2; p++)
            {
                bufs_[i].length[p] = planes[p].length;
                bufs_[i].start[p] = mmap(NULL, planes[p].length,
                                         PROT_READ | PROT_WRITE, MAP_SHARED,
                                         fd_, planes[p].m.mem_offset);
                if (bufs_[i].start[p] == MAP_FAILED)
                {
                    printf("[v4l2] mmap fail\n");
                    return -1;
                }
            }
        }
        else
        {
            if (ioctl(fd_, VIDIOC_QUERYBUF, &buf) < 0)
            {
                printf("[v4l2] QUERYBUF fail: %s\n", strerror(errno));
                return -1;
            }
            bufs_[i].nplane    = 1;
            bufs_[i].length[0] = buf.length;
            bufs_[i].start[0]  = mmap(NULL, buf.length,
                                      PROT_READ | PROT_WRITE, MAP_SHARED,
                                      fd_, buf.m.offset);
            if (bufs_[i].start[0] == MAP_FAILED)
            {
                printf("[v4l2] mmap fail\n");
                return -1;
            }
        }
    }
    return 0;
}

int32_t V4l2Camera::start_streaming()
{
    for (int32_t i = 0; i < nbuf_; i++)
    {
        struct v4l2_buffer buf;
        memset(&buf, 0, sizeof(buf));
        buf.type   = buf_type_;
        buf.memory = V4L2_MEMORY_MMAP;
        buf.index  = i;

        if (mplane_)
        {
            struct v4l2_plane planes[2];
            memset(planes, 0, sizeof(planes));
            buf.m.planes = planes;
            buf.length   = 2;
        }
        if (ioctl(fd_, VIDIOC_QBUF, &buf) < 0)
        {
            printf("[v4l2] QBUF fail: %s\n", strerror(errno));
            return -1;
        }
    }

    enum v4l2_buf_type type = (enum v4l2_buf_type)buf_type_;
    if (ioctl(fd_, VIDIOC_STREAMON, &type) < 0)
    {
        printf("[v4l2] STREAMON fail: %s\n", strerror(errno));
        return -1;
    }
    streaming_ = true;
    return 0;
}

int32_t V4l2Camera::get_frame(image_buffer_t* img)
{
    if (fd_ < 0 || !img) return -1;

    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd_, &fds);
    struct timeval tv;
    tv.tv_sec  = 2;
    tv.tv_usec = 0;
    int32_t r = select(fd_ + 1, &fds, NULL, NULL, &tv);
    if (r <= 0) return -1;

    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type   = buf_type_;
    buf.memory = V4L2_MEMORY_MMAP;

    struct v4l2_plane planes[2];
    if (mplane_)
    {
        memset(planes, 0, sizeof(planes));
        buf.m.planes = planes;
        buf.length   = 2;
    }

    if (ioctl(fd_, VIDIOC_DQBUF, &buf) < 0) return -1;
    dq_index_ = buf.index;

    memset(img, 0, sizeof(*img));
    img->width         = width_;
    img->height        = height_;
    img->width_stride  = stride_y_;
    img->height_stride = height_;
    img->fd            = -1;

    if (mplane_)
    {
        img->virt_addr       = (uint8_t*)bufs_[dq_index_].start[0];  // Y
        img->virt_addr_uv    = (uint8_t*)bufs_[dq_index_].start[1];  // UV
        img->width_stride    = stride_y_;
        img->width_stride_uv = stride_uv_;
        img->height_stride   = height_;
        img->fd              = -1;
        img->format          = IMAGE_FORMAT_YUV420SP_NV12;
        img->size            = stride_y_ * height_ + stride_uv_ * (height_ / 2);  // 仅供参考
    }
    else
    {
        img->virt_addr = (uint8_t*)bufs_[dq_index_].start[0];
        img->size      = buf.bytesused;
        if (pixfmt_ == V4L2_PIX_FMT_YUYV)
            img->format = IMAGE_FORMAT_YUYV;
        else if (pixfmt_ == V4L2_PIX_FMT_MJPEG)
            img->format = IMAGE_FORMAT_MJPEG;
        else
            img->format = IMAGE_FORMAT_YUV420SP_NV12;
    }
    return 0;
}

void V4l2Camera::release_frame()
{
    if (fd_ < 0 || dq_index_ < 0) return;

    struct v4l2_buffer buf;
    memset(&buf, 0, sizeof(buf));
    buf.type   = buf_type_;
    buf.memory = V4L2_MEMORY_MMAP;
    buf.index  = dq_index_;

    if (mplane_)
    {
        struct v4l2_plane planes[2];
        memset(planes, 0, sizeof(planes));
        buf.m.planes = planes;
        buf.length   = 2;
    }
    ioctl(fd_, VIDIOC_QBUF, &buf);
    dq_index_ = -1;
}