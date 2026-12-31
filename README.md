# simple-logger-cpp

A small thread-safe file logger for C++17 that you use like `std::cout`. It is
about 130 lines in two files, with no dependencies beyond the standard library.

```cpp
#include "logger.h"

Logger logger("app.log");

logger() << "Loaded " << count << " records";
logger(Level::Warning) << "Disk is " << percent << "% full";
```

```
[2026-12-23 13:54:49][Info]	Loaded 120 records
[2026-12-23 13:54:49][Warning]	Disk is 91% full
```

Each statement becomes one line in the file, even when many threads log at the
same time.

## Build and run

With CMake:

```bash
cmake -B build
cmake --build build
ctest --test-dir build
./build/demo
```

Or directly with the compiler:

```bash
mkdir -p build
g++ -std=c++17 -pthread -Isrc src/logger.cpp examples/demo.cpp -o build/demo
./build/demo
```

In VS Code, open the project folder and install the recommended C/C++ extension:

- **F5** builds the demo and runs it in the debugger. Pick "Tests" in the Run
  and Debug panel to debug the tests instead.
- **Ctrl+Shift+B** builds the demo.
- **Terminal > Run Task** has "run demo" and "run tests".

The VS Code setup is for Linux and needs `g++` and `gdb`.

The demo is a pretend image resizer with three workers sharing one log:

```
[2026-12-23 14:10:04][Config]	Target width 800, 3 workers
[2026-12-23 14:10:04][Info]	Resizing 7 images
[2026-12-23 14:10:04][Fine]	Worker 1: opening beach.jpg
[2026-12-23 14:10:04][Fine]	Worker 2: opening sunset.jpg
[2026-12-23 14:10:04][Fine]	Worker 3: opening scan-01.png
[2026-12-23 14:10:04][Warning]	Worker 3: scan-01.png: no colour profile, assuming sRGB
[2026-12-23 14:10:04][Info]	Worker 3: resized scan-01.png from 2480x3508 to 800x1131 in 300 ms
[2026-12-23 14:10:04][Fine]	Worker 3: opening broken.jpg
[2026-12-23 14:10:04][Info]	Worker 1: resized beach.jpg from 4032x3024 to 800x600 in 400 ms
...
[2026-12-23 14:10:05][Warning]	Finished: 6 processed, 1 failed
```

`./build/logger_test` runs the tests and lists every check.

To use it in your own project, copy `src/logger.h` and `src/logger.cpp`.

## How it works

`logger()` returns a temporary `LogStream`, which is a `std::ostringstream`. The
`<<` operators fill its private buffer, so no lock is needed while the message
is being built. At the end of the statement the temporary is destroyed, and its
destructor passes the finished text to `Logger::write()`. Only that last step
takes the mutex.

## Good to know

- Levels are `Finest`, `Finer`, `Fine`, `Config`, `Info` (the default),
  `Warning` and `Severe`. They label messages and do not filter them.
- The file is opened in append mode. The constructor throws
  `std::runtime_error` if it cannot be opened.
- After that, write errors are not reported. If the disk is full, messages are
  lost without a warning.
- A message that contains a line break takes up more than one line. Remove line
  breaks from text that comes from outside, or it could look like a separate
  log entry.
- Every message is flushed to the file. That is safe but slow, so this is not
  the right tool for heavy logging.
- The `Logger` must outlive every thread that uses it.
- If you use C++20 and only need lines that stay whole, without a time and a
  level, `std::osyncstream` from the standard library is enough.
- There is no log rotation or formatting configuration. For those, use a full
  library such as [spdlog](https://github.com/gabime/spdlog).

Developed and tested on Linux with GCC 15.

## History

First written in 2014 for Visual Studio 2013 and GCC 4.8, and updated to C++17
in 2026.

## License

[MIT](LICENSE)
