#include <filesystem>
#include <string>
#include "app_led_test.h"

int main(int argc, char* argv[])
{
    const std::filesystem::path exeDir = appExecutableDir();
    std::string ledConfigPath    = (exeDir / "led_config.json").string();
    std::string appLedConfigPath = (exeDir / "app_led_config.json").string();
    if (argc >= 3)
    { 
        ledConfigPath = argv[1]; 
        appLedConfigPath = argv[2]; 
    }

    LedBlinkConfig blink{};
    if (!loadLedBlinkConfig(appLedConfigPath, blink))
        logWarn("main(): use default led blink config");

    AppLedTest app(ledConfigPath, blink, (exeDir / "log").string(), "led");
    app.start();
    return 0;
}