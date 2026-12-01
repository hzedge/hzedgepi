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

#ifndef SUBSCRIBER_BASE_H
#define SUBSCRIBER_BASE_H

#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "delivery_handler_base.h"
#include "subscription_service.h"

// Virtual inherentance to allow being both a Subscriber and a Listener
class SubscriberBase : public virtual DeliveryHandlerBase
{
public:
    SubscriberBase() = default;
    ~SubscriberBase() override = default;

    // 动态初始订阅：主事件循环启动后，先bindDelivery()，再调本函数接入系统。
    // 注意：这里只是把订阅消息投进队列，"落表"发生在SubscriptionManager（worker线程）上，
    // 属于异步生效；调用返回不代表已经订阅成功。
    void initDynSubscriber()
    {
        EventCollection eventCollection = {};
        initDynSubscribe(eventCollection);
        dynSubscribeMulti(eventCollection);
    }

    // Identifier in the SubscriptionTable
    // SubscriberBase* ListenerBase* may be different because of virtual inherentance
    std::uintptr_t getSubscriberAddr() const noexcept
    {
        return reinterpret_cast<std::uintptr_t>(static_cast<const void*>(this));
    }

protected:
    using KeyedEventHandlers = std::map<DeliveryKey, std::function<void(const std::any&)>>;
    using EventCollection = std::vector<DeliveryKey>;

    virtual void regEventHandlers(KeyedEventHandlers& out) = 0;
    virtual void initDynSubscribe(EventCollection& out) = 0;

private:
    using EventHandlerMap = std::map<std::uint32_t, std::function<void(const std::any&)>>;

    void initSubscriber() override final
    {
        KeyedEventHandlers keyedEventHandlers = {};
        regEventHandlers(keyedEventHandlers);
        initEventHandlers(keyedEventHandlers);
    }

    void initEventHandlers(const KeyedEventHandlers& keyedEventHandlers)
    {
        for (auto [key, handlerFn] : keyedEventHandlers)
        {
            auto lookup = lookupEventId(key.first, key.second);
            if (lookup.first)
            {
                eventHandlerMap_.emplace(lookup.second, handlerFn);
            }
            else
            {
                logError("DeliveryHandlerBase::initEventHandlers() failed to lookup eventId for {}:{}",
                         key.first, key.second);
            }
        }
    }

    void handleEvent(const Event& event) override final
    {
        const auto it = eventHandlerMap_.find(event.getId());
        if (eventHandlerMap_.end() == it)
        {
            logWarn("DeliveryHandlerBase::handleEvent() eventHandler not found for id: {}",
                    event.getId());
            return;
        }
        it->second(event.getData());
    }

    // 取本对象的shared_ptr。
    // 必须由make_shared/shared_ptr持有，否则为空（weak_from_this未初始化）。
    // 虚继承下不能写 std::static_pointer_cast<SubscriberBase>(...)：从虚基类向下转型static_cast是非法的，
    // 只能用别名构造 —— 共享控制块 + 把指针指向SubscriberBase子对象。
    std::shared_ptr<SubscriberBase> sharedSubscriber() noexcept
    {
        std::shared_ptr<DeliveryHandlerBase> self = weak_from_this().lock();
        if (!self)
        {
            return nullptr;
        }
        return std::shared_ptr<SubscriberBase>(std::move(self), this);
    }

protected:
    void dynSubscribe(const DeliveryKey& event)
    {
        const std::shared_ptr<SubscriberBase> self = sharedSubscriber();
        if (!self)
        {
            return;   // 未被shared_ptr持有：无法把自身交给订阅表，直接放弃
        }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_SUBSCRIBE_EVENT,
                          SubsvcSubscribeEventData{event.first, event.second, self});
    }

    void dynSubscribeMulti(const EventCollection& events)
    {
        if (events.empty())
        {
            return;
        }
        const std::shared_ptr<SubscriberBase> self = sharedSubscriber();
        if (!self)
        {
            return;
        }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_SUBSCRIBE_EVENT_MULTI,
                          SubsvcSubscribeEventMultiData{toSubSvcSymbols(events), self});
    }

    void dynUnSubscribe(const DeliveryKey& event)
    {
        const std::shared_ptr<SubscriberBase> self = sharedSubscriber();
        if (!self)
        {
            return;
        }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT,
                          SubsvcUnsubscribeEventData{event.first, event.second, self});
    }

    void dynUnSubscribeMulti(const EventCollection& events)
    {
        if (events.empty())
        {
            return;
        }
        const std::shared_ptr<SubscriberBase> self = sharedSubscriber();
        if (!self)
        {
            return;
        }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT_MULTI,
                          SubsvcUnsubscribeEventMultiData{toSubSvcSymbols(events), self});
    }

    void dynClearSubscribe()
    {
        const std::shared_ptr<SubscriberBase> self = sharedSubscriber();
        if (!self)
        {
            return;
        }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_CLEAR_EVENTS,
                          SubsvcClearEventsData{self});
    }

private:
    EventHandlerMap eventHandlerMap_;
};

#endif // SUBSCRIBER_BASE_H