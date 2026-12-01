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

#include "work_executor.h"
#include "timer_backend_epoll.h"
#include "support/logger/logger.h"

WorkExecutor::WorkExecutor(std::shared_ptr<TimerBackend> timer)
    : timer_(timer ? std::move(timer) : makeEpollTimerBackend())
{
    timerThread_ = std::thread([this] { timerLoop(); });
}

WorkExecutor::~WorkExecutor()
{
    stop_.store(true, std::memory_order_release);
    if (timer_)
    {
        timer_->requestStop();
    }

    if (timerThread_.joinable())
    {
        timerThread_.join();
    }
}

void WorkExecutor::pushToHeap(WorkHandle workHandle, WorkClock::time_point deadline)
{
    bool needWake = false;
    {
        std::lock_guard<std::mutex> lock(heapMutex_);
        needWake = heap_.empty() || (deadline < heap_.top().deadline);
        heap_.push(HeapItem{deadline, workHandle});
    }

    if (needWake && timer_)
    {
        timer_->wake();
    }
}

static void markTreeFinished(const std::shared_ptr<Workable>& root)
{
    forEachWorkable(root, [](const std::shared_ptr<Workable>& w)
    {
        w->markFinished();
        if (w->type() == WorkableType::Work)
        {
            std::static_pointer_cast<Work>(w)->clearClosure();
        }
    });
}

// Recursion not good
// static bool cancelNodeInTree(const std::shared_ptr<Workable>& node, WorkHandle handle)
// {
//     if (!node) return false;

//     if (node->handle() == handle)
//     {
//         node->cancel();
//         return true;
//     }

//     if (node->type() == WorkableType::Workflow)
//     {
//         for (const auto& c : std::static_pointer_cast<Workflow>(node)->children())
//         {
//             if (cancelNodeInTree(c, handle)) return true;
//         }
//     }
//     return false;
// }

// Iterative version goooooood
static bool cancelNodeInTree(const std::shared_ptr<Workable>& root, WorkHandle handle)
{
    std::vector<std::shared_ptr<Workable>> stack;
    if (root) stack.push_back(root);

    while (!stack.empty())
    {
        auto node = std::move(stack.back());
        stack.pop_back();

        if (node->handle() == handle)
        {
            node->cancel();
            return true;
        }

        if (node->type() == WorkableType::Workflow)
        {
            const auto wf = std::static_pointer_cast<Workflow>(node);
            for (const auto& c : wf->children())
            {
                stack.push_back(c);
            }
        }
    }
    return false;
}

void WorkExecutor::executeWorkable(std::unique_lock<std::mutex>& workLock,
                                   const std::shared_ptr<RunningWorkable>& running,
                                   WorkClock::time_point now)
{
    for (;;)
    {
        if (running->root->cancelled())
        {
            markTreeFinished(running->root);
            running_.erase(running->handle);
            return;
        }
        if (running->stack.empty()) // 正常完成
        {
            markTreeFinished(running->root);
            running_.erase(running->handle);
            return;
        }

        Frame& f = running->stack.back();

        if (f.node->cancelled())
        {
            markTreeFinished(f.node);
            running->stack.pop_back();
            if (!running->stack.empty()) 
            {
                ++running->stack.back().childIndex;
            }
            continue;
        }

        switch (f.state)
        {
        case FrameState::Fresh:
        {
            f.state = FrameState::Body;
            const auto policy = f.node->policy();
            if (!policy)
            {
                f.forever = false;
                f.remaining = 1;
            }
            else
            {
                const auto [forever, times] = policy->foreverOrTimes();
                f.forever = forever;
                if (!forever && 0 == times)
                {
                    running->stack.pop_back();
                    if (!running->stack.empty())
                    {
                        ++running->stack.back().childIndex;
                    } 
                    continue;
                }
                f.remaining = forever ? 1u : times;
            }
            const auto deadline = policy ? policy->nextDeadline(now) : now;
            if (deadline > now)
            {
                f.state = FrameState::Waiting;
                pushToHeap(running->handle, deadline);
                return;
            }
            break;
        }
        case FrameState::Waiting:
        {
            f.state = FrameState::Body;
            break;            
        }
        case FrameState::RepeatPending:
        {
            const auto policy = f.node->policy();
            const auto deadline =
                now + (policy ? policy->interval() : WorkClock::duration::zero());
            if (deadline > now)
            {
                f.state = FrameState::Waiting;
                pushToHeap(running->handle, deadline);
                return;
            }
            f.state = FrameState::Body;
            break;
        }
        case FrameState::Body:
            break;
        }

        if (f.node->type() == WorkableType::Work)
        {
            auto work = std::static_pointer_cast<Work>(f.node);
            const bool done = !f.forever && (0 == --f.remaining);

            workLock.unlock();
            try
            {
                (*work)();
            }
            catch (...)
            {
                logError("WorkExecutor: work {} failed", running->handle);
            }
            workLock.lock();

            if (done)
            {
                running->stack.pop_back();
                if (!running->stack.empty())
                {
                    ++running->stack.back().childIndex;
                }
            }
            else
            {
                f.state = FrameState::RepeatPending;
            }
            now = WorkClock::now();
            continue;
        }
        else
        {
            auto wf = std::static_pointer_cast<Workflow>(f.node);
            if (f.childIndex >= wf->children().size())
            {
                const bool done = !f.forever && (0 == --f.remaining);
                if (done)
                {
                    running->stack.pop_back();
                    if (!running->stack.empty())
                    {
                        ++running->stack.back().childIndex;
                    }
                }
                else
                {
                    f.childIndex = 0;
                    f.state = FrameState::RepeatPending;
                }
                now = WorkClock::now();
                continue;
            }
            running->stack.push_back(Frame{wf->children()[f.childIndex]});
            continue;
        }
    }
}

void WorkExecutor::handleSubmitWorkable(const std::any& data)
{
    if (data.type() != typeid(WorkSubmitData))
    {
        logError("WorkExecutor::handleSubmitWorkable() invalid data");
        return;
    }

    const auto& req = std::any_cast<const WorkSubmitData&>(data);
    if (!req.workable || !req.workable->valid() || req.workable->finished())
    {
        logWarn("WorkExecutor::handleSubmitWorkable() invalid workable");
        return;
    }

    std::unique_lock<std::mutex> lock(workMutex_);
    auto running = std::make_shared<RunningWorkable>();
    running->handle = req.workable->handle();
    running->root   = req.workable;
    running->stack.push_back(Frame{req.workable});
    running_.emplace(running->handle, running);

    executeWorkable(lock, running, WorkClock::now());
}

void WorkExecutor::handleExecuteWorkable(const std::any& data)
{
    if (data.type() != typeid(WorkExecuteData))
    {
        logError("WorkExecutor::handleExecuteWorkable() invalid data");
        return;
    }
    const WorkHandle handle = std::any_cast<const WorkExecuteData&>(data).workHandle;

    std::unique_lock<std::mutex> lock(workMutex_);
    auto it = running_.find(handle);
    if (it == running_.end()) // 残留堆项，忽略
    {
        logWarn("WorkExecutor::handleExecuteWorkable() workable not found");
        return;
    }
    executeWorkable(lock, it->second, WorkClock::now());
}

void WorkExecutor::handleCancelWorkable(const std::any& data)
{
    if (data.type() != typeid(WorkCancelData))
    {
        logError("WorkExecutor::handleCancelWorkable() invalid data");
        return;
    }
    const WorkHandle handle = std::any_cast<const WorkCancelData&>(data).workHandle;

    std::lock_guard<std::mutex> lock(workMutex_);

    auto it = running_.find(handle);
    if (it != running_.end())
    {
        it->second->root->cancel();
        markTreeFinished(it->second->root);
        running_.erase(it);
        return;
    }

    for (const auto& [h, running] : running_)
    {
        if (cancelNodeInTree(running->root, handle))
        {
            return;
        }
    }
}

void WorkExecutor::timerLoop()
{
    for (;;)
    {
        if (stop_.load(std::memory_order_acquire))
        {
            break;
        }

        // 一次性弹出所有到期项，持堆锁取下一次唤醒时刻
        std::vector<WorkHandle> due;
        WorkClock::time_point next = WorkClock::time_point::max();
        {
            std::lock_guard<std::mutex> lock(heapMutex_);
            const WorkClock::time_point now = WorkClock::now();
            while (!heap_.empty() && heap_.top().deadline <= now)
            {
                due.push_back(heap_.top().workHandle);
                heap_.pop();
            }
            if (!heap_.empty())
            {
                next = heap_.top().deadline;
            }
        }

        // 投递唤醒消息
        for (const WorkHandle workHandle : due)
        {
            (void)sendMessage(MODULE_WORK_SERVICE, MESSAGE_WORKSVC_EXECUTE_WORKABLE,
                              WorkExecuteData{workHandle});
        }

        if (stop_.load(std::memory_order_acquire))
        {
            break;
        }

        // 等待，epoll阻塞
        timer_->waitUntil(next);

        // 等待异常超期log告警
        if (next != WorkClock::time_point::max())
        {
            const auto over = WorkClock::now() - next;
            if (over > std::chrono::seconds(1))
            {
                logWarn("WorkExecutor::timerLoop(): timer overslept {} ms",
                             std::chrono::duration_cast<std::chrono::milliseconds>(over).count());
            }
        }
    }
}