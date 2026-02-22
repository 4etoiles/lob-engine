#pragma once

#include "lob/types.h"

namespace lob {

/// Single order in the book. Kept small for cache efficiency.
struct Order {
    OrderId   id        = INVALID_ORDER_ID;
    Price     price     = INVALID_PRICE;
    Quantity  quantity   = 0;
    Side      side      = Side::BID;
    Timestamp timestamp = 0;

    // Intrusive doubly-linked list pointers (FIFO within a price level)
    Order* prev = nullptr;
    Order* next = nullptr;

    Order() = default;
    Order(OrderId id, Price price, Quantity qty, Side side, Timestamp ts)
        : id(id), price(price), quantity(qty), side(side), timestamp(ts) {}
};

} // namespace lob
