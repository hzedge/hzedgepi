#ifndef APP_LED_TEST_H
#define APP_LED_TEST_H

#include <memory>
#include <string>
#include <utility>

#include "app_base.h"
#include "led_blink_controller.h"
#include "led_control_listener.h"
#include "led_blink_config.h"

class AppLedTest final : public AppBase
{
public:
    AppLedTest(std::string ledConfigPath, 
               std::string appLedConfigPath,
               std::string logDir, 
               std::string logBaseName)
        : ledConfigPath_(std::move(ledConfigPath)), 
          logDir_(std::move(logDir)), 
          logBaseName_(std::move(logBaseName))
    {
        if (!loadLedBlinkConfig(appLedConfigPath, blink_))
        {
            logWarn("AppLedTest: use default led blink config");
        }
    }

private:
    logger::LoggerSingleton::Config buildLoggerCfg() override
    {
        logger::LoggerSingleton::Config cfg;
        cfg.mode           = logger::LoggerSingleton::Mode::Async;
        cfg.level          = logger::LoggerSingleton::Level::Trace;
        cfg.flush_level    = logger::LoggerSingleton::Level::Warn;
        cfg.log_dir        = logDir_;
        cfg.base_name      = logBaseName_;
        cfg.enable_console = true;
        cfg.enable_file    = true;
        return cfg;
    }

    SystemSeeds::DeliverySymbols buildEventTable() override
    {
        return { { MODULE_LED, { EVENT_LED_ON, EVENT_LED_OFF } } };
    }

    SystemSeeds::DeliverySymbols buildMessageTable() override
    {
        return { { MODULE_LED, { MESSAGE_LED_TURN_ON, MESSAGE_LED_TURN_OFF } } };
    }

    void buildRegistrations(SystemSeeds::KeyedSubscribers& subscribersReg,
                            SystemSeeds::KeyedListeners& listenersReg) override
    {
        auto ledListener = std::make_shared<mod_led::LedControlListener>(ledConfigPath_);
        auto blinkController = std::make_shared<LedBlinkController>(blink_); 

        subscribersReg = SystemSeeds::KeyedSubscribers
        { 
            { 
                { MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED }, { blinkController } 
            } 
        };
        listenersReg = SystemSeeds::KeyedListeners
        {
            { { MODULE_LED, MESSAGE_LED_TURN_ON },  ledListener },
            { { MODULE_LED, MESSAGE_LED_TURN_OFF }, ledListener },
        };
    }
    void buildlayouts(SystemLayouts& layouts) override { (void)layouts; }
    void cleantmp() override {}

private:
    std::string ledConfigPath_;
    LedBlinkConfig blink_;
    std::string logDir_;
    std::string logBaseName_;
};

#endif // APP_LED_TEST_H