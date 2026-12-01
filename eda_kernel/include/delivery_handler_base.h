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

#ifndef DELIVERY_HANDLER_BASE_H
#define DELIVERY_HANDLER_BASE_H

#include <cstdint>
#include <string>
#include <memory>
#include <mutex>
#include <utility>
#include <any>
#include <map>
#include <functional>
#include <atomic>
#include "delivery_handler_trait.h"
#include "delivery_queue.h"
#include "event_publisher_trait.h"
#include "event_table.h"
#include "message_sender_trait.h"
#include "message_table.h"
#include "workable_submitter_trait.h"
#include "work_service.h"
#include "support/logger/logger.h"

// DeliveryHandlerBase是所有Subscriber/Listener的共同基类。
// 注册时由框架注入两样东西：
//   1. DeliveryQueue：发布事件/消息；
//   2. EventTable/MessageTable：把 (模块名, 符号名) 解析成id。
//
// 两张表在disableReg()之后只读，谁需要读就持有它们的shared_ptr即可。
// 不做任何id缓存：名字版发布每次都直接查表，这点开销在控制面上可以忽略。
class DeliveryHandlerBase : public virtual DeliveryHandlerTrait,
                            public virtual EventPublisherTrait,
                            public virtual MessageSenderTrait,
                            public virtual WorkableSubmitterTrait,
                            public std::enable_shared_from_this<DeliveryHandlerBase>
{
public:
    DeliveryHandlerBase() = default;
    ~DeliveryHandlerBase() override
    {
        cancelAllWorkables();
    }

    void bindDelivery(std::shared_ptr<DeliveryQueue>      queue,
                      std::shared_ptr<const EventTable>   eventTable,
                      std::shared_ptr<const MessageTable> messageTable)
    {
        if (bound.load())
        {
            return;
        }
        
        std::lock_guard<std::mutex> lock(deliveryMutex_);
        if (bound.load())
        {
            return;
        }
        deliveryQueue_ = std::move(queue);
        eventTable_    = std::move(eventTable);
        messageTable_  = std::move(messageTable);
        bound.store(true);
        init();
    }

    std::shared_ptr<DeliveryQueue> deliveryQueue() const noexcept
    {
        if (bound.load())
        {
            return deliveryQueue_;
        }
        return nullptr;
    }

    std::shared_ptr<const EventTable> eventTable() const noexcept
    {
        if (bound.load()) { return eventTable_; }
        return nullptr;
    }

    std::shared_ptr<const MessageTable> messageTable() const noexcept
    {
        if (bound.load()) { return messageTable_; }
        return nullptr;
    }
        
protected:
    using DeliveryKey = std::pair<std::string, std::string>; // module-name, event/message-name

    template <typename Derived>
    static std::function<void(const std::any&)>
    bindHandler(Derived* self, void (Derived::*fn)(const std::any&))
    {
        return [self, fn](const std::any& data)
        {
            (self->*fn)(data);
        };
    }

    template<typename T>
    bool publishEvent(const std::string& moduleName, const std::string& eventName, T&& data)
    {
        if (bound.load())
        {
            const auto [ok, eventId] = lookupEventId(moduleName, eventName);
            if (!ok)
            {
                return false;
            }
            return enqueue(Event::makeEvent(eventId, std::forward<T>(data)));
        }
        return false;
    }

    template<typename T>
    bool sendMessage(const std::string& moduleName, const std::string& messageName, T&& data)
    {
        if (bound.load())
        {
            const auto [ok, messageId] = lookupMessageId(moduleName, messageName);
            if (!ok)
            {
                return false;
            }
            return enqueue(Message::makeMessage(messageId, std::forward<T>(data)));
        }
        return false;
    }

    void publishEvent(std::shared_ptr<const Event> event) override
    {
        (void)enqueue(std::move(event));
    }

    void sendMessage(std::shared_ptr<const Message> message) override
    {
        (void)enqueue(std::move(message));
    }
    
    std::pair<bool, std::uint32_t>
    lookupEventId(const std::string& moduleName, const std::string& eventName) const
    {
        if (bound.load())
        {
            if (!eventTable_)
            {
                return {false, 0}; 
            }
            auto [err, eventId] = eventTable_->queryEventId(moduleName, eventName);
            if (EventTable::ErrorCode::SUCCESS == err)
            {
                return {true, eventId};
            } 
            return {false, 0};   
        }
        return {false, 0};
    }

    std::pair<bool, std::uint32_t>
    lookupMessageId(const std::string& moduleName, const std::string& messageName) const
    {
        if (bound.load())
        {
            if (!messageTable_)
            {
                return {false, 0};
            }
            auto [err, messageId] = messageTable_->queryMessageId(moduleName, messageName);
            if (MessageTable::ErrorCode::SUCCESS == err)
            {
                return {true, messageId};
            } 
            return {false, 0};                     
        }
        return {false, 0};
    }

    bool submitWorkable(std::shared_ptr<Workable> workable) override
    {
        if (!workable || !workable->valid() || workable->finished())
        {
            return false; 
        }

        {
            std::lock_guard<std::mutex> lock(submittedMutex_);
            pruneFinishedLocked();
            forEachWorkable
            (
                workable,
                [this](const std::shared_ptr<Workable>& w)
                {
                    submitted_.emplace(w->handle(), w);
                }
            );
        }

        return sendMessage(MODULE_WORK_SERVICE, MESSAGE_WORKSVC_SUBMIT_WORKABLE,
                           WorkSubmitData{ std::move(workable) });
    }

    bool cancelWorkable(WorkHandle handle) override
    {
        std::lock_guard<std::mutex> lock(submittedMutex_);
        pruneFinishedLocked();
        auto it = submitted_.find(handle);
        if (it == submitted_.end())
        {
            return false;
        }
        it->second->cancel();
        submitted_.erase(it);
        return true;
    }

    void cancelAllWorkables()
    {
        std::lock_guard<std::mutex> lock(submittedMutex_);
        for (auto& [handle, w] : submitted_)
        {
            w->cancel();
        }
        submitted_.clear();
    }

private:
    void init()
    {
        initSubscriber();
        initListener();
    }

    virtual void initSubscriber() {}
    virtual void initListener() {}

    bool enqueue(std::shared_ptr<const Deliverable> deliverable)
    {
        if (bound.load())
        {
            if (!deliveryQueue_ || !deliverable)
            {
                return false;
            }
            deliveryQueue_->publish(std::move(deliverable));
            return true;
        }
        return false;
    }

    void pruneFinishedLocked()
    {
        for (auto it = submitted_.begin(); it != submitted_.end(); )
        {
            if (it->second->finished())
            {
                it = submitted_.erase(it);
            }
            else
            {
                ++it;
            }
        }
    }

private:
    mutable std::mutex                  deliveryMutex_;
    std::atomic<bool>                   bound{false};
    std::shared_ptr<DeliveryQueue>      deliveryQueue_;
    std::shared_ptr<const EventTable>   eventTable_;
    std::shared_ptr<const MessageTable> messageTable_;

    mutable std::mutex submittedMutex_;
    std::map<WorkHandle, std::shared_ptr<Workable>> submitted_;
};

#endif // DELIVERY_HANDLER_BASE_H