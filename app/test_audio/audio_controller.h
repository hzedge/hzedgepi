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

#ifndef AUDIO_CONTROLLER_H
#define AUDIO_CONTROLLER_H

#include <any>
#include <typeinfo>
#include <chrono>
#include "app_audio_config.h"
#include "audio_api.h"
#include "subscriber_base.h"
#include "support/logger/logger.h"
#include "system_control_service.h"

class AudioController final : public SubscriberBase
{
public:
    explicit AudioController(AppAudioConfig cfg) : cfg_(cfg) {}

protected:
    void regEventHandlers(KeyedEventHandlers& out) override
    {
        out.emplace(DeliveryKey{MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED},
                    bindHandler(this, &AudioController::onSystemStarted));
        out.emplace(DeliveryKey{MODULE_AUDIO, EVENT_AUDIO_WORD_DETECTED},
                    bindHandler(this, &AudioController::onWordDetected));
    }
    void initDynSubscribe(EventCollection& /*out*/) override {}

private:
    void onSystemStarted(const std::any& /*d*/)
    {
        logInfo("AudioController: send MESSAGE_AUDIO_PIPELINE_START");
        (void)sendMessage(MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_START, NullData{});

        if (cfg_.autoStop && cfg_.stopCountdownSec > 0)
        {
            auto work = makeWork([this]{ onAutoStop(); });
            work->ensureLife(weak_from_this());
            work->setTimingPolicy(DelayOncePolicy::make(std::chrono::seconds(cfg_.stopCountdownSec)));
            (void)submitWorkable(std::move(work));
            logInfo("AudioController: auto-stop in {}s", cfg_.stopCountdownSec);
        }
    }

    void onAutoStop()
    {
        logInfo("AudioController: send MESSAGE_AUDIO_PIPELINE_STOP (auto-stop)");
        (void)sendMessage(MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_STOP, NullData{});
    }
    
    void onWordDetected(const std::any& data)
    {
        if (data.type() != typeid(WordDetectedData)) return;
        const auto& d = std::any_cast<const WordDetectedData&>(data);
        logInfo("word detected: '{}' confidence={:.3f}", d.word, d.confidence);
    }

private:
    AppAudioConfig cfg_;
};

#endif // AUDIO_CONTROLLER_H