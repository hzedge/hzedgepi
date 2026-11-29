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

#include "timer_backend_epoll.h"

#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <unistd.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include <time.h>

// 注：项目最初是用std::condition_variable + std::mutex实现的定时器，
//     但测试中发现了非常隐蔽的系统时钟跳变时的bug，
//     如果在app运行期间，系统时钟因为ntp服务回拨了一段时间，
//     并且此时正好创建定时任务，
//     这个任务就会随着系统时钟回拨而被延迟执行。
//     于是改用epoll + timerfd实现定时器。

namespace
{

using Steady = TimerBackend::Clock;

timespec monotonicAbsFromNow(const Steady::duration& remain) noexcept
{
    using Sec  = std::chrono::seconds;
    using Nsec = std::chrono::nanoseconds;

    timespec ts{};
    (void)::clock_gettime(CLOCK_MONOTONIC, &ts);

    if (remain > Steady::duration::zero())
    {
        const auto ns = std::chrono::duration_cast<Nsec>(remain);
        ts.tv_sec  += static_cast<time_t>(ns / Sec{1});
        ts.tv_nsec += static_cast<std::int64_t>((ns % Sec{1}).count());
        // nanoseconds may overflow 1 second, normalize it
        // pure math, not magic number
        if (ts.tv_nsec >= 1000000000L)
        {
            ts.tv_nsec -= 1000000000L;
            ++ts.tv_sec;
        }
    }
    return ts;
}

bool fdReady(const epoll_event* evs, std::int32_t n, std::int32_t fd) noexcept
{
    for (std::int32_t i = 0; i < n; ++i)
    {
        if (evs[i].data.fd == fd)
        {
            return true;
        }
    }
    return false;
}

void drain(std::int32_t fd) noexcept
{
    std::uint64_t v = 0;
    const ssize_t r = ::read(fd, &v, sizeof(v));
    (void)r;
}

class EpollTimerBackend final : public TimerBackend
{
public:
    EpollTimerBackend()
    {
        epfd_ = ::epoll_create1(EPOLL_CLOEXEC);
        if (epfd_ < 0)
        {
            throw std::runtime_error("EpollTimerBackend: epoll_create1 failed");
        }

        wakeFd_ = ::eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
        if (wakeFd_ < 0)
        {
            closeAll();
            throw std::runtime_error("EpollTimerBackend: eventfd failed");
        }

        // timer is pinned on CLOCK_MONOTONIC, insensitive to system time fluctuation
        timerFd_ = ::timerfd_create(CLOCK_MONOTONIC, TFD_CLOEXEC | TFD_NONBLOCK);
        if (timerFd_ < 0)
        {
            closeAll();
            throw std::runtime_error("EpollTimerBackend: timerfd_create failed");
        }

        addToEpoll(wakeFd_);
        addToEpoll(timerFd_);
    }

    ~EpollTimerBackend() override
    {
        closeAll();
    }

    EpollTimerBackend(const EpollTimerBackend&)            = delete;
    EpollTimerBackend& operator=(const EpollTimerBackend&) = delete;

    void waitUntil(time_point deadline) override
    {
        if (stop_.load(std::memory_order_acquire))
        {
            return;
        }

        setTimer(deadline);

        epoll_event evs[2];
        const std::int32_t n = ::epoll_wait(epfd_, evs, 2, -1);
        if (n < 0)
        {
            if (EINTR == errno)
            {
                return;
            }
            return;
        }

        if (fdReady(evs, n, wakeFd_))
        {
            drain(wakeFd_);
        }

        if (fdReady(evs, n, timerFd_))
        {
            drain(timerFd_);
        }
    }

    void wake() noexcept override
    {
        const std::uint64_t one = 1;
        const ssize_t r = ::write(wakeFd_, &one, sizeof(one));
        (void)r;
    }

    void requestStop() noexcept override
    {
        stop_.store(true, std::memory_order_release);
        wake();
    }

private:
    void addToEpoll(std::int32_t fd)
    {
        epoll_event ev{};
        ev.events  = EPOLLIN;
        ev.data.fd = fd;
        if (::epoll_ctl(epfd_, EPOLL_CTL_ADD, fd, &ev) < 0)
        {
            closeAll();
            throw std::runtime_error("EpollTimerBackend: epoll_ctl failed");
        }
    }

    void setTimer(time_point deadline) noexcept
    {
        itimerspec its{};
        its.it_interval.tv_sec  = 0;
        its.it_interval.tv_nsec = 0;

        if (deadline == time_point::max())
        {
            its.it_value.tv_sec  = 0;
            its.it_value.tv_nsec = 0;
        }
        else
        {
            const auto remain = deadline - Clock::now();
            const auto safe = (remain > Clock::duration::zero())
                            ? remain
                            : std::chrono::nanoseconds{1};
            its.it_value = monotonicAbsFromNow(safe);
        }

        (void)::timerfd_settime(timerFd_, TFD_TIMER_ABSTIME, &its, nullptr);
    }

    void closeAll() noexcept
    {
        if (timerFd_ >= 0)
        {
            ::close(timerFd_);
            timerFd_ = -1;
        }

        if (wakeFd_ >= 0)
        {
            ::close(wakeFd_);
            wakeFd_  = -1;
        }

        if (epfd_ >= 0)
        {
            ::close(epfd_);
            epfd_ = -1; 
        }
    }

    std::int32_t epfd_    = -1;
    std::int32_t wakeFd_  = -1;
    std::int32_t timerFd_ = -1;
    std::atomic<bool> stop_{false};
};

} // namespace

std::shared_ptr<TimerBackend> makeEpollTimerBackend()
{
    return std::make_shared<EpollTimerBackend>();
}