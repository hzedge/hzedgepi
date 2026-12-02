#ifndef APP_VIDEO_CONFIG_H
#define APP_VIDEO_CONFIG_H

#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>

#include "support/json/json.h"
#include "support/logger/logger.h"

struct AppVideoConfig
{
    bool          autoStop         = false;
    std::uint32_t stopCountdownSec = 0;
};

inline bool loadAppVideoConfig(const std::string& path, AppVideoConfig& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) 
    { 
        logError("loadAppVideoConfig(): open fail: {}", path); 
        return false; 
    }
    std::ostringstream ss; ss << in.rdbuf();
    json::Document doc = json::parse(ss.str());
    if (doc.HasParseError() || !doc.IsObject()) 
    { 
        logError("loadAppVideoConfig(): parse fail"); 
        return false; 
    }

    if (doc.HasMember("auto_stop") && doc["auto_stop"].IsBool())
        out.autoStop = doc["auto_stop"].GetBool();
    if (doc.HasMember("stop_countdown") && doc["stop_countdown"].IsInt())
        out.stopCountdownSec = static_cast<std::uint32_t>(doc["stop_countdown"].GetInt());
    return true;
}

#endif // APP_VIDEO_CONFIG_H