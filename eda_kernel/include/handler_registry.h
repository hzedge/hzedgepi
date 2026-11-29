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

#ifndef HANDLER_REGISTRY_H
#define HANDLER_REGISTRY_H

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "delivery_queue.h"
#include "event_table.h"
#include "listener_table.h"
#include "message_table.h"
#include "subscriber_table.h"

// SubscriptionManager 改表用的唯一入口（组合式具体类）。
// DeliveryBus 持有本类实例，由它全权管理 subscriberTable_ / listenerTable_：
//   - 动态路径（SubscriptionManager 调用）：走HandlerTable的COW增删；
//   - 静态路径（DeliveryBus::seal 调用）：走HandlerTable的直接落桶（无COW）。
// 调用方拿不到SubscriberTable/ListenerTable/DeliveryQueue本身。
class HandlerRegistry
{
public:
    HandlerRegistry() = default;
    ~HandlerRegistry() = default;
    HandlerRegistry(const HandlerRegistry&) = delete;
    HandlerRegistry& operator=(const HandlerRegistry&) = delete;

    // DeliveryBus 在建表之后、注册组件之前调用一次。
    void attach(std::shared_ptr<DeliveryQueue> queue,
                std::shared_ptr<const EventTable> eventTable,
                std::shared_ptr<const MessageTable> messageTable,
                std::unique_ptr<SubscriberTable> subscriberTable,
                std::unique_ptr<ListenerTable> listenerTable);

    // 动态路径：SubscriptionManager 运行期改表（COW）
    bool subscribeEvent  (const std::string& moduleName, const std::string& eventName,
                          const std::shared_ptr<SubscriberBase>& subscriber);
    bool unsubscribeEvent(const std::string& moduleName, const std::string& eventName,
                          const std::shared_ptr<SubscriberBase>& subscriber);
    bool clearEvents     (const std::shared_ptr<SubscriberBase>& subscriber);

    bool listenMessage   (const std::string& moduleName, const std::string& messageName,
                          const std::shared_ptr<ListenerBase>& listener);
    bool unlistenMessage (const std::string& moduleName, const std::string& messageName,
                          const std::shared_ptr<ListenerBase>& listener);
    bool clearMessages   (const std::shared_ptr<ListenerBase>& listener);

    // 静态路径：DeliveryBus::seal() 期间直接落桶（无COW）
    HandlerTable::ErrorCode subscribeStatic(const std::string& moduleName, const std::string& eventName,
                                            const std::shared_ptr<SubscriberBase>& subscriber);
    HandlerTable::ErrorCode listenStatic(const std::string& moduleName, const std::string& messageName,
                                         const std::shared_ptr<ListenerBase>& listener);

    // 热路径：主事件循环按id取桶（只读、无锁）
    std::pair<HandlerTable::ErrorCode, HandlerBucketPtr> getSubscriberBucket(std::uint32_t id) const noexcept;
    std::pair<HandlerTable::ErrorCode, HandlerBucketPtr> getListenerBucket(std::uint32_t id) const noexcept;

private:
    std::pair<bool, std::uint32_t> lookupEventId(const std::string& moduleName,
                                                 const std::string& eventName) const;
    std::pair<bool, std::uint32_t> lookupMessageId(const std::string& moduleName,
                                                   const std::string& messageName) const;

    std::shared_ptr<DeliveryQueue>      deliveryQueue_;
    std::shared_ptr<const EventTable>   eventTable_;
    std::shared_ptr<const MessageTable> messageTable_;

    std::unique_ptr<SubscriberTable> subscriberTable_;
    std::unique_ptr<ListenerTable>   listenerTable_;
};

#endif // HANDLER_REGISTRY_H