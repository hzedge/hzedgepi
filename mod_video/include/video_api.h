#ifndef MOD_VIDEO_VIDEO_API_H
#define MOD_VIDEO_VIDEO_API_H

#include <cstdint>

#define MODULE_VIDEO          "MODULE_VIDEO"

// message: VIDEO_PIPELINE_START / VIDEO_PIPELINE_STOP
#define VIDEO_PIPELINE_START  "VIDEO_PIPELINE_START"
// VIDEO_PIPELINE_START use NullData defined in deliverable.h

#define VIDEO_PIPELINE_STOP   "VIDEO_PIPELINE_STOP"
// VIDEO_PIPELINE_STOP use NullData defined in deliverable.h

// event: VIDEO_PERSON_DETECTED
#define VIDEO_PERSON_DETECTED "VIDEO_PERSON_DETECTED"
struct PersonDetectedData
{
    std::uint32_t count         = 0;    // 本帧检出人像数量
    float         maxConfidence = 0.f;  // 本帧人像最高置信度
};

#endif // MOD_VIDEO_VIDEO_API_H