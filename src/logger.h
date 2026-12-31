#pragma once

#include <fstream>
#include <mutex>
#include <sstream>
#include <string>

// Message severity, from the least to the most important.
enum class Level { Finest, Finer, Fine, Config, Info, Warning, Severe };

class Logger;

// Collects one message and hands it to the logger when it is destroyed.
// Created by Logger::operator(), so it lives until the end of the statement:
//
//     logger() << "answer: " << 42;   // written at the semicolon
//
class LogStream : public std::ostringstream
{
public:
    LogStream(Logger& logger, Level level);
    ~LogStream() override;

    LogStream(const LogStream&) = delete;
    LogStream& operator=(const LogStream&) = delete;

private:
    Logger& logger_;
    Level level_;
};

// Appends timestamped messages to a file. One instance can be shared by any
// number of threads.
class Logger
{
public:
    // Throws std::runtime_error if the file cannot be opened.
    explicit Logger(const std::string& filename);

    // Write a complete message.
    void write(Level level, const std::string& message);

    // Start a message that is built with operator<<.
    LogStream operator()(Level level = Level::Info);

private:
    std::mutex mutex_;
    std::ofstream file_;
};
