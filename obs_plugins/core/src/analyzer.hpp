#pragma once
#include "biquad.hpp"
#include "rng.hpp"
#include "vm_api.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

/* Natural-order radix-2 DIT FFT. The Hann window is applied at the natural
 * sample index, then transformed. This matches numpy.fft, not the legacy
 * bit-reversed window indexing. */
inline void fft_radix2(std::complex<double> *a, int n)
{
	int j = 0;
	for (int i = 1; i < n; i++) {
		int bit = n >> 1;
		for (; j & bit; bit >>= 1)
			j ^= bit;
		j ^= bit;
		if (i < j)
			std::swap(a[i], a[j]);
	}
	for (int len = 2; len <= n; len <<= 1) {
		double ang = -2.0 * M_PI / len;
		std::complex<double> wlen(std::cos(ang), std::sin(ang));
		for (int i = 0; i < n; i += len) {
			std::complex<double> w(1, 0);
			for (int k = 0; k < len / 2; k++) {
				auto u = a[i + k];
				auto v = a[i + k + len / 2] * w;
				a[i + k] = u + v;
				a[i + k + len / 2] = u - v;
				w *= wlen;
			}
		}
	}
}

inline constexpr double kBandsHz[VM_BANDS] = {100, 140, 200,  280,  400,	560,  800, 1120,
					       1600, 2240, 3200, 4480, 6400, 9000, 10900};

struct FrameSlot {
	float samples[2048 * 2]{};
	int channels = 1;
	double level_db = -100;
};

struct Analyzer {
	static constexpr int N = 2048;
	static constexpr int STEP = 4096;
	static constexpr int MAXF = 240;
	PyRng rng{};
	FrameSlot frames[MAXF];
	int count = 0;
	int seen = 0;
	double spectrum_db[VM_BANDS]{};
	double band_abs_db[VM_BANDS]{};
	double weight[VM_BANDS]{};
	double speech_rms70 = -40;
	double speech_spread = 0;
	int gated = 0;
	bool ok = false;

	void reset()
	{
		rng.seed(16);
		count = 0;
		seen = 0;
		gated = 0;
		ok = false;
		for (int i = 0; i < VM_BANDS; i++) {
			spectrum_db[i] = -100;
			band_abs_db[i] = -100;
			weight[i] = 0;
		}
	}

	/* block is interleaved, STEP * channels samples, already at 24 kHz.
	 * The frame is the first N samples (schema 1). */
	void push_block(const float *interleaved, int channels)
	{
		seen++;
		double energy = 0;
		int n = N * channels;
		for (int i = 0; i < n; i++)
			energy += (double)interleaved[i] * interleaved[i];
		energy /= n;
		double level = power_to_db(energy);
		FrameSlot *slot;
		if (count < MAXF) {
			slot = &frames[count++];
		} else {
			uint32_t pick = rng.below((uint32_t)seen);
			if (pick >= (uint32_t)MAXF)
				return;
			slot = &frames[pick];
		}
		slot->level_db = level;
		slot->channels = channels;
		for (int i = 0; i < n; i++)
			slot->samples[i] = interleaved[i];
	}

	static double percentile(double *sorted, int n, double fraction)
	{
		if (n <= 1)
			return sorted[0];
		double index = (n - 1) * fraction;
		int lo = (int)index;
		int hi = std::min(n - 1, lo + 1);
		return sorted[lo] + (sorted[hi] - sorted[lo]) * (index - lo);
	}

	bool finish()
	{
		ok = false;
		if (count < 4)
			return false;
		std::vector<double> levels(count);
		for (int i = 0; i < count; i++)
			levels[i] = frames[i].level_db;
		std::sort(levels.begin(), levels.end());
		double gate = percentile(levels.data(), count, 0.90) - 18.0;
		double g2 = percentile(levels.data(), count, 0.99) - 27.0;
		gate = std::max(gate, g2);
		gate = std::max(gate, -65.0);

		double edges[VM_BANDS + 1];
		edges[0] = kBandsHz[0] / std::sqrt(1.4);
		for (int i = 0; i < VM_BANDS - 1; i++)
			edges[i + 1] = std::sqrt(kBandsHz[i] * kBandsHz[i + 1]);
		edges[VM_BANDS] = 11900.0;
		const double bins_per_hz = (double)N / 24000.0;

		double hann[N];
		for (int i = 0; i < N; i++)
			hann[i] = 0.5 - 0.5 * std::cos(2.0 * M_PI * i / (N - 1));

		double band_sum[VM_BANDS]{};
		double band_abs[VM_BANDS]{};
		int used = 0;
		std::vector<double> gated_levels;
		std::vector<std::complex<double>> spec(N);
		for (int f = 0; f < count; f++) {
			if (frames[f].level_db < gate)
				continue;
			gated_levels.push_back(frames[f].level_db);
			double band_e[VM_BANDS]{};
			for (int c = 0; c < frames[f].channels; c++) {
				for (int i = 0; i < N; i++) {
					float s = frames[f].samples[i * frames[f].channels + c];
					spec[i] = std::complex<double>(s * hann[i], 0);
				}
				fft_radix2(spec.data(), N);
				for (int b = 0; b < VM_BANDS; b++) {
					int lo = (int)std::ceil(edges[b] * bins_per_hz);
					int hi = (int)std::ceil(edges[b + 1] * bins_per_hz);
					lo = std::max(lo, 1);
					hi = std::min(hi, N / 2);
					for (int k = lo; k < hi; k++) {
						double p = std::norm(spec[k]);
						band_e[b] += p;
					}
				}
			}
			double total = 0;
			for (int b = 0; b < VM_BANDS; b++)
				total += band_e[b];
			if (total < 1e-20)
				total = 1e-20;
			for (int b = 0; b < VM_BANDS; b++) {
				band_sum[b] += band_e[b] / total;
				band_abs[b] += band_e[b];
			}
			used++;
		}
		gated = used;
		if (used < 4)
			return false;
		std::sort(gated_levels.begin(), gated_levels.end());
		speech_rms70 = percentile(gated_levels.data(), (int)gated_levels.size(), 0.70);
		speech_spread = percentile(gated_levels.data(), (int)gated_levels.size(), 0.90) -
				percentile(gated_levels.data(), (int)gated_levels.size(), 0.20);
		double abs_max = -1e300;
		for (int b = 0; b < VM_BANDS; b++) {
			double v = band_sum[b] / used;
			spectrum_db[b] = 10.0 * std::log10(std::max(v, 1e-20));
			double a = band_abs[b] / used;
			band_abs_db[b] = 10.0 * std::log10(std::max(a, 1e-20));
			abs_max = std::max(abs_max, band_abs_db[b]);
		}
		for (int b = 0; b < VM_BANDS; b++) {
			double rel = band_abs_db[b] - abs_max;
			/* Unobservable bands are not boosted into a match. */
			if (rel < -45.0)
				weight[b] = 0;
			else if (kBandsHz[b] >= 8000 && rel < -28.0)
				weight[b] = 0;
			else
				weight[b] = 1.0;
			if (kBandsHz[b] >= 3000 && kBandsHz[b] <= 5000 && weight[b] > 0)
				weight[b] = 1.6;
		}
		ok = true;
		return true;
	}
};
