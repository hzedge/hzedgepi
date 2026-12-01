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

#include "led_control_listener.h"

#include <typeinfo>
#include "support/logger/logger.h"
#include <chrono>

namespace
{
inline std::uint64_t nowMs()
{
    return static_cast<std::uint64_t>
    (
        std::chrono::duration_cast<std::chrono::milliseconds>
        (
            std::chrono::system_clock::now().time_since_epoch()
        ).count()
    );
}
} // namespace

namespace mod_led
{

LedControlListener::LedControlListener(std::string configPath)
    : configPath_(std::move(configPath))
{
}

void LedControlListener::regMessageHandlers(KeyedMessageHandlers& out)
{
    out.emplace(DeliveryKey{MODULE_LED, MESSAGE_LED_TURN_ON},
                bindHandler(this, &LedControlListener::handleTurnOn));
    out.emplace(DeliveryKey{MODULE_LED, MESSAGE_LED_TURN_OFF},
                bindHandler(this, &LedControlListener::handleTurnOff));
}

void LedControlListener::initDynListen(MessageCollection& /*out*/)
{
    // 全部走静态注册（App的buildEssentialListeners）。
}

bool LedControlListener::ensureInitialized()
{
    std::call_once(initOnce_, [this]() 
    {
        if (service_.loadConfig(configPath_))
        {
            initialized_.store(service_.init(), std::memory_order_release);
        }
        else
        {
            initialized_.store(false, std::memory_order_release);
        }
    });
    return initialized_.load(std::memory_order_acquire);
}

void LedControlListener::handleTurnOn(const std::any& data)
{
    if (data.type() != typeid(LedTurnOnData))
    {
        logWarn("LedControlListener::handleTurnOn(): unexpected data type");
        return;
    }
    const auto& req = std::any_cast<const LedTurnOnData&>(data);

    if (!ensureInitialized())
    {
        logCritical("LedControlListener::handleTurnOn(): LED init failed, ignore command");
        return;
    }

    // 开灯 + session更新需要互斥，与灭灯任务到期回调串行化
    std::lock_guard<std::mutex> lock(stateMutex_);

    if (!service_.turnOn())
    {
        logError("LedControlListener::handleTurnOn(): turn on failed");
        return;
    }

    if (req.autoOff)
    {
        if (0 == req.autoOffDelayMs)
        {
            logWarn("LedControlListener::handleTurnOn(): autoOff=true but delay=0, off immediately");
        }

        // 组建"定时灭灯"任务
        const std::uint64_t seq = ++sessionSeq_;
        auto work = makeWork([this, seq]{ handleOffDue(seq); });
        work->ensureLife(weak_from_this());
        work->setTimingPolicy(DelayOncePolicy::make(std::chrono::milliseconds(req.autoOffDelayMs)));

        sessionActive_ = true;
        if (!submitWorkable(std::move(work)))
        {
            sessionActive_ = false;
            return;
        }

        logInfo("LedControlListener::handleTurnOn(): auto-off scheduled, delay {} ms, session {}",
                     req.autoOffDelayMs, seq);
    }
    else
    {
        // 无定时熄灭：当前无session
        sessionActive_ = false;
        logInfo("LedControlListener::handleTurnOn(): no auto-off, no active session");
    }

    const std::uint64_t session = req.autoOff ? sessionSeq_ : 0;
    (void)publishEvent(MODULE_LED, EVENT_LED_ON,
                       LedIsOnData{nowMs(), req.autoOff, session, req.autoOffDelayMs});
}

void LedControlListener::handleOffDue(std::uint64_t seq)
{
    logDebug("LedControlListener::handleOffDue(): OffDue ENTER session={}", seq);
    std::lock_guard<std::mutex> lock(stateMutex_);
    logInfo("LedControlListener::handleOffDue(): offDue session active={} cur={} session={}",
                 sessionActive_, sessionSeq_, seq);

    // 会话匹配校验：只有"当前session仍指向本任务"才允许灭灯
    if (!sessionActive_ || seq != sessionSeq_)
    {
        logInfo("LedControlListener::handleOffDue(): session mismatch (seq {} vs current {}), skip",
                     seq, sessionSeq_);
        return;
    }

    if (!service_.turnOff())
    {
        logError("LedControlListener::handleOffDue(): turn off failed");
    }
    else
    {
        logInfo("LedControlListener::handleOffDue(): offDue OFF ok seq={}", seq);
        (void)publishEvent(MODULE_LED, EVENT_LED_OFF, LedIsOffData{nowMs()});
    }
    
    // 该灭灯任务已消费，清空session
    sessionActive_ = false;
}

void LedControlListener::handleTurnOff(const std::any& /*data*/)
{
    if (!ensureInitialized())
    {
        logCritical("LedControlListener::handleTurnOff(): LED init failed, ignore command");
        return;
    }

    std::lock_guard<std::mutex> lock(stateMutex_);

    // 无条件熄灭
    if (!service_.turnOff())
    {
        logError("LedControlListener::handleTurnOff(): turn off failed");
        return;
    }

    (void)publishEvent(MODULE_LED, EVENT_LED_OFF, LedIsOffData{nowMs()});
    
    // 熄灭后当前会话立即作废：
    // 尚未到期的灭灯任务到期时会因session不匹配而跳过，不会重复动作
    sessionActive_ = false;

    logInfo("LedControlListener::handleTurnOff(): LED off (unconditional), session cleared");
}

} // namespace mod_led