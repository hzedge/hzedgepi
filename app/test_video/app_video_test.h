// Part of the logic of this file is derived from rknn_model_zoo's yolo11 demo,
// copyright/license info see mod_video/engine/NOTICE_*.md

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

#ifndef APP_VIDEO_TEST_H
#define APP_VIDEO_TEST_H

#include <filesystem>
#include <memory>
#include <string>
#include <utility>

#include "app_base.h"
#include "video_controller.h"
#include "system_control_service.h"
#include "video_api.h"
#include "video_detector.h"

class AppVideoTest final : public AppBase
{
public:
    AppVideoTest(std::string videoConfigPath,
                 std::string appVideoConfigPath,
                 std::string logDir, 
                 std::string logBaseName)
        : videoConfigPath_(std::move(videoConfigPath)),
          logDir_(std::move(logDir)),
          logBaseName_(std::move(logBaseName))
    {
        if (!loadAppVideoConfig(appVideoConfigPath, appConfig_))
        {
            logWarn("AppVideoTest: use default video app config");
        }
    }
    ~AppVideoTest() override = default;

    AppVideoTest(const AppVideoTest&) = delete;
    AppVideoTest& operator=(const AppVideoTest&) = delete;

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
                MODULE_VIDEO, 
                { 
                    EVENT_VIDEO_PERSON_DETECTED, 
                    EVENT_VIDEO_PIPELINE_STARTED, 
                    EVENT_VIDEO_PIPELINE_STOPPED 
                } 
            }
        };
    }

    SystemSeeds::DeliverySymbols buildMessageTable() override
    {
        return SystemSeeds::DeliverySymbols
        {
            { 
                MODULE_VIDEO, 
                { 
                    MESSAGE_VIDEO_PIPELINE_START, 
                    MESSAGE_VIDEO_PIPELINE_STOP 
                } 
            }
        };
    }

    void buildRegistrations(SystemSeeds::KeyedSubscribers& subscribersReg,
                            SystemSeeds::KeyedListeners& listenersReg) override
    {
        auto videoDetector = std::make_shared<mod_video::VideoDetector>(videoConfigPath_);
        auto videoController = std::make_shared<VideoController>(appConfig_);

        subscribersReg = SystemSeeds::KeyedSubscribers
        {
            { { MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED }, { videoController } },
            { { MODULE_VIDEO, EVENT_VIDEO_PERSON_DETECTED },           { videoController } },
        };

        listenersReg = SystemSeeds::KeyedListeners
        {
            { { MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_START }, videoDetector },
            { { MODULE_VIDEO, MESSAGE_VIDEO_PIPELINE_STOP  }, videoDetector },
        };
    }

    void buildlayouts(SystemLayouts& layouts) override
    {
        (void)layouts;
    }

    void cleantmp() override {}

    std::string videoConfigPath_;
    AppVideoConfig appConfig_;
    std::string logDir_;
    std::string logBaseName_;
};

#endif // APP_VIDEO_TEST_H