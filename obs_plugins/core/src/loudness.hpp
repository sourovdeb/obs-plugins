#pragma once
#include "biquad.hpp"
#include "truepeak.hpp"
#include <vector>

/* BS.1770 K-weighting. Coefficients follow the libebur128 bilinear design
 * (high shelf 1681.97 Hz, +4 dB, then high-pass 38.14 Hz). Verified against
 * FFmpeg ebur128 on 997 Hz sines at 44.1 and 48 kHz (error <= 0.01 LU).
 * Channel energy is summed, not averaged. */
struct KWeight {
	Biquad shelf, hp;
	void design(double fs)
	{
		auto shelf_c = [&](double f0, double G, double Q) {
			double K = std::tan(M_PI * f0 / fs);
			double Vh = std::pow(10.0, G / 20.0);
			double Vb = std::pow(Vh, 0.4996667741545416);
			double a0 = 1.0 + K / Q + K * K;
			shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
			shelf.b1 = 2.0 * (K * K - Vh) / a0;
			shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
			shelf.a1 = 2.0 * (K * K - 1.0) / a0;
			shelf.a2 = (1.0 - K / Q + K * K) / a0;
		};
		auto hp_c = [&](double f0, double Q) {
			double K = std::tan(M_PI * f0 / fs);
			double a0 = 1.0 + K / Q + K * K;
			hp.b0 = 1;
			hp.b1 = -2;
			hp.b2 = 1;
			hp.a1 = 2.0 * (K * K - 1.0) / a0;
			hp.a2 = (1.0 - K / Q + K * K) / a0;
		};
		shelf_c(1681.974450955533, 3.999843853973347, 0.7071752369554196);
		hp_c(38.13547087602444, 0.5003270373238773);
		shelf.reset();
		hp.reset();
	}
	double process(double x) { return hp.process(shelf.process(x)); }
	void reset()
	{
		shelf.reset();
		hp.reset();
	}
};

inline double lufs_from_energy(double mean_square)
{
	if (mean_square <= 1e-20)
		return -70.0;
	return -0.691 + 10.0 * std::log10(mean_square);
}

/* Gated integrated loudness over a list of block energies (already channel-summed
 * mean squares). Block length is the caller's responsibility (400 ms). */
inline double integrated_from_blocks(const double *z, int n, int *used = nullptr)
{
	if (n <= 0) {
		if (used)
			*used = 0;
		return -70;
	}
	const double abs_thr = std::pow(10.0, (-70.0 + 0.691) / 10.0);
	double sum = 0;
	int c = 0;
	for (int i = 0; i < n; i++)
		if (z[i] >= abs_thr) {
			sum += z[i];
			c++;
		}
	if (c == 0) {
		if (used)
			*used = 0;
		return -70;
	}
	double ungated = lufs_from_energy(sum / c);
	const double rel_thr = std::pow(10.0, (ungated - 10.0 + 0.691) / 10.0);
	sum = 0;
	c = 0;
	for (int i = 0; i < n; i++)
		if (z[i] >= rel_thr) {
			sum += z[i];
			c++;
		}
	if (used)
		*used = c;
	if (c == 0)
		return ungated;
	return lufs_from_energy(sum / c);
}

struct LoudnessMeter {
	int channels = 1;
	int rate = 48000;
	int block = 19200;
	int hop = 4800;
	int in_block = 0;
	KWeight kw[2];
	double acc = 0; /* sum of channel mean-square contributions * block, running */
	double partial[2]{};
	std::vector<double> blocks;
	double max_sample = 0;
	int64_t samples = 0;

	/* Live rings: 3 s short-term running sum of squares per channel, and a
	 * fixed history of block energies for a rolling gated estimate. */
	int st_len = 0;
	std::vector<double> st_ring[2];
	int st_pos = 0;
	int st_fill = 0;
	double st_sum[2]{};
	double rolling[256]{};
	int rolling_n = 0;
	int rolling_i = 0;
	double learn_z[160]{};
	int learn_n = 0;

	void setup(int ch, int fs)
	{
		channels = ch;
		rate = fs;
		block = std::max(1, (int)std::llround(0.4 * fs));
		hop = std::max(1, (int)std::llround(0.1 * fs));
		for (int c = 0; c < ch; c++)
			kw[c].design(fs);
		blocks.clear();
		st_len = std::max(block, (int)std::llround(3.0 * fs));
		for (int c = 0; c < ch; c++)
			st_ring[c].assign(st_len, 0);
		reset_live();
	}

	void reset_live()
	{
		for (int c = 0; c < channels; c++)
			kw[c].reset();
		in_block = 0;
		acc = 0;
		partial[0] = partial[1] = 0;
		max_sample = 0;
		samples = 0;
		st_sum[0] = st_sum[1] = 0;
		st_pos = 0;
		st_fill = 0;
		rolling_n = 0;
		rolling_i = 0;
		learn_n = 0;
	}

	void push(const double *x)
	{
		double energy = 0;
		for (int c = 0; c < channels; c++) {
			max_sample = std::max(max_sample, std::fabs(x[c]));
			double y = kw[c].process(x[c]);
			partial[c] += y * y;
			energy += y * y;
			double &slot = st_ring[c][st_pos];
			if (st_fill == st_len)
				st_sum[c] -= slot;
			slot = y * y;
			st_sum[c] += slot;
		}
		st_pos++;
		if (st_pos == st_len)
			st_pos = 0;
		if (st_fill < st_len)
			st_fill++;
		in_block++;
		samples++;
		if (in_block == block) {
			double z = 0;
			for (int c = 0; c < channels; c++) {
				z += partial[c] / block;
				partial[c] = 0;
			}
			rolling[rolling_i % 256] = z;
			rolling_i++;
			if (rolling_n < 256)
				rolling_n++;
			if (learn_n < 160)
				learn_z[learn_n++] = z;
			in_block = 0;
			/* Non-overlapping 400 ms blocks. The offline path uses
			 * measure_integrated(), which hops by 100 ms. Live feedback
			 * uses the exact 3 s short-term ring plus this rolling gate. */
		}
	}

	double short_term_lufs() const
	{
		if (st_fill < hop)
			return -70;
		double z = 0;
		for (int c = 0; c < channels; c++)
			z += st_sum[c] / st_fill;
		return lufs_from_energy(z);
	}

	double rolling_lufs() const
	{
		if (rolling_n <= 0)
			return -70;
		double tmp[256];
		for (int i = 0; i < rolling_n; i++)
			tmp[i] = rolling[(rolling_i - rolling_n + i + 256 * 8) % 256];
		return integrated_from_blocks(tmp, rolling_n);
	}

	double learn_lufs() const
	{
		if (learn_n < 3)
			return -70;
		return integrated_from_blocks(learn_z, learn_n);
	}

	double integrated_lufs() const { return rolling_lufs(); }
};

/* Exact 400 ms / 100 ms hop meter over an already-buffered stream. */
inline double measure_integrated(const double *interleaved_or_planar_unused, const float *const *planes,
				 int channels, int frames, int rate, double *true_peak_db, double *sample_peak_db)
{
	KWeight kw[2];
	for (int c = 0; c < channels; c++)
		kw[c].design(rate);
	TruePeakMeter tp;
	tp.reset(channels);
	const int block = std::max(1, (int)std::llround(0.4 * rate));
	const int hop = std::max(1, (int)std::llround(0.1 * rate));
	std::vector<double> kwbuf[2];
	kwbuf[0].resize(frames);
	if (channels > 1)
		kwbuf[1].resize(frames);
	double sp = 0;
	for (int i = 0; i < frames; i++) {
		double x[2] = {planes[0][i], channels > 1 ? planes[1][i] : 0};
		sp = std::max(sp, std::fabs(x[0]));
		if (channels > 1)
			sp = std::max(sp, std::fabs(x[1]));
		for (int c = 0; c < channels; c++)
			kwbuf[c][i] = kw[c].process(x[c]);
		tp.push(x);
	}
	std::vector<double> blocks;
	if (frames >= block) {
		for (int start = 0; start + block <= frames; start += hop) {
			double z = 0;
			for (int c = 0; c < channels; c++) {
				double s = 0;
				const double *p = kwbuf[c].data() + start;
				for (int n = 0; n < block; n++)
					s += p[n] * p[n];
				z += s / block;
			}
			blocks.push_back(z);
		}
	}
	if (true_peak_db)
		*true_peak_db = tp.db();
	if (sample_peak_db)
		*sample_peak_db = lin_to_db(sp);
	(void)interleaved_or_planar_unused;
	if (blocks.empty())
		return -70;
	return integrated_from_blocks(blocks.data(), (int)blocks.size());
}
