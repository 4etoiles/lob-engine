#include "lob/order_book.h"
#include "lob/metrics.h"
#include <iostream>
#include <iomanip>
#include <chrono>
#include <random>
#include <vector>

using namespace lob;
using Clock = std::chrono::high_resolution_clock;

static void benchInsertCancel(size_t n) {
    OrderBook book;
    Metrics metrics;
    book.setTradeCallback([&](const Trade& t) { metrics.onTrade(t); });

    std::mt19937 rng(42);
    std::uniform_int_distribution<Price> price_dist(9900, 10100);
    std::uniform_int_distribution<Quantity> qty_dist(1, 500);
    std::uniform_int_distribution<int> side_dist(0, 1);

    auto t0 = Clock::now();
    for (size_t i = 1; i <= n; ++i) {
        Side s = side_dist(rng) ? Side::BID : Side::ASK;
        Price p = price_dist(rng);
        Quantity q = qty_dist(rng);
        book.addOrder(static_cast<OrderId>(i), s, p, q, static_cast<Timestamp>(i));
    }
    auto t1 = Clock::now();
    double insert_us = std::chrono::duration<double, std::micro>(t1 - t0).count();

    auto t2 = Clock::now();
    for (size_t i = 1; i <= n / 2; ++i) {
        book.cancelOrder(static_cast<OrderId>(i));
    }
    auto t3 = Clock::now();
    double cancel_us = std::chrono::duration<double, std::micro>(t3 - t2).count();

    auto t4 = Clock::now();
    for (size_t i = 0; i < n; ++i) {
        metrics.onBookUpdate(book, static_cast<Timestamp>(i));
    }
    auto t5 = Clock::now();
    double metrics_us = std::chrono::duration<double, std::micro>(t5 - t4).count();

    std::cout << "  N = " << std::setw(8) << n << "\n"
              << "    Insert " << n << " orders: "
              << std::fixed << std::setprecision(0) << insert_us << " us ("
              << std::setprecision(0) << insert_us * 1000.0 / n << " ns/op)\n"
              << "    Cancel " << n/2 << " orders: "
              << cancel_us << " us ("
              << cancel_us * 1000.0 / (n/2) << " ns/op)\n"
              << "    Metrics " << n << " updates: "
              << metrics_us << " us ("
              << metrics_us * 1000.0 / n << " ns/op)\n"
              << "    Live orders: " << book.orderCount()
              << "  Bid levels: " << book.bidLevels()
              << "  Ask levels: " << book.askLevels() << "\n\n";
}

static void benchRealisticFlow(size_t n) {
    OrderBook book;
    size_t trade_count = 0;
    book.setTradeCallback([&](const Trade&) { ++trade_count; });

    std::mt19937 rng(123);
    std::normal_distribution<double> bid_price(9998.0, 2.0);
    std::normal_distribution<double> ask_price(10002.0, 2.0);
    std::uniform_int_distribution<Quantity> qty_dist(10, 200);
    std::uniform_int_distribution<int> action_dist(0, 99);

    OrderId next_id = 1;

    auto t0 = Clock::now();
    for (size_t i = 0; i < n; ++i) {
        int action = action_dist(rng);

        if (action < 50) {
            Price p = static_cast<Price>(bid_price(rng));
            book.addOrder(next_id++, Side::BID, p, qty_dist(rng),
                          static_cast<Timestamp>(i));
        } else if (action < 85) {
            Price p = static_cast<Price>(ask_price(rng));
            book.addOrder(next_id++, Side::ASK, p, qty_dist(rng),
                          static_cast<Timestamp>(i));
        } else if (action < 95) {
            if (next_id > 2) {
                OrderId cancel_id = rng() % (next_id - 1) + 1;
                book.cancelOrder(cancel_id);
            }
        } else {
            if (rng() % 2) {
                book.addOrder(next_id++, Side::BID, 10010, qty_dist(rng),
                              static_cast<Timestamp>(i));
            } else {
                book.addOrder(next_id++, Side::ASK, 9990, qty_dist(rng),
                              static_cast<Timestamp>(i));
            }
        }
    }
    auto t1 = Clock::now();
    double total_us = std::chrono::duration<double, std::micro>(t1 - t0).count();

    std::cout << "  Realistic flow (" << n << " events):\n"
              << "    Total time:   " << std::fixed << std::setprecision(0)
              << total_us << " us\n"
              << "    Per event:    " << std::setprecision(0)
              << total_us * 1000.0 / n << " ns\n"
              << "    Trades:       " << trade_count << "\n"
              << "    Live orders:  " << book.orderCount() << "\n"
              << "    Throughput:   " << std::setprecision(2)
              << n / (total_us / 1e6) << " events/sec\n\n";
}

int main() {
    std::cout << "LOB Engine - Benchmark\n\n";

    std::cout << "Insert + Cancel benchmark\n";
    benchInsertCancel(10'000);
    benchInsertCancel(100'000);
    benchInsertCancel(1'000'000);

    std::cout << "Realistic flow benchmark\n";
    benchRealisticFlow(100'000);
    benchRealisticFlow(1'000'000);

    return 0;
}
