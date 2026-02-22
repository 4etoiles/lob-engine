CXX       = g++
CXXFLAGS  = -std=c++17 -O2 -Wall -Wextra -I include

SRCS = src/order.cpp src/price_level.cpp src/order_book.cpp src/metrics.cpp src/tick_parser.cpp

all: engine test_lob bench_lob

engine: src/main.cpp $(SRCS)
	$(CXX) $(CXXFLAGS) -o $@ $^

test_lob: tests/test_lob.cpp $(SRCS)
	$(CXX) $(CXXFLAGS) -o $@ $^

bench_lob: benchmarks/bench_lob.cpp $(SRCS)
	$(CXX) $(CXXFLAGS) -o $@ $^

clean:
	rm -f engine test_lob bench_lob *.exe

.PHONY: all clean
