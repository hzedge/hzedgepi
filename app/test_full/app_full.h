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

#ifndef APP_FULL_H
#define APP_FULL_H

#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "app_base.h"
#include "audio_api.h"
#include "audio_detector.h"
#include "led_api.h"
#include "led_control_listener.h"
#include "full_controller.h"
#include "system_control_service.h"
#include "video_api.h"
#include "video_detector.h"
#include "full_app_config.h"

// 音频常驻 + 词控视频启停 + 人像控灯 + 词控灯
class AppFull final : public AppBase
{
public:
    AppFull(std::string ledConfigPath, 
            std::string videoConfigPath,
            std::string audioConfigPath, 
            std::string appConfigPath,
            std::string logDir, 
            std::string logBaseName)
        : ledConfigPath_(std::move(ledConfigPath)),
          videoConfigPath_(std::move(videoConfigPath)),
          audioConfigPath_(std::move(audioConfigPath)),
          logDir_(std::move(logDir)),
          logBaseName_(std::move(logBaseName))
    {
        if (!loadFullAppConfig(appConfigPath, appConfig_))
        {
            logWarn("AppFull: use default app config");
        }
    }
    ~AppFull() override = default;

    AppFull(const AppFull&) = delete;
    AppFull& operator=(const AppFull&) = delete;

private:
    logger::LoggerSingleton::Config buildLoggerCfg() override
    {
        logger::LoggerSingleton::Config cfg;
        cfg.mode           = logger::LoggerSingleton::Mode::Async;
        cfg.level          = logger::LoggerSingleton::Level::Trace;
        cfg.flush_level    = logger::LoggerSingleton::Level::Warn;
        cfg.log_dir        = logDir_;
        cfg.base_name      = logBaseName_;
        cfg.enable_console = true;
        cfg.enable_file    = true;
        return cfg;
    }

    SystemSeeds::DeliverySymbols buildEventTable() override
    {
        return SystemSeeds::DeliverySymbols
        {
            { MODULE_LED,   { EVENT_LED_ON, EVENT_LED_OFF } },
            { MODULE_VIDEO, { EVENT_VIDEO_PERSON_DETECTED,
                              EVENT_VIDEO_PIPELINE_STARTED,
                              EVENT_VIDEO_PIPELINE_STOPPED } },
            { MODULE_AUDIO, { EVENT_AUDIO_WORD_DETECTED,
                              EVENT_AUDIO_PIPELINE_STARTED,
                              EVENT_AUDIO_PIPELINE_STOPPED } },
        };
    }

    SystemSeeds::DeliverySymbols buildMessageTable() override
    {
        return SystemSeeds::DeliverySymbols
        {
            { MODULE_LED,   { MESSAGE_LED_TURN_ON, MESSAGE_LED_TURN_OFF } },
            { MODULE_VIDEO, { MESSAGE_VIDEO_PIPELINE_START, MESSAGE_VIDEO_PIPELINE_STOP } },
            { MODULE_AUDIO, { MESSAGE_AUDIO_PIPELINE_START, MESSAGE_AUDIO_PIPELINE_STOP } },
        };
    }

    void buildRegistrations(SystemSeeds::KeyedSubscribers& subscribersReg,
                            SystemSeeds::KeyedListeners& listenersReg) override
    {
        auto ledListener = std::make_shared<mod_led::LedControlListener>(ledConfigPath_);
        auto videoDetector = std::make_shared<mod_video::VideoDetector>(videoConfigPath_);
        auto audioDetector = std::make_shared<mod_audio::AudioDetector>(audioConfigPath_);
        auto fullController = std::make_shared<FullController>(appConfig_);

        subscribersReg = SystemSeeds::KeyedSubscribers
        {
            { { MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED }, { fullController } },
            { { MODULE_VIDEO, EVENT_VIDEO_PERSON_DETECTED },           { fullController } },
            { { MODULE_AUDIO, EVENT_AUDIO_WORD_DETECTED },             { fullController } },
        };

        listenersReg = SystemSeeds::KeyedListeners
        {
            { { MODULE_LED,   MESSAGE_LED_TURN_ON },          ledListener },
            { { MODULE_LED,   MESSAGE_LED_TURN_OFF },         ledListener },
            { { MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_START }, videoDetector },
            { { MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_STOP },  videoDetector },
            { { MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_START }, audioDetector },
            { { MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_STOP },  audioDetector },
        };
    }

    void buildlayouts(SystemLayouts& layouts) override { (void)layouts; }

    void cleantmp() override {}

    std::string ledConfigPath_;
    std::string videoConfigPath_;
    std::string audioConfigPath_;
    FullAppConfig appConfig_;
    std::string logDir_;
    std::string logBaseName_;
};

#endif // APP_FULL_H