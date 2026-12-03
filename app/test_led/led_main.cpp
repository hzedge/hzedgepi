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

    AppLedTest app(ledConfigPath, appLedConfigPath, (exeDir / "log").string(), "led");
    app.start();
    return 0;
}