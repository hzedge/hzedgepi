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

#include <filesystem>
#include <string>

#include "app_full.h"

int main(int argc, char* argv[])
{
    const std::filesystem::path exeDir = appExecutableDir();

    std::string ledConfigPath   = (exeDir / "led_config.json").string();
    std::string videoConfigPath = (exeDir / "video_config.json").string();
    std::string audioConfigPath = (exeDir / "audio_config.json").string();
    std::string appConfigPath   = (exeDir / "app_full_config.json").string();

    if (argc >= 5)
    {
        ledConfigPath   = argv[1];
        videoConfigPath = argv[2];
        audioConfigPath = argv[3];
        appConfigPath   = argv[4];
    }

    FullAppConfig appCfg{};
    if (!loadFullAppConfig(appConfigPath, appCfg))
    {
        logWarn("main(): use default app config");
    }

    const std::string logDir      = (exeDir / "log").string();
    const std::string logBaseName = "full";

    AppFull app(ledConfigPath, videoConfigPath, audioConfigPath, appCfg, logDir, logBaseName);
    app.start();
    return 0;
}