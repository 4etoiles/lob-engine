#include "lob/order_book.h"
#include "lob/metrics.h"
#include "lob/tick_parser.h"

#include <iostream>
#include <iomanip>
#include <string>

using namespace lob;

static void printBook(const OrderBook& book, size_t depth = 5) {
    auto asks = book.topAsks(depth);
    auto bids = book.topBids(depth);

    std::cout << "\n  ORDER BOOK\n";
    std::cout << "  ASKS (sell)\n";
    std::cout << "  Price      Qty    Orders\n";

    for (int i = static_cast<int>(asks.size()) - 1; i >= 0; --i) {
        std::cout << "  " << std::setw(8) << asks[i].price / 100.0
                  << "  " << std::setw(6) << asks[i].qty
                  << "  " << std::setw(4) << asks[i].order_count
                  << "\n";
    }

    std::cout << "  --- spread: "
              << std::setw(4) << (book.spread() != INVALID_PRICE ? book.spread() : 0)
              << " ---\n";

    for (auto& lv : bids) {
        std::cout << "  " << std::setw(8) << lv.price / 100.0
                  << "  " << std::setw(6) << lv.qty
                  << "  " << std::setw(4) << lv.order_count
                  << "\n";
    }
    std::cout << "  BIDS (buy)\n\n";
}

static void printMetrics(const Metrics& m) {
    std::cout << "\nMetrics:\n";
    std::cout << "  Microprice:     " << std::fixed << std::setprecision(2)
              << m.microprice() / 100.0 << "\n";
    std::cout << "  Queue Imb:      " << std::setprecision(4)
              << m.queueImbalance() << "\n";
    std::cout << "  OFI:            " << m.orderFlowImbalance() << "\n";
    std::cout << "  Realized Vol:   " << std::setprecision(4)
              << m.realizedVolatility() << "\n";
    std::cout << "  VWAP:           " << std::setprecision(2)
              << m.vwap() / 100.0 << "\n";
    std::cout << "  Volume:         " << m.totalVolume() << "\n";
    std::cout << "  Trades:         " << m.tradeCount() << "\n\n";
}

int main(int argc, char* argv[]) {
    std::cout << "LOB Engine v0.1\n";

    OrderBook book;
    Metrics   metrics(100, 50);

    book.setTradeCallback([&metrics](const Trade& t) {
        metrics.onTrade(t);
    });

    if (argc >= 2) {
        std::string filepath = argv[1];
        std::cout << "\nLoading tick data from: " << filepath << "\n";

        TickParser parser;

        size_t event_count = 0;
        try {
            event_count = parser.parseFile(filepath, [&](const TickEvent& ev) {
                switch (ev.type) {
                    case OrderType::LIMIT:
                        book.addOrder(ev.id, ev.side, ev.price, ev.quantity, ev.timestamp);
                        break;
                    case OrderType::CANCEL:
                        book.cancelOrder(ev.id);
                        break;
                    case OrderType::MODIFY:
                        book.modifyOrder(ev.id, ev.quantity);
                        break;
                    case OrderType::MARKET:
                        book.addOrder(ev.id, ev.side,
                                      ev.side == Side::BID ? 999999999 : 1,
                                      ev.quantity, ev.timestamp);
                        break;
                }
                metrics.onBookUpdate(book, ev.timestamp);
            });
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << "\n";
            return 1;
        }

        std::cout << "Processed " << event_count << " events.\n";
        printBook(book);
        printMetrics(metrics);
        return 0;
    }

    // no file: run synthetic demo
    std::cout << "\nNo data file provided. Running synthetic demo...\n"
              << "(Usage: engine <path/to/ticks.csv>)\n";

    Timestamp ts = 1000000000;

    book.addOrder(1,  Side::BID, 15000, 100, ts++);
    book.addOrder(2,  Side::BID, 15000, 200, ts++);
    book.addOrder(3,  Side::BID, 14999, 300, ts++);
    book.addOrder(4,  Side::BID, 14998, 150, ts++);
    book.addOrder(5,  Side::BID, 14995, 500, ts++);

    book.addOrder(6,  Side::ASK, 15001, 100, ts++);
    book.addOrder(7,  Side::ASK, 15001, 150, ts++);
    book.addOrder(8,  Side::ASK, 15002, 200, ts++);
    book.addOrder(9,  Side::ASK, 15003, 300, ts++);
    book.addOrder(10, Side::ASK, 15005, 400, ts++);

    metrics.onBookUpdate(book, ts);
    std::cout << "\nInitial book:";
    printBook(book);
    printMetrics(metrics);

    std::cout << ">> Aggressive BUY 120 @ 15001 (crosses spread)\n";
    book.addOrder(11, Side::BID, 15001, 120, ts++);
    metrics.onBookUpdate(book, ts);
    printBook(book);
    printMetrics(metrics);

    std::cout << ">> Cancel order #5 (bid 500 @ 14995)\n";
    book.cancelOrder(5);
    metrics.onBookUpdate(book, ts++);
    printBook(book);

    std::cout << ">> Modify order #3: qty 300 -> 100\n";
    book.modifyOrder(3, 100);
    metrics.onBookUpdate(book, ts++);
    printBook(book);

    std::cout << ">> Aggressive SELL 400 @ 14999 (eats through bids)\n";
    book.addOrder(12, Side::ASK, 14999, 400, ts++);
    metrics.onBookUpdate(book, ts);
    printBook(book);
    printMetrics(metrics);

    std::cout << "Summary:\n"
              << "  Live orders: " << book.orderCount() << "\n"
              << "  Bid levels:  " << book.bidLevels() << "\n"
              << "  Ask levels:  " << book.askLevels() << "\n";

    return 0;
}
