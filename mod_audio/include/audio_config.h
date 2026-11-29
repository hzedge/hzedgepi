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

#ifndef MOD_AUDIO_AUDIO_CONFIG_H
#define MOD_AUDIO_AUDIO_CONFIG_H

#include <cstdint>
#include <string>
#include <vector>

namespace mod_audio
{

struct AudioAppConfig
{
    // ---- capture ----
    std::string device       = "hw:0,0";
    std::int32_t captureRate = 16000;
    std::int32_t channels    = 1;

    // ---- model ----
    std::int32_t modelRate     = 16000;
    std::int32_t windowSamples = 16000;   // 1s
    std::int32_t numThreads    = 2;
    std::string  modelPath;               // 单个 DS-CNN 模型

    // ---- 连续推理窗口 ----
    std::int32_t sliceMs   = 250;
    std::int32_t avgWindow = 4;

    // ---- detect ----
    float threshold = 0.8f;   // 平滑后 softmax 得分阈值

    // ---- labels（直接来自 JSON，顺序即模型输出顺序）----
    std::vector<std::string> labels;
    std::vector<std::string> reportWords;
};

bool loadAudioConfig(const std::string& configPath, AudioAppConfig& out);

} // namespace mod_audio

#endif