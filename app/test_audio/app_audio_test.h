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

#ifndef APP_AUDIO_TEST_H
#define APP_AUDIO_TEST_H

#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "app_base.h"
#include "audio_api.h"
#include "audio_detector.h"
#include "audio_controller.h"
#include "system_control_service.h"
#include "app_audio_config.h"

class AppAudioTest final : public AppBase
{
public:
    AppAudioTest(std::string audioConfigPath, 
                 std::string appAudioConfigPath,
                 std::string logDir, 
                 std::string logBaseName)
        : audioConfigPath_(std::move(audioConfigPath)),
          logDir_(std::move(logDir)),
          logBaseName_(std::move(logBaseName))
    {
        if (!loadAppAudioConfig(appAudioConfigPath, appConfig_))
        {
            logWarn("AppAudioTest: use default audio app config");
        }
    }
    ~AppAudioTest() override = default;

    AppAudioTest(const AppAudioTest&) = delete;
    AppAudioTest& operator=(const AppAudioTest&) = delete;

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
            { 
                MODULE_AUDIO, 
                { 
                    EVENT_AUDIO_WORD_DETECTED,
                    EVENT_AUDIO_PIPELINE_STARTED,
                    EVENT_AUDIO_PIPELINE_STOPPED 
                } 
            }
        };
    }

    SystemSeeds::DeliverySymbols buildMessageTable() override
    {
        return SystemSeeds::DeliverySymbols
        {
            { 
                MODULE_AUDIO, 
                { 
                    MESSAGE_AUDIO_PIPELINE_START, 
                    MESSAGE_AUDIO_PIPELINE_STOP 
                } 
            }
        };
    }

    void buildRegistrations(SystemSeeds::KeyedSubscribers& subscribersReg,
                            SystemSeeds::KeyedListeners& listenersReg) override
    {
        auto audioDetector = std::make_shared<mod_audio::AudioDetector>(audioConfigPath_);
        auto audioController = std::make_shared<AudioController>(appConfig_);

        subscribersReg = SystemSeeds::KeyedSubscribers
        {
            { { MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED }, { audioController } },
            { { MODULE_AUDIO, EVENT_AUDIO_WORD_DETECTED },             { audioController } },
        };

        listenersReg = SystemSeeds::KeyedListeners
        {
            { { MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_START }, audioDetector },
            { { MODULE_AUDIO, MESSAGE_AUDIO_PIPELINE_STOP },  audioDetector },
        };
    }

    void buildlayouts(SystemLayouts& layouts) override { (void)layouts; }

    void cleantmp() override {}

    std::string audioConfigPath_;
    AppAudioConfig appConfig_;
    std::string logDir_;
    std::string logBaseName_;
};

#endif // APP_AUDIO_TEST_H