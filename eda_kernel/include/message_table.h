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

#ifndef MESSAGE_TABLE_H
#define MESSAGE_TABLE_H

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Specification:
// 1. the full message id is a 32-bit unsigned integer, 
//    where the high 16 bits are the module id and the low 16 bits are the message id under that module.
// 2. the module id starts from 0, and increments consecutively;
// 3. the message id under each module starts from 0, and increments consecutively.


// MessageTable manages message registration and querying in the system.
// It allows modules to register messages with unique identifiers
// and provides functionality to query message names based on their IDs.
// This table can only be initialized before event loop starts.
// Once initialized, disable registration to prevent further modifications.
// Table registration is not thread-safe and should be used in a single-threaded context.
// After the message loop starts, the table is read-only and can be queried safely.
class MessageTable 
{
public:
    enum ErrorCode
    {
        UNKNOWN = -1,
        SUCCESS = 0,
        MESSAGE_EXISTS,
        INVALID_INPUT,
        MODULE_OVERFLOW,
        MESSAGE_OVERFLOW,
        MODULE_NOT_FOUND,
        MESSAGE_NOT_FOUND,
        REGISTRATION_DISABLED
    };

    MessageTable()  = default;
    ~MessageTable() = default;

    // Disable copy and assignment
    MessageTable(const MessageTable&) = delete;
    MessageTable& operator=(const MessageTable&) = delete;

    ErrorCode regMessage(const std::string& moduleName, const std::string& messageName)
    {
        if (regDisabled_)
        { 
            return REGISTRATION_DISABLED; 
        }
        if (moduleName.empty() || messageName.empty()) 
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

            MessageCollection collection;
            collection.moduleId_ = static_cast<std::uint16_t>(moduleNext_++);
            moduleIt = moduleMap_.emplace(moduleName, std::move(collection)).first;
        }

        MessageCollection& collection = moduleIt->second;
        if (collection.messageMap_.end() != collection.messageMap_.find(messageName))
        {
            return MESSAGE_EXISTS;
        }
        if (collection.messageNext_ > kMaxLocalId) 
        { 
            return MESSAGE_OVERFLOW; 
        }

        const std::uint16_t localId = static_cast<std::uint16_t>(collection.messageNext_++);
        collection.messageMap_.emplace(messageName, localId);
        messageIdMap_.emplace(makeMessageId(collection.moduleId_, localId),
                              moduleName + "::" + messageName);   // moduleName::messageName
        return SUCCESS;
    }
    
    void disableReg() 
    { 
        regDisabled_ = true; 
    }

    // Queries return a pair where the first element indicates success,
    // and the second element is the result if found.
    std::pair<ErrorCode, std::string> 
    queryMessageName(std::uint32_t messageId) const
    {
        const auto it = messageIdMap_.find(messageId);
        if (messageIdMap_.end() == it) 
        { 
            return {MESSAGE_NOT_FOUND, std::string()}; 
        }
        return {SUCCESS, it->second};
    }

    std::pair<ErrorCode, std::uint32_t>
    queryMessageId(const std::string& moduleName, const std::string& messageName) const
    {
        const auto moduleIt = moduleMap_.find(moduleName);
        if (moduleMap_.end() == moduleIt) 
        { 
            return {MODULE_NOT_FOUND, 0}; 
        }

        const MessageCollection& collection = moduleIt->second;
        const auto messageIt = collection.messageMap_.find(messageName);
        if (collection.messageMap_.end() == messageIt) 
        { 
            return {MESSAGE_NOT_FOUND, 0}; 
        }

        return {SUCCESS, makeMessageId(collection.moduleId_, messageIt->second)};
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

    std::vector<std::size_t> perModuleMessageCount() const
    {
        std::vector<std::size_t> counts(moduleNext_, 0); // index = moduleId
        for (const auto& [moduleName, collection] : moduleMap_)
        {
            if (collection.moduleId_ < counts.size()) // just be defensive
            {
                counts[collection.moduleId_] = collection.messageNext_; // messageNext_即该模块已用数量
            }
        }
        return counts;
    }

private:
    static constexpr std::uint32_t kMaxLocalId = 0xFFFFu; // maximum of uint16_t

    static std::uint32_t makeMessageId(std::uint16_t moduleId, std::uint16_t messageId)
    {
        return (static_cast<std::uint32_t>(moduleId) << 16) |
               (static_cast<std::uint32_t>(messageId));
    }

private:
    // string --> messageId
    struct MessageCollection
    {
        MessageCollection() {}
        ~MessageCollection() {}

        uint16_t moduleId_ = 0;
        uint16_t messageNext_ = 0;
        std::map<std::string, uint16_t> messageMap_ = {};
    };

    uint16_t moduleNext_ = 0;
    std::map<std::string, MessageCollection> moduleMap_;

    // messageId --> moduleName::messageName
    std::map<uint32_t, std::string> messageIdMap_;

    bool regDisabled_ = false;
};

#endif // MESSAGE_TABLE_H