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

#include "system_registration.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "subscription_manager.h"      // SubscriptionManager
#include "subscription_service.h"      // MODULE_SUBSCRIPTION_SERVICE + SUBSVC_*
#include "system_control_service.h"    // MODULE_SYSTEM_CONTROL + EVENT_SYSCTRL_SYSTEM_STARTED
#include "work_service.h"
#include "work_executor.h"

// 1) 系统必要事件：DeliveryBus构造函数调用
SystemSymbols SystemRegistration::regBuiltInEvents()
{
    return SystemSymbols
    {
        { MODULE_SYSTEM_CONTROL, { EVENT_SYSCTRL_SYSTEM_STARTED } },
    };
}

// 2) 系统必要消息：DeliveryBus构造函数调用
SystemSymbols SystemRegistration::regBuiltInMessages()
{
    return SystemSymbols
    {
        { MODULE_SUBSCRIPTION_SERVICE,
          {
              MESSAGE_SUBSVC_SUBSCRIBE_EVENT,
              MESSAGE_SUBSVC_SUBSCRIBE_EVENT_MULTI,
              MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT,
              MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT_MULTI,
              MESSAGE_SUBSVC_CLEAR_EVENTS,
              MESSAGE_SUBSVC_LISTEN_MESSAGE,
              MESSAGE_SUBSVC_LISTEN_MESSAGE_MULTI,
              MESSAGE_SUBSVC_UNLISTEN_MESSAGE,
              MESSAGE_SUBSVC_UNLISTEN_MESSAGE_MULTI,
              MESSAGE_SUBSVC_CLEAR_MESSAGES,
          } },

        { MODULE_WORK_SERVICE,
          {
              MESSAGE_WORKSVC_SUBMIT_WORKABLE,
              MESSAGE_WORKSVC_EXECUTE_WORKABLE,
              MESSAGE_WORKSVC_CANCEL_WORKABLE
          } },
    };
}

// 3) 系统必要订阅者：DeliveryBus::seal()调用
EssentialSubscribers SystemRegistration::regBuiltInSubscribers(HandlerRegistry& /*registry*/)
{
    // 当前没有内置subscriber（SubscriptionManager是listener），返回空表即可。
    // 将来内置组件若要订阅事件，按 (模块名, 事件名) 为key放进这张表。
    return EssentialSubscribers{};
}

// 4) 系统必要监听者：DeliveryBus::seal()调用
EssentialListeners SystemRegistration::regBuiltInListeners(HandlerRegistry& registry)
{
    const std::shared_ptr<ListenerBase> manager =
        std::make_shared<SubscriptionManager>(registry);
    const std::shared_ptr<ListenerBase> workExecutor = 
        std::make_shared<WorkExecutor>();

    return EssentialListeners
    {
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_SUBSCRIBE_EVENT        }, manager },
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_SUBSCRIBE_EVENT_MULTI  }, manager },
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT      }, manager },
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNSUBSCRIBE_EVENT_MULTI}, manager },
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_CLEAR_EVENTS           }, manager },
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_LISTEN_MESSAGE         }, manager },
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_LISTEN_MESSAGE_MULTI   }, manager },
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNLISTEN_MESSAGE       }, manager },
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_UNLISTEN_MESSAGE_MULTI }, manager },
        { { MODULE_SUBSCRIPTION_SERVICE, MESSAGE_SUBSVC_CLEAR_MESSAGES         }, manager },

        { { MODULE_WORK_SERVICE, MESSAGE_WORKSVC_SUBMIT_WORKABLE  }, workExecutor },
        { { MODULE_WORK_SERVICE, MESSAGE_WORKSVC_EXECUTE_WORKABLE }, workExecutor },
        { { MODULE_WORK_SERVICE, MESSAGE_WORKSVC_CANCEL_WORKABLE  }, workExecutor },
    };
}