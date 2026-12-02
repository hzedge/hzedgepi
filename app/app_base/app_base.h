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

#ifndef APP_BASE_H
#define APP_BASE_H

#include <filesystem>
#include <functional>
#include "delivery_bus.h"
#include "support/logger/logger.h"

inline std::filesystem::path appExecutableDir()
{
    std::error_code ec;
    const std::filesystem::path exe = std::filesystem::canonical("/proc/self/exe", ec);
    if (ec)
    {
        return std::filesystem::current_path();
    }
    return exe.parent_path();
} 

// 应用启动基类：start()是固定的启动流程（模板设计模式），
// 子类只实现4个build* 钩子，声明本App需要的符号与必要组件。
class AppBase
{
public:
    AppBase() = default;
    virtual ~AppBase() = default;
    AppBase(const AppBase&) = delete;
    AppBase& operator=(const AppBase&) = delete;

    // template design pattern
    // create a DeliveryBus, give it options and seeds, make it run
    // 固定启动流程：
    //   1) 收集本App的符号表/必要组件（虚钩子）
    //   2) 建DeliveryBus（构造函数里built-in符号先占位）
    //   3) seal()：注册本App符号 + 冻结两表 + 装配built-in/本App的必要组件
    //   4) run()：主循环（阻塞，直到 stop()）
    void start()
    {
        cfgLogger();
        buildSeeds(seeds_);
        buildlayouts(layouts_);

        DeliveryBus bus(seeds_, layouts_);
        cleantmp();

        const DeliveryBus::ErrorCode sealed = bus.seal();
        if (DeliveryBus::ErrorCode::SUCCESS != sealed)
        {
            logCritical("AppBase::start() seal() failed: {}", static_cast<std::int32_t>(sealed));
            return;
        }

        bus.run();
    }

private:
    void cfgLogger()
    {
        logConfigure(buildLoggerCfg());
    }

    // Template design pattern again
    void buildSeeds(SystemSeeds& seeds)
    {
        seeds.makeEventTableFn_ = std::bind(&AppBase::buildEventTable, this);
        seeds.makeMessageTableFn_ = std::bind(&AppBase::buildMessageTable, this);
        seeds.makeRegistrationsFn_ = [this](SystemSeeds::KeyedSubscribers& subscribersReg,
                                            SystemSeeds::KeyedListeners& listenersReg)
        {
            buildRegistrations(subscribersReg, listenersReg);
        };
    }

    virtual logger::LoggerSingleton::Config buildLoggerCfg() = 0;

    virtual SystemSeeds::DeliverySymbols buildEventTable() = 0;
    virtual SystemSeeds::DeliverySymbols buildMessageTable() = 0;
    virtual void buildRegistrations(SystemSeeds::KeyedSubscribers& subscribersReg,
                                    SystemSeeds::KeyedListeners& listenersReg) = 0;

    virtual void buildlayouts(SystemLayouts& layouts) = 0;

    virtual void cleantmp() = 0;

private:
    SystemLayouts layouts_ = SystemLayouts();
    SystemSeeds seeds_ = SystemSeeds();
};

#endif // APP_BASE_H