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

#ifndef SUBSCRIPTION_MANAGER_H
#define SUBSCRIPTION_MANAGER_H

#include <any>
#include <cstdint>
#include <typeinfo>

#include "handler_registry.h"
#include "listener_base.h"
#include "subscription_service.h"
#include "support/logger/logger.h"

// 订阅/监听管理组件：系统必要组件之一，常驻。
// 它是SUBSCRIPTION_SERVICE模块消息的Listener，对外只通过
// handleMessage提供服务，不暴露任何成员函数。
class SubscriptionManager final : public ListenerBase
{
public:
    explicit SubscriptionManager(HandlerRegistry& registry) noexcept
        : registry_(registry)
    {
    }

    ~SubscriptionManager() override = default;

    SubscriptionManager(const SubscriptionManager&) = delete;
    SubscriptionManager& operator=(const SubscriptionManager&) = delete;

protected:
    void regMessageHandlers(KeyedMessageHandlers& out) override
    {  
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_SUBSCRIBE_EVENT},
                    bindHandler(this, &SubscriptionManager::handleSubscribeEvent));
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_SUBSCRIBE_EVENT_MULTI},
                    bindHandler(this, &SubscriptionManager::handleSubscribeEventMulti));
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT},
                    bindHandler(this, &SubscriptionManager::handleUnsubscribeEvent));
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT_MULTI},
                    bindHandler(this, &SubscriptionManager::handleUnsubscribeEventMulti));
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_CLEAR_EVENTS},
                    bindHandler(this, &SubscriptionManager::handleClearEvents));
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_LISTEN_MESSAGE},
                    bindHandler(this, &SubscriptionManager::handleListenMessage));
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_LISTEN_MESSAGE_MULTI},
                    bindHandler(this, &SubscriptionManager::handleListenMessageMulti));
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNLISTEN_MESSAGE},
                    bindHandler(this, &SubscriptionManager::handleUnlistenMessage));
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNLISTEN_MESSAGE_MULTI},
                    bindHandler(this, &SubscriptionManager::handleUnlistenMessageMulti));
        out.emplace(DeliveryKey{MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_CLEAR_MESSAGES},
                    bindHandler(this, &SubscriptionManager::handleClearMessages));
    }

    void initDynListen(MessageCollection& out) override {} // all done statically, no need to init dynamic listening

private:
    // 签名必须与MessageHandlerFn一致：void、参数为const std::any&、非const成员函数。
    void handleSubscribeEvent(const std::any& data)
    {
        if (data.type() != typeid(SubsvcSubscribeEventData)) 
        {
            return;
        }
        const auto& request = std::any_cast<const SubsvcSubscribeEventData&>(data);
        if (!registry_.subscribeEvent(request.moduleName, request.eventName, request.subscriber))
        {
            logWarn("SubscriptionManager::handleSubscribeEvent() failed to subscribe to event: {}:{}",
                request.moduleName, request.eventName);
        }
    }

    void handleSubscribeEventMulti(const std::any& data)
    {
        if (data.type() != typeid(SubsvcSubscribeEventMultiData)) 
        { 
            return; 
        }
        const auto& request = std::any_cast<const SubsvcSubscribeEventMultiData&>(data);
        for (const auto& symbol : request.events)
        {
            if (!registry_.subscribeEvent(symbol.moduleName, symbol.evMsgName, request.subscriber))
            {
                logWarn("SubscriptionManager::handleSubscribeEventMulti() failed to subscribe to event: {}:{}",
                    symbol.moduleName, symbol.evMsgName);
            }
        }
    }

    void handleUnsubscribeEvent(const std::any& data)
    {
        if (data.type() != typeid(SubsvcUnsubscribeEventData)) 
        {
            return;
        }
        const auto& request = std::any_cast<const SubsvcUnsubscribeEventData&>(data);
        if (!registry_.unsubscribeEvent(request.moduleName, request.eventName, request.subscriber))
        {
            logWarn("SubscriptionManager::handleUnsubscribeEvent() failed to unsubscribe from event: {}:{}",
                request.moduleName, request.eventName);
        }
    }

    void handleUnsubscribeEventMulti(const std::any& data)
    {
        if (data.type() != typeid(SubsvcUnsubscribeEventMultiData))
        {
            return;
        }
        const auto& request = std::any_cast<const SubsvcUnsubscribeEventMultiData&>(data);
        for (const auto& symbol : request.events)
        {
            if (!registry_.unsubscribeEvent(symbol.moduleName, symbol.evMsgName, request.subscriber))
            {
                logWarn("SubscriptionManager::handleUnsubscribeEventMulti() failed to unsubscribe from event: {}:{}",
                    symbol.moduleName, symbol.evMsgName);
            }
        }
    }

    void handleClearEvents(const std::any& data)
    {
        if (data.type() != typeid(SubsvcClearEventsData)) 
        {
            return;
        }
        const auto& request = std::any_cast<const SubsvcClearEventsData&>(data);
        if (!registry_.clearEvents(request.subscriber))
        {
            logWarn("SubscriptionManager::handleClearEvents() failed to clear events for subscriber: {}",
                request.subscriber->getSubscriberAddr());
        }
    }

    void handleListenMessage(const std::any& data)
    {
        if (data.type() != typeid(SubsvcListenMessageData)) 
        {
            return;
        }
        const auto& request = std::any_cast<const SubsvcListenMessageData&>(data);
        if (!registry_.listenMessage(request.moduleName, request.messageName, request.listener))
        {
            logWarn("SubscriptionManager::handleListenMessage() failed to listen to message: {}:{}",
                request.moduleName, request.messageName);
        }
    }

    void handleListenMessageMulti(const std::any& data)
    {
        if (data.type() != typeid(SubsvcListenMessageMultiData))
        {
            return;
        }
        const auto& request = std::any_cast<const SubsvcListenMessageMultiData&>(data);
        for (const auto& symbol : request.messages)
        {
            if (!registry_.listenMessage(symbol.moduleName, symbol.evMsgName, request.listener))
            {
                logWarn("SubscriptionManager::handleListenMessageMulti() failed to listen to message: {}:{}",
                    symbol.moduleName, symbol.evMsgName);
            }
        }
    }

    void handleUnlistenMessage(const std::any& data)
    {
        if (data.type() != typeid(SubsvcUnlistenMessageData)) 
        {
            return;
        }
        const auto& request = std::any_cast<const SubsvcUnlistenMessageData&>(data);
        if (!registry_.unlistenMessage(request.moduleName, request.messageName, request.listener))
        {
            logWarn("SubscriptionManager::handleUnlistenMessage() failed to unlisten from message: {}:{}",
                request.moduleName, request.messageName);
        }
    }

    void handleUnlistenMessageMulti(const std::any& data)
    {
        if (data.type() != typeid(SubsvcUnlistenMessageMultiData))
        {
            return;
        }
        const auto& request = std::any_cast<const SubsvcUnlistenMessageMultiData&>(data);
        for (const auto& symbol : request.messages)
        {
            if (!registry_.unlistenMessage(symbol.moduleName, symbol.evMsgName, request.listener))
            {
                logWarn("SubscriptionManager::handleUnlistenMessageMulti() failed to unlisten from message: {}:{}",
                    symbol.moduleName, symbol.evMsgName);
            }
        }
    }

    void handleClearMessages(const std::any& data)
    {
        if (data.type() != typeid(SubsvcClearMessagesData))
        {
            return;
        }
        const auto& request = std::any_cast<const SubsvcClearMessagesData&>(data);
        if (!registry_.clearMessages(request.listener))
        {
            logWarn("SubscriptionManager::handleClearMessages() failed to clear messages for subscriber: {}",
                request.listener->getListenerAddr());
        }
    }

private:
    HandlerRegistry& registry_; 
};

#endif // SUBSCRIPTION_MANAGER_H