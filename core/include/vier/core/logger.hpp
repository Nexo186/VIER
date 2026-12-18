// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include <cstdio>
#include <mutex>
#include <string>

namespace vier {

enum class LogLevel { Debug = 0, Info = 1, Warn = 2, Error = 3, Off = 4 };

class Logger {
public:
    static Logger& instance();
    void setLevel(LogLevel level) { level_ = level; }
    LogLevel level() const { return level_; }
    void setFile(const std::string& path);
    void log(LogLevel level, const std::string& category, const std::string& message);
private:
    Logger() = default;
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    LogLevel level_ = LogLevel::Info;
    std::mutex mutex_;
    FILE* file_ = nullptr;
};

} // namespace vier

#define VIER_LOG_DEBUG(cat, msg) vier::Logger::instance().log(vier::LogLevel::Debug, cat, msg)
#define VIER_LOG_INFO(cat, msg) vier::Logger::instance().log(vier::LogLevel::Info, cat, msg)
#define VIER_LOG_WARN(cat, msg) vier::Logger::instance().log(vier::LogLevel::Warn, cat, msg)
#define VIER_LOG_ERROR(cat, msg) vier::Logger::instance().log(vier::LogLevel::Error, cat, msg)
