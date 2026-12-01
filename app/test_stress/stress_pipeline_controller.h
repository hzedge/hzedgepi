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

#ifndef STRESS_PIPELINE_CONTROLLER_H
#define STRESS_PIPELINE_CONTROLLER_H

#include <any>
#include <typeinfo>

#include "led_api.h"
#include "subscriber_base.h"
#include "support/logger/logger.h"
#include "system_control_service.h"
#include "video_api.h"

// 管线控制层（视频+LED）：
//   系统启动发布VIDEO_PIPELINE_START；
//   检测到人像开灯1秒。
class StressPipelineController final : public SubscriberBase
{
public:
    StressPipelineController() = default;
    ~StressPipelineController() override = default;

    StressPipelineController(const StressPipelineController&) = delete;
    StressPipelineController& operator=(const StressPipelineController&) = delete;

protected:
    void regEventHandlers(KeyedEventHandlers& out) override
    {
        out.emplace(DeliveryKey{MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED},
                    bindHandler(this, &StressPipelineController::onSystemStarted));
        out.emplace(DeliveryKey{MODULE_VIDEO, EVENT_VIDEO_PERSON_DETECTED},
                    bindHandler(this, &StressPipelineController::onPersonDetected));
    }

    void initDynSubscribe(EventCollection& /*out*/) override {}

private:
    void onSystemStarted(const std::any& /*data*/)
    {
        // logInfo("StressPipelineController::onSystemStarted(): send VIDEO_PIPELINE_START");
        // (void)sendMessage(MODULE_VIDEO, VIDEO_PIPELINE_START, NullData{});
    }

    void onPersonDetected(const std::any& data)
    {
        if (data.type() == typeid(PersonDetectedData))
        {
            const auto& p = std::any_cast<const PersonDetectedData&>(data);
            logInfo("StressPipelineController::onPersonDetected(): person detected (count={}), light LED 1s",
                         p.count);
        }
        (void)sendMessage(MODULE_LED, MESSAGE_LED_TURN_ON, LedTurnOnData{true, 1000});
    }
};

#endif // STRESS_PIPELINE_CONTROLLER_H