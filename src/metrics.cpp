#include "lob/metrics.h"
#include <cmath>
#include <numeric>

namespace lob {

Metrics::Metrics(size_t vol_window, size_t ofi_window)
    : vol_window_(vol_window), ofi_window_(ofi_window) {}

void Metrics::onBookUpdate(const OrderBook& book, Timestamp /*ts*/) {
    Price bb = book.bestBid();
    Price ba = book.bestAsk();

    if (bb == INVALID_PRICE || ba == INVALID_PRICE) return;

    Quantity bq = book.bestBidQty();
    Quantity aq = book.bestAskQty();

    // microprice = (aq * bb + bq * ba) / (bq + aq)
    if (bq + aq > 0) {
        microprice_ = (static_cast<double>(aq) * bb + static_cast<double>(bq) * ba)
                     / static_cast<double>(bq + aq);
    }

    // QI = (bq - aq) / (bq + aq)
    if (bq + aq > 0) {
        queue_imb_ = static_cast<double>(bq - aq) / static_cast<double>(bq + aq);
    }

    double mid = static_cast<double>(bb + ba) / 2.0;
    updateVolatility(mid);
}

void Metrics::onTrade(const Trade& trade) {
    int64_t signed_vol = (trade.aggressor_side == Side::BID)
                          ? trade.quantity
                          : -trade.quantity;

    ofi_history_.push_back(signed_vol);
    ofi_ += signed_vol;

    while (ofi_history_.size() > ofi_window_) {
        ofi_ -= ofi_history_.front();
        ofi_history_.pop_front();
    }

    sum_pv_ += static_cast<double>(trade.price) * static_cast<double>(trade.quantity);
    total_volume_ += trade.quantity;
    ++trade_count_;
}

double Metrics::vwap() const {
    if (total_volume_ == 0) return 0.0;
    return sum_pv_ / static_cast<double>(total_volume_);
}

void Metrics::updateVolatility(double mid) {
    mid_prices_.push_back(mid);

    if (mid_prices_.size() > vol_window_ + 1) {
        mid_prices_.pop_front();
    }

    if (mid_prices_.size() < 3) {
        realized_vol_ = 0.0;
        return;
    }

    size_t n = mid_prices_.size() - 1;
    double sum = 0.0, sum_sq = 0.0;

    for (size_t i = 1; i <= n; ++i) {
        if (mid_prices_[i - 1] <= 0.0 || mid_prices_[i] <= 0.0) continue;
        double r = std::log(mid_prices_[i] / mid_prices_[i - 1]);
        sum    += r;
        sum_sq += r * r;
    }

    double mean = sum / static_cast<double>(n);
    double var  = (sum_sq / static_cast<double>(n)) - (mean * mean);

    // annualise: ~6.5h trading day, ~23400 seconds
    constexpr double TICKS_PER_YEAR = 252.0 * 23400.0;
    realized_vol_ = std::sqrt(std::max(0.0, var) * TICKS_PER_YEAR);
}

} // namespace lob
