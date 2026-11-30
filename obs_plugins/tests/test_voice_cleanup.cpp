#include "voice_cleanup.hpp"
#include <cassert>
#include <cstdio>
static double run(int rate, double hz, double amplitude, double strength)
{
    VoiceCleanup cleanup;
    cleanup.setup(rate);
    cleanup.strength = strength;
    double input_energy = 0, output_energy = 0;
    for (int i = 0; i < rate; i++) {
        double original = amplitude * std::sin(2 * M_PI * hz * i / rate);
        double x[2] = {original, original};
        cleanup.process(x, 2);
        assert(std::isfinite(x[0]) && x[0] == x[1]);
        if (strength == 0) assert(std::fabs(x[0] - original) < 1e-12);
        if (i > rate / 2) {
            input_energy += original * original;
            output_energy += x[0] * x[0];
        }
    }
    return power_to_db(output_energy / input_energy);
}
int main()
{
    for (int rate : {44100, 48000}) {
        VoiceCleanup recovery;
        recovery.setup(rate);
        for (int i = 0; i < rate; ++i) {
            double tone = 0.3 * std::sin(2 * M_PI * 8000 * i / rate);
            double samples[2] = {tone, -0.25 * tone};
            recovery.process(samples, 2);
            assert(std::fabs(samples[1] + 0.25 * samples[0]) < 1e-12);
        }
        for (int i = 0; i < rate * 2; ++i) {
            double samples[2] = {};
            recovery.process(samples, 2);
            assert(std::isfinite(samples[0]) && std::isfinite(samples[1]));
            if (i == rate * 2 - 1) assert(std::fabs(samples[0]) < 1e-12);
        }
        assert(recovery.high_gain > 0.999);
        recovery.setup(rate);
        assert(recovery.low_gain == 1 && recovery.high_gain == 1);
        assert(recovery.low_power == 0 && recovery.high_power == 0);

        for (int hz : {80, 1000, 8000}) run(rate, hz, 0.3, 0);
        double low = run(rate, 80, 0.7, 1);
        double mid = run(rate, 1000, 0.1, 1);
        double high = run(rate, 8000, 0.3, 1);
        assert(low < -1 && low > -6.1);
        assert(std::fabs(mid) < 0.2);
        assert(high < -1 && high > -5.1);
        std::printf("%d Hz: low %.2f dB; mid %.2f dB; high %.2f dB\n", rate, low, mid, high);
    }
}
