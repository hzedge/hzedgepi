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

#include "led_config.h"

#include <fstream>
#include <sstream>
#include <string>
#include "support/json/json.h"
#include "support/logger/logger.h"

namespace mod_led
{
namespace
{

bool readFile(const std::string& path, std::string& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open())
    {
        return false;
    }

    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

bool readCommand(const json::Value& v, led::LedCommandPtr& out)
{
    // 叶子：{"path": "...", "value": "..."}
    if (v.IsObject())
    {
        std::string path;
        std::string val;
        if (v.HasMember("path") && v["path"].IsString())
        {
            path = v["path"].GetString();
        }
        if (v.HasMember("value") && v["value"].IsString())
        {
            val = v["value"].GetString();
        }
        if (path.empty())
        {
            return false;
        }
        out = std::make_shared<led::LedCommandWrite>(std::move(path), std::move(val));
        return true;
    }

    // 组合：[ {"path":..., "value":...}, ... ]
    if (v.IsArray())
    {
        auto seq = std::make_shared<led::LedCommandCombo>();
        for (const auto& item : v.GetArray())
        {
            led::LedCommandPtr child;
            if (!readCommand(item, child))
            {
                return false; // 任一子项非法，整条序列无效
            }
            seq->add(std::move(child));
        }
        if (seq->empty())
        {
            return false;
        }
        out = std::move(seq);
        return true;
    }

    return false;
}

} // namespace

bool loadLedConfig(const std::string& configPath, LedAppConfig& out)
{
    std::string text;
    if (!readFile(configPath, text))
    {
        logError("loadLedConfig(): cannot open config file: {}", configPath);
        return false;
    }

    json::Document doc = json::parse(text);
    if (doc.HasParseError())
    {
        logError("loadLedConfig(): JSON parse error at offset {}", doc.GetErrorOffset());
        return false;
    }
    if (!doc.IsObject())
    {
        logError("loadLedConfig(): config root must be an object");
        return false;
    }

    if (doc.HasMember("init") && readCommand(doc["init"], out.led.init))
    {
        // ok
    }
    else
    {
        logWarn("loadLedConfig(): 'init' missing/invalid, skip it");
        out.led.init = nullptr;
    }

    if (!doc.HasMember("on")  || !readCommand(doc["on"],  out.led.on) ||
        !doc.HasMember("off") || !readCommand(doc["off"], out.led.off))
    {
        logError("loadLedConfig(): 'on' and 'off' are required");
        return false;
    }

    if (doc.HasMember("release"))
    {
        if (!readCommand(doc["release"], out.led.release))
        {
            logWarn("loadLedConfig(): 'release' invalid, skip it");
            out.led.release = nullptr;
        }
    }

    logInfo("loadLedConfig(): loaded from {}", configPath);
    return true;
}

} // namespace mod_led