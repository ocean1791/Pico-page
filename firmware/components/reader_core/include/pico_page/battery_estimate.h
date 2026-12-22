#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace pico_page {

/** Fork: steadier battery percentage from the PMU voltage samples.
 *  The PMU maps one voltage sample about every 30 s through a table and latches the lowest value while
 *  discharging, so a sample taken during a panel refresh or Wi-Fi burst drops the level for good.
 *  This keeps only samples taken while the device was at rest, uses their median, and moves the shown
 *  level by at most one point per step: down while discharging, up while charging. */
class BatteryEstimate {
public:
    struct Sample {
        int millivolts = 0;
        bool pmu_valid = false;
        int pmu_percent = 0;
        bool charging = false;
        bool full = false;
        /** No panel refresh, radio or USB load in the last few seconds. */
        bool rested = false;
        std::int64_t now_ms = 0;
    };

    static constexpr std::int64_t kStepMs = 60'000;
    static constexpr std::int64_t kLowStepMs = 20'000;
    static constexpr int kChargingOffsetMv = 120;

    /** Open-circuit voltage to percent, the PMU's own table (permille points), linear in between. */
    static int percent_for_millivolts(int millivolts) {
        static constexpr std::array<std::array<int, 2>, 13> table{{{4200, 1000}, {4100, 960}, {4000, 900}, {3900, 780},
            {3800, 620}, {3700, 450}, {3650, 330}, {3600, 200}, {3550, 110}, {3450, 70}, {3300, 50}, {3150, 20}, {3050, 0}}};
        if (millivolts >= table.front()[0]) return 100;
        if (millivolts <= table.back()[0]) return 0;
        for (std::size_t i = 1; i < table.size(); ++i) {
            if (millivolts < table[i][0]) continue;
            const int high_mv = table[i - 1][0], high = table[i - 1][1], low_mv = table[i][0], low = table[i][1];
            const int permille = low + (high - low) * (millivolts - low_mv) / (high_mv - low_mv);
            return (permille + 5) / 10;
        }
        return 0;
    }

    std::optional<int> update(const Sample& sample) {
        const bool usable_voltage = sample.millivolts >= 2700 && sample.millivolts <= 4400;
        if (!usable_voltage) {
            if (shown_ < 0 && sample.pmu_valid) shown_ = std::clamp(sample.pmu_percent, 0, 100);
            return shown_ < 0 ? std::nullopt : std::optional<int>(shown_);
        }
        const bool fresh = sample.millivolts != last_mv_ || sample.now_ms - last_sample_ms_ >= 30'000;
        if (sample.charging != was_charging_ || sample.full != was_full_) { count_ = 0; next_ = 0; }
        was_charging_ = sample.charging; was_full_ = sample.full;
        if (!fresh) return shown_ < 0 ? std::nullopt : std::optional<int>(shown_);
        last_mv_ = sample.millivolts;
        last_sample_ms_ = sample.now_ms;
        if (shown_ < 0) {
            shown_ = sample.pmu_valid ? std::clamp(sample.pmu_percent, 0, 100) : percent_for_millivolts(sample.millivolts);
            last_step_ms_ = sample.now_ms;
        }
        if (sample.full) {
            shown_ = 100;
            return shown_;
        }
        if (!sample.rested) return shown_;
        samples_[next_] = sample.millivolts;
        next_ = (next_ + 1) % samples_.size();
        count_ = std::min<std::size_t>(count_ + 1, samples_.size());
        auto sorted = samples_;
        std::sort(sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t>(count_));
        const int median_mv = sorted[count_ / 2];
        const int target = sample.charging ? std::min(99, percent_for_millivolts(median_mv - kChargingOffsetMv))
                                           : percent_for_millivolts(median_mv);
        if (!calibrated_ && !sample.charging && count_ >= 3) {
            // One correction after start: the PMU's latched value may come from a sample taken under load.
            calibrated_ = true;
            if (std::abs(target - shown_) >= 3) { shown_ = target; last_step_ms_ = sample.now_ms; return shown_; }
        }
        const auto step_ms = shown_ <= 10 ? kLowStepMs : kStepMs;
        if (sample.now_ms - last_step_ms_ < step_ms) return shown_;
        if (sample.charging ? target > shown_ : target < shown_) {
            shown_ += sample.charging ? 1 : -1;
            last_step_ms_ = sample.now_ms;
        }
        return shown_;
    }

private:
    std::array<int, 5> samples_{};
    std::size_t count_ = 0, next_ = 0;
    int last_mv_ = -1;
    int shown_ = -1;
    std::int64_t last_sample_ms_ = 0, last_step_ms_ = 0;
    bool was_charging_ = false, was_full_ = false, calibrated_ = false;
};

}  // namespace pico_page
