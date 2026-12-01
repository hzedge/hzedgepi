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

#ifndef MOD_AUDIO_AUDIO_DETECTOR_H
#define MOD_AUDIO_AUDIO_DETECTOR_H

#include <any>
#include <atomic>
#include <string>

#include "audio_api.h"
#include "audio_config.h"
#include "audio_service.h"
#include "listener_base.h"

namespace mod_audio
{

// 唤醒词组件：以 listener 角色监听 AUDIO_PIPELINE_START/STOP，
// 驱动 AudioService，检测到词后发布 AUDIO_WORD_DETECTED 事件。
class AudioDetector final : public ListenerBase
{
public:
    explicit AudioDetector(std::string configPath);
    ~AudioDetector() override;   // service_.stop()

protected:
    void regMessageHandlers(KeyedMessageHandlers& out) override
    {
        out.emplace(DeliveryKey{MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_START},
                    bindHandler(this, &AudioDetector::handleStart));
        out.emplace(DeliveryKey{MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_STOP},
                    bindHandler(this, &AudioDetector::handleStop));
    }

    void initDynListen(MessageCollection& /*out*/) override {}

private:
    void handleStart(const std::any& data);
    void handleStop(const std::any& data);
    void onWord(const std::string& word, float confidence, double timeSec);

    std::string    configPath_;
    AudioAppConfig cfg_;
    AudioService   service_;
    std::atomic<bool> running_{false};
};

} // namespace mod_audio

#endif // MOD_AUDIO_AUDIO_DETECTOR_H