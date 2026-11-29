#ifndef MOD_VIDEO_VIDEO_CONFIG_H
#define MOD_VIDEO_VIDEO_CONFIG_H

#include <string>
#include <cstdint>

namespace mod_video
{

struct VideoAppConfig
{
    std::string device = "/dev/video0";
    std::int32_t  width  = 800;
    std::int32_t  height = 600;
    std::int32_t  fps    = 30;
    std::string modelPath;
    std::string labelPath;
    std::int32_t  personClassId = 0;  // coco person=0；SSD labelmapping person=1
    std::int32_t  tfliteThreads = 2;  // TFLite CPU/XNNPACK推理线程数，仅DISABLE_RKNN时生效
    std::int32_t  inferEveryNFrames = 1;  // 跳帧：每N帧推理一次；1=不跳帧，建议TFLite时在配置文件中设置3~5
};

bool loadVideoConfig(const std::string& configPath, VideoAppConfig& out);

} // namespace mod_video

#endif // MOD_VIDEO_VIDEO_CONFIG_H