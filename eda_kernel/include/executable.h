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

#ifndef EXECUTABLE_H
#define EXECUTABLE_H

#include <cstddef>
#include <cstdint>
#include <memory>
#include "blockingconcurrentqueue.h"
#include "deliverable.h"
#include "delivery_handler_trait.h"

// 主事件循环 --> ExecutableQueue --> 工作线程
struct Executable
{
    std::shared_ptr<const Deliverable>    payload;
    std::shared_ptr<DeliveryHandlerTrait> handler;

    void operator()() const
    {
        if (handler && payload)
        {
            handler->handleDelivery(*payload);
        }
    }
};

using ExecutableQueue = moodycamel::BlockingConcurrentQueue<Executable>;

// 桶由HandlerTable拥有、永不销毁；主循环通过shared_ptr引用它
//（在途的Executable/快照没有额外关系，桶本身只做分发）。
class HandlerBucket;
using HandlerBucketPtr = std::shared_ptr<HandlerBucket>;

#endif // EXECUTABLE_H