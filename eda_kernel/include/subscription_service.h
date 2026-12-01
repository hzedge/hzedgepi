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

#ifndef SUBSCRIPTION_SERVICE_H
#define SUBSCRIPTION_SERVICE_H

#include <memory>
#include <utility>
#include <string>
#include <vector>

// 前置声明
class SubscriberBase;   
class ListenerBase;

// SubSvcSymbol是多种消息data中共用的结构
struct SubSvcSymbol
{
    std::string moduleName = {};
    std::string evMsgName  = {}; // event name or messge name
};

inline std::vector<SubSvcSymbol>
toSubSvcSymbols(const std::vector<std::pair<std::string, std::string>>& symbols)
{
    std::vector<SubSvcSymbol> out;
    out.reserve(symbols.size());
    for (const auto& [moduleName, name] : symbols)
    {
        out.push_back(SubSvcSymbol{moduleName, name});
    }
    return out;
}

// 订阅/监听管理模块的对外契约。
//
// 只有两类代码依赖本头文件：
//   1. SubscriptionManager —— 实现这些消息；
//   2. 任何想动态订阅/取消订阅/监听/取消监听的组件 —— 发送这些消息。
// 两者都不依赖DeliveryBus/订阅表/投递管道。
//
// 本文件也是"模块 API 头文件"的样板：
//   module name -> 该模块的 message/event -> 各自的Data结构体

#define MODULE_SUBSCRIPTION_SERVICE "MODULE_SUBSCRIPTION_SERVICE"


// messages：每种动作一条独立消息
#define MESSAGE_SUBSVC_SUBSCRIBE_EVENT          "MESSAGE_SUBSVC_SUBSCRIBE_EVENT"
struct SubsvcSubscribeEventData
{
    std::string                     moduleName;
    std::string                     eventName;
    std::shared_ptr<SubscriberBase> subscriber;
};

#define MESSAGE_SUBSVC_SUBSCRIBE_EVENT_MULTI    "MESSAGE_SUBSVC_SUBSCRIBE_EVENT_MULTI"
struct SubsvcSubscribeEventMultiData
{
    std::vector<SubSvcSymbol>       events;
    std::shared_ptr<SubscriberBase> subscriber;
};

#define MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT        "MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT"
struct SubsvcUnsubscribeEventData
{
    std::string                     moduleName;
    std::string                     eventName;
    std::shared_ptr<SubscriberBase> subscriber;
};

#define MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT_MULTI  "MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT_MULTI"
struct SubsvcUnsubscribeEventMultiData
{
    std::vector<SubSvcSymbol>       events;
    std::shared_ptr<SubscriberBase> subscriber;
};

#define MESSAGE_SUBSVC_CLEAR_EVENTS             "MESSAGE_SUBSVC_CLEAR_EVENTS"
struct SubsvcClearEventsData
{
    std::shared_ptr<SubscriberBase> subscriber;
};

#define MESSAGE_SUBSVC_LISTEN_MESSAGE           "MESSAGE_SUBSVC_LISTEN_MESSAGE"
struct SubsvcListenMessageData
{
    std::string                   moduleName;
    std::string                   messageName;
    std::shared_ptr<ListenerBase> listener;
};

#define MESSAGE_SUBSVC_LISTEN_MESSAGE_MULTI     "MESSAGE_SUBSVC_LISTEN_MESSAGE_MULTI"
struct SubsvcListenMessageMultiData
{
    std::vector<SubSvcSymbol>     messages;
    std::shared_ptr<ListenerBase> listener;
};

#define MESSAGE_SUBSVC_UNLISTEN_MESSAGE         "MESSAGE_SUBSVC_UNLISTEN_MESSAGE"
struct SubsvcUnlistenMessageData
{
    std::string                   moduleName;
    std::string                   messageName;
    std::shared_ptr<ListenerBase> listener;
};

#define MESSAGE_SUBSVC_UNLISTEN_MESSAGE_MULTI   "MESSAGE_SUBSVC_UNLISTEN_MESSAGE_MULTI"
struct SubsvcUnlistenMessageMultiData
{
    std::vector<SubSvcSymbol>     messages;
    std::shared_ptr<ListenerBase> listener;
};

#define MESSAGE_SUBSVC_CLEAR_MESSAGES           "MESSAGE_SUBSVC_CLEAR_MESSAGES"
struct SubsvcClearMessagesData
{
    std::shared_ptr<ListenerBase> listener;
};

#endif // SUBSCRIPTION_SERVICE_H