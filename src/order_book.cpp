#include "lob/order_book.h"
#include <algorithm>
#include <cassert>

namespace lob {

OrderBook::~OrderBook() {
    for (auto& [id, order] : orders_) {
        delete order;
    }
    orders_.clear();
}

OrderBook::OrderBook(OrderBook&& other) noexcept
    : bids_(std::move(other.bids_))
    , asks_(std::move(other.asks_))
    , orders_(std::move(other.orders_))
    , trade_cb_(std::move(other.trade_cb_))
{}

OrderBook& OrderBook::operator=(OrderBook&& other) noexcept {
    if (this != &other) {
        for (auto& [id, order] : orders_) delete order;
        bids_     = std::move(other.bids_);
        asks_     = std::move(other.asks_);
        orders_   = std::move(other.orders_);
        trade_cb_ = std::move(other.trade_cb_);
    }
    return *this;
}

void OrderBook::addOrder(OrderId id, Side side, Price price, Quantity qty,
                         Timestamp ts) {
    auto* order = new Order(id, price, qty, side, ts);
    orders_[id] = order;

    matchOrder(order);

    if (order->quantity > 0) {
        if (side == Side::BID) {
            auto& level = bids_[price];
            if (level.price() == INVALID_PRICE) {
                level = PriceLevel(price);
            }
            level.pushBack(order);
        } else {
            auto& level = asks_[price];
            if (level.price() == INVALID_PRICE) {
                level = PriceLevel(price);
            }
            level.pushBack(order);
        }
    } else {
        orders_.erase(id);
        delete order;
    }
}

bool OrderBook::cancelOrder(OrderId id) {
    auto it = orders_.find(id);
    if (it == orders_.end()) return false;

    Order* order = it->second;
    removeOrderFromLevel(order);
    orders_.erase(it);
    delete order;
    return true;
}

bool OrderBook::modifyOrder(OrderId id, Quantity newQty) {
    auto it = orders_.find(id);
    if (it == orders_.end()) return false;

    Order* order = it->second;

    if (newQty <= 0) {
        return cancelOrder(id);
    }

    if (newQty < order->quantity) {
        // Reduce: remove and re-add to keep level totals consistent.
        // Loses FIFO priority; in production we'd adjust in-place.
        Price price = order->price;
        Side  side  = order->side;

        removeOrderFromLevel(order);
        order->quantity = newQty;

        if (side == Side::BID) {
            auto& level = bids_[price];
            if (level.price() == INVALID_PRICE) level = PriceLevel(price);
            level.pushBack(order);
        } else {
            auto& level = asks_[price];
            if (level.price() == INVALID_PRICE) level = PriceLevel(price);
            level.pushBack(order);
        }
        return true;
    }

    if (newQty > order->quantity) {
        // Increase: lose priority, move to back of queue
        Price price = order->price;
        Side  side  = order->side;

        removeOrderFromLevel(order);
        order->quantity = newQty;

        if (side == Side::BID) {
            auto& level = bids_[price];
            if (level.price() == INVALID_PRICE) level = PriceLevel(price);
            level.pushBack(order);
        } else {
            auto& level = asks_[price];
            if (level.price() == INVALID_PRICE) level = PriceLevel(price);
            level.pushBack(order);
        }
        return true;
    }

    return true; // same qty, no-op
}

Price OrderBook::bestBid() const {
    if (bids_.empty()) return INVALID_PRICE;
    return bids_.begin()->first;
}

Price OrderBook::bestAsk() const {
    if (asks_.empty()) return INVALID_PRICE;
    return asks_.begin()->first;
}

Price OrderBook::midPrice() const {
    Price bb = bestBid(), ba = bestAsk();
    if (bb == INVALID_PRICE || ba == INVALID_PRICE) return INVALID_PRICE;
    return (bb + ba) / 2;
}

Price OrderBook::spread() const {
    Price bb = bestBid(), ba = bestAsk();
    if (bb == INVALID_PRICE || ba == INVALID_PRICE) return INVALID_PRICE;
    return ba - bb;
}

Quantity OrderBook::bidQtyAt(Price p) const {
    auto it = bids_.find(p);
    return (it != bids_.end()) ? it->second.totalQty() : 0;
}

Quantity OrderBook::askQtyAt(Price p) const {
    auto it = asks_.find(p);
    return (it != asks_.end()) ? it->second.totalQty() : 0;
}

Quantity OrderBook::bestBidQty() const {
    if (bids_.empty()) return 0;
    return bids_.begin()->second.totalQty();
}

Quantity OrderBook::bestAskQty() const {
    if (asks_.empty()) return 0;
    return asks_.begin()->second.totalQty();
}

std::vector<OrderBook::LevelSnapshot> OrderBook::topBids(size_t n) const {
    std::vector<LevelSnapshot> result;
    result.reserve(n);
    size_t i = 0;
    for (auto& [price, level] : bids_) {
        if (i++ >= n) break;
        result.push_back({price, level.totalQty(), level.orderCount()});
    }
    return result;
}

std::vector<OrderBook::LevelSnapshot> OrderBook::topAsks(size_t n) const {
    std::vector<LevelSnapshot> result;
    result.reserve(n);
    size_t i = 0;
    for (auto& [price, level] : asks_) {
        if (i++ >= n) break;
        result.push_back({price, level.totalQty(), level.orderCount()});
    }
    return result;
}

void OrderBook::matchOrder(Order* aggressor) {
    if (aggressor->side == Side::BID) {
        while (aggressor->quantity > 0 && !asks_.empty()) {
            auto it = asks_.begin();
            if (aggressor->price < it->first) break;

            PriceLevel& level = it->second;
            while (aggressor->quantity > 0 && !level.empty()) {
                Order* passive = level.front();
                Quantity fill = std::min(aggressor->quantity, passive->quantity);

                emitTrade(passive->price, fill, aggressor->id, passive->id,
                          Side::BID, aggressor->timestamp);

                aggressor->quantity -= fill;
                Quantity actually_filled = level.fillFront(fill);
                (void)actually_filled;

                if (passive->quantity == 0) {
                    orders_.erase(passive->id);
                    delete passive;
                }
            }
            if (level.empty()) {
                asks_.erase(it);
            }
        }
    } else {
        while (aggressor->quantity > 0 && !bids_.empty()) {
            auto it = bids_.begin();
            if (aggressor->price > it->first) break;

            PriceLevel& level = it->second;
            while (aggressor->quantity > 0 && !level.empty()) {
                Order* passive = level.front();
                Quantity fill = std::min(aggressor->quantity, passive->quantity);

                emitTrade(passive->price, fill, aggressor->id, passive->id,
                          Side::ASK, aggressor->timestamp);

                aggressor->quantity -= fill;
                Quantity actually_filled = level.fillFront(fill);
                (void)actually_filled;

                if (passive->quantity == 0) {
                    orders_.erase(passive->id);
                    delete passive;
                }
            }
            if (level.empty()) {
                bids_.erase(it);
            }
        }
    }
}

void OrderBook::emitTrade(Price price, Quantity qty, OrderId agg, OrderId pass,
                          Side aggSide, Timestamp ts) {
    if (trade_cb_) {
        trade_cb_(Trade{price, qty, agg, pass, aggSide, ts});
    }
}

void OrderBook::removeOrderFromLevel(Order* order) {
    if (order->side == Side::BID) {
        auto it = bids_.find(order->price);
        if (it != bids_.end()) {
            it->second.remove(order);
            if (it->second.empty()) {
                bids_.erase(it);
            }
        }
    } else {
        auto it = asks_.find(order->price);
        if (it != asks_.end()) {
            it->second.remove(order);
            if (it->second.empty()) {
                asks_.erase(it);
            }
        }
    }
}

} // namespace lob
