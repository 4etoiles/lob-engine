#pragma once

#include "lob/types.h"
#include "lob/order.h"
#include "lob/price_level.h"

#include <map>
#include <unordered_map>
#include <vector>
#include <functional>

namespace lob {

struct Trade {
    Price     price;
    Quantity  quantity;
    OrderId   aggressor_id;
    OrderId   passive_id;
    Side      aggressor_side;
    Timestamp timestamp;
};

/// Full limit-order book with price-time (FIFO) matching.
///
/// Internal structures:
///   - bids_: std::map<Price, PriceLevel, greater<>>  (sorted descending)
///   - asks_: std::map<Price, PriceLevel>              (sorted ascending)
///   - orders_: unordered_map<OrderId, Order*>         (O(1) lookup)
///
/// Complexities:
///   - Add/Cancel/Modify: O(log N) where N = distinct price levels
///   - Best bid/ask: O(1) via map iterators
///   - Fill at best: O(1) amortized
class OrderBook {
public:
    using TradeCallback = std::function<void(const Trade&)>;

    OrderBook() = default;
    ~OrderBook();

    OrderBook(const OrderBook&) = delete;
    OrderBook& operator=(const OrderBook&) = delete;
    OrderBook(OrderBook&&) noexcept;
    OrderBook& operator=(OrderBook&&) noexcept;

    void addOrder(OrderId id, Side side, Price price, Quantity qty, Timestamp ts);
    bool cancelOrder(OrderId id);
    bool modifyOrder(OrderId id, Quantity newQty);

    Price  bestBid()  const;
    Price  bestAsk()  const;
    Price  midPrice() const;
    Price  spread()   const;

    Quantity bidQtyAt(Price p) const;
    Quantity askQtyAt(Price p) const;
    Quantity bestBidQty() const;
    Quantity bestAskQty() const;

    size_t bidLevels()  const { return bids_.size(); }
    size_t askLevels()  const { return asks_.size(); }
    size_t orderCount() const { return orders_.size(); }

    struct LevelSnapshot {
        Price    price;
        Quantity qty;
        size_t   order_count;
    };

    std::vector<LevelSnapshot> topBids(size_t n) const;
    std::vector<LevelSnapshot> topAsks(size_t n) const;

    void setTradeCallback(TradeCallback cb) { trade_cb_ = std::move(cb); }

private:
    std::map<Price, PriceLevel, std::greater<Price>> bids_;
    std::map<Price, PriceLevel>                      asks_;
    std::unordered_map<OrderId, Order*>              orders_;

    TradeCallback trade_cb_;

    void matchOrder(Order* aggressor);
    void emitTrade(Price price, Quantity qty, OrderId agg, OrderId pass,
                   Side aggSide, Timestamp ts);
    void removeOrderFromLevel(Order* order);
};

} // namespace lob
