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

#ifndef SYSTEM_REGISTRATION_H
#define SYSTEM_REGISTRATION_H

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "listener_base.h"
#include "subscriber_base.h"
#include "handler_registry.h"

// 系统符号表
// 每个(模块名 -> [符号名...])都会在EventTable/MessageTable里注册成一个32位id。
using SystemSymbols = std::map<std::string, std::vector<std::string>>;

// 系统必要组件
// key = (模块名, 符号名)
using ModuleSymbolKey      = std::pair<std::string, std::string>;
using EssentialSubscribers = std::map<ModuleSymbolKey, std::vector<std::shared_ptr<SubscriberBase>>>;
using EssentialListeners   = std::map<ModuleSymbolKey, std::shared_ptr<ListenerBase>>;

class SystemRegistration
{
private:
    SystemRegistration() = default;
    ~SystemRegistration() = default;
    SystemRegistration(const SystemRegistration&) = delete;
    SystemRegistration& operator=(const SystemRegistration&) = delete;

public:
    // 1) 系统必要事件/消息：由DeliveryBus构造函数调用（built-in符号先占位，用户符号排其后）。
    //    regBuiltInEvents()必须包含(MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED)。
    //    regBuiltInMessages()必须包含MODULE_SUBSCRIPTION_SERVICE和MODULE_WORK_SERVICE的消息。
    static SystemSymbols regBuiltInEvents();
    static SystemSymbols regBuiltInMessages();

    // 2) 系统必要订阅者/监听者：由DeliveryBus::seal()调用。
    //    调用时两张表已disableReg()、SubscriberTable/ListenerTable已按容量快照建好、
    //    HandlerRegistry已可用；但返回的组件在其构造期不得回调registry的任何虚函数。
    //    订阅/监听管理组件本身（SubscriptionManager）也在这里创建并返回（它需要registry才能改表）。
    static EssentialSubscribers regBuiltInSubscribers(HandlerRegistry& registry);
    static EssentialListeners   regBuiltInListeners(HandlerRegistry& registry);
};


#endif // SYSTEM_REGISTRATION_H