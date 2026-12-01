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

#include "audio_detector.h"

#include <algorithm>
#include <typeinfo>
#include <utility>

#include "support/logger/logger.h"
#include <chrono>

namespace
{
inline std::uint64_t nowMs()
{
    return static_cast<std::uint64_t>
    (
        std::chrono::duration_cast<std::chrono::milliseconds>
        (
            std::chrono::system_clock::now().time_since_epoch()
        ).count()
    );
}
} // namespace

namespace mod_audio
{

AudioDetector::AudioDetector(std::string configPath)
    : configPath_(std::move(configPath))
{
}

AudioDetector::~AudioDetector()
{
    service_.stop();
}

void AudioDetector::handleStart(const std::any& /*data*/)
{
    bool expected = false;
    if (!running_.compare_exchange_strong(expected, true))
    {
        logWarn("AudioDetector::handleStart(): already running");
        return;
    }

    if (!loadAudioConfig(configPath_, cfg_))
    {
        logCritical("AudioDetector::handleStart(): load config failed: {}", configPath_);
        running_.store(false, std::memory_order_release);
        return;
    }

    if (!service_.init(cfg_))
    {
        logCritical("AudioDetector::handleStart(): audio service init failed");
        running_.store(false, std::memory_order_release);
        return;
    }

    service_.start([this](const std::string& w, float c, double t) { onWord(w, c, t); });
    logInfo("AudioDetector::handleStart(): audio pipeline started");
    (void)publishEvent(MODULE_AUDIO, EVENT_AUDIO_PIPELINE_STARTED,
                       AudioPipelineStartedData{nowMs()});
}

void AudioDetector::handleStop(const std::any& /*data*/)
{
    bool expected = true;
    if (!running_.compare_exchange_strong(expected, false))
    {
        logWarn("AudioDetector::handleStop(): not running");
        return;
    }

    service_.stop();
    logInfo("AudioDetector::handleStop(): audio pipeline stopped");
    (void)publishEvent(MODULE_AUDIO, EVENT_AUDIO_PIPELINE_STOPPED,
                       AudioPipelineStoppedData{nowMs()});
}

void AudioDetector::onWord(const std::string& word, float confidence, double /*timeSec*/)
{
    // 只上报report_words里的词, 空 = 全部上报
    if (!cfg_.reportWords.empty())
    {
        const bool reportable =
            std::find(cfg_.reportWords.begin(), cfg_.reportWords.end(), word) !=
            cfg_.reportWords.end();
        if (!reportable)
        {
            // logDebug("AudioDetector::onWord(): ignore non-reportable word '{}'", word);
            return;
        }
    }

    logInfo("AudioDetector::onWord(): word='{}' confidence={:.3f}", word, confidence);
    (void)publishEvent(MODULE_AUDIO, EVENT_AUDIO_WORD_DETECTED,
                       WordDetectedData{word, confidence});
}

} // namespace mod_audio