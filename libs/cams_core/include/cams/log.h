#pragma once

#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>

namespace cams {

enum class LogLevel { Debug, Info, Warn, Error };

std::string_view levelName(LogLevel level);

// Current UTC time as "YYYY-MM-DDTHH:MM:SSZ".
std::string isoUtcNow();

// Receives each formatted log line. Called on the logging thread with the logger's lock held,
// so it must not log itself.
using LogSink = std::function<void(const std::string& line)>;

// Appends "<ISO-8601 UTC> <LEVEL> <component> <message>" lines to a file. Thread-safe.
class Logger {
public:
    explicit Logger(std::filesystem::path file);

    // When on, every line is also written to stderr.
    void setEcho(bool on);
    // Every line is also passed to `sink` (empty to remove it).
    void setSink(LogSink sink);

    void log(LogLevel level, std::string_view component, std::string_view message);
    void debug(std::string_view component, std::string_view message) { log(LogLevel::Debug, component, message); }
    void info(std::string_view component, std::string_view message) { log(LogLevel::Info, component, message); }
    void warn(std::string_view component, std::string_view message) { log(LogLevel::Warn, component, message); }
    void error(std::string_view component, std::string_view message) { log(LogLevel::Error, component, message); }

private:
    std::filesystem::path file_;
    std::mutex mutex_;
    LogSink sink_;
    bool echo_ = false;
    bool warned_ = false;
};

} // namespace cams
