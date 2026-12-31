cmake_minimum_required(VERSION 3.16)
project(simple_logger LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(simple_logger STATIC src/logger.cpp)
target_include_directories(simple_logger PUBLIC src)
target_link_libraries(simple_logger PUBLIC Threads::Threads)

add_executable(demo examples/demo.cpp)
target_link_libraries(demo PRIVATE simple_logger)

enable_testing()
add_executable(logger_test tests/logger_test.cpp)
target_link_libraries(logger_test PRIVATE simple_logger)
add_test(NAME logger_test COMMAND logger_test)
