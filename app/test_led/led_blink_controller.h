#ifndef LED_BLINK_CONTROLLER_H
#define LED_BLINK_CONTROLLER_H

#include <any>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

#include "led_api.h"
#include "subscriber_base.h"
#include "support/json/json.h"
#include "support/logger/logger.h"
#include "system_control_service.h"
#include "led_blink_config.h"

class LedBlinkController final : public SubscriberBase
{
public:
    explicit LedBlinkController(LedBlinkConfig cfg) : cfg_(cfg) {}

protected:
    void regEventHandlers(KeyedEventHandlers& out) override
    {
        out.emplace(DeliveryKey{MODULE_SYSTEM_CONTROL, EVENT_SYSCTRL_SYSTEM_STARTED},
                    bindHandler(this, &LedBlinkController::onSystemStarted));
    }
    void initDynSubscribe(EventCollection& /*out*/) override {}

private:
    void onSystemStarted(const std::any& /*d*/)
    {
        if (cfg_.method == BlinkMethod::Manual) startManual();
        else                                   startAuto();
    }

    void startAuto()
    {
        auto work = makeWork([this]{ onAutoOn(); });
        work->ensureLife(weak_from_this());
        work->setTimingPolicy
            (RepeatForeverPolicy::make(std::chrono::milliseconds(cfg_.intervalMs)));
        (void)submitWorkable(std::move(work));
        logInfo("LedBlinkController: auto blink interval={}ms on={}ms", cfg_.intervalMs, cfg_.onDurationMs);
    }

    void startManual()
    {
        const std::uint32_t gap = (cfg_.onDurationMs < cfg_.intervalMs)
                                ? (cfg_.intervalMs - cfg_.onDurationMs) : 1;

        auto wf = makeWorkflow();
        wf->setTimingPolicy
            (RepeatForeverPolicy::make(std::chrono::milliseconds(gap)));

        auto on = makeWork([this]{ onManualOn(); });
        on->ensureLife(weak_from_this());
        on->setTimingPolicy(ImmediatePolicy::make());
        wf->add(on);

        auto off = makeWork([this]{ onManualOff(); });
        off->ensureLife(weak_from_this());
        off->setTimingPolicy
            (DelayOncePolicy::make(std::chrono::milliseconds(cfg_.onDurationMs)));
        wf->add(off);

        (void)submitWorkable(std::move(wf));
        logInfo("LedBlinkController: manual blink workflow interval={}ms on={}ms", cfg_.intervalMs, cfg_.onDurationMs);
    }

    void onAutoOn()
    {
        logInfo("LedBlinkController: send MESSAGE_LED_TURN_ON autoOff={}ms", cfg_.onDurationMs);
        (void)sendMessage(MODULE_LED, MESSAGE_LED_TURN_ON, LedTurnOnData{true, cfg_.onDurationMs});
    }
    void onManualOn()
    {
        logInfo("LedBlinkController: send MESSAGE_LED_TURN_ON (steady)");
        (void)sendMessage(MODULE_LED, MESSAGE_LED_TURN_ON, LedTurnOnData{false, 0});
    }
    void onManualOff()
    {
        logInfo("LedBlinkController: send MESSAGE_LED_TURN_OFF");
        (void)sendMessage(MODULE_LED, MESSAGE_LED_TURN_OFF, NullData{});
    }

    LedBlinkConfig cfg_;
};

#endif // LED_BLINK_CONTROLLER_H