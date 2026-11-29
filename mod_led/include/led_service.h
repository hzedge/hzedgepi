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

#ifndef MOD_LED_LED_SERVICE_H
#define MOD_LED_LED_SERVICE_H

#include <atomic>
#include <memory>
#include <string>

#include "led_config.h"
#include "led_controller.h"

namespace mod_led
{

// LED业务组件：加载配置 -> 构造控制器 -> 开/关灯。
class LedService
{
public:
    LedService() = default;
    ~LedService();

    bool loadConfig(const std::string& configPath);
    bool init();
    bool turnOn();
    bool turnOff();
    bool release();

    bool isOn() const
    {
        return on_.load(std::memory_order_acquire);
    }

private:
    LedAppConfig config_;
    std::unique_ptr<led::LedController> controller_;
    std::atomic<bool> on_{false};
    std::atomic<bool> released_{false};
};

} // namespace mod_led

#endif // MOD_LED_LED_SERVICE_H