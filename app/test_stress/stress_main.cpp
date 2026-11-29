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

#include <cstdlib>
#include <filesystem>
#include <string>

#include "app_stress_test.h"

int main(int argc, char* argv[])
{
    const std::filesystem::path exeDir = appExecutableDir();

    std::string ledConfigPath   = (exeDir / "led_config.json").string();
    std::string videoConfigPath = (exeDir / "video_config.json").string();

    // 压测参数（默认值，可通过命令行覆盖）
    std::uint32_t burstSize  = 500;   // 每周期消息数/任务数
    std::uint32_t intervalMs = 1000;  // 压测周期（毫秒）
    std::uint32_t ledDelayMs = 50;    // LED 定时熄灭时延（毫秒）

    if (argc >= 6)
    {
        ledConfigPath   = argv[1];
        videoConfigPath = argv[2];
        burstSize       = static_cast<std::uint32_t>(std::strtoul(argv[3], nullptr, 10));
        intervalMs      = static_cast<std::uint32_t>(std::strtoul(argv[4], nullptr, 10));
        ledDelayMs      = static_cast<std::uint32_t>(std::strtoul(argv[5], nullptr, 10));
    }

    const std::string logDir      = (exeDir / "log").string();
    const std::string logBaseName = "stress";

    AppStressTest app(ledConfigPath, videoConfigPath, logDir, logBaseName,
                      burstSize, intervalMs, ledDelayMs);
    app.start();
    return 0;
}