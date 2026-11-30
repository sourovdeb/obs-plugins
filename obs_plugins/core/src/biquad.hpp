#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#ifndef M_PI
#define M_PI 3.141592653589793238462643383279502884
#endif

struct Biquad {
	double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
	double z1 = 0, z2 = 0;
	void reset() { z1 = z2 = 0; }
	inline double process(double x)
	{
		double y = b0 * x + z1;
		z1 = b1 * x - a1 * y + z2;
		z2 = b2 * x - a2 * y;
		return y;
	}
	void copy_coeffs_from(const Biquad &o)
	{
		b0 = o.b0;
		b1 = o.b1;
		b2 = o.b2;
		a1 = o.a1;
		a2 = o.a2;
	}
};

inline void design_hpf(Biquad &b, double fs, double f0)
{
	const double q = 0.7071067811865476;
	const double w0 = 2.0 * M_PI * f0 / fs;
	const double cw = std::cos(w0);
	const double alpha = std::sin(w0) / (2.0 * q);
	const double a0 = 1.0 + alpha;
	b.b0 = ((1.0 + cw) * 0.5) / a0;
	b.b1 = -(1.0 + cw) / a0;
	b.b2 = b.b0;
	b.a1 = (-2.0 * cw) / a0;
	b.a2 = (1.0 - alpha) / a0;
}

inline void design_peaking(Biquad &b, double fs, double f0, double q, double gain_db)
{
	const double A = std::pow(10.0, gain_db / 40.0);
	const double w0 = 2.0 * M_PI * f0 / fs;
	const double cw = std::cos(w0);
	const double alpha = std::sin(w0) / (2.0 * q);
	const double a0 = 1.0 + alpha / A;
	b.b0 = (1.0 + alpha * A) / a0;
	b.b1 = (-2.0 * cw) / a0;
	b.b2 = (1.0 - alpha * A) / a0;
	b.a1 = (-2.0 * cw) / a0;
	b.a2 = (1.0 - alpha / A) / a0;
}

inline void design_bandpass(Biquad &b, double fs, double f0, double q)
{
	/* RBJ band-pass, peak gain 0 dB. Used as a detector, not a tone control. */
	const double w0 = 2.0 * M_PI * f0 / fs;
	const double alpha = std::sin(w0) / (2.0 * std::max(q, 0.05));
	const double a0 = 1.0 + alpha;
	b.b0 = alpha / a0;
	b.b1 = 0;
	b.b2 = -alpha / a0;
	b.a1 = (-2.0 * std::cos(w0)) / a0;
	b.a2 = (1.0 - alpha) / a0;
}

inline void design_highshelf(Biquad &b, double fs, double f0, double q, double gain_db)
{
	const double A = std::pow(10.0, gain_db / 40.0);
	const double w0 = 2.0 * M_PI * f0 / fs;
	const double cw = std::cos(w0);
	const double alpha = std::sin(w0) / (2.0 * q);
	const double sq = 2.0 * std::sqrt(A) * alpha;
	const double a0 = (A + 1.0) - (A - 1.0) * cw + sq;
	b.b0 = A * ((A + 1.0) + (A - 1.0) * cw + sq) / a0;
	b.b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw) / a0;
	b.b2 = A * ((A + 1.0) + (A - 1.0) * cw - sq) / a0;
	b.a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cw) / a0;
	b.a2 = ((A + 1.0) - (A - 1.0) * cw - sq) / a0;
}

inline double biquad_mag_db(const Biquad &b, double fs, double freq)
{
	const double w = 2.0 * M_PI * freq / fs;
	const double cw = std::cos(w), sw = std::sin(w);
	const double c2 = std::cos(2.0 * w), s2 = std::sin(2.0 * w);
	const double nr = b.b0 + b.b1 * cw + b.b2 * c2;
	const double ni = -b.b1 * sw - b.b2 * s2;
	const double dr = 1.0 + b.a1 * cw + b.a2 * c2;
	const double di = -b.a1 * sw - b.a2 * s2;
	const double mag = std::sqrt((nr * nr + ni * ni) / std::max(1e-30, dr * dr + di * di));
	return 20.0 * std::log10(std::max(mag, 1e-20));
}

inline double db_to_lin(double db) { return std::pow(10.0, db / 20.0); }
inline double lin_to_db(double x) { return 20.0 * std::log10(std::max(std::fabs(x), 1e-20)); }
inline double power_to_db(double p) { return 10.0 * std::log10(std::max(p, 1e-30)); }
inline double clampd(double v, double lo, double hi) { return std::max(lo, std::min(hi, v)); }
