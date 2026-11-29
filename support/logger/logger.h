#ifndef SUPPORT_LOG_LOGGER_H
#define SUPPORT_LOG_LOGGER_H

#include <atomic>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <spdlog/spdlog.h>
#include <spdlog/async.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/rotating_file_sink.h>

namespace logger
{

class LoggerSingleton
{
public:
    enum class Level
    {
        Trace,
        Debug,
        Info,
        Warn,
        Error,
        Critical,
        Off
    };

    enum class Mode
    {
        Sync,
        Async
    };

    struct Config
    {
        Mode        mode             = Mode::Async;
        Level       level            = Level::Trace;  // 默认全部打印
        Level       flush_level      = Level::Warn;   // 默认warn及以上自动刷盘
        std::string log_dir          = "./logs";
        std::string base_name        = "eda";
        std::size_t max_file_size    = 5 * 1024 * 1024;
        std::size_t max_files        = 10;
        std::string pattern          =
            "[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [t:%t] [%s:%#] %v";
        bool        enable_console   = true;
        bool        enable_file      = true;
        std::size_t async_queue_size = 8192;
        std::size_t async_thread_num = 1;
    };

    // 单例
    static LoggerSingleton& instance()
    {
        static LoggerSingleton inst;
        return inst;
    }

    // 配置接口
    // 可在任意时刻调用；会重建底层 spdlog logger。
    // 强烈建议在打第一条日志之前完成配置。
void configure(const Config& cfg)
{
    std::lock_guard<std::mutex> lk(cfg_mtx_);
    cfg_ = cfg;
    if (std::atomic_load(&logger_)) // 已经 build 过 → 立即重建替换
    {
        std::atomic_store(&logger_, build(cfg_));
    }
    // 还没build → 首次load()会直接用新的cfg_构建
}

    Config config() const
    {
        std::lock_guard<std::mutex> lk(cfg_mtx_);
        return cfg_;
    }

    // 日志接口
    template <typename... Args>
    void trace(const spdlog::source_loc& loc, std::string_view fmt, Args&&... args)
    {
        auto lg = load();
        if (lg) lg->log(loc, spdlog::level::trace, fmt, std::forward<Args>(args)...);
    }

    template <typename... Args>
    void debug(const spdlog::source_loc& loc, std::string_view fmt, Args&&... args)
    {
        auto lg = load();
        if (lg) lg->log(loc, spdlog::level::debug, fmt, std::forward<Args>(args)...);
    }

    template <typename... Args>
    void info(const spdlog::source_loc& loc, std::string_view fmt, Args&&... args)
    {
        auto lg = load();
        if (lg) lg->log(loc, spdlog::level::info, fmt, std::forward<Args>(args)...);
    }

    template <typename... Args>
    void warn(const spdlog::source_loc& loc, std::string_view fmt, Args&&... args)
    {
        auto lg = load();
        if (lg) lg->log(loc, spdlog::level::warn, fmt, std::forward<Args>(args)...);
    }

    template <typename... Args>
    void error(const spdlog::source_loc& loc, std::string_view fmt, Args&&... args)
    {
        auto lg = load();
        if (lg) lg->log(loc, spdlog::level::err, fmt, std::forward<Args>(args)...);
    }

    template <typename... Args>
    void critical(const spdlog::source_loc& loc, std::string_view fmt, Args&&... args)
    {
        auto lg = load();
        if (lg) lg->log(loc, spdlog::level::critical, fmt, std::forward<Args>(args)...);
    }

    void flush()
    {
        auto lg = std::atomic_load(&logger_); // 不经过load()，避免flush反而把logger构建出来
        if (lg)
        {
            lg->flush();
        }
    }

    void shutdown()
    {
        std::shared_ptr<spdlog::logger> lg;
        {
            std::lock_guard<std::mutex> lk(cfg_mtx_);
            // 取出并置空，析构函数之后就不会再flush
            lg = std::atomic_exchange(&logger_, std::shared_ptr<spdlog::logger>{});
        }

        if (lg)
        {
            try 
            {
                lg->flush();
            }
            catch (...) 
            {
            }
        }

        spdlog::shutdown();
    }

private:
    LoggerSingleton()
    {
        cfg_ = Config{};
    }

    ~LoggerSingleton()
    {
        auto lg = std::atomic_load(&logger_); // 直接读，不用load()
        if (lg)
        {
            try
            {
                lg->flush();
            }
            catch (...)
            {
                // 进程退出时吞掉
            }
        }
    }

    LoggerSingleton(const LoggerSingleton&)            = delete;
    LoggerSingleton& operator=(const LoggerSingleton&) = delete;

    std::shared_ptr<spdlog::logger> load()
    {
        std::shared_ptr<spdlog::logger> lg = std::atomic_load(&logger_);
        if (lg)
        {
            return lg;
        } // 快路径：已构建，无锁

        std::lock_guard<std::mutex> lk(cfg_mtx_);
        lg = std::atomic_load(&logger_); // 双检：可能已被别的线程构建
        if (!lg)
        {
            lg = build(cfg_); // 首次构建，使用当前配置
            std::atomic_store(&logger_, lg);
        }
        return lg;
    }

    static spdlog::level::level_enum to_spdlog_level(Level lvl)
    {
        switch (lvl)
        {
            case Level::Trace:    return spdlog::level::trace;
            case Level::Debug:    return spdlog::level::debug;
            case Level::Info:     return spdlog::level::info;
            case Level::Warn:     return spdlog::level::warn;
            case Level::Error:    return spdlog::level::err;
            case Level::Critical: return spdlog::level::critical;
            case Level::Off:      return spdlog::level::off;
        }
        return spdlog::level::info;
    }

    static std::shared_ptr<spdlog::logger> build(const Config& cfg)
    {
        std::vector<spdlog::sink_ptr> sinks;

        // sink1: 标准输出
        if (cfg.enable_console)
        {
            sinks.push_back
            (
                std::make_shared<spdlog::sinks::stdout_color_sink_mt>()
            );
        }

        // sink2: 循环文件
        if (cfg.enable_file) 
        {
            std::error_code ec;
            std::filesystem::create_directories(cfg.log_dir, ec);

            const auto path = (std::filesystem::path(cfg.log_dir) /
                               (cfg.base_name + ".log")).string();

            // max_file_size = 5MB, max_files = 10 → 自动轮转 + 删除最旧
            sinks.push_back
            (
                std::make_shared<spdlog::sinks::rotating_file_sink_mt>
                (
                    path, cfg.max_file_size, cfg.max_files
                )
            );
        }

        // 组装logger
        std::shared_ptr<spdlog::logger> lg;
        if (cfg.mode == Mode::Async) 
        {
            spdlog::init_thread_pool(cfg.async_queue_size, cfg.async_thread_num);
            lg = std::make_shared<spdlog::async_logger>
            (
                "app",
                sinks.begin(), sinks.end(),
                spdlog::thread_pool(),
                spdlog::async_overflow_policy::block);
        }
        else
        {
            lg = std::make_shared<spdlog::logger>
            (
                "app", sinks.begin(), sinks.end()
            );
        }

        lg->set_level(to_spdlog_level(cfg.level));
        lg->set_pattern(cfg.pattern);
        lg->flush_on(to_spdlog_level(cfg.flush_level));
        return lg;
    }

    mutable std::mutex              cfg_mtx_;
    Config                          cfg_;
    std::shared_ptr<spdlog::logger> logger_;
}; // class LoggerSingleton

} // namespace logger

inline void logConfigure(const logger::LoggerSingleton::Config& cfg)
{
    logger::LoggerSingleton::instance().configure(cfg);
}

inline void logFlush()
{
    logger::LoggerSingleton::instance().flush();
}

inline void logShutdown()
{
    logger::LoggerSingleton::instance().shutdown();
}

#define logTrace(...)                                                       \
    ::logger::LoggerSingleton::instance().trace(                             \
        spdlog::source_loc{__FILE__, __LINE__, __func__}, __VA_ARGS__)

#define logDebug(...)                                                       \
    ::logger::LoggerSingleton::instance().debug(                             \
        spdlog::source_loc{__FILE__, __LINE__, __func__}, __VA_ARGS__)

#define logInfo(...)                                                        \
    ::logger::LoggerSingleton::instance().info(                              \
        spdlog::source_loc{__FILE__, __LINE__, __func__}, __VA_ARGS__)

#define logWarn(...)                                                        \
    ::logger::LoggerSingleton::instance().warn(                              \
        spdlog::source_loc{__FILE__, __LINE__, __func__}, __VA_ARGS__)

#define logError(...)                                                       \
    ::logger::LoggerSingleton::instance().error(                             \
        spdlog::source_loc{__FILE__, __LINE__, __func__}, __VA_ARGS__)

#define logCritical(...)                                                    \
    ::logger::LoggerSingleton::instance().critical(                          \
        spdlog::source_loc{__FILE__, __LINE__, __func__}, __VA_ARGS__)


#endif // SUPPORT_LOG_LOGGER_H