#pragma once

#include <cstdint>
#include <limits>

namespace lob {

using Price    = int64_t;   // price in ticks (integer cents, no float issues)
using Quantity = int64_t;
using OrderId  = uint64_t;
using Timestamp = uint64_t; // nanoseconds since epoch

enum class Side : uint8_t { BID = 0, ASK = 1 };

inline Side opposite(Side s) {
    return s == Side::BID ? Side::ASK : Side::BID;
}

enum class OrderType : uint8_t {
    LIMIT = 0,
    MARKET = 1,
    CANCEL = 2,
    MODIFY = 3
};

constexpr Price INVALID_PRICE = std::numeric_limits<Price>::min();
constexpr Quantity INVALID_QTY = -1;
constexpr OrderId INVALID_ORDER_ID = 0;

} // namespace lob
