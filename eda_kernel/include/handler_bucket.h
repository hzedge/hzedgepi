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

#ifndef HANDLER_BUCKET_H
#define HANDLER_BUCKET_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <utility>
#include "executable.h"
#include "support/logger/logger.h"

class HandlerBucket
{
public:
    // size_t is the naked pointer of the handler,
    // used only for the convenience of pinpointing the handler through reverse index of handler table
    using HandlerMap = std::map<std::uintptr_t, std::shared_ptr<DeliveryHandlerTrait>>;

    enum ErrorCode
    {
        UNKNOWN = -1,
        SUCCESS = 0,
        FULL,
        NOT_FOUND
    };
    
    struct FanoutResult
    {
        std::uint32_t delivered = 0;
        std::uint32_t dropped   = 0;
        bool          empty     = false;
    };

    // single means one handler per bucket, for message listeners
    explicit HandlerBucket(bool single = false) noexcept
        : single_(single),
          handlers_(std::make_shared<HandlerMap>())
    {
    }

    ErrorCode addHandler(std::uintptr_t address, std::shared_ptr<DeliveryHandlerTrait> handler)
    {
        std::lock_guard<std::mutex> lock(writeMutex_);

        auto snapshotOld = loadHandlers();
        auto snapshotCpy = std::make_shared<HandlerMap>(*snapshotOld);
        
        const auto it = snapshotCpy->find(address);
        if (it != snapshotCpy->end()) // not so likely ...
        {
            it->second = std::move(handler); // in fact, this handler should be the same as the old one
            storeHandlers(std::move(snapshotCpy));
            return ErrorCode::SUCCESS;
        }
        if (single_ && !snapshotCpy->empty())
        {
            return ErrorCode::FULL;
        }

        snapshotCpy->emplace(address, std::move(handler));
        count_.store(snapshotCpy->size(), std::memory_order_relaxed);
        storeHandlers(std::move(snapshotCpy));
        return ErrorCode::SUCCESS;
    }

    // 静态注册专用：此时无读者并发，直接原地改，不走COW
    ErrorCode addHandlerStatic(std::uintptr_t address, std::shared_ptr<DeliveryHandlerTrait> handler)
    {
        std::lock_guard<std::mutex> lock(writeMutex_);

        auto current = loadHandlers();
        const auto it = current->find(address);
        if (it != current->end())
        {
            it->second = std::move(handler);
            return ErrorCode::SUCCESS;
        }
        if (single_ && !current->empty())
        {
            return ErrorCode::FULL;
        }

        current->emplace(address, std::move(handler));
        count_.store(current->size(), std::memory_order_relaxed);
        return ErrorCode::SUCCESS;
    }

    ErrorCode removeHandler(std::uintptr_t address)
    {
        std::lock_guard<std::mutex> lock(writeMutex_);

        auto snapshotOld = loadHandlers();
        auto snapshotCpy = std::make_shared<HandlerMap>(*snapshotOld);

        const auto it = snapshotCpy->find(address);
        if (it == snapshotCpy->end())
        {
            return ErrorCode::NOT_FOUND;
        }

        snapshotCpy->erase(it);
        count_.store(snapshotCpy->size(), std::memory_order_relaxed);
        storeHandlers(std::move(snapshotCpy));
        return ErrorCode::SUCCESS;
    }

    FanoutResult fanout(const std::shared_ptr<const Deliverable>& payload,
                        ExecutableQueue& out,
                        moodycamel::ProducerToken& token)
    {
        FanoutResult result;
        auto snapshot = loadHandlers();
        if (snapshot->empty())
        {
            result.empty = true;
            return result;
        }

        for (const auto& pair : *snapshot)
        {
            Executable executable{payload, pair.second};
            if (out.enqueue(token, std::move(executable)))
            {
                ++result.delivered;
            }
            else
            {
                // OOM
                logError("HandlerBucket::fanout(): enqueue failed for handler {}", pair.first);
                ++result.dropped;
            }
        }
        return result;
    }

    std::size_t sizeHint() const noexcept
    {
        return count_.load(std::memory_order_acquire);
    }

private:
    using HandlerMapPtr = std::shared_ptr<HandlerMap>;

    // shared_ptr's atomic load/store in c++17 is deprecated by c++20
    // in c++20, change to std::atomic<std::shared_ptr<HandlerMap>>
    HandlerMapPtr loadHandlers() const noexcept
    {
        return std::atomic_load_explicit(&handlers_, std::memory_order_acquire);
    }

    void storeHandlers(HandlerMapPtr next) noexcept
    {
        std::atomic_store_explicit(&handlers_, std::move(next), std::memory_order_release);
    }

    mutable std::mutex       writeMutex_;
    mutable HandlerMapPtr    handlers_;
    std::atomic<std::size_t> count_{0};
    const bool               single_ = false; // true if Listener bucket
};

#endif // HANDLER_BUCKET_H