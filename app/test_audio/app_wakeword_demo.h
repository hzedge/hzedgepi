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

#ifndef APP_WAKEWORD_DEMO_H
#define APP_WAKEWORD_DEMO_H

#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "app_base.h"
#include "audio_api.h"
#include "audio_detector.h"
#include "led_api.h"
#include "led_control_listener.h"
#include "wakeword_pipeline_controller.h"
#include "system_control_service.h"
#include "video_api.h"
#include "video_detector.h"

inline std::filesystem::path appExecutableDir()
{
    std::error_code ec;
    const std::filesystem::path exe = std::filesystem::canonical("/proc/self/exe", ec);
    if (ec) { return std::filesystem::current_path(); }
    return exe.parent_path();
}

// 唤醒词演示 App：音频常驻 + 词控视频启停 + 人像控灯 + 词控灯
class AppWakewordDemo final : public AppBase
{
public:
    AppWakewordDemo(std::string ledConfigPath, std::string videoConfigPath,
                    std::string audioConfigPath, std::string logDir, std::string logBaseName)
        : ledConfigPath_(std::move(ledConfigPath)),
          videoConfigPath_(std::move(videoConfigPath)),
          audioConfigPath_(std::move(audioConfigPath)),
          logDir_(std::move(logDir)),
          logBaseName_(std::move(logBaseName)),
          ledListener_(std::make_shared<mod_led::LedControlListener>(ledConfigPath_)),
          videoDetector_(std::make_shared<mod_video::VideoDetector>(videoConfigPath_)),
          audioDetector_(std::make_shared<mod_audio::AudioDetector>(audioConfigPath_)),
          pipelineController_(std::make_shared<WakewordPipelineController>())
    {
    }
    ~AppWakewordDemo() override = default;

    AppWakewordDemo(const AppWakewordDemo&) = delete;
    AppWakewordDemo& operator=(const AppWakewordDemo&) = delete;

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
        subscribersReg = SystemSeeds::KeyedSubscribers
        {
            { { MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED }, { pipelineController_ } },
            { { MODULE_VIDEO, EVENT_VIDEO_PERSON_DETECTED },           { pipelineController_ } },
            { { MODULE_AUDIO, EVENT_AUDIO_WORD_DETECTED },             { pipelineController_ } },
        };

        listenersReg = SystemSeeds::KeyedListeners
        {
            { { MODULE_LED,   MESSAGE_LED_TURN_ON },          ledListener_ },
            { { MODULE_LED,   MESSAGE_LED_TURN_OFF },         ledListener_ },
            { { MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_START }, videoDetector_ },
            { { MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_STOP },  videoDetector_ },
            { { MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_START }, audioDetector_ },
            { { MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_STOP },  audioDetector_ },
        };
    }

    void buildlayouts(SystemLayouts& layouts) override { (void)layouts; }

    void cleantmp() override {}

    std::string ledConfigPath_;
    std::string videoConfigPath_;
    std::string audioConfigPath_;
    std::string logDir_;
    std::string logBaseName_;
    std::shared_ptr<mod_led::LedControlListener>  ledListener_;
    std::shared_ptr<mod_video::VideoDetector>     videoDetector_;
    std::shared_ptr<mod_audio::AudioDetector>     audioDetector_;
    std::shared_ptr<WakewordPipelineController>   pipelineController_;
};

#endif // APP_WAKEWORD_DEMO_H