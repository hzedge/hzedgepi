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

bool readAction(const json::Value& v, LedAction& out)
{
    out.commands.clear();

    // 叶子：{"path":"...", "value":"..."}
    if (v.IsObject())
    {
        std::string path, val;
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
        out.commands.push_back(LedWriteCommand{std::move(path), std::move(val)});
        return true;
    }

    // 组合：[ {...}, {...} ]
    if (v.IsArray())
    {
        for (const auto& item : v.GetArray())
        {
            LedAction single;
            if (!readAction(item, single) || single.commands.empty())
            {
                return false;
            } 
            out.commands.insert(out.commands.end(),
                                single.commands.begin(), single.commands.end());
        }
        return !out.commands.empty();
    }
    return false;
}

} // namespace

bool loadLedConfig(const std::string& configPath, LedConfig& out)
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

    if (doc.HasMember("init") && readAction(doc["init"], out.init))
    {
        // ok
    }
    else
    {
        logWarn("loadLedConfig(): 'init' missing/invalid, skip it");
        out.init.commands.clear();
    }

    if (!doc.HasMember("on")  || !readAction(doc["on"],  out.on) ||
        !doc.HasMember("off") || !readAction(doc["off"], out.off))
    {
        logError("loadLedConfig(): 'on' and 'off' are required");
        return false;
    }

    if (doc.HasMember("release"))
    {
        if (!readAction(doc["release"], out.release))
        {
            logWarn("loadLedConfig(): 'release' invalid, skip it");
            out.release.commands.clear();
        }
    }

    logInfo("loadLedConfig(): loaded from {}", configPath);
    return true;
}

} // namespace mod_led