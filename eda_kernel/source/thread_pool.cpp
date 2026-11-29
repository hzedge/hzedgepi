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

#include "thread_pool.h"

#include <cstddef>
#include <exception>
#include <utility>
#include "support/logger/logger.h"

ThreadPool::ThreadPool(std::shared_ptr<ExecutableQueue> queue)
    : queue_(std::move(queue))
{
}

ThreadPool::~ThreadPool()
{
    stop();
    join();
}

void ThreadPool::setThreadCount(std::size_t threadCount) noexcept
{
    threadCount_ = (threadCount == 0) ? 1 : threadCount;
}

void ThreadPool::start()
{
    if (running_.exchange(true, std::memory_order_acq_rel))
    {
        return;
    }

    stop_.store(false, std::memory_order_release);
    threads_.reserve(threadCount_);
    for (std::size_t i = 0; i < threadCount_; ++i)
    {
        threads_.emplace_back([this] { workerLoop(); });
    }
}

void ThreadPool::stop() noexcept
{
    stop_.store(true, std::memory_order_release);
}

void ThreadPool::join()
{
    for (std::thread& thread : threads_)
    {
        if (thread.joinable())
        {
            thread.join();
        }
    }
    threads_.clear();
    running_.store(false, std::memory_order_release);
}

void ThreadPool::workerLoop()
{
    moodycamel::ConsumerToken token(*queue_);
    Executable executable;

    for (;;)
    {
        if (queue_->wait_dequeue_timed(token, executable, dequeueTimeoutMicros_))
        {
            try
            {
                executable();
            }
            catch (...)
            {
                logError("ThreadPool::workerLoop() caught exception from executable.");
            }
            executable = Executable{};
            continue;
        }

        if (stop_.load(std::memory_order_acquire))
        {
            break;
        }
    }
}

void ThreadPool::setDequeueTimeout(std::int64_t timeoutMicros) noexcept
{
    dequeueTimeoutMicros_ = timeoutMicros;
}