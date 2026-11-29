#ifndef MOD_VIDEO_VIDEO_DETECTOR_H
#define MOD_VIDEO_VIDEO_DETECTOR_H

#include <any>
#include <atomic>
#include <string>
#include <utility>

#include "listener_base.h"
#include "video_api.h"
#include "video_config.h"
#include "video_service.h"

namespace mod_video
{

// 启动后运行摄像头+推理管线，检测到人像时发布VIDEO_PERSON_DETECTED事件。
class VideoDetector final : public ListenerBase
{
public:
    explicit VideoDetector(std::string configPath);
    ~VideoDetector() override;

    VideoDetector(const VideoDetector&) = delete;
    VideoDetector& operator=(const VideoDetector&) = delete;

protected:
    void regMessageHandlers(KeyedMessageHandlers& out) override;
    void initDynListen(MessageCollection& out) override;

private:
    void handleStart(const std::any& data); // VIDEO_PIPELINE_START
    void handleStop(const std::any& data);  // VIDEO_PIPELINE_STOP
    void onFrame(const object_detect_result_list& results);

    std::string configPath_;
    VideoAppConfig cfg_;
    VideoService service_;
    std::atomic<bool> running_{false};
};

} // namespace mod_video

#endif