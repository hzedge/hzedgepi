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

#include "audio_config.h"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "support/json/json.h"
#include "support/logger/logger.h"

namespace mod_audio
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

std::string resolvePath(const std::string& baseDir, const std::string& p)
{
    if (p.empty())
    {
        return p;
    }
    std::filesystem::path path(p);
    if (path.is_absolute())
    {
        return p;
    }
    return (std::filesystem::path(baseDir) / path).string();
}

} // namespace

bool loadAudioConfig(const std::string& configPath, AudioAppConfig& out)
{
    std::string text;
    if (!readFile(configPath, text))
    {
        logError("loadAudioConfig(): cannot open config file: {}", configPath);
        return false;
    }

    json::Document doc = json::parse(text);
    if (doc.HasParseError())
    {
        logError("loadAudioConfig(): JSON parse error at offset {}", doc.GetErrorOffset());
        return false;
    }
    if (!doc.IsObject())
    {
        logError("loadAudioConfig(): config root must be an object");
        return false;
    }

    if (doc.HasMember("capture") && doc["capture"].IsObject())
    {
        const auto& c = doc["capture"];
        if (c.HasMember("device") && c["device"].IsString())
            out.device = c["device"].GetString();
        if (c.HasMember("rate") && c["rate"].IsInt())
            out.captureRate = c["rate"].GetInt();
        if (c.HasMember("channels") && c["channels"].IsInt())
            out.channels = c["channels"].GetInt();
    }

    if (doc.HasMember("model") && doc["model"].IsObject())
    {
        const auto& m = doc["model"];
        if (m.HasMember("model_rate") && m["model_rate"].IsInt())
            out.modelRate = m["model_rate"].GetInt();
        if (m.HasMember("window_samples") && m["window_samples"].IsInt())
            out.windowSamples = m["window_samples"].GetInt();
        if (m.HasMember("num_threads") && m["num_threads"].IsInt())
            out.numThreads = m["num_threads"].GetInt();
        if (out.numThreads < 1)   out.numThreads = 1;
        if (m.HasMember("model_path") && m["model_path"].IsString())
            out.modelPath = m["model_path"].GetString();

        if (m.HasMember("labels") && m["labels"].IsArray())
        {
            out.labels.clear();
            for (const auto& w : m["labels"].GetArray())
            {
                if (w.IsString())
                    out.labels.emplace_back(w.GetString());
            }
        }
    }

    if (doc.HasMember("detect") && doc["detect"].IsObject())
    {
        const auto& d = doc["detect"];
        if (d.HasMember("threshold") && d["threshold"].IsNumber())
            out.threshold = d["threshold"].GetFloat();
        if (d.HasMember("report_words") && d["report_words"].IsArray())
        {
            out.reportWords.clear();
            for (const auto& w : d["report_words"].GetArray())
            {
                if (w.IsString())
                {
                    out.reportWords.emplace_back(w.GetString());
                }
            }
        }
    }

    if (doc.HasMember("window") && doc["window"].IsObject())
    {
        const auto& w = doc["window"];
        if (w.HasMember("slice_ms") && w["slice_ms"].IsInt())
            out.sliceMs = w["slice_ms"].GetInt();
        if (w.HasMember("avg_window") && w["avg_window"].IsInt())
            out.avgWindow = w["avg_window"].GetInt();
    }

    const std::string base = std::filesystem::path(configPath).parent_path().string();
    out.modelPath = resolvePath(base, out.modelPath);

    if (out.labels.empty())
    {
        logError("loadAudioConfig(): labels is empty");
        return false;
    }

    logInfo("loadAudioConfig(): device={} rate={} ch={} model={} labels={}",
                 out.device, out.captureRate, out.channels,
                 out.modelPath, out.labels.size());
    return true;
}

} // namespace mod_audio