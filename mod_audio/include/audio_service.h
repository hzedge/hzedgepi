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

#ifndef MOD_AUDIO_AUDIO_SERVICE_H
#define MOD_AUDIO_AUDIO_SERVICE_H

#include <functional>
#include <memory>
#include <string>

#include "audio_config.h"

namespace mod_audio
{

using WordDetectedCallback =
    std::function<void(const std::string& word, float confidence, double timeSec)>;

// 采集 + TFLite 两段推理的服务封装（内部实现细节用 pimpl 隐藏，避免泄漏 ALSA/TFLite 头）
class AudioService
{
public:
    AudioService();
    ~AudioService();   // stop + join + 释放模型/关闭采集

    AudioService(const AudioService&) = delete;
    AudioService& operator=(const AudioService&) = delete;

    bool init(const AudioAppConfig& cfg);   // 打开 ALSA + 加载两个模型
    void start(WordDetectedCallback cb);    // 启动采集/推理线程
    void stop();                            // 置停止标志并 join

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace mod_audio

#endif // MOD_AUDIO_AUDIO_SERVICE_H