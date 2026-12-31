// Plain test program without a framework. Prints every check and returns
// non-zero if one fails.

#include "logger.h"

#include <cstdio>
#include <iostream>
#include <regex>
#include <stdexcept>
#include <thread>
#include <vector>

namespace
{
    int checks = 0;
    int failures = 0;

    void check(bool ok, const std::string& what)
    {
        std::cout << (ok ? "  ok      " : "  FAILED  ") << what << '\n';
        ++checks;
        if (!ok)
        {
            ++failures;
        }
    }

    const std::string logFile = "logger_test.log";

    std::vector<std::string> readLines()
    {
        std::ifstream file(logFile);
        std::vector<std::string> lines;
        for (std::string line; std::getline(file, line);)
        {
            lines.push_back(line);
        }
        return lines;
    }

    void testFormat()
    {
        std::remove(logFile.c_str());
        {
            Logger logger(logFile);
            logger() << "number " << 42;
            logger(Level::Severe) << "bad";
        }
        const auto lines = readLines();
        const std::string time = R"(\[\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\])";
        check(lines.size() == 2, "two messages give two lines");
        if (lines.size() == 2)
        {
            check(std::regex_match(lines[0], std::regex(time + R"(\[Info\]\tnumber 42)")),
                  "Info is the default level");
            check(std::regex_match(lines[1], std::regex(time + R"(\[Severe\]\tbad)")),
                  "explicit level is written");
        }
    }

    void testAppends()
    {
        std::remove(logFile.c_str());
        { Logger logger(logFile); logger() << "first"; }
        { Logger logger(logFile); logger() << "second"; }
        check(readLines().size() == 2, "reopening a log keeps its content");
    }

    void testOpenFailure()
    {
        bool thrown = false;
        try
        {
            Logger logger("no-such-directory/test.log");
        }
        catch (const std::runtime_error&)
        {
            thrown = true;
        }
        check(thrown, "a file that cannot be opened throws");
    }

    // Every line must be whole, none may be missing, and the messages of each
    // thread must be in the order in which that thread wrote them.
    void testThreads()
    {
        const int threadCount = 100;
        const int messageCount = 100;

        std::remove(logFile.c_str());
        {
            Logger logger(logFile);
            std::vector<std::thread> threads;
            for (int id = 0; id < threadCount; ++id)
            {
                threads.emplace_back([&logger, id] {
                    for (int i = 0; i < messageCount; ++i)
                    {
                        logger() << "thread " << id << " message " << i;
                    }
                });
            }
            for (auto& thread : threads)
            {
                thread.join();
            }
        }

        const auto lines = readLines();
        check(lines.size() == std::size_t(threadCount * messageCount), "no message is lost");

        const std::regex pattern(R"(\[[^\]]+\]\[Info\]\tthread (\d+) message (\d+))");
        std::vector<int> next(threadCount, 0);
        bool intact = true;
        bool ordered = true;
        for (const auto& line : lines)
        {
            std::smatch match;
            if (!std::regex_match(line, match, pattern))
            {
                intact = false;
                continue;
            }
            const int id = std::stoi(match[1]);
            ordered = ordered && next.at(id)++ == std::stoi(match[2]);
        }
        check(intact, "lines from different threads are not mixed");
        check(ordered, "each thread's messages stay in order");
    }
}

int main()
{
    testFormat();
    testAppends();
    testOpenFailure();
    testThreads();
    std::remove(logFile.c_str());

    std::cout << '\n' << checks - failures << " of " << checks << " checks passed\n";
    return failures ? 1 : 0;
}
