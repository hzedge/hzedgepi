#include "video_detector.h"
#include "support/logger/logger.h"
#include <chrono>

namespace
{
inline std::uint64_t nowMs()
{
    return static_cast<std::uint64_t>
    (
        std::chrono::duration_cast<std::chrono::milliseconds>
        (
            std::chrono::system_clock::now().time_since_epoch()
        ).count()
    );
}
} // namespace

namespace mod_video
{

VideoDetector::VideoDetector(std::string configPath)
    : configPath_(std::move(configPath))
{
}

VideoDetector::~VideoDetector()
{
    service_.release();
}

void VideoDetector::regMessageHandlers(KeyedMessageHandlers& out)
{
    out.emplace(DeliveryKey{MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_START},
                bindHandler(this, &VideoDetector::handleStart));
    out.emplace(DeliveryKey{MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_STOP},
                bindHandler(this, &VideoDetector::handleStop));
}

void VideoDetector::initDynListen(MessageCollection& /*out*/)
{
    // 走静态注册
}

void VideoDetector::handleStart(const std::any& /*data*/)
{
    bool expected = false;
    if (!running_.compare_exchange_strong(expected, true))
    {
        logWarn("VideoDetector::handleStart(): already running");
        return;
    }

    if (!loadVideoConfig(configPath_, cfg_))
    {
        logCritical("VideoDetector::handleStart(): load config failed: {}", configPath_);
        running_.store(false, std::memory_order_release);
        return;
    }

    if (!service_.init(cfg_))
    {
        logCritical("VideoDetector::handleStart(): video service init failed");
        running_.store(false, std::memory_order_release);
        return;
    }

    service_.start([this](const object_detect_result_list& r) { onFrame(r); });
    logInfo("VideoDetector::handleStart(): video pipeline started");
    (void)publishEvent(MODULE_VIDEO, EVENT_VIDEO_PIPELINE_STARTED,
                       VideoPipelineStartedData{nowMs()});
}

void VideoDetector::handleStop(const std::any& /*data*/)
{
    bool expected = true;
    if (!running_.compare_exchange_strong(expected, false))
    {
        logWarn("VideoDetector::handleStop(): not running");
        return;
    }

    service_.stop();
    logInfo("VideoDetector::handleStop(): video pipeline stopped");
    (void)publishEvent(MODULE_VIDEO, EVENT_VIDEO_PIPELINE_STOPPED,
                       VideoPipelineStoppedData{nowMs()});
}

void VideoDetector::onFrame(const object_detect_result_list& results)
{
    std::uint32_t personCount = 0;
    float maxConf = 0.f;
    for (std::int32_t i = 0; i < results.count; ++i)
    {
        const object_detect_result& det = results.results[i];
        if (det.cls_id == cfg_.personClassId)
        {
            ++personCount;
            if (det.prop > maxConf)
            {
                maxConf = det.prop;
            }
        }
    }

    if (personCount > 0)
    {
        logInfo("VideoDetector::onFrame(): person detected, count={}, maxConf={:.2f}",
                     personCount, maxConf);
        (void)publishEvent(MODULE_VIDEO, EVENT_VIDEO_PERSON_DETECTED,
                           PersonDetectedData{personCount, maxConf});
    }
}

} // namespace mod_video