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

#ifndef MOD_LED_LED_CONTROL_LISTENER_H
#define MOD_LED_LED_CONTROL_LISTENER_H

#include <any>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <utility>

#include "led_api.h"
#include "led_service.h"
#include "listener_base.h"
#include "workable.h"

namespace mod_led
{

// LED控制组件：以listener角色监听LED_TURN_ON消息。
// 收到开灯指令后亮灯，并按指令的定时参数调度灭灯任务；
// 用session（当前亮灯会话）保证旧任务不能熄灭新指令的灯。
class LedControlListener final : public ListenerBase
{
public:
    explicit LedControlListener(std::string configPath);
    ~LedControlListener() override = default;

    LedControlListener(const LedControlListener&) = delete;
    LedControlListener& operator=(const LedControlListener&) = delete;

protected:
    void regMessageHandlers(KeyedMessageHandlers& out) override;
    void initDynListen(MessageCollection& out) override;

private:
    void handleTurnOn(const std::any& data);  // 开灯消息处理
    void handleTurnOff(const std::any& data); // 立即关灯消息处理
    void handleOffDue(std::uint64_t seq);     // 灭灯任务到期回调

    bool ensureInitialized();

    std::string configPath_;
    LedService  service_;

    std::atomic<bool> initialized_{false};
    std::once_flag    initOnce_;

    // 保护"开/关灯 + session更新"为一个原子操作，避免灭灯任务与开灯指令并发竞争
    std::mutex stateMutex_;
    std::uint64_t sessionSeq_ = 0;
    bool       sessionActive_ = false; // true：存在带定时熄灭的当前会话
};

} // namespace mod_led

#endif // MOD_LED_LED_CONTROL_LISTENER_H