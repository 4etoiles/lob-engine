#include "lob/price_level.h"
#include <algorithm>

namespace lob {

void PriceLevel::pushBack(Order* order) {
    order->prev = tail_;
    order->next = nullptr;

    if (tail_) {
        tail_->next = order;
    } else {
        head_ = order;
    }
    tail_ = order;

    total_qty_ += order->quantity;
    ++count_;
}

void PriceLevel::remove(Order* order) {
    if (order->prev) {
        order->prev->next = order->next;
    } else {
        head_ = order->next;
    }

    if (order->next) {
        order->next->prev = order->prev;
    } else {
        tail_ = order->prev;
    }

    total_qty_ -= order->quantity;
    --count_;

    order->prev = nullptr;
    order->next = nullptr;
}

Quantity PriceLevel::fillFront(Quantity qty) {
    if (!head_) return 0;

    Quantity filled = std::min(qty, head_->quantity);
    head_->quantity -= filled;
    total_qty_ -= filled;

    if (head_->quantity == 0) {
        Order* old = head_;
        head_ = head_->next;
        if (head_) {
            head_->prev = nullptr;
        } else {
            tail_ = nullptr;
        }
        old->prev = nullptr;
        old->next = nullptr;
        --count_;
    }

    return filled;
}

} // namespace lob
