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

#ifndef WORKABLE_H
#define WORKABLE_H

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

using WorkClock = std::chrono::steady_clock;
using WorkHandle = std::uintptr_t;             // 不透明句柄：仅标识，勿解引用
constexpr WorkHandle kNullWorkHandle = 0;
constexpr std::uint32_t kNotStarted = 0; // 执行器内部哨兵：当前unit尚未开始；0符合语义，因为有效的执行次数不可能为0

enum class TimingTag : std::uint8_t
{
    Immediate,
    DelayOnce,
    RepeatTimes,
    RepeatForever,
    AtAbsolute,
};

// 抽象策略：Tag与派生类型在构造时绑定且不可变，构成类型级不变式
// 所有查询都发生在"执行到该unit的那一刻"，不做任何预计算。
class TimingPolicy
{
public:
    virtual ~TimingPolicy() = default;

    TimingTag tag() const noexcept
    {
        return tag_;
    }

    // 从现在起，本unit的首次执行时刻；返回值 <= now表示立即执行
    virtual WorkClock::time_point nextDeadline(WorkClock::time_point now) const noexcept = 0;

    // 本 unit 相邻两次执行之间的间隔；0 = 只执行一次
    virtual std::chrono::milliseconds interval() const noexcept = 0;

    // {first, second}：
    //   first == true  → 无限重复（此时second无意义，约定填 0）
    //   first == false → second是本unit的总执行次数（含首次）；0表示"一次都不执行"（到达时跳过该unit）
    virtual std::pair<bool, std::uint32_t> foreverOrTimes() const noexcept = 0;

protected:
    explicit TimingPolicy(TimingTag tag) noexcept : tag_(tag) {}

private:
    const TimingTag tag_;
};

// 五个具体策略：统一static make + 私有构造；非法入参返回nullptr

class ImmediatePolicy final : public TimingPolicy
{
public:
    static std::shared_ptr<const ImmediatePolicy> make()
    {
        return std::shared_ptr<const ImmediatePolicy>(new ImmediatePolicy());
    }

    WorkClock::time_point nextDeadline(WorkClock::time_point now) const noexcept override
    {
        return now;
    }

    std::chrono::milliseconds interval() const noexcept override
    {
        return std::chrono::milliseconds{0};
    }

    std::pair<bool, std::uint32_t> foreverOrTimes() const noexcept override
    {
        return {false, 1};
    }

private:
    ImmediatePolicy() noexcept : TimingPolicy(TimingTag::Immediate) {}
};

class DelayOncePolicy final : public TimingPolicy
{
public:
    static std::shared_ptr<const DelayOncePolicy> make(std::chrono::milliseconds delay)
    {
        return std::shared_ptr<const DelayOncePolicy>(new DelayOncePolicy(delay));
    }

    std::chrono::milliseconds delay() const noexcept
    {
        return delay_;
    }

    WorkClock::time_point nextDeadline(WorkClock::time_point now) const noexcept override
    {
        return now + delay_;
    }

    std::chrono::milliseconds interval() const noexcept override
    {
        return std::chrono::milliseconds{0};
    }

    std::pair<bool, std::uint32_t> foreverOrTimes() const noexcept override
    {
        return {false, 1};
    }

private:
    explicit DelayOncePolicy(std::chrono::milliseconds delay) noexcept
        : TimingPolicy(TimingTag::DelayOnce), delay_(delay) {}
    std::chrono::milliseconds delay_;
};

class RepeatTimesPolicy final : public TimingPolicy
{
public:
    // times == 0 → 非法入参，返回nullptr
    static std::shared_ptr<const RepeatTimesPolicy> make(std::chrono::milliseconds delay, std::uint32_t times)
    {
        if (0 == times)
        {
            return nullptr;
        }
        return std::shared_ptr<const RepeatTimesPolicy>(new RepeatTimesPolicy(delay, times));
    }

    std::chrono::milliseconds delay() const noexcept
    {
        return delay_;
    }

    WorkClock::time_point nextDeadline(WorkClock::time_point now) const noexcept override
    {
        return now + delay_;
    }

    std::chrono::milliseconds interval() const noexcept override
    {
        return delay_;
    }

    std::pair<bool, std::uint32_t> foreverOrTimes() const noexcept override
    {
        return {false, times_};
    }

private:
    RepeatTimesPolicy(std::chrono::milliseconds delay, std::uint32_t times) noexcept
        : TimingPolicy(TimingTag::RepeatTimes), delay_(delay), times_(times) {}
    std::chrono::milliseconds delay_;
    std::uint32_t             times_;
};

class RepeatForeverPolicy final : public TimingPolicy
{
public:
    static std::shared_ptr<const RepeatForeverPolicy> make(std::chrono::milliseconds delay)
    {
        return std::shared_ptr<const RepeatForeverPolicy>(new RepeatForeverPolicy(delay));
    }

    std::chrono::milliseconds delay() const noexcept
    {
        return delay_;
    }

    WorkClock::time_point nextDeadline(WorkClock::time_point now) const noexcept override
    {
        return now + delay_;
    }

    std::chrono::milliseconds interval() const noexcept override
    {
        return delay_;
    }

    std::pair<bool, std::uint32_t> foreverOrTimes() const noexcept override
    {
        return {true, 0};
    }   // second 占位

private:
    explicit RepeatForeverPolicy(std::chrono::milliseconds delay) noexcept
        : TimingPolicy(TimingTag::RepeatForever), delay_(delay) {}
    std::chrono::milliseconds delay_;
};

class AtAbsolutePolicy final : public TimingPolicy
{
public:
    static std::shared_ptr<const AtAbsolutePolicy> make(WorkClock::time_point when)
    {
        return std::shared_ptr<const AtAbsolutePolicy>(new AtAbsolutePolicy(when));
    }

    WorkClock::time_point when() const noexcept
    {
        return when_;
    }

    // 已过期即立即执行（<= now）
    WorkClock::time_point nextDeadline(WorkClock::time_point /*now*/) const noexcept override
    {
        return when_;
    }

    std::chrono::milliseconds interval() const noexcept override
    {
        return std::chrono::milliseconds{0};
    }

    std::pair<bool, std::uint32_t> foreverOrTimes() const noexcept override
    {
        return {false, 1};
    }

private:
    explicit AtAbsolutePolicy(WorkClock::time_point when) noexcept
        : TimingPolicy(TimingTag::AtAbsolute), when_(when) {}
    WorkClock::time_point when_;
};

enum class WorkableType : std::uint8_t
{
    Work,
    Workflow 
};

class Workable
{
public:
    virtual ~Workable() = default;

    // 句柄 = this地址
    WorkHandle handle() const noexcept
    {
        return reinterpret_cast<WorkHandle>(this);
    }

    WorkableType type() const noexcept
    {
        return type_;
    }

    virtual bool valid() const noexcept = 0;

    bool setTimingPolicy(std::shared_ptr<const TimingPolicy> policy)
    {
        if (!policy) return false;
        policy_ = std::move(policy);
        return true;
    }

    std::shared_ptr<const TimingPolicy> policy() const noexcept
    {
        return policy_;
    }

    void cancel() noexcept
    {
        cancelled_.store(true, std::memory_order_release);
    }

    bool cancelled() const noexcept
    {
        return cancelled_.load(std::memory_order_acquire);
    }

    void markFinished() noexcept
    {
        finished_.store(true, std::memory_order_release);
    }

    bool finished() const noexcept
    {
        return finished_.load(std::memory_order_acquire);
    }

protected:
    explicit Workable(WorkableType type) noexcept : type_(type) {}

private:
    WorkableType          type_;
    std::shared_ptr<const TimingPolicy> policy_;
    std::atomic<bool>     cancelled_{false};
    std::atomic<bool>     finished_{false};
};

class Work final : public Workable
{
public:
    using Closure = std::function<void()>;

    static std::shared_ptr<Work> make(Closure closure)
    {
        if (!closure) return nullptr;
        return std::shared_ptr<Work>(new Work(std::move(closure)));
    }

    bool valid() const noexcept override
    {
        return static_cast<bool>(closure_);
    }

    template<typename T>
    void ensureLife(std::weak_ptr<T> life)
    {
        closure_ = [closure = std::move(closure_), life = std::move(life)]() mutable
        {
            if (auto guard = life.lock())
            {
                closure();
            }
        };
    }

    void operator()() const
    {
        if (closure_) closure_();
    }

    void clearClosure() noexcept
    {
        closure_ = {};
    }

private:
    explicit Work(Closure closure) noexcept
        : Workable(WorkableType::Work), closure_(std::move(closure)) {}
    Closure closure_;
};

class Workflow final : public Workable
{
public:
    static std::shared_ptr<Workflow> make()
    {
        return std::shared_ptr<Workflow>(new Workflow());
    }

    bool valid() const noexcept override
    {
        return !children_.empty();
    }

    // no cycle check, ensure acyclic graph by yourself
    bool add(std::shared_ptr<Workable> child)
    {
        if (!child || !child->valid()) return false;
        children_.push_back(std::move(child));
        return true;
    }

    const std::vector<std::shared_ptr<Workable>>& children() const noexcept
    {
        return children_;
    }

    bool empty() const noexcept
    {
        return children_.empty();
    }

private:
    Workflow() noexcept : Workable(WorkableType::Workflow) {}
    std::vector<std::shared_ptr<Workable>> children_;
};

// 深度优先遍历整棵树（含根）递归实现
// template<typename Fn>
// void forEachWorkable(const std::shared_ptr<Workable>& root, Fn&& fn)
// {
//     if (!root) return;
//     fn(root);
//     if (root->type() == WorkableType::Workflow)
//     {
//         const auto wf = std::static_pointer_cast<Workflow>(root);
//         for (const auto& child : wf->children())
//         {
//             forEachWorkable(child, fn);
//         }
//     }
// }

// 深度优先遍历整棵树（含根）迭代实现
template<typename Fn>
void forEachWorkable(const std::shared_ptr<Workable>& root, Fn&& fn)
{
    if (!root) return;
    std::vector<std::shared_ptr<Workable>> stack{ root };
    while (!stack.empty())
    {
        auto node = std::move(stack.back());
        stack.pop_back();
        fn(node);
        if (node->type() == WorkableType::Workflow)
        {
            const auto wf = std::static_pointer_cast<Workflow>(node);
            for (auto it = wf->children().rbegin(); it != wf->children().rend(); ++it)
                stack.push_back(*it);
        }
    }
}

#endif // WORKABLE_H