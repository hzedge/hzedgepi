#ifndef FULL_APP_CONFIG_H
#define FULL_APP_CONFIG_H

#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>

#include "support/json/json.h"
#include "support/logger/logger.h"

struct FullAppConfig
{
    std::uint32_t personLedAutoOffMs = 1000;   // 识别到人像时 LED auto off 时间
};

inline bool loadFullAppConfig(const std::string& path, FullAppConfig& out)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) 
    { 
        logError("loadFullAppConfig(): open fail: {}", path);
        return false; 
    }
    std::ostringstream ss; ss << in.rdbuf();
    json::Document doc = json::parse(ss.str());
    if (doc.HasParseError() || !doc.IsObject()) 
    { 
        logError("loadFullAppConfig(): parse fail"); 
        return false; 
    }

    if (doc.HasMember("person_led_auto_off_ms") && doc["person_led_auto_off_ms"].IsInt())
        out.personLedAutoOffMs = static_cast<std::uint32_t>(doc["person_led_auto_off_ms"].GetInt());
    return true;
}

#endif