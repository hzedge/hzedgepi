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

#ifndef THREAD_POOL_H
#define THREAD_POOL_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <thread>
#include <vector>
#include "executable.h"

class ThreadPool
{
public:
    explicit ThreadPool(std::shared_ptr<ExecutableQueue> queue);
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    ~ThreadPool();

    // 必须在start()之前调用。
    void setThreadCount(std::size_t threadCount) noexcept;
    void setDequeueTimeout(std::int64_t timeoutMicros) noexcept;
    std::size_t threadCount() const noexcept
    {
        return threadCount_;
    }

    void start();
    void stop() noexcept;
    void join();
    bool running() const noexcept
    {
        return running_.load(std::memory_order_acquire);
    }

    std::size_t pendingApprox() const noexcept
    {
        return queue_->size_approx();
    }

private:
    void workerLoop();

    std::shared_ptr<ExecutableQueue> queue_;

    std::vector<std::thread> threads_;
    std::size_t threadCount_ = 4;
    std::int64_t dequeueTimeoutMicros_ = 200000;

    std::atomic<bool> running_{false};
    std::atomic<bool> stop_{false};
};

#endif // THREAD_POOL_H