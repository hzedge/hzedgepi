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

#ifndef LISTENER_BASE_H
#define LISTENER_BASE_H

#include <cstdint>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "delivery_handler_base.h"
#include "subscription_service.h"

class ListenerBase : public virtual DeliveryHandlerBase
{
public:
    ListenerBase() = default;
    ~ListenerBase() override = default;

    // if not statically listened before the start of main event loop, listen dynamically 
    void initDynListener()
    {
        MessageCollection messageCollection = {};
        initDynListen(messageCollection);
        dynListenMulti(messageCollection);
    }

    std::uintptr_t getListenerAddr() const noexcept
    {
        return reinterpret_cast<std::uintptr_t>(static_cast<const void*>(this));
    }

protected:
    using KeyedMessageHandlers = std::map<DeliveryKey, std::function<void(const std::any&)>>;
    using MessageCollection = std::vector<DeliveryKey>;

    virtual void regMessageHandlers(KeyedMessageHandlers& out) = 0;
    virtual void initDynListen(MessageCollection& out) = 0;
private:
    using MessageHandlerMap    = std::map<std::uint32_t, std::function<void(const std::any&)>>;

    void initListener() override final
    {
        KeyedMessageHandlers keyedMessageHandlers = {};
        regMessageHandlers(keyedMessageHandlers);
        initMessageHandlers(keyedMessageHandlers);
    }

    void initMessageHandlers(const KeyedMessageHandlers& keyedMessageHandlers)
    {
        for (auto [key, handlerFn] : keyedMessageHandlers)
        {
            auto lookup = lookupMessageId(key.first, key.second);
            if (lookup.first)
            {
                messageHandlerMap_.emplace(lookup.second, handlerFn);
            }
            else
            {
                logError("DeliveryHandlerBase::initMessageHandlers() failed to lookup messageId for {}:{}",
                         key.first, key.second);
            }
        }
    }

    void handleMessage(const Message& message) override final
    {
        const auto it = messageHandlerMap_.find(message.getId());
        if (messageHandlerMap_.end() == it)
        {
            logWarn("DeliveryHandlerBase::handleMessage() messageHandler not found for id: {}",
                    message.getId());
            return;
        }
        it->second(message.getData());
    }

    std::shared_ptr<ListenerBase> sharedListener() noexcept
    {
        std::shared_ptr<DeliveryHandlerBase> self = weak_from_this().lock();
        if (!self)
        {
            return nullptr;
        }
        return std::shared_ptr<ListenerBase>(std::move(self), this);
    }

protected:
    void dynListen(const DeliveryKey& message)
    {
        const std::shared_ptr<ListenerBase> self = sharedListener();
        if (!self) { return; }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_LISTEN_MESSAGE,
                          SubsvcListenMessageData{message.first, message.second, self});
    }

    void dynListenMulti(const MessageCollection& messages)
    {
        if (messages.empty())
        {
            return;
        }
        const std::shared_ptr<ListenerBase> self = sharedListener();
        if (!self)
        {
            return;
        }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_LISTEN_MESSAGE_MULTI,
                          SubsvcListenMessageMultiData{toSubSvcSymbols(messages), self});
    }

    void dynUnListen(const DeliveryKey& message)
    {
        const std::shared_ptr<ListenerBase> self = sharedListener();
        if (!self)
        {
            return;
        }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNLISTEN_MESSAGE,
                          SubsvcUnlistenMessageData{message.first, message.second, self});
    }

    void dynUnListenMulti(const MessageCollection& messages)
    {
        if (messages.empty())
        {
            return;
        }
        const std::shared_ptr<ListenerBase> self = sharedListener();
        if (!self)
        {
            return;
        }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNLISTEN_MESSAGE_MULTI,
                          SubsvcUnlistenMessageMultiData{toSubSvcSymbols(messages), self});
    }

    void dynClearListen()
    {
        const std::shared_ptr<ListenerBase> self = sharedListener();
        if (!self)
        {
            return;
        }
        (void)sendMessage(MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_CLEAR_MESSAGES,
                          SubsvcClearMessagesData{self});
    }

private:
    MessageHandlerMap messageHandlerMap_;
};

#endif // LISTENER_BASE_H