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

#ifndef MOD_LED_LED_API_H
#define MOD_LED_LED_API_H

#include <cstdint>

#define MODULE_LED   "MODULE_LED"

// 开灯消息：
//   autoOff = true  -> autoOffDelayMs有效,亮灯后定时熄灭，单位毫秒；
//   autoOff = false -> 常亮，autoOffDelayMs无效。
#define LED_TURN_ON  "LED_TURN_ON"
struct LedTurnOnData
{
    bool          autoOff        = false;
    std::uint32_t autoOffDelayMs = 0;
};

// 立即关灯消息：无载荷，收到即无条件熄灭
#define LED_TURN_OFF "LED_TURN_OFF"
// LED_TURN_OFF use NullData defined in deliverable.h

#endif // MOD_LED_LED_API_H