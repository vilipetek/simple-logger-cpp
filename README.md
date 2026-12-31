# A thread-safe C++ logger in about 130 lines

This is a small file logger for C++17 that you use like `std::cout`. It consists
of two files and needs nothing but the standard library:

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

Every statement becomes one line in the file, even when many threads log at the
same time.

I originally published this on my blog in 2014 and just got around to moving it
to GitHub. To run it, go to [Try it yourself](#try-it-yourself).

## The problem

Writing to one stream from several threads looks harmless:

```cpp
file << "Thread " << id << ", message " << i << std::endl;
```

This is not one operation but five, and another thread can write in between any
two of them. The result is lines that are mixed together or missing.

You could put a lock around every such statement, but then every caller has to
remember it. It is easier if the logger does it.

## The idea: let a destructor write the line

I wanted logging to look like this, with no `endl` and no lock in sight:

```cpp
logger() << "Thread " << id << ", message " << i;
```

`logger()` returns a temporary object, a `LogStream`, which inherits from
`std::ostringstream`. Each `<<` adds text to that object's own buffer. No other
thread can see it, so no locking is needed yet.

C++ destroys a temporary at the end of the full expression, which here means at
the semicolon. At that point the message is complete, so the destructor sends
it to the logger:

```cpp
LogStream::~LogStream()
{
    try
    {
        logger_.write(level_, str());
    }
    catch (...)
    {
    }
}
```

The `try` block matters. An exception that leaves a destructor ends the
program, and a lost log message is not worth that.

Now there is only one place that touches the file, and only one lock:

```cpp
void Logger::write(Level level, const std::string& message)
{
    const std::lock_guard<std::mutex> lock(mutex_);

    const std::tm now = localTime();
    file_ << '[' << std::put_time(&now, "%Y-%m-%d %H:%M:%S") << "]["
          << name(level) << "]\t" << message << std::endl;
}
```

`std::lock_guard` unlocks the mutex when the function ends, whichever way that
happens, also after an exception.

The clock is read while the lock is held. If it were read earlier, a thread
could take its timestamp, wait for the lock, and then write an older time below
a newer one.

## What changed since 2014

**The copy constructor is gone.** `logger()` returns a `LogStream` by value. In
C++11 that required a copy or move constructor, even though compilers skipped
the call. GCC 4.8 could not move streams, so I had to write a copy constructor
that was never used. Since C++17 the copy is guaranteed not to happen, and the
copy constructor can simply be deleted.

**`std::put_time` works everywhere.** GCC 4.8 did not have it, so the old
version put the date together by hand with `setw` and `setfill`.

**C++20 has the idea built in.** `std::osyncstream` solves the same problem in
the same way:

```cpp
#include <syncstream>

std::osyncstream(file) << "Thread " << id << ", message " << i << '\n';
```

It is also a temporary object that collects the text and hands it over in one
piece when it is destroyed. If whole lines are all you need, use it. You do not
need a logger for that. Just make sure that every thread writes to the file this
way, because a plain `file << ...` in between is not protected.

What it does not add is the time and the level. You can write the time yourself,
but then you read the clock before the line is handed over. Another thread can
get in between, and the times in the file are no longer in order. My logger
reads the clock while it holds the lock, so that cannot happen.

## How I test it

The main test starts 100 threads that write 100 messages each. Then it checks
that all 10,000 lines are there, that each one is whole, and that every thread's
messages are in order.

A test like this is only useful if it can fail, so I also ran it with the lock
removed. All three checks failed, as they should.

## Should you use it?

For a small tool, or to see how the pattern works, yes. For a large application,
use an established library such as [spdlog](https://github.com/gabime/spdlog).
This is what you should know before you decide:

- **It is safe but slow.** Every message is written to the file immediately, so
  it is not the right tool for heavy logging.
- **Levels are only labels.** There are `Finest`, `Finer`, `Fine`, `Config`,
  `Info` (the default), `Warning` and `Severe`. Nothing is filtered.
- **The file only grows.** New messages are added at the end, also after a
  restart, and nothing is ever deleted.
- **A file that cannot be opened is reported,** with a `std::runtime_error` from
  the constructor. You find out right away and not when you need the log.
- **A disk that fills up later is not.** Messages are then lost without a
  warning.
- **A line break in a message gives you more than one line.** Remove line breaks
  from text that comes from outside, or it could look like a separate log entry.
- **The `Logger` must outlive every thread that uses it.**

## Try it yourself

You need `g++`, and `gdb` if you use VS Code. The VS Code setup is made for
Linux.

### In VS Code

1. Choose **File > Open Folder** and open the `simple-logger-cpp` folder.
2. Install the recommended C/C++ extension when VS Code offers it. You can also
   find it by typing `@recommended` in the Extensions view.
3. Open **Run and Debug** with **Ctrl+Shift+D**.
4. Choose what to run in the list at the top:

   | Name | What it does |
   |---|---|
   | Demo | Logs the work of three threads and prints the log file |
   | Tests | Runs the 8 checks |

5. Press **F5**. VS Code builds the program and starts it in the debugger. The
   output appears in the **Terminal** panel.

To run something without the debugger, choose **Terminal > Run Task** and then
"run demo" or "run tests".

### In the terminal

With CMake:

```bash
cmake -B build
cmake --build build
./build/demo
./build/logger_test
```

Or directly with the compiler:

```bash
mkdir -p build
g++ -std=c++17 -pthread -Isrc src/logger.cpp examples/demo.cpp -o build/demo
./build/demo
```

### What you should see

The demo is a pretend image resizer. Three workers share a list of seven images
and one log:

```
Contents of demo.log:

[2026-12-31 13:56:26][Config]	Target width 800, 3 workers
[2026-12-31 13:56:26][Info]	Resizing 7 images
[2026-12-31 13:56:26][Fine]	Worker 1: opening beach.jpg
[2026-12-31 13:56:26][Fine]	Worker 2: opening sunset.jpg
[2026-12-31 13:56:26][Fine]	Worker 3: opening scan-01.png
[2026-12-31 13:56:27][Warning]	Worker 3: scan-01.png: no colour profile, assuming sRGB
[2026-12-31 13:56:27][Info]	Worker 3: resized scan-01.png from 2480x3508 to 800x1131 in 300 ms
[2026-12-31 13:56:27][Fine]	Worker 3: opening broken.jpg
[2026-12-31 13:56:27][Info]	Worker 1: resized beach.jpg from 4032x3024 to 800x600 in 400 ms
[2026-12-31 13:56:27][Fine]	Worker 1: opening portrait.jpg
[2026-12-31 13:56:27][Severe]	Worker 3: cannot read broken.jpg: unexpected end of file
[2026-12-31 13:56:27][Fine]	Worker 3: opening icon.png
[2026-12-31 13:56:27][Warning]	Worker 3: icon.png: smaller than the target size, not enlarged
[2026-12-31 13:56:27][Fine]	Worker 3: opening mountain.jpg
[2026-12-31 13:56:27][Info]	Worker 2: resized sunset.jpg from 6000x4000 to 800x533 in 700 ms
[2026-12-31 13:56:27][Info]	Worker 1: resized portrait.jpg from 3024x4032 to 800x1066 in 450 ms
[2026-12-31 13:56:27][Info]	Worker 3: resized mountain.jpg from 5472x3648 to 800x533 in 600 ms
[2026-12-31 13:56:27][Warning]	Finished: 6 processed, 1 failed
```

Every line has the time, the level and the message. The three workers run at the
same time, so their lines take turns, but no line is ever cut in half. The exact
order can be different on your computer.

To see what one of them did, follow its number. Worker 3 opens `scan-01.png`,
warns about a missing colour profile and still resizes the image. Then it gets
`broken.jpg`, which it cannot read. That is logged as `Severe`, and the worker
goes on with the next image. The warning in the last line tells you that
something went wrong, so you know to look further up.

The tests print one line per check:

```
  ok      two messages give two lines
  ok      Info is the default level
  ok      explicit level is written
  ok      reopening a log keeps its content
  ok      a file that cannot be opened throws
  ok      no message is lost
  ok      lines from different threads are not mixed
  ok      each thread's messages stay in order

8 of 8 checks passed
```

A check that does not pass is marked `FAILED`.

## Use it in your own project

Copy `src/logger.h` and `src/logger.cpp`. That is all.

I develop and test it on Linux with GCC 15.

## License

[MIT](LICENSE)
