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

#ifndef EVENT_TABLE_H
#define EVENT_TABLE_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Specification:
// 1. the full event id is a 32-bit unsigned integer, 
//    where the high 16 bits are the module id and the low 16 bits are the event id under that module.
// 2. the module id starts from 0, and increments consecutively;
// 3. the event id under each module starts from 0, and increments consecutively.


// EventTable manages event registration and querying in the system.
// It allows modules to register events with unique identifiers
// and provides functionality to query event names based on their IDs.
// This table can only be initialized before event loop starts.
// Once initialized, disable registration to prevent further modifications.
// Table registration is not thread-safe and should be used in a single-threaded context.
// After the event loop starts, the table is read-only and can be queried safely.
class EventTable 
{
public:
    enum ErrorCode
    {
        UNKNOWN = -1,
        SUCCESS = 0,
        EVENT_EXISTS,
        INVALID_INPUT,
        MODULE_OVERFLOW,
        EVENT_OVERFLOW,
        MODULE_NOT_FOUND,
        EVENT_NOT_FOUND,
        REGISTRATION_DISABLED
    };

    EventTable()  = default;
    ~EventTable() = default;
    EventTable(const EventTable&) = delete;
    EventTable& operator=(const EventTable&) = delete;

    ErrorCode regEvent(const std::string& moduleName, const std::string& eventName)
    {
        if (regDisabled_)
        { 
            return REGISTRATION_DISABLED; 
        }
        if (moduleName.empty() || eventName.empty())
        { 
            return INVALID_INPUT; 
        }

        auto moduleIt = moduleMap_.find(moduleName);
        if (moduleMap_.end() == moduleIt)
        {
            if (moduleNext_ > kMaxLocalId)
            { 
                return MODULE_OVERFLOW; 
            }

            EventCollection collection;
            collection.moduleId_ = static_cast<std::uint16_t>(moduleNext_++);
            moduleIt = moduleMap_.emplace(moduleName, std::move(collection)).first;
        }

        EventCollection& collection = moduleIt->second;
        if (collection.eventMap_.end() != collection.eventMap_.find(eventName))
        {
            return EVENT_EXISTS;
        }
        if (collection.eventNext_ > kMaxLocalId)
        { 
            return EVENT_OVERFLOW; 
        }

        const std::uint16_t localId = static_cast<std::uint16_t>(collection.eventNext_++);
        collection.eventMap_.emplace(eventName, localId);
        eventIdMap_.emplace(makeEventId(collection.moduleId_, localId),
                            moduleName + "::" + eventName);   // moduleName::eventName
        return SUCCESS;
    }

    void disableReg()
    { 
        regDisabled_ = true; 
    }

    // Queries return a pair where the first element indicates success,
    // and the second element is the result if found.
    std::pair<ErrorCode, std::string>
    queryEventName(std::uint32_t eventId) const
    {
        const auto it = eventIdMap_.find(eventId);
        if (eventIdMap_.end() == it) 
        { 
            return {EVENT_NOT_FOUND, std::string()}; 
        }
        return {SUCCESS, it->second};
    }

    std::pair<ErrorCode, std::uint32_t>
    queryEventId(const std::string& moduleName, const std::string& eventName) const
    {
        const auto moduleIt = moduleMap_.find(moduleName);
        if (moduleMap_.end() == moduleIt) 
        { 
            return {MODULE_NOT_FOUND, 0}; 
        }

        const EventCollection& collection = moduleIt->second;
        const auto eventIt = collection.eventMap_.find(eventName);
        if (collection.eventMap_.end() == eventIt) 
        { 
            return {EVENT_NOT_FOUND, 0}; 
        }

        return {SUCCESS, makeEventId(collection.moduleId_, eventIt->second)};
    }

    std::pair<ErrorCode, std::uint16_t>
    queryModuleId(const std::string& moduleName) const
    {
        const auto it = moduleMap_.find(moduleName);
        if (moduleMap_.end() == it) 
        { 
            return {MODULE_NOT_FOUND, 0}; 
        }
        return {SUCCESS, it->second.moduleId_};
    }

    std::vector<std::size_t> perModuleEventCount() const
    {
        std::vector<std::size_t> counts(moduleNext_, 0); // index = moduleId
        for (const auto& [moduleName, collection] : moduleMap_)
        {
            if (collection.moduleId_ < counts.size()) // just be defensive
            {
                counts[collection.moduleId_] = collection.eventNext_; // eventNext_即该模块已用数量
            }
        }
        return counts;
    }

private:
    static constexpr std::uint32_t kMaxLocalId = 0xFFFFu; // maximum of uint16_t

    static std::uint32_t makeEventId(std::uint16_t moduleId, std::uint16_t eventId)
    {
        return (static_cast<std::uint32_t>(moduleId) << 16) |
               (static_cast<std::uint32_t>(eventId));
    }

private:
    // string --> eventId
    struct EventCollection
    {
        EventCollection() {}
        ~EventCollection() {}

        uint16_t moduleId_ = 0;
        uint16_t eventNext_ = 0;
        std::map<std::string, uint16_t> eventMap_ = {};
    };

    uint16_t moduleNext_ = 0;
    std::map<std::string, EventCollection> moduleMap_;

    // eventId --> moduleName::eventName
    std::map<uint32_t, std::string> eventIdMap_;

    bool regDisabled_ = false;
};

#endif // EVENT_TABLE_H