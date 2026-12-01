#ifndef MOD_VIDEO_VIDEO_API_H
#define MOD_VIDEO_VIDEO_API_H

#include <cstdint>

#define MODULE_VIDEO "MODULE_VIDEO"

// message: 启停视频管线（收到即执行）
#define MESSAGE_VIDEO_PIPELINE_START "MESSAGE_VIDEO_PIPELINE_START"
// MESSAGE_VIDEO_PIPELINE_START use NullData defined in deliverable.h

#define MESSAGE_VIDEO_PIPELINE_STOP  "MESSAGE_VIDEO_PIPELINE_STOP"
// MESSAGE_VIDEO_PIPELINE_STOP use NullData defined in deliverable.h

// event: 管线真正启动/停止后派生（预留扩展点）
#define EVENT_VIDEO_PIPELINE_STARTED "EVENT_VIDEO_PIPELINE_STARTED"
struct VideoPipelineStartedData
{
    std::uint64_t timestamp = 0; // ms since epoch
};

#define EVENT_VIDEO_PIPELINE_STOPPED "EVENT_VIDEO_PIPELINE_STOPPED"
struct VideoPipelineStoppedData
{
    std::uint64_t timestamp = 0;
};

// event: 人像检测
#define EVENT_VIDEO_PERSON_DETECTED "EVENT_VIDEO_PERSON_DETECTED"
struct PersonDetectedData
{
    std::uint32_t count         = 0;
    float         maxConfidence = 0.f;
};

#endif // MOD_VIDEO_VIDEO_API_H