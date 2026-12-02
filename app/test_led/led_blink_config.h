#ifndef LED_BLINK_CONFIG_H
#define LED_BLINK_CONFIG_H

#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>

#include "support/json/json.h"
#include "support/logger/logger.h"

enum class BlinkMethod 
{ 
    Auto, 
    Manual 
};

struct LedBlinkConfig
{
    std::uint32_t intervalMs   = 1000;
    std::uint32_t onDurationMs = 200;
    BlinkMethod   method       = BlinkMethod::Auto;
};

inline bool loadLedBlinkConfig(const std::string& path, LedBlinkConfig& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) 
    { 
        logError("loadLedBlinkConfig(): open fail: {}", path); 
        return false; 
    }

    std::ostringstream ss; 
    ss << in.rdbuf();
    json::Document doc = json::parse(ss.str());
    if (doc.HasParseError() || !doc.IsObject()) 
    { 
        logError("loadLedBlinkConfig(): parse fail"); 
        return false; 
    }

    if (doc.HasMember("interval_ms") && doc["interval_ms"].IsInt())
        out.intervalMs = static_cast<std::uint32_t>(doc["interval_ms"].GetInt());
    if (doc.HasMember("on_duration_ms") && doc["on_duration_ms"].IsInt())
        out.onDurationMs = static_cast<std::uint32_t>(doc["on_duration_ms"].GetInt());
    if (doc.HasMember("method") && doc["method"].IsString())
    {
        const std::string m = doc["method"].GetString();
        out.method = (m == "manual") ? BlinkMethod::Manual : BlinkMethod::Auto;
    }
    return true;
}

#endif // LED_BLINK_CONFIG_H