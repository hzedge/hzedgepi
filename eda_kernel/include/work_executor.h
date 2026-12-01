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

#ifndef WORK_EXECUTOR_H
#define WORK_EXECUTOR_H

#include <atomic>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <unordered_map>
#include <vector>

#include "timer_backend.h"
#include "listener_base.h"
#include "work_service.h"

class WorkExecutor final : public ListenerBase
{
public:
    explicit WorkExecutor(std::shared_ptr<TimerBackend> timer = nullptr);
    ~WorkExecutor() override;
    WorkExecutor(const WorkExecutor&) = delete;
    WorkExecutor& operator=(const WorkExecutor&) = delete;

protected:
    void regMessageHandlers(KeyedMessageHandlers& out) override
    {
        out.emplace(DeliveryKey{MODULE_WORK_SERVICE, MESSAGE_WORKSVC_SUBMIT_WORKABLE},
                    bindHandler(this, &WorkExecutor::handleSubmitWorkable));
        out.emplace(DeliveryKey{MODULE_WORK_SERVICE, MESSAGE_WORKSVC_EXECUTE_WORKABLE},
                    bindHandler(this, &WorkExecutor::handleExecuteWorkable));
        out.emplace(DeliveryKey{MODULE_WORK_SERVICE, MESSAGE_WORKSVC_CANCEL_WORKABLE},
                    bindHandler(this, &WorkExecutor::handleCancelWorkable));
    }
    void initDynListen(MessageCollection&) override {}

private:
    enum class FrameState : std::uint8_t
    {
        Fresh,
        Waiting,
        Body,
        RepeatPending
    };

    struct Frame
    {
        explicit Frame(std::shared_ptr<Workable> n) : node(std::move(n)) {}

        std::shared_ptr<Workable> node;
        FrameState  state      = FrameState::Fresh;
        std::size_t childIndex = 0;
        std::uint32_t remaining = kNotStarted;
        bool forever = false;
    };

    struct RunningWorkable
    {
        WorkHandle handle = kNullWorkHandle;
        std::shared_ptr<Workable> root;
        std::vector<Frame> stack;
    };

    struct HeapItem
    {
        WorkClock::time_point deadline;
        WorkHandle workHandle;
        bool operator>(const HeapItem& rhs) const
        {
            return (deadline != rhs.deadline)
                 ? (deadline > rhs.deadline)
                 : (workHandle > rhs.workHandle);
        }
    };

    void handleSubmitWorkable(const std::any& data);
    void handleExecuteWorkable(const std::any& data);
    void handleCancelWorkable(const std::any& data);

    void pushToHeap(WorkHandle workHandle, WorkClock::time_point deadline);
    void executeWorkable(std::unique_lock<std::mutex>& workLock,
                         const std::shared_ptr<RunningWorkable>& running,
                         WorkClock::time_point now);
    void timerLoop();

    std::shared_ptr<TimerBackend> timer_;
    std::mutex heapMutex_;
    std::priority_queue<HeapItem, std::vector<HeapItem>, std::greater<HeapItem>> heap_;

    std::mutex workMutex_;
    std::unordered_map<WorkHandle, std::shared_ptr<RunningWorkable>> running_;

    std::thread timerThread_;
    std::atomic<bool> stop_{false};
};

#endif