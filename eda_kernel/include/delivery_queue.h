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

#ifndef DELIVERY_QUEUE_H
#define DELIVERY_QUEUE_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include "blockingconcurrentqueue.h"
#include "deliverable.h"
#include "support/logger/logger.h"

// DeliveryQueue持有投递管道唯一的入口：承载Deliverable的MPMC阻塞队列，
// 把生产者（publishEvent/sendMessage）与DeliveryBus的主循环解耦。
class DeliveryQueue
{
public:
    using QueueType     = moodycamel::BlockingConcurrentQueue<std::shared_ptr<const Deliverable>>;
    using ProducerToken = moodycamel::ProducerToken;
    using ConsumerToken = moodycamel::ConsumerToken;
    using constDeliverablePtr= std::shared_ptr<const Deliverable>;

    explicit DeliveryQueue(std::size_t capacityHint = 1024)
        : queue_(capacityHint)
    {
    }

    DeliveryQueue(const DeliveryQueue&) = delete;
    DeliveryQueue& operator=(const DeliveryQueue&) = delete;

    // token绑定线程，且只对创建它的队列实例有效。
    std::unique_ptr<ProducerToken> makeProducerToken()
    {
        return std::make_unique<ProducerToken>(queue_);
    }

    // We do NOT currently use this try* version, only provided for completeness.
    bool tryPublish(constDeliverablePtr deliverable) noexcept
    {
        if (!deliverable)
        {
            return false;
        }
        if (queue_.try_enqueue(std::move(deliverable)))
        {
            return true;
        }
        logError("DeliveryQueue::tryPublish() failed to enqueue deliverable.");
        return false;
    }

    bool tryPublish(const ProducerToken& token, constDeliverablePtr deliverable) noexcept
    {
        if (!deliverable)
        {
            return false;
        }
        if (queue_.try_enqueue(token, std::move(deliverable)))
        {
            return true;
        }
        logError("DeliveryQueue::tryPublish() failed to enqueue deliverable.");
        return false;
    }

    // We only use this blocking version, continue malloc'ing until OOM,
    // because dropping events/messages is as intolerable as OOM.
    void publish(constDeliverablePtr deliverable) noexcept
    {
        if (!deliverable)
        {
            return;
        }

        static thread_local ProducerToken token(queue_); 
        if (!queue_.enqueue(token, std::move(deliverable)))
        {
            // OOM
            logError("DeliveryQueue::publish() failed to enqueue deliverable.");
        }
    }

    // 阻塞式读取：队列非空立即返回；为空则在信号量上休眠，
    // 直到被生产者唤醒或超过timeoutMicros（后者只是为了让stop()能生效）。
    bool waitDequeue(ConsumerToken& token,
                     constDeliverablePtr& out,
                     std::int64_t timeoutMicros) noexcept
    {
        return queue_.wait_dequeue_timed(token, out, timeoutMicros);
    }

    bool tryDequeue(ConsumerToken& token, constDeliverablePtr& out) noexcept
    {
        return queue_.try_dequeue(token, out);
    }

    QueueType& raw() noexcept
    {
        return queue_;
    }

    std::size_t sizeApprox() const noexcept
    {
        return queue_.size_approx();
    }

private:
    QueueType queue_;
};

#endif // DELIVERY_QUEUE_H