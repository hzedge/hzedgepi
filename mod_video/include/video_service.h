#ifndef MOD_VIDEO_VIDEO_SERVICE_H
#define MOD_VIDEO_VIDEO_SERVICE_H

#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "video_config.h"
#include "v4l2_camera.h"
#include "od_result.h"
#ifndef DISABLE_RKNN
#include "yolo11.h"
#else
#include "tflite/ssd_mobilenet.h"
#endif

namespace mod_video
{

using DetectResultCallback = std::function<void(const object_detect_result_list&)>;

// 摄像头 + RKNN推理的服务封装。
class VideoService
{
public:
    VideoService();
    ~VideoService(); // release

    bool init(const VideoAppConfig& cfg);
    void start(DetectResultCallback cb);
    void stop();
    void release();

    bool isInited() const
    {
        return inited_.load(std::memory_order_acquire);
    }

private:
    void pipelineLoop(const DetectResultCallback& cb);

    VideoAppConfig cfg_;
    V4l2Camera cap_;
#ifndef DISABLE_RKNN
    rknn_app_context_t  rknnAppCtx_{};
#else
    tflite_app_context_t tfliteAppCtx_{};
#endif

    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> inited_{false};
};

} // namespace mod_video

#endif