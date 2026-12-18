// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/core/logger.hpp"

#include <chrono>
#include <cstdio>

namespace vier {

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

void Logger::setFile(const std::string& path) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (file_) { std::fclose(file_); file_ = nullptr; }
    if (!path.empty()) file_ = std::fopen(path.c_str(), "a");
}

void Logger::log(LogLevel level, const std::string& category, const std::string& message) {
    if (level < level_ || level_ == LogLevel::Off) return;
    static const char* names[] = {"DEBUG", "INFO", "WARN", "ERROR"};
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    char timeBuf[32] = {};
#if defined(_WIN32)
    std::tm tmv{};
    localtime_s(&tmv, &t);
    std::strftime(timeBuf, sizeof(timeBuf), "%H:%M:%S", &tmv);
#else
    std::tm tmv{};
    localtime_r(&t, &tmv);
    std::strftime(timeBuf, sizeof(timeBuf), "%H:%M:%S", &tmv);
#endif
    char line[2048];
    std::snprintf(line, sizeof(line), "[%s] %-5s [%s] %s\n", timeBuf, names[static_cast<int>(level)], category.c_str(), message.c_str());
    std::lock_guard<std::mutex> lock(mutex_);
    std::fputs(line, stderr);
    if (file_) { std::fputs(line, file_); std::fflush(file_); }
}

} // namespace vier
