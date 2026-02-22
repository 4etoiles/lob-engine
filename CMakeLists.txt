cmake_minimum_required(VERSION 3.16)
project(lob-engine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Wpedantic -O2 -march=native)
elseif(MSVC)
    add_compile_options(/W4 /O2)
endif()

include_directories(${CMAKE_SOURCE_DIR}/include)

add_library(lob STATIC
    src/order.cpp
    src/price_level.cpp
    src/order_book.cpp
    src/metrics.cpp
    src/tick_parser.cpp
)

add_executable(engine src/main.cpp)
target_link_libraries(engine PRIVATE lob)

add_executable(test_lob tests/test_lob.cpp)
target_link_libraries(test_lob PRIVATE lob)

add_executable(bench_lob benchmarks/bench_lob.cpp)
target_link_libraries(bench_lob PRIVATE lob)
