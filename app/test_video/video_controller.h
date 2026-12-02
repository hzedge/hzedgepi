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

#ifndef VIDEO_CONTROLLER_H
#define VIDEO_CONTROLLER_H

#include <any>
#include <typeinfo>
#include <chrono>

#include "subscriber_base.h"
#include "support/logger/logger.h"
#include "system_control_service.h"
#include "video_api.h"
#include "app_video_config.h"

class VideoController final : public SubscriberBase
{
public:
    explicit VideoController(AppVideoConfig cfg) : cfg_(cfg) {}

protected:
    void regEventHandlers(KeyedEventHandlers& out) override
    {
        out.emplace(DeliveryKey{MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED},
                    bindHandler(this, &VideoController::onSystemStarted));
        out.emplace(DeliveryKey{MODULE_VIDEO, EVENT_VIDEO_PERSON_DETECTED},
                    bindHandler(this, &VideoController::onPersonDetected));
    }
    void initDynSubscribe(EventCollection& /*out*/) override {}

private:
    void onSystemStarted(const std::any& /*d*/)
    {
        logInfo("VideoController: send MESSAGE_VIDEO_PIPELINE_START");
        (void)sendMessage(MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_START, NullData{});

        if (cfg_.autoStop && cfg_.stopCountdownSec > 0)
        {
            auto work = makeWork([this]{ onAutoStop(); });
            work->ensureLife(weak_from_this());
            work->setTimingPolicy
                (DelayOncePolicy::make(std::chrono::seconds(cfg_.stopCountdownSec)));
            (void)submitWorkable(std::move(work));
            logInfo("VideoController: auto-stop in {}s", cfg_.stopCountdownSec);
        }
    }
    void onAutoStop()
    {
        logInfo("VideoController: send MESSAGE_VIDEO_PIPELINE_STOP (auto-stop)");
        (void)sendMessage(MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_STOP, NullData{});
    }
    void onPersonDetected(const std::any& data)
    {
        if (data.type() == typeid(PersonDetectedData))
        {
            const auto& p = std::any_cast<const PersonDetectedData&>(data);
            logInfo("person detected: count={} maxConfidence={:.2f}", p.count, p.maxConfidence);
        }
    }

    AppVideoConfig cfg_;
};

#endif // VIDEO_CONTROLLER_H