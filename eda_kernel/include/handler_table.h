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

#ifndef HANDLER_TABLE_H
#define HANDLER_TABLE_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <utility>
#include <vector>
#include "handler_bucket.h"

// HandlerTable is the mapping from event/message id to handler bucket.
//   1. getBucket(): for the main event loop, read only, lock free;
//   2. add() / remove() / removeAll(): for the subscriber/listener management module.

// reverseIndex_：handler address -> (handler updating mutex, subscribed/listening ids)
// handler updating mutex(handlerMutex) ensures the atomic updating of this handler's subscription/listening.
// reverseMutex_: controls the updating of reverseIndex_ itself.
// mandatory lock order: reverseMutex_ -> handlerMutex -> HandlerBucket::writeMutex_
class HandlerTable
{
public:
    using BucketPtr  = std::shared_ptr<HandlerBucket>;
    using HandlerPtr = std::shared_ptr<DeliveryHandlerTrait>;

    struct HandlerIndex
    {
        std::shared_ptr<std::mutex> mutex;
        std::set<std::uint32_t>     ids;
    };
    using ReverseIndex = std::map<std::uintptr_t, HandlerIndex>;

    enum ErrorCode
    {
        UNKNOWN = -1,
        SUCCESS = 0,
        INVALID_ID,
        INVALID_HANDLER,
        CAPACITY_FULL,
        NOT_REGISTERED,
    };

    // perModuleIdCount[moduleId] = 该模块注册的id数量（来自*Table的容量快照）。
    // single == true表示点对点（ListenerTable）。
    HandlerTable(const std::vector<std::size_t>& perModuleIdCount, bool single)
    {
        buckets_.resize(perModuleIdCount.size());
        for (std::size_t moduleId = 0; moduleId < perModuleIdCount.size(); ++moduleId)
        {
            std::vector<BucketPtr>& module = buckets_[moduleId];
            module.reserve(perModuleIdCount[moduleId]);
            for (std::size_t localId = 0; localId < perModuleIdCount[moduleId]; ++localId)
            {
                module.push_back(std::make_shared<HandlerBucket>(single));
            }
        }
    }

    HandlerTable(const HandlerTable&) = delete;
    HandlerTable& operator=(const HandlerTable&) = delete;
    virtual ~HandlerTable() = default;
 
    // 热路径：无锁。
    std::pair<ErrorCode, HandlerBucketPtr> getBucket(std::uint32_t id) const noexcept
    {
        std::uint16_t moduleId = 0;
        std::uint16_t localId  = 0;
        splitId(id, moduleId, localId);

        if (moduleId >= buckets_.size())
        {
            return {ErrorCode::INVALID_ID, nullptr};
        }
        const std::vector<BucketPtr>& module = buckets_[moduleId];
        if (localId >= module.size())
        {
            return {ErrorCode::INVALID_ID, nullptr};
        }
        return {ErrorCode::SUCCESS, module[localId]};
    }

    ErrorCode add(std::uint32_t id, const HandlerPtr& handler)
    {
        if (!handler)
        {
            return ErrorCode::INVALID_HANDLER;
        }

        auto [addrError, address] = getHandlerAddr(handler);
        if (addrError != ErrorCode::SUCCESS || 0 == address)
        {
            return ErrorCode::INVALID_HANDLER;
        }
        
        auto [idError, bucket] = getBucket(id);
        if (idError != ErrorCode::SUCCESS || !bucket)
        {
            return ErrorCode::INVALID_ID;
        }

        // FYI: always wrap a lock in a separate {} pair is my coding habit.
        {
            std::lock_guard<std::mutex> reverseLock(reverseMutex_);
            auto it = reverseIndex_.find(address);
            if (reverseIndex_.end() == it)
            {
                it = reverseIndex_.emplace(address, HandlerIndex{std::make_shared<std::mutex>(), {}}).first;
            }

            {
                std::lock_guard<std::mutex> handlerLock(*it->second.mutex);
                switch (bucket->addHandler(address, handler))
                {
                case HandlerBucket::ErrorCode::SUCCESS:    
                    it->second.ids.insert(id);
                    return ErrorCode::SUCCESS; 
                case HandlerBucket::ErrorCode::FULL: 
                    if (it->second.ids.empty())
                    {
                        reverseIndex_.erase(it);   // reverse the previous reverseIndex_.emplace op
                    }    
                    return ErrorCode::CAPACITY_FULL;
                default:
                    return ErrorCode::INVALID_HANDLER;                    
                }
            }
        }
        return ErrorCode::UNKNOWN;
    }

    // 静态注册：seal()期间无读者，桶内直接落桶（无COW），反向索引照常维护
    ErrorCode addStatic(std::uint32_t id, const HandlerPtr& handler)
    {
        if (!handler)
        {
            return ErrorCode::INVALID_HANDLER;
        }

        auto [addrError, address] = getHandlerAddr(handler);
        if (addrError != ErrorCode::SUCCESS || 0 == address)
        {
            return ErrorCode::INVALID_HANDLER;
        }

        auto [idError, bucket] = getBucket(id);
        if (idError != ErrorCode::SUCCESS || !bucket)
        {
            return ErrorCode::INVALID_ID;
        }

        {
            std::lock_guard<std::mutex> reverseLock(reverseMutex_);
            auto it = reverseIndex_.find(address);
            if (reverseIndex_.end() == it)
            {
                it = reverseIndex_.emplace(address, HandlerIndex{std::make_shared<std::mutex>(), {}}).first;
            }

            {
                std::lock_guard<std::mutex> handlerLock(*it->second.mutex);
                switch (bucket->addHandlerStatic(address, handler))
                {
                case HandlerBucket::ErrorCode::SUCCESS:
                    it->second.ids.insert(id);
                    return ErrorCode::SUCCESS;
                case HandlerBucket::ErrorCode::FULL:
                    if (it->second.ids.empty())
                    {
                        reverseIndex_.erase(it);
                    }
                    return ErrorCode::CAPACITY_FULL;
                default:
                    return ErrorCode::INVALID_HANDLER;
                }
            }
        }
        return ErrorCode::UNKNOWN;
    }

    ErrorCode remove(std::uint32_t id, const HandlerPtr& handler)
    {
        auto [addrError, address] = getHandlerAddr(handler);
        if (addrError != ErrorCode::SUCCESS || 0 == address)
        {
            return ErrorCode::INVALID_HANDLER;
        }

        {
            std::lock_guard<std::mutex> lock(reverseMutex_);
            const auto it = reverseIndex_.find(address);
            if (it == reverseIndex_.end())
            {
                return ErrorCode::NOT_REGISTERED;
            }
            
            {
                std::lock_guard<std::mutex> handlerLock(*it->second.mutex);
                
                auto [idError, bucket] = getBucket(id);
                if (idError != ErrorCode::SUCCESS || !bucket)
                {
                    return ErrorCode::INVALID_ID;
                }

                bool inBucket = 
                (
                    bucket->removeHandler(address) == HandlerBucket::ErrorCode::SUCCESS
                );
                bool inIndex  = 
                (
                    it->second.ids.erase(id) > 0
                );
                if (!inBucket && !inIndex)
                {
                    return ErrorCode::NOT_REGISTERED;
                }

                if (it->second.ids.empty())
                {
                    reverseIndex_.erase(it);
                }
            }
        }

        return ErrorCode::SUCCESS;
    }

    ErrorCode removeAll(const HandlerPtr& handler)
    {
        auto [addrError, address] = getHandlerAddr(handler);
        if (addrError != ErrorCode::SUCCESS || 0 == address)
        {
            return ErrorCode::INVALID_HANDLER;
        }

        {
            std::lock_guard<std::mutex> lock(reverseMutex_);
            const auto it = reverseIndex_.find(address);
            if (it == reverseIndex_.end())
            {
                return ErrorCode::NOT_REGISTERED;
            }
            
            {
                std::lock_guard<std::mutex> handlerLock(*it->second.mutex);
                for (std::uint32_t id : it->second.ids)
                {
                    const auto [idError, bucket] = getBucket(id);
                    if (idError == ErrorCode::SUCCESS && bucket)
                    {
                        bucket->removeHandler(address);   // 每次只持有一把桶写锁
                    }
                }
                reverseIndex_.erase(it);
            }
        }

        return ErrorCode::SUCCESS;
    }

private:
    virtual std::pair<ErrorCode, std::uintptr_t> getHandlerAddr(const HandlerPtr& handler) = 0;
    static void splitId(std::uint32_t id, std::uint16_t& moduleId, std::uint16_t& localId)
    {
        moduleId = static_cast<std::uint16_t>(id >> 16);
        localId  = static_cast<std::uint16_t>(id & 0xFFFFu);
    }

    std::vector<std::vector<BucketPtr>> buckets_;   // [moduleId][localId]

    mutable std::mutex reverseMutex_;
    ReverseIndex reverseIndex_;
};

#endif // HANDLER_TABLE_H