# lob-engine

Limit Order Book engine in C++17 with FIFO (price-time) matching and streaming microstructure metrics.

## What it does

- Full limit-order book: add, cancel, modify orders with price-time priority
- Matching engine that handles aggressive orders crossing the spread
- Streaming metrics: microprice, realized volatility, OFI, queue imbalance, VWAP
- CSV tick data parser (LOBSTER-compatible format)

## Structure

```
include/lob/     headers
src/             implementation
tests/           unit tests (16 tests)
benchmarks/      latency benchmarks
data/            sample tick data
```

## Build

Needs a C++17 compiler (g++, clang++, MSVC).

```bash
# with make
make

# or directly
g++ -std=c++17 -O2 -Wall -Wextra -I include -o engine src/main.cpp src/order.cpp src/price_level.cpp src/order_book.cpp src/metrics.cpp src/tick_parser.cpp
```

## Run

```bash
# synthetic demo
./engine

# with tick data
./engine data/sample_trades.csv
```

## Tests

```bash
make test_lob
./test_lob
```

## Benchmarks

```bash
make bench_lob
./bench_lob
```

Typical numbers on my machine:
- Insert: ~400 ns/op
- Cancel: ~70 ns/op
- Throughput: ~3.7M events/sec on realistic order flow

## Design notes

- Prices stored as `int64_t` (integer cents) to avoid floating-point issues
- Intrusive doubly-linked list for O(1) FIFO queue operations within each price level
- `std::map` for price levels (O(log N) insert/lookup, O(1) best price via iterator)
- `std::unordered_map` for O(1) order lookup by ID
- Trade callback for hooking metrics or external systems

## Data format

CSV with columns: `timestamp, type, order_id, side, price, quantity`

- type: 1=LIMIT, 2=MARKET, 3=CANCEL, 4=MODIFY
- side: 1=BUY, -1=SELL
- price: in dollars (multiplied by 100 internally)
