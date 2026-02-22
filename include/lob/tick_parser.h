#pragma once

#include "lob/types.h"
#include <string>
#include <vector>
#include <functional>

namespace lob {

struct TickEvent {
    Timestamp timestamp;
    OrderType type;
    OrderId   id;
    Side      side;
    Price     price;
    Quantity  quantity;
};

/// CSV tick data parser. Supports LOBSTER-style and generic formats.
class TickParser {
public:
    using EventCallback = std::function<void(const TickEvent&)>;

    size_t parseFile(const std::string& filepath, EventCallback cb) const;
    bool   parseLine(const std::string& line, TickEvent& out) const;

    void setPriceMultiplier(double mult) { price_mult_ = mult; }
    void setColumnLayout(std::vector<int> layout) { columns_ = std::move(layout); }

private:
    double price_mult_ = 100.0;
    std::vector<int> columns_ = {0, 1, 2, 3, 4, 5};
};

} // namespace lob
