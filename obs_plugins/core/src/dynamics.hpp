#pragma once
#include "biquad.hpp"

/* Linked RMS compressor. One detector for all channels: the hotter channel's
 * instantaneous power drives a shared envelope. Time constants are
 * exp(-1/(fs*tau)) with tau in seconds, applied once per sample.
 * Soft knee is in dB. Ratio 1 is unity gain (no expansion). */
struct Compressor {
	double threshold_db = -20;
	double ratio = 1;
	double knee_db = 4;
	double env = 1e-8; /* power */
	double attack = 0;
	double release = 0;
	double gain = 1;
	int rate = 48000;

	void setup(int fs, double thresh, double ratio_, double attack_ms = 12, double release_ms = 120,
		   double knee = 4)
	{
		rate = fs;
		threshold_db = thresh;
		ratio = std::max(1.0, ratio_);
		knee_db = knee;
		attack = std::exp(-1.0 / (fs * attack_ms / 1000.0));
		release = std::exp(-1.0 / (fs * release_ms / 1000.0));
		env = 1e-8;
		gain = 1;
	}

	double process(const double *x, int channels)
	{
		double p = 0;
		for (int c = 0; c < channels; c++)
			p = std::max(p, x[c] * x[c]);
		double coef = p > env ? attack : release;
		env = p + (env - p) * coef;
		double level = power_to_db(env);
		double over = level - threshold_db;
		double reduction = 0;
		const double W = std::max(knee_db, 0.1);
		const double slope = 1.0 - 1.0 / ratio;
		if (ratio <= 1.001 || over <= -W * 0.5) {
			reduction = 0;
		} else if (over >= W * 0.5) {
			reduction = -(over - W * 0.5) * slope;
			/* The half-knee offset above keeps the linear region continuous
			 * with the quadratic at the knee edge. Classic:
			 * reduction = -slope * (over - W/2) for over > W/2, which meets
			 * the knee formula at the boundary. */
		} else {
			double xk = over + W * 0.5;
			reduction = -slope * (xk * xk) / (2.0 * W);
		}
		double target = db_to_lin(reduction);
		/* 5 ms gain smooth, still per sample. */
		double gs = std::exp(-1.0 / (rate * 0.005));
		gain = target + (gain - target) * gs;
		return gain;
	}
};

/* Solve a moderate ratio from the P90-P20 spread. No expansion when the
 * source is already within 1 dB of the reference spread. */
inline void solve_dynamics(double src_spread, double ref_spread, double src_p70, double control_pct,
			   double &threshold_db, double &ratio)
{
	double excess = src_spread - ref_spread - 1.0;
	if (excess < 0)
		excess = 0;
	double solved = 1.0 + std::min(2.0, excess / 6.0);
	double ctrl = clampd(control_pct, 0, 100) / 100.0;
	ratio = 1.0 + (solved - 1.0) * ctrl;
	threshold_db = clampd(src_p70 - 1.5, -32.0, -10.0);
}
