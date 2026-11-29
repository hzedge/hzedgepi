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

#include "handler_registry.h"

void HandlerRegistry::attach(std::shared_ptr<DeliveryQueue> queue,
                              std::shared_ptr<const EventTable> eventTable,
                              std::shared_ptr<const MessageTable> messageTable,
                              std::unique_ptr<SubscriberTable> subscriberTable,
                              std::unique_ptr<ListenerTable> listenerTable)
{
    deliveryQueue_   = std::move(queue);
    eventTable_      = std::move(eventTable);
    messageTable_    = std::move(messageTable);
    subscriberTable_ = std::move(subscriberTable);
    listenerTable_   = std::move(listenerTable);
}

std::pair<bool, std::uint32_t>
HandlerRegistry::lookupEventId(const std::string& moduleName, const std::string& eventName) const
{
    if (!eventTable_)
    {
        return {false, 0};
    }
    const auto [code, eventId] = eventTable_->queryEventId(moduleName, eventName);
    if (EventTable::ErrorCode::SUCCESS != code)
    {
        return {false, 0};
    }
    return {true, eventId};
}

std::pair<bool, std::uint32_t>
HandlerRegistry::lookupMessageId(const std::string& moduleName, const std::string& messageName) const
{
    if (!messageTable_)
    {
        return {false, 0};
    }
    const auto [code, messageId] = messageTable_->queryMessageId(moduleName, messageName);
    if (MessageTable::ErrorCode::SUCCESS != code)
    {
        return {false, 0};
    }
    return {true, messageId};
}

bool HandlerRegistry::subscribeEvent(const std::string& moduleName, const std::string& eventName,
                                      const std::shared_ptr<SubscriberBase>& subscriber)
{
    if (!subscriber || !subscriberTable_)
    {
        return false;
    }
    const auto [ok, eventId] = lookupEventId(moduleName, eventName);
    if (!ok)
    {
        return false;
    }
    subscriber->bindDelivery(deliveryQueue_, eventTable_, messageTable_);
    return HandlerTable::ErrorCode::SUCCESS == subscriberTable_->add(eventId, subscriber);
}

bool HandlerRegistry::unsubscribeEvent(const std::string& moduleName, const std::string& eventName,
                                        const std::shared_ptr<SubscriberBase>& subscriber)
{
    if (!subscriber || !subscriberTable_)
    {
        return false;
    }
    const auto [ok, eventId] = lookupEventId(moduleName, eventName);
    if (!ok)
    {
        return false;
    }
    return HandlerTable::ErrorCode::SUCCESS == subscriberTable_->remove(eventId, subscriber);
}

bool HandlerRegistry::clearEvents(const std::shared_ptr<SubscriberBase>& subscriber)
{
    if (!subscriber || !subscriberTable_)
    {
        return false;
    }
    return HandlerTable::ErrorCode::SUCCESS == subscriberTable_->removeAll(subscriber);
}

bool HandlerRegistry::listenMessage(const std::string& moduleName, const std::string& messageName,
                                     const std::shared_ptr<ListenerBase>& listener)
{
    if (!listener || !listenerTable_)
    {
        return false;
    }
    const auto [ok, messageId] = lookupMessageId(moduleName, messageName);
    if (!ok)
    {
        return false;
    }
    listener->bindDelivery(deliveryQueue_, eventTable_, messageTable_);
    return HandlerTable::ErrorCode::SUCCESS == listenerTable_->add(messageId, listener);
}

bool HandlerRegistry::unlistenMessage(const std::string& moduleName, const std::string& messageName,
                                       const std::shared_ptr<ListenerBase>& listener)
{
    if (!listener || !listenerTable_)
    {
        return false;
    }
    const auto [ok, messageId] = lookupMessageId(moduleName, messageName);
    if (!ok)
    {
        return false;
    }
    return HandlerTable::ErrorCode::SUCCESS == listenerTable_->remove(messageId, listener);
}

bool HandlerRegistry::clearMessages(const std::shared_ptr<ListenerBase>& listener)
{
    if (!listener || !listenerTable_)
    {
        return false;
    }
    return HandlerTable::ErrorCode::SUCCESS == listenerTable_->removeAll(listener);
}

HandlerTable::ErrorCode
HandlerRegistry::subscribeStatic(const std::string& moduleName, const std::string& eventName,
                                  const std::shared_ptr<SubscriberBase>& subscriber)
{
    if (!subscriber || !subscriberTable_ || !deliveryQueue_)
    {
        return HandlerTable::ErrorCode::INVALID_HANDLER;
    }
    const auto [ok, eventId] = lookupEventId(moduleName, eventName);
    if (!ok)
    {
        return HandlerTable::ErrorCode::INVALID_ID;   // 名字没解析到
    }
    subscriber->bindDelivery(deliveryQueue_, eventTable_, messageTable_);
    return subscriberTable_->addStatic(eventId, subscriber);
}

HandlerTable::ErrorCode
HandlerRegistry::listenStatic(const std::string& moduleName, const std::string& messageName,
                               const std::shared_ptr<ListenerBase>& listener)
{
    if (!listener || !listenerTable_ || !deliveryQueue_)
    {
        return HandlerTable::ErrorCode::INVALID_HANDLER;
    }
    const auto [ok, messageId] = lookupMessageId(moduleName, messageName);
    if (!ok)
    {
        return HandlerTable::ErrorCode::INVALID_ID;   // 名字没解析到
    }
    listener->bindDelivery(deliveryQueue_, eventTable_, messageTable_);
    return listenerTable_->addStatic(messageId, listener);
}

std::pair<HandlerTable::ErrorCode, HandlerBucketPtr>
HandlerRegistry::getSubscriberBucket(std::uint32_t id) const noexcept
{
    if (!subscriberTable_)
    {
        return {HandlerTable::ErrorCode::INVALID_ID, nullptr};
    }
    return subscriberTable_->getBucket(id);
}

std::pair<HandlerTable::ErrorCode, HandlerBucketPtr>
HandlerRegistry::getListenerBucket(std::uint32_t id) const noexcept
{
    if (!listenerTable_)
    {
        return {HandlerTable::ErrorCode::INVALID_ID, nullptr};
    }
    return listenerTable_->getBucket(id);
}