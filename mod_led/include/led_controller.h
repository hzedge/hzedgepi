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

#ifndef LED_CONTROLLER_H
#define LED_CONTROLLER_H

#include <chrono>
#include <cstdint>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

// use case (single command for each action)：
//     led::LedConfig config;
//     config.init    = std::make_shared<led::LedCommandWrite>("/sys/class/leds/gpio3d3/trigger",    "none");
//     config.on      = std::make_shared<led::LedCommandWrite>("/sys/class/leds/gpio3d3/brightness", "1");
//     config.off     = std::make_shared<led::LedCommandWrite>("/sys/class/leds/gpio3d3/brightness", "0");
//     config.release = std::make_shared<led::LedCommandWrite>("/sys/class/leds/gpio3d3/brightness", "0");
//
// use case (multiple commands in one action)：
//     auto init = std::make_shared<led::LedCommandCombo>();
//     init->add(std::make_shared<led::LedCommandWrite>("/sys/class/leds/gpio3d3/trigger",    "none"));
//     init->add(std::make_shared<led::LedCommandWrite>("/sys/class/leds/gpio3d3/brightness", "0"));
//     config.init = init;
//
//     led::LedController ctrl(config);
//     ctrl.init();
//     ctrl.on();
//     ctrl.off();
//     ctrl.release();

namespace led
{

enum class ErrorCode : std::int32_t
{
    SUCCESS = 0,
    FILE_OPEN_FAILURE,
    FILE_WRITE_FAILURE,
    UNKNOWN = -1
};

inline ErrorCode writeFile(const std::string& path, const std::string& value)
{
    std::ofstream file(path);
    if (!file.is_open())
    {
        return ErrorCode::FILE_OPEN_FAILURE;
    }
    file << value;
    if (file.fail())
    {
        return ErrorCode::FILE_WRITE_FAILURE;
    }
    return ErrorCode::SUCCESS;
}

// Composite pattern：统一命令接口
class LedCommand
{
public:
    virtual ~LedCommand() = default;
    virtual ErrorCode execute() = 0;
};

using LedCommandPtr = std::shared_ptr<LedCommand>;

// 单条写文件命令
class LedCommandWrite final : public LedCommand
{
public:
    LedCommandWrite() = default;
    LedCommandWrite(std::string path, std::string value)
        : path_(std::move(path)), value_(std::move(value)) {}

    ErrorCode execute() override
    {
        return writeFile(path_, value_);
    }

    const std::string& path() const
    {
        return path_;
    }

    const std::string& value() const
    {
        return value_;
    }

private:
    std::string path_;
    std::string value_;
};

// 单条命令：简单等待，睡固定毫秒数
// 这个命令主要是给需要在demo中导出gpio引脚的朋友们使用的
// 注意尽量不要睡觉，建议在shell中启动app的时候导出gpio，就不需要在app中现导出了
class LedCommandWait final : public LedCommand
{
public:
    explicit LedCommandWait(std::uint32_t ms) : ms_(ms) {}

    ErrorCode execute() override
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(ms_));
        return ErrorCode::SUCCESS;
    }

    std::uint32_t ms() const
    {
        return ms_;
    }

private:
    std::uint32_t ms_ = 0;
};

// 多条命令组合：按顺序执行
class LedCommandCombo final : public LedCommand
{
public:
    LedCommandCombo() = default;
    LedCommandCombo(std::initializer_list<LedCommandPtr> cmds)
    {
        for (const auto& c : cmds)
        {
            add(c);
        }
    }

    void add(LedCommandPtr cmd)
    {
        if (cmd)
        {
            commands_.push_back(std::move(cmd));
        }
    }

    ErrorCode execute() override
    {
        for (const auto& cmd : commands_)
        {
            ErrorCode rc = cmd->execute();
            if (rc != ErrorCode::SUCCESS)
            {
                return rc;
            }
        }
        return ErrorCode::SUCCESS;
    }

    bool empty() const
    {
        return commands_.empty();
    }

    const std::vector<LedCommandPtr>& commands() const
    {
        return commands_;
    }

private:
    std::vector<LedCommandPtr> commands_;
};

struct LedConfig
{
    LedCommandPtr init    = nullptr;
    LedCommandPtr on      = nullptr;
    LedCommandPtr off     = nullptr;
    LedCommandPtr release = nullptr;
};

class LedController
{
public:
    explicit LedController(const LedConfig& config) : m_config(config) {}

    ErrorCode init()
    {
        return execute(m_config.init);
    }

    ErrorCode on()
    {
        return execute(m_config.on);
    }

    ErrorCode off()
    {
        return execute(m_config.off);
    }

    ErrorCode release()
    {
        return execute(m_config.release);
    }

    ErrorCode execute(const LedCommandPtr& cmd)
    {
        if (!cmd)
        {
            return ErrorCode::SUCCESS;
        }
        return cmd->execute();
    }

    // backward compatible, not used
    ErrorCode doAction(const std::string& path, const std::string& value)
    {
        return writeFile(path, value);
    }

private:
    LedConfig m_config;
};

} // namespace led

#endif // LED_CONTROLLER_H