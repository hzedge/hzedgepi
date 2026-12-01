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

#ifndef WAKEWORD_PIPELINE_CONTROLLER_H
#define WAKEWORD_PIPELINE_CONTROLLER_H

#include <any>
#include <typeinfo>

#include "audio_api.h"
#include "led_api.h"
#include "subscriber_base.h"
#include "support/logger/logger.h"
#include "system_control_service.h"
#include "video_api.h"

// 唤醒词管线控制层：
//   系统启动 -> 常驻开启音频唤醒词管线（AUDIO_PIPELINE_START）；
//   唤醒词yes -> VIDEO_PIPELINE_START；no -> VIDEO_PIPELINE_STOP；
//   on -> 开灯常亮；off -> 关灯；检测到人像 -> 开灯1秒。
class WakewordPipelineController final : public SubscriberBase
{
public:
    WakewordPipelineController() = default;
    ~WakewordPipelineController() override = default;

    WakewordPipelineController(const WakewordPipelineController&) = delete;
    WakewordPipelineController& operator=(const WakewordPipelineController&) = delete;

protected:
    void regEventHandlers(KeyedEventHandlers& out) override
    {
        out.emplace(DeliveryKey{MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED},
                    bindHandler(this, &WakewordPipelineController::onSystemStarted));
        out.emplace(DeliveryKey{MODULE_AUDIO, EVENT_AUDIO_WORD_DETECTED},
                    bindHandler(this, &WakewordPipelineController::onWordDetected));
        out.emplace(DeliveryKey{MODULE_VIDEO, EVENT_VIDEO_PERSON_DETECTED},
                    bindHandler(this, &WakewordPipelineController::onPersonDetected));
    }

    void initDynSubscribe(EventCollection& /*out*/) override {}

private:
    void onSystemStarted(const std::any& /*data*/)
    {
        logInfo("WakewordPipelineController::onSystemStarted(): send AUDIO_PIPELINE_START");
        (void)sendMessage(MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_START, NullData{});
    }

    void onWordDetected(const std::any& data)
    {
        if (data.type() != typeid(WordDetectedData))
        {
            logWarn("WakewordPipelineController::onWordDetected(): unexpected data type");
            return;
        }
        const auto& d = std::any_cast<const WordDetectedData&>(data);
        logInfo("WakewordPipelineController::onWordDetected(): word='{}' confidence={:.3f}",
                     d.word, d.confidence);

        if (d.word == "go")      (void)sendMessage(MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_START, NullData{});
        else if (d.word == "stop") (void)sendMessage(MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_STOP,  NullData{});
        else if (d.word == "yes")  (void)sendMessage(MODULE_LED,   MESSAGE_LED_TURN_ON,  LedTurnOnData{false, 0});
        else if (d.word == "no")   (void)sendMessage(MODULE_LED,   MESSAGE_LED_TURN_OFF, NullData{});
    }

    void onPersonDetected(const std::any& data)
    {
        if (data.type() == typeid(PersonDetectedData))
        {
            const auto& p = std::any_cast<const PersonDetectedData&>(data);
            logInfo("WakewordPipelineController::onPersonDetected(): person detected (count={}), light LED 200ms",
                         p.count);
        }
        (void)sendMessage(MODULE_LED, MESSAGE_LED_TURN_ON, LedTurnOnData{true, 200});
    }
};

#endif // WAKEWORD_PIPELINE_CONTROLLER_H