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

#include "app_video_test.h"
#include "app_video_config.h"

int main(int argc, char* argv[])
{
    const std::filesystem::path exeDir = appExecutableDir();

    std::string videoConfigPath    = (exeDir / "video_config.json").string();
    std::string appVideoConfigPath = (exeDir / "app_video_config.json").string();
    if (argc >= 3) 
    { 
        videoConfigPath = argv[1]; 
        appVideoConfigPath = argv[2]; 
    }

    AppVideoConfig appCfg{};
    if (!loadAppVideoConfig(appVideoConfigPath, appCfg))
    {
        logWarn("main(): use default video app config");
    }

    AppVideoTest app(videoConfigPath, appCfg, (exeDir / "log").string(), "video");
    app.start();
    return 0;
}