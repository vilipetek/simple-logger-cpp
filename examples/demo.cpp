// A pretend image resizer: three workers share a list of files and report
// what they do to one log. The work is only simulated, the logging is real.

#include "logger.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace
{
    struct Image
    {
        std::string name;
        int width;
        int height;
        int milliseconds;     // how long the pretend work takes
        std::string warning;  // empty if there is nothing to warn about
        std::string error;    // empty if the image is fine
    };

    const std::vector<Image> images = {
        {"beach.jpg",    4032, 3024, 400, "", ""},
        {"sunset.jpg",   6000, 4000, 700, "", ""},
        {"scan-01.png",  2480, 3508, 300, "no colour profile, assuming sRGB", ""},
        {"broken.jpg",      0,    0, 100, "", "unexpected end of file"},
        {"portrait.jpg", 3024, 4032, 450, "", ""},
        {"icon.png",       64,   64, 100, "smaller than the target size, not enlarged", ""},
        {"mountain.jpg", 5472, 3648, 600, "", ""},
    };

    const int targetWidth = 800;

    // Returns true if the image could be processed.
    bool process(Logger& logger, int worker, const Image& image)
    {
        logger(Level::Fine) << "Worker " << worker << ": opening " << image.name;
        std::this_thread::sleep_for(std::chrono::milliseconds(image.milliseconds));

        if (!image.error.empty())
        {
            logger(Level::Severe) << "Worker " << worker << ": cannot read " << image.name
                                  << ": " << image.error;
            return false;
        }
        if (!image.warning.empty())
        {
            logger(Level::Warning) << "Worker " << worker << ": " << image.name << ": "
                                   << image.warning;
        }
        if (image.width > targetWidth)
        {
            logger() << "Worker " << worker << ": resized " << image.name << " from "
                     << image.width << 'x' << image.height << " to " << targetWidth << 'x'
                     << image.height * targetWidth / image.width << " in "
                     << image.milliseconds << " ms";
        }
        return true;
    }
}

int main()
{
    const std::string filename = "demo.log";
    std::remove(filename.c_str()); // the logger appends, but the demo starts fresh

    {
        Logger logger(filename);
        const int workerCount = 3;
        logger(Level::Config) << "Target width " << targetWidth << ", " << workerCount
                              << " workers";
        logger() << "Resizing " << images.size() << " images";

        std::atomic<std::size_t> next{0};
        std::atomic<int> failed{0};
        std::vector<std::thread> workers;
        for (int id = 1; id <= workerCount; ++id)
        {
            workers.emplace_back([&, id] {
                // Every worker takes the next free image until none are left.
                for (std::size_t i = next++; i < images.size(); i = next++)
                {
                    if (!process(logger, id, images[i]))
                    {
                        ++failed;
                    }
                }
            });
        }
        for (auto& worker : workers)
        {
            worker.join();
        }

        logger(failed > 0 ? Level::Warning : Level::Info)
            << "Finished: " << images.size() - failed << " processed, " << failed << " failed";
    }

    std::cout << "Contents of " << filename << ":\n\n" << std::ifstream(filename).rdbuf();
}
