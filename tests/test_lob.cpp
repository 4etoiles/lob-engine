#include "lob/order_book.h"
#include "lob/metrics.h"
#include <iostream>
#include <cassert>
#include <cmath>
#include <vector>
#include <string>

using namespace lob;

static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) \
    std::cout << "  [TEST] " << name << "... "; \
    try {

#define PASS() \
        std::cout << "PASS\n"; \
        ++tests_passed; \
    } catch (const std::exception& e) { \
        std::cout << "FAIL (" << e.what() << ")\n"; \
        ++tests_failed; \
    }

#define ASSERT_EQ(a, b) \
    if ((a) != (b)) { \
        throw std::runtime_error( \
            std::string(#a " == " #b " failed: ") + \
            std::to_string(a) + " != " + std::to_string(b)); \
    }

#define ASSERT_TRUE(cond) \
    if (!(cond)) { \
        throw std::runtime_error(std::string("assertion failed: " #cond)); \
    }

#define ASSERT_NEAR(a, b, eps) \
    if (std::abs((a) - (b)) > (eps)) { \
        throw std::runtime_error( \
            std::string(#a " ~= " #b " failed: ") + \
            std::to_string(a) + " vs " + std::to_string(b)); \
    }

// PriceLevel tests
void test_price_level() {
    std::cout << "\nPriceLevel\n";

    TEST("push_back and total_qty")
        PriceLevel level(10000);
        Order o1(1, 10000, 100, Side::BID, 1);
        Order o2(2, 10000, 200, Side::BID, 2);
        level.pushBack(&o1);
        level.pushBack(&o2);
        ASSERT_EQ(level.totalQty(), 300);
        ASSERT_EQ(level.orderCount(), 2u);
        ASSERT_TRUE(level.front() == &o1);
    PASS()

    TEST("remove middle order")
        PriceLevel level(10000);
        Order o1(1, 10000, 100, Side::BID, 1);
        Order o2(2, 10000, 200, Side::BID, 2);
        Order o3(3, 10000, 300, Side::BID, 3);
        level.pushBack(&o1);
        level.pushBack(&o2);
        level.pushBack(&o3);
        level.remove(&o2);
        ASSERT_EQ(level.totalQty(), 400);
        ASSERT_EQ(level.orderCount(), 2u);
    PASS()

    TEST("fill_front partial")
        PriceLevel level(10000);
        Order o1(1, 10000, 100, Side::BID, 1);
        Order o2(2, 10000, 200, Side::BID, 2);
        level.pushBack(&o1);
        level.pushBack(&o2);
        Quantity filled = level.fillFront(60);
        ASSERT_EQ(filled, 60);
        ASSERT_EQ(o1.quantity, 40);
        ASSERT_EQ(level.totalQty(), 240);
    PASS()

    TEST("fill_front full removes front order")
        PriceLevel level(10000);
        Order o1(1, 10000, 100, Side::BID, 1);
        Order o2(2, 10000, 200, Side::BID, 2);
        level.pushBack(&o1);
        level.pushBack(&o2);
        Quantity filled = level.fillFront(100);
        ASSERT_EQ(filled, 100);
        ASSERT_TRUE(level.front() == &o2);
        ASSERT_EQ(level.totalQty(), 200);
        ASSERT_EQ(level.orderCount(), 1u);
    PASS()
}

// OrderBook tests
void test_order_book() {
    std::cout << "\nOrderBook\n";

    TEST("add orders, best bid/ask")
        OrderBook book;
        book.addOrder(1, Side::BID, 10000, 100, 1);
        book.addOrder(2, Side::BID, 10001, 200, 2);
        book.addOrder(3, Side::ASK, 10003, 100, 3);
        book.addOrder(4, Side::ASK, 10002, 150, 4);
        ASSERT_EQ(book.bestBid(), 10001);
        ASSERT_EQ(book.bestAsk(), 10002);
        ASSERT_EQ(book.spread(), 1);
        ASSERT_EQ(book.midPrice(), 10001);
    PASS()

    TEST("cancel order")
        OrderBook book;
        book.addOrder(1, Side::BID, 10000, 100, 1);
        book.addOrder(2, Side::BID, 10000, 200, 2);
        ASSERT_EQ(book.bestBidQty(), 300);
        book.cancelOrder(1);
        ASSERT_EQ(book.bestBidQty(), 200);
        ASSERT_EQ(book.orderCount(), 1u);
    PASS()

    TEST("cancel non-existent order")
        OrderBook book;
        ASSERT_TRUE(!book.cancelOrder(999));
    PASS()

    TEST("crossing orders, matching")
        OrderBook book;
        std::vector<Trade> trades;
        book.setTradeCallback([&](const Trade& t) { trades.push_back(t); });

        book.addOrder(1, Side::ASK, 10000, 100, 1);
        book.addOrder(2, Side::BID, 10000, 60, 2);

        ASSERT_EQ(trades.size(), 1u);
        ASSERT_EQ(trades[0].quantity, 60);
        ASSERT_EQ(trades[0].price, 10000);
        ASSERT_EQ(book.bestAskQty(), 40);
    PASS()

    TEST("aggressive buy eats multiple levels")
        OrderBook book;
        std::vector<Trade> trades;
        book.setTradeCallback([&](const Trade& t) { trades.push_back(t); });

        book.addOrder(1, Side::ASK, 10000, 50, 1);
        book.addOrder(2, Side::ASK, 10001, 50, 2);
        book.addOrder(3, Side::ASK, 10002, 50, 3);

        book.addOrder(4, Side::BID, 10002, 120, 4);

        ASSERT_EQ(trades.size(), 3u);
        ASSERT_EQ(trades[0].quantity, 50);
        ASSERT_EQ(trades[1].quantity, 50);
        ASSERT_EQ(trades[2].quantity, 20);
        ASSERT_EQ(book.bestAskQty(), 30);
    PASS()

    TEST("no cross, orders rest in book")
        OrderBook book;
        std::vector<Trade> trades;
        book.setTradeCallback([&](const Trade& t) { trades.push_back(t); });

        book.addOrder(1, Side::BID, 10000, 100, 1);
        book.addOrder(2, Side::ASK, 10002, 100, 2);

        ASSERT_TRUE(trades.empty());
        ASSERT_EQ(book.orderCount(), 2u);
    PASS()

    TEST("FIFO priority")
        OrderBook book;
        std::vector<Trade> trades;
        book.setTradeCallback([&](const Trade& t) { trades.push_back(t); });

        book.addOrder(1, Side::ASK, 10000, 100, 1);
        book.addOrder(2, Side::ASK, 10000, 100, 2);
        book.addOrder(3, Side::BID, 10000, 50, 3);

        ASSERT_EQ(trades.size(), 1u);
        ASSERT_EQ(trades[0].passive_id, 1u);
    PASS()

    TEST("top levels snapshot")
        OrderBook book;
        book.addOrder(1, Side::BID, 10000, 100, 1);
        book.addOrder(2, Side::BID, 9999, 200, 2);
        book.addOrder(3, Side::BID, 9998, 300, 3);

        auto top = book.topBids(2);
        ASSERT_EQ(top.size(), 2u);
        ASSERT_EQ(top[0].price, 10000);
        ASSERT_EQ(top[1].price, 9999);
    PASS()
}

// Metrics tests
void test_metrics() {
    std::cout << "\nMetrics\n";

    TEST("microprice computation")
        OrderBook book;
        Metrics m;
        book.addOrder(1, Side::BID, 10000, 100, 1);
        book.addOrder(2, Side::ASK, 10002, 200, 2);
        m.onBookUpdate(book, 1);
        ASSERT_NEAR(m.microprice(), 10000.6667, 0.01);
    PASS()

    TEST("queue imbalance")
        OrderBook book;
        Metrics m;
        book.addOrder(1, Side::BID, 10000, 300, 1);
        book.addOrder(2, Side::ASK, 10001, 100, 2);
        m.onBookUpdate(book, 1);
        ASSERT_NEAR(m.queueImbalance(), 0.5, 0.001);
    PASS()

    TEST("OFI accumulation")
        OrderBook book;
        Metrics m;
        book.addOrder(1, Side::BID, 10000, 100, 1);
        book.addOrder(2, Side::ASK, 10001, 100, 2);

        book.setTradeCallback([&](const Trade& t) { m.onTrade(t); });

        book.addOrder(3, Side::BID, 10001, 50, 3);
        ASSERT_EQ(m.orderFlowImbalance(), 50);

        book.addOrder(4, Side::ASK, 10000, 30, 4);
        ASSERT_EQ(m.orderFlowImbalance(), 20);
    PASS()

    TEST("VWAP")
        Metrics m;
        m.onTrade(Trade{10000, 100, 1, 2, Side::BID, 1});
        m.onTrade(Trade{10002, 200, 3, 4, Side::BID, 2});
        ASSERT_NEAR(m.vwap(), 10001.333, 0.01);
    PASS()
}

int main() {
    std::cout << "LOB Engine - Test Suite\n";

    test_price_level();
    test_order_book();
    test_metrics();

    std::cout << "\nResults: " << tests_passed << " passed, "
              << tests_failed << " failed\n";

    return tests_failed > 0 ? 1 : 0;
}
