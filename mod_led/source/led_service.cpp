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

#include "led_service.h"

#include "support/logger/logger.h"

namespace mod_led
{

LedService::~LedService()
{
    release();
}

bool LedService::loadConfig(const std::string& configPath)
{
    if (!loadLedConfig(configPath, config_))
    {
        return false;
    }
    
    controller_ = std::make_unique<led::LedController>(config_.led);
    return true;
}

bool LedService::init()
{
    if (!controller_)
    {
        logError("LedService::init(): controller not loaded yet");
        return false;
    }

    if (led::ErrorCode::SUCCESS != controller_->init())
    {
        logError("LedService::init(): init action failed");
        return false;
    }

    if (led::ErrorCode::SUCCESS != controller_->off())
    {
        logWarn("LedService::init(): initial off failed");
    }
    else
    {
        on_.store(false, std::memory_order_release);
    }

    logInfo("LedService::init(): LED initialized");
    return true;
}

bool LedService::turnOn()
{
    if (!controller_)
    {
        logError("LedService::turnOn(): controller not loaded");
        return false;
    }
    if (led::ErrorCode::SUCCESS != controller_->on())
    {
        logError("LedService::turnOn(): write on failed");
        return false;
    }
    on_.store(true, std::memory_order_release);
    logDebug("LedService::turnOn(): LED on");
    return true;
}

bool LedService::turnOff()
{
    if (!controller_)
    {
        logError("LedService::turnOff(): controller not loaded");
        return false;
    }
    if (led::ErrorCode::SUCCESS != controller_->off())
    {
        logError("LedService::turnOff(): write off failed");
        return false;
    }
    on_.store(false, std::memory_order_release);
    logDebug("LedService::turnOff(): LED off");
    return true;
}

bool LedService::release()
{
    if (released_.exchange(true, std::memory_order_acq_rel))
    {
        return true;
    }
    if (!controller_)
    {
        return false;
    }
    if (led::ErrorCode::SUCCESS != controller_->release())
    {
        logWarn("LedService::release(): release action failed");
        return false;
    }
    logInfo("LedService::release(): LED released");
    return true;
}

} // namespace mod_led