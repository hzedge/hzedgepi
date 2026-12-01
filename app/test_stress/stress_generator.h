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

#ifndef STRESS_GENERATOR_H
#define STRESS_GENERATOR_H

#include <any>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

#include "led_api.h"
#include "subscriber_base.h"
#include "support/logger/logger.h"
#include "system_control_service.h"
#include "workable.h"

// 压测组件：系统启动后开一个独立线程，周期性制造两类负载：
//   1) 消息洪峰：批量LED_TURN_ON（短定时熄灭），压消息链 + LED session；
//   2) 任务洪峰：批量一次性work，压WorkExecutor定时堆。
class StressGenerator final : public SubscriberBase
{
public:
    StressGenerator(std::uint32_t burstSize, std::uint32_t intervalMs, std::uint32_t ledDelayMs)
        : burstSize_(burstSize), intervalMs_(intervalMs), ledDelayMs_(ledDelayMs)
    {
    }
    ~StressGenerator() override
    {
        stop_.store(true, std::memory_order_release);
        if (thread_.joinable()) { thread_.join(); }
    }

    StressGenerator(const StressGenerator&) = delete;
    StressGenerator& operator=(const StressGenerator&) = delete;

protected:
    void regEventHandlers(KeyedEventHandlers& out) override
    {
        out.emplace(DeliveryKey{MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED},
                    bindHandler(this, &StressGenerator::onSystemStarted));
    }

    void initDynSubscribe(EventCollection& /*out*/) override {}

private:
    void onSystemStarted(const std::any& /*data*/)
    {
        bool expected = false;
        if (!started_.compare_exchange_strong(expected, true))
        {
            logWarn("StressGenerator::onSystemStarted(): already started");
            return;
        }
        thread_ = std::thread([this] { run(); });
        logInfo("StressGenerator::onSystemStarted(): started, burst={}, interval={}ms, ledDelay={}ms",
                     burstSize_, intervalMs_, ledDelayMs_);
    }

    void run()
    {
        std::uint64_t sentMsg  = 0;
        std::uint64_t sentWork = 0;

        while (!stop_.load(std::memory_order_acquire))
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(intervalMs_));
            if (stop_.load(std::memory_order_acquire)) { break; }

            // 1) 消息洪峰：批量开灯（短定时熄灭）
            for (std::uint32_t i = 0; i < burstSize_; ++i)
            {
                (void)sendMessage(MODULE_LED, MESSAGE_LED_TURN_ON, LedTurnOnData{true, ledDelayMs_});
            }
            sentMsg += burstSize_;

            // 2) work洪峰
            for (std::uint32_t i = 0; i < burstSize_; ++i)
            {
                auto work = makeWork(std::bind(&StressGenerator::onTaskTick, this));
                work->ensureLife(weak_from_this());
                work->setTimingPolicy(DelayOncePolicy::make(std::chrono::milliseconds(ledDelayMs_)));
                (void)submitWorkable(std::move(work));
            }
            sentWork += burstSize_;

            logInfo("StressGenerator::run(): tick done, total sent {} msgs / {} works",
                         sentMsg, sentWork);
        }
    }

    void onTaskTick()
    {
        // 占位任务：仅用于压WorkExecutor的定时堆与执行路径，不做事
    }

    std::uint32_t burstSize_;
    std::uint32_t intervalMs_;
    std::uint32_t ledDelayMs_;

    std::thread thread_;
    std::atomic<bool> stop_{false};
    std::atomic<bool> started_{false};
};

#endif // STRESS_GENERATOR_H