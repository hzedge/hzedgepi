#include "video_service.h"

#include "support/logger/logger.h"

namespace mod_video
{

VideoService::VideoService() = default;

VideoService::~VideoService()
{
    stop();
}

bool VideoService::init(const VideoAppConfig& cfg)
{
    cfg_ = cfg;

    logInfo("VideoService::init(): opening camera {} ({}x{}@{}fps)",
                 cfg_.device, cfg_.width, cfg_.height, cfg_.fps);

    if (cap_.open(cfg_.device, cfg_.width, cfg_.height) != 0)
    {
        logCritical("VideoService::init(): failed to open camera {}", cfg_.device);
        return false;
    }
    logInfo("VideoService::init(): camera opened: {}", cfg_.device);

#ifndef DISABLE_RKNN
    init_post_process(cfg_.labelPath.c_str());
    if (0 != init_yolo11_model(cfg_.modelPath.c_str(), &rknnAppCtx_))
    {
        logCritical("VideoService::init(): model init failed");
        return false;
    }
#else
    if (0 != init_ssd_labels(cfg_.labelPath.c_str()))
    {
        logCritical("VideoService::init(): labels init failed");
        return false;
    }
    if (0 != init_ssd_model(cfg_.modelPath.c_str(), cfg_.tfliteThreads, &tfliteAppCtx_))
    {
        logCritical("VideoService::init(): model init failed");
        return false;
    }
#endif

    modelInited_ = true;
    logInfo("VideoService::init(): model loaded: {}", cfg_.modelPath);
    return true;
}

void VideoService::start(DetectResultCallback cb)
{
    stop_.store(false, std::memory_order_release);   // 支持stop后再次start
    thread_ = std::thread([this, cb = std::move(cb)]() { pipelineLoop(cb); });
}

void VideoService::stop()
{
    stop_.store(true, std::memory_order_release);
    if (thread_.joinable())
    {
        thread_.join();
    }
}

void VideoService::pipelineLoop(const DetectResultCallback& cb)
{
    image_buffer_t src_image{};
    object_detect_result_list od_results{};
    std::int32_t frame_id = 0;

    while (!stop_.load(std::memory_order_acquire))
    {
        if (cap_.get_frame(&src_image) != 0)
        {
            logError("VideoService::pipelineLoop(): no frame, exiting");
            break;
        }

        if (frame_id % cfg_.inferEveryNFrames == 0)
        {
#ifndef DISABLE_RKNN
            int ret = inference_yolo11_model(&rknnAppCtx_, &src_image, &od_results);
#else
            int ret = inference_ssd_model(&tfliteAppCtx_, &src_image, &od_results);
#endif
            cap_.release_frame();   // 归还buffer（必须在推理之后）

            if (ret != 0)
            {
                logError("VideoService::pipelineLoop(): inference failed");
                break;
            }
        }
        else
        {
            cap_.release_frame();   // 跳帧：不推理，od_results保持上一帧结果
        }

        if (cb)
        {
            cb(od_results);
        }

        ++frame_id;
    }

    if (modelInited_)
    {
#ifndef DISABLE_RKNN
        release_yolo11_model(&rknnAppCtx_);
        deinit_post_process();
#else
        release_ssd_model(&tfliteAppCtx_);
        deinit_ssd_labels();
#endif
        modelInited_ = false;
    }
    cap_.close();
    logInfo("VideoService::pipelineLoop(): pipeline stopped");
}

} // namespace mod_video