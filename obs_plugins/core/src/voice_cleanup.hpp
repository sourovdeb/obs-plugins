#pragma once
#include "biquad.hpp"

// Complementary splits reconstruct the input at unity gain.
// Linked detectors preserve stereo balance. No allocations or lookahead.
struct VoiceCleanup {
    double low_state[2]{}, upper_state[2]{};
    double low_power = 0, mid_power = 0, high_power = 0;
    double low_gain = 1, high_gain = 1;
    double low_alpha = 0, upper_alpha = 0, detector_alpha = 0;
    double attack = 0, release = 0;
    double strength = 1;

    void setup(int rate)
    {
        *this = VoiceCleanup{};
        low_alpha = 1 - std::exp(-2 * M_PI * 180 / rate);
        upper_alpha = 1 - std::exp(-2 * M_PI * 4500 / rate);
        detector_alpha = 1 - std::exp(-1.0 / (rate * 0.008));
        attack = 1 - std::exp(-1.0 / (rate * 0.003));
        release = 1 - std::exp(-1.0 / (rate * 0.100));
    }

    void process(double *samples, int channels)
    {
        double low[2]{}, mid[2]{}, high[2]{};
        double lp = 0, mp = 0, hp = 0;
        for (int c = 0; c < channels; c++) {
            low_state[c] += low_alpha * (samples[c] - low_state[c]);
            upper_state[c] += upper_alpha * (samples[c] - upper_state[c]);
            low[c] = low_state[c];
            high[c] = samples[c] - upper_state[c];
            mid[c] = upper_state[c] - low_state[c];
            lp = std::max(lp, low[c] * low[c]);
            mp = std::max(mp, mid[c] * mid[c]);
            hp = std::max(hp, high[c] * high[c]);
        }
        low_power += detector_alpha * (lp - low_power);
        mid_power += detector_alpha * (mp - mid_power);
        high_power += detector_alpha * (hp - high_power);

        // Require both absolute energy and spectral dominance.
        // Floors prevent silence or weak hiss from driving the detector.
        double low_excess = std::max(0.0, std::min(
            power_to_db(low_power) + 24, power_to_db(low_power / (mid_power + 1e-12)) - 6));
        double high_excess = std::max(0.0, std::min(
            power_to_db(high_power) + 38, power_to_db(high_power / (mid_power + 1e-12)) + 6));
        double low_target = db_to_lin(-std::min(6.0, 0.6 * low_excess) * strength);
        double high_target = db_to_lin(-std::min(5.0, 0.65 * high_excess) * strength);
        low_gain += (low_target < low_gain ? attack : release) * (low_target - low_gain);
        high_gain += (high_target < high_gain ? attack : release) * (high_target - high_gain);
        for (int c = 0; c < channels; c++)
            samples[c] = low[c] * low_gain + mid[c] + high[c] * high_gain;
    }
};
