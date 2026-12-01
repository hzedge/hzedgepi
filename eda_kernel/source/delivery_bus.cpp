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

#include <utility>
#include <exception>
#include "delivery_bus.h"
#include "event.h"
#include "system_control_service.h"

namespace
{
    DeliveryBus::ErrorCode mapSubscribeResult(HandlerTable::ErrorCode e)
    {
        switch (e)
        {
        case HandlerTable::ErrorCode::SUCCESS:         return DeliveryBus::ErrorCode::SUCCESS;
        case HandlerTable::ErrorCode::CAPACITY_FULL:   return DeliveryBus::ErrorCode::CAPACITY_FULL;
        case HandlerTable::ErrorCode::INVALID_ID:      return DeliveryBus::ErrorCode::EVENT_NOT_FOUND;
        default:                                       return DeliveryBus::ErrorCode::INVALID_INPUT;
        }
    }

    DeliveryBus::ErrorCode mapListenResult(HandlerTable::ErrorCode e)
    {
        switch (e)
        {
        case HandlerTable::ErrorCode::SUCCESS:         return DeliveryBus::ErrorCode::SUCCESS;
        case HandlerTable::ErrorCode::CAPACITY_FULL:   return DeliveryBus::ErrorCode::CAPACITY_FULL;
        case HandlerTable::ErrorCode::INVALID_ID:      return DeliveryBus::ErrorCode::MESSAGE_NOT_FOUND;
        default:                                       return DeliveryBus::ErrorCode::INVALID_INPUT;
        }
    }
}

DeliveryBus::DeliveryBus(const SystemSeeds& seeds, const SystemLayouts& layouts)
    : seeds_(seeds),
      layouts_(layouts),
      eventTable_  (std::make_shared<EventTable>()),
      messageTable_(std::make_shared<MessageTable>()),
      deliveryQueue_(std::make_shared<DeliveryQueue>(layouts.deliveryCapHint)),
      executableQueue_ (std::make_shared<ExecutableQueue>(layouts.executableCapHint)),
      threadPool_  (executableQueue_)
{
    threadPool_.setThreadCount(layouts.workerThreads);
    threadPool_.setDequeueTimeout(layouts.dequeueTimeoutUs);

    (void)regEvents  (SystemRegistration::regBuiltInEvents());
    (void)regMessages(SystemRegistration::regBuiltInMessages());
}

DeliveryBus::~DeliveryBus()
{
    stop();
}

DeliveryBus::ErrorCode DeliveryBus::regEvents(const SystemSymbols& events)
{
    if (Phase::REGISTERING != phase_) { return ErrorCode::WRONG_PHASE; }

    for (const auto& [moduleName, names] : events)
    {
        for (const auto& name : names)
        {
            if (EventTable::ErrorCode::SUCCESS != eventTable_->regEvent(moduleName, name))
            {
                return ErrorCode::INVALID_INPUT;
            }
        }
    }
    return ErrorCode::SUCCESS;
}

DeliveryBus::ErrorCode DeliveryBus::regMessages(const SystemSymbols& messages)
{
    if (Phase::REGISTERING != phase_) { return ErrorCode::WRONG_PHASE; }

    for (const auto& [moduleName, names] : messages)
    {
        for (const auto& name : names)
        {
            if (MessageTable::ErrorCode::SUCCESS != messageTable_->regMessage(moduleName, name))
            {
                return ErrorCode::INVALID_INPUT;
            }
        }
    }
    return ErrorCode::SUCCESS;
}

DeliveryBus::ErrorCode DeliveryBus::seal()
{
    if (Phase::REGISTERING != phase_) { return ErrorCode::WRONG_PHASE; }

    ErrorCode result = ErrorCode::SUCCESS;

    if (seeds_.makeEventTableFn_)
    {
        result = regEvents(seeds_.makeEventTableFn_());
        if (ErrorCode::SUCCESS != result) { return result; }
    }
    if (seeds_.makeMessageTableFn_)
    {
        result = regMessages(seeds_.makeMessageTableFn_());
        if (ErrorCode::SUCCESS != result) { return result; }
    }

    eventTable_->disableReg();
    messageTable_->disableReg();

    // 建桶后立即把两张表交给 registry_ 全权管理
    registry_.attach(deliveryQueue_,
                     eventTable_,
                     messageTable_,
                     std::make_unique<SubscriberTable>(eventTable_->perModuleEventCount()),
                     std::make_unique<ListenerTable>(messageTable_->perModuleMessageCount()));

    phase_ = Phase::SEALED;

    if (EventTable::ErrorCode::SUCCESS !=
        eventTable_->queryEventId(MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED).first)
    {
        return ErrorCode::EVENT_NOT_FOUND;
    }

    try
    {
        result = regEssentialHandlers();
        if (ErrorCode::SUCCESS != result) { return result; }
    }
    catch (const std::exception& e)
    {
        logCritical("DeliveryBus::seal(): component init threw: {}", e.what());
        return ErrorCode::COMPONENT_INIT_FAILED;
    }
    catch (...)
    {
        logCritical("DeliveryBus::seal(): component init threw unknown exception");
        return ErrorCode::COMPONENT_INIT_FAILED;
    }

    return ErrorCode::SUCCESS;
}

DeliveryBus::ErrorCode DeliveryBus::regEssentialHandlers()
{
    const auto applySubscribers =
        [this](const SystemSeeds::KeyedSubscribers& subscribers) -> ErrorCode
        {
            for (const auto& [key, group] : subscribers)
            {
                const auto& [moduleName, eventName] = key;
                for (const auto& subscriber : group)
                {
                    const ErrorCode result = mapSubscribeResult(
                        registry_.subscribeStatic(moduleName, eventName, subscriber));
                    if (ErrorCode::SUCCESS != result) { return result; }
                }
            }
            return ErrorCode::SUCCESS;
        };

    const auto applyListeners =
        [this](const SystemSeeds::KeyedListeners& listeners) -> ErrorCode
        {
            for (const auto& [key, listener] : listeners)
            {
                const auto& [moduleName, messageName] = key;
                const ErrorCode result = mapListenResult(
                    registry_.listenStatic(moduleName, messageName, listener));
                if (ErrorCode::SUCCESS != result) { return result; }
            }
            return ErrorCode::SUCCESS;
        };

    const EssentialSubscribers builtInSubscribers =
        SystemRegistration::regBuiltInSubscribers(registry_);
    const EssentialListeners builtInListeners =
        SystemRegistration::regBuiltInListeners(registry_);

    SystemSeeds::KeyedSubscribers appSubscribers;
    SystemSeeds::KeyedListeners   appListeners;
    if (seeds_.makeRegistrationsFn_)
    {
        seeds_.makeRegistrationsFn_(appSubscribers, appListeners);
    }

    // 顺序：subscriber 先、listener 后；built-in 先、app 后
    ErrorCode result = applySubscribers(builtInSubscribers);
    if (ErrorCode::SUCCESS != result) { return result; }

    result = applySubscribers(appSubscribers);
    if (ErrorCode::SUCCESS != result) { return result; }

    result = applyListeners(builtInListeners);
    if (ErrorCode::SUCCESS != result) { return result; }

    result = applyListeners(appListeners);
    if (ErrorCode::SUCCESS != result) { return result; }

    return ErrorCode::SUCCESS;
}

DeliveryBus::ErrorCode DeliveryBus::run()
{
    if (Phase::SEALED != phase_) { return ErrorCode::WRONG_PHASE; }

    if (running_.exchange(true, std::memory_order_acq_rel))
    {
        return ErrorCode::EVENT_LOOP_RUNNING;
    }

    phase_ = Phase::RUNNING;

    threadPool_.start();
    publishSystemStarted();

    DeliveryQueue::ConsumerToken consumerToken(deliveryQueue_->raw());
    moodycamel::ProducerToken producerToken(*executableQueue_);

    while (!stop_.load(std::memory_order_acquire))
    {
        DeliveryQueue::constDeliverablePtr deliverable;
        if (!deliveryQueue_->waitDequeue(consumerToken, deliverable, layouts_.dequeueTimeoutUs))
        {
            continue;
        }
        if (!deliverable) { continue; }

        const auto [code, bucket] = (Deliverable::EVENT == deliverable->getTag())
                ? registry_.getSubscriberBucket(deliverable->getId())
                : registry_.getListenerBucket(deliverable->getId());
        if (HandlerTable::ErrorCode::SUCCESS != code || !bucket)
        {
            logWarn("Drop deliverable: tag={} id={} code={} event_of_id={} message_of_id={}",
                         static_cast<std::int32_t>(deliverable->getTag()),
                         deliverable->getId(), static_cast<std::int32_t>(code),
                         (eventTable_->queryEventName(deliverable->getId())).second,
                         (messageTable_->queryMessageName(deliverable->getId())).second);
            continue;
        }

        bucket->fanout(deliverable, *executableQueue_, producerToken);
    }

    threadPool_.stop();
    threadPool_.join();
    running_.store(false, std::memory_order_release);
    return ErrorCode::SUCCESS;
}

void DeliveryBus::stop() noexcept
{
    stop_.store(true, std::memory_order_release);
}

void DeliveryBus::publishSystemStarted()
{
    const auto [code, eventId] = eventTable_->queryEventId(MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED);
    if (EventTable::ErrorCode::SUCCESS != code) { return; }

    deliveryQueue_->publish(Event::makeEvent(eventId, NullData{}));
}