#pragma once

#include "lob/order.h"
#include <cstddef>

namespace lob {

/// A price level (one side, one price).
/// Orders are maintained in FIFO order via an intrusive doubly-linked list.
/// All operations are O(1).
class PriceLevel {
public:
    PriceLevel() = default;
    explicit PriceLevel(Price price) : price_(price) {}

    Price     price()       const { return price_; }
    Quantity  totalQty()    const { return total_qty_; }
    size_t    orderCount()  const { return count_; }
    bool      empty()       const { return count_ == 0; }
    Order*    front()       const { return head_; }

    void pushBack(Order* order);
    void remove(Order* order);
    Quantity fillFront(Quantity qty);

private:
    Price    price_     = INVALID_PRICE;
    Quantity total_qty_ = 0;
    size_t   count_     = 0;
    Order*   head_      = nullptr;
    Order*   tail_      = nullptr;
};

} // namespace lob
