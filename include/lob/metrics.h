#pragma once

#include "lob/types.h"
#include "lob/order_book.h"
#include <cmath>
#include <deque>

namespace lob {

/// Streaming microstructure metrics computed incrementally.
/// All metrics are O(1) per update.
class Metrics {
public:
    explicit Metrics(size_t vol_window = 100, size_t ofi_window = 50);

    void onBookUpdate(const OrderBook& book, Timestamp ts);
    void onTrade(const Trade& trade);

    double  microprice()         const { return microprice_; }
    double  realizedVolatility() const { return realized_vol_; }
    int64_t orderFlowImbalance() const { return ofi_; }
    double  queueImbalance()     const { return queue_imb_; }
    double  vwap()               const;
    Quantity totalVolume()       const { return total_volume_; }
    size_t   tradeCount()        const { return trade_count_; }

private:
    double microprice_ = 0.0;

    size_t vol_window_;
    std::deque<double> mid_prices_;
    double realized_vol_ = 0.0;
    void updateVolatility(double mid);

    size_t ofi_window_;
    std::deque<int64_t> ofi_history_;
    int64_t ofi_ = 0;

    double queue_imb_ = 0.0;

    double   sum_pv_       = 0.0;
    Quantity total_volume_  = 0;
    size_t   trade_count_   = 0;
};

} // namespace lob
