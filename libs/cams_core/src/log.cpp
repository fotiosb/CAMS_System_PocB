#include "cams/log.h"

#include <chrono>
#include <format>
#include <fstream>
#include <iostream>
#include <system_error>

namespace cams {

std::string_view levelName(LogLevel level)
{
    switch (level) {
    case LogLevel::Debug: return "DEBUG";
    case LogLevel::Info: return "INFO";
    case LogLevel::Warn: return "WARN";
    case LogLevel::Error: return "ERROR";
    }
    return "INFO";
}

std::string isoUtcNow()
{
    const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    return std::format("{:%Y-%m-%dT%H:%M:%SZ}", now);
}

Logger::Logger(std::filesystem::path file) : file_(std::move(file))
{
    std::error_code ec;
    std::filesystem::create_directories(file_.parent_path(), ec);
}

void Logger::setEcho(bool on)
{
    const std::lock_guard lock(mutex_);
    echo_ = on;
}

void Logger::setSink(LogSink sink)
{
    const std::lock_guard lock(mutex_);
    sink_ = std::move(sink);
}

void Logger::log(LogLevel level, std::string_view component, std::string_view message)
{
    std::string line = std::format("{} {} {} {}", isoUtcNow(), levelName(level), component, message);
    for (char& c : line) {
        if (c == '\r' || c == '\n') c = ' ';
    }

    const std::lock_guard lock(mutex_);
    if (echo_) std::cerr << line << '\n';
    if (sink_) sink_(line);
    std::ofstream out(file_, std::ios::app | std::ios::binary);
    if (out) {
        out << line << '\n';
    } else if (!warned_) {
        warned_ = true;
        std::cerr << "warning: cannot write log file " << file_.string() << '\n';
    }
}

} // namespace cams
