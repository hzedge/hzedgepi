// Copyright (c) 2026 hzedge. All Rights Reserved.
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#ifndef MOD_AUDIO_AUDIO_API_H
#define MOD_AUDIO_AUDIO_API_H

#include <cstdint>
#include <string>

#define MODULE_AUDIO "MODULE_AUDIO"

#define MESSAGE_AUDIO_PIPELINE_START "MESSAGE_AUDIO_PIPELINE_START"
// use NullData defined in deliverable.h

#define MESSAGE_AUDIO_PIPELINE_STOP  "MESSAGE_AUDIO_PIPELINE_STOP"
// use NullData defined in deliverable.h

#define EVENT_AUDIO_PIPELINE_STARTED "EVENT_AUDIO_PIPELINE_STARTED"
struct AudioPipelineStartedData
{
    std::uint64_t timestamp = 0;
};

#define EVENT_AUDIO_PIPELINE_STOPPED "EVENT_AUDIO_PIPELINE_STOPPED"
struct AudioPipelineStoppedData
{
    std::uint64_t timestamp = 0;
};

#define EVENT_AUDIO_WORD_DETECTED "EVENT_AUDIO_WORD_DETECTED"
struct WordDetectedData
{
    std::string word;
    float       confidence = 0.f;
};

#endif // MOD_AUDIO_AUDIO_API_H