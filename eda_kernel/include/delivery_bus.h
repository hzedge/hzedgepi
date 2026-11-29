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

#ifndef DELIVERY_BUS_H
#define DELIVERY_BUS_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include <map>
#include <functional>
#include "delivery_queue.h"
#include "handler_registry.h"
#include "event_table.h"
#include "listener_table.h"
#include "message_table.h"
#include "subscriber_table.h"
#include "system_registration.h"   // SystemSymbols
#include "executable.h"
#include "thread_pool.h"

struct SystemLayouts
{
    std::size_t  deliveryCapHint   = 1024;   // DeliveryQueue初始容量
    std::size_t  executableCapHint = 1024;   // ExecutableQueue初始容量
    std::size_t  workerThreads     = 4;      // 工作线程数
    std::int64_t dequeueTimeoutUs  = 200000; // 出队超时（微秒），实测如果20ms就会有5%的cpu占用，200ms几乎消失
};

struct SystemSeeds
{
    using DeliverySymbols = std::map<std::string, std::vector<std::string>>;
    using DeliveryKey = std::pair<std::string, std::string>;
    using KeyedSubscribers = std::map<DeliveryKey, std::vector<std::shared_ptr<SubscriberBase>>>;
    using KeyedListeners = std::map<DeliveryKey, std::shared_ptr<ListenerBase>>;

    using MakeEventTableFn = std::function<DeliverySymbols()>;
    using MakeMessageTableFn = std::function<DeliverySymbols()>;
    using MakeRegistrationsFn = std::function<void(KeyedSubscribers&, KeyedListeners&)>;

    MakeEventTableFn    makeEventTableFn_    = {};
    MakeMessageTableFn  makeMessageTableFn_  = {};
    MakeRegistrationsFn makeRegistrationsFn_ = {};
};

class DeliveryBus final
{
public:
    enum ErrorCode
    {
        UNKNOWN = -1,
        SUCCESS = 0,
        WRONG_PHASE,
        INVALID_INPUT,
        EVENT_NOT_FOUND,
        MESSAGE_NOT_FOUND,
        CAPACITY_FULL,
        EVENT_LOOP_RUNNING,
        COMPONENT_INIT_FAILED,
    };

    explicit DeliveryBus(const SystemSeeds& seeds, const SystemLayouts& layouts = SystemLayouts());
    ~DeliveryBus();
    DeliveryBus(const DeliveryBus&) = delete;
    DeliveryBus& operator=(const DeliveryBus&) = delete;

    ErrorCode seal();
    ErrorCode run();
    void stop() noexcept;
    bool running() const noexcept
    {
        return running_.load(std::memory_order_acquire);
    }

private:
    ErrorCode regEvents  (const SystemSymbols& events);
    ErrorCode regMessages(const SystemSymbols& messages);

    ErrorCode regEssentialHandlers();
    void      publishSystemStarted();

private:
    enum class Phase
    {
        REGISTERING,
        SEALED,
        RUNNING,
    };

    SystemSeeds   seeds_;
    SystemLayouts layouts_;

    Phase   phase_ = Phase::REGISTERING;

    std::shared_ptr<EventTable>   eventTable_;
    std::shared_ptr<MessageTable> messageTable_;

    HandlerRegistry registry_;

    std::shared_ptr<DeliveryQueue> deliveryQueue_;
    std::shared_ptr<ExecutableQueue> executableQueue_;
    ThreadPool threadPool_;

    std::atomic<bool> running_{false};
    std::atomic<bool> stop_{false};
};

#endif // DELIVERY_BUS_H