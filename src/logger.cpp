#include "logger.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <stdexcept>

namespace
{
    const char* name(Level level)
    {
        switch (level)
        {
        case Level::Finest:  return "Finest";
        case Level::Finer:   return "Finer";
        case Level::Fine:    return "Fine";
        case Level::Config:  return "Config";
        case Level::Info:    return "Info";
        case Level::Warning: return "Warning";
        case Level::Severe:  return "Severe";
        }
        return "Unknown";
    }

    // std::localtime returns a pointer to shared static data, so use the
    // reentrant version, which has a different name on every platform.
    std::tm localTime()
    {
        const std::time_t now =
            std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        std::tm result{};
#ifdef _WIN32
        localtime_s(&result, &now);
#else
        localtime_r(&now, &result);
#endif
        return result;
    }
}

LogStream::LogStream(Logger& logger, Level level) : logger_(logger), level_(level)
{
}

LogStream::~LogStream()
{
    // An exception leaving a destructor ends the program. Losing a log
    // message is the smaller problem.
    try
    {
        logger_.write(level_, str());
    }
    catch (...)
    {
    }
}

Logger::Logger(const std::string& filename) : file_(filename, std::ios::app)
{
    if (!file_)
    {
        throw std::runtime_error("cannot open log file: " + filename);
    }
}

void Logger::write(Level level, const std::string& message)
{
    const std::lock_guard<std::mutex> lock(mutex_);

    // Read the clock while holding the lock, so that lines are in time order.
    const std::tm now = localTime();
    file_ << '[' << std::put_time(&now, "%Y-%m-%d %H:%M:%S") << "]["
          << name(level) << "]\t" << message << std::endl;
}

LogStream Logger::operator()(Level level)
{
    return LogStream(*this, level);
}
