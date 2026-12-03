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

#ifndef MOD_LED_LED_CONFIG_H
#define MOD_LED_LED_CONFIG_H

#include <string>
#include <vector>

namespace mod_led
{

// 一条写文件命令
struct LedWriteCommand
{
    std::string path;
    std::string value;
};

// 一个动作 = 一组顺序执行的写命令；空commands表示无此动作
struct LedAction
{
    std::vector<LedWriteCommand> commands;
};

struct LedConfig
{
    LedAction init;
    LedAction on;
    LedAction off;
    LedAction release;
};

bool loadLedConfig(const std::string& configPath, LedConfig& out);

} // namespace mod_led

#endif // MOD_LED_LED_CONFIG_H