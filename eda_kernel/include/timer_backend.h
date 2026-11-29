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

#ifndef TIMER_BACKEND_H
#define TIMER_BACKEND_H

#include <chrono>

class TimerBackend
{
public:
    using Clock      = std::chrono::steady_clock;
    using time_point = Clock::time_point;

    virtual ~TimerBackend() = default;

    virtual void waitUntil(time_point deadline) = 0;
    virtual void wake() noexcept = 0;
    virtual void requestStop() noexcept = 0;
};

#endif // TIMER_BACKEND_H