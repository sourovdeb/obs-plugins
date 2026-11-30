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
