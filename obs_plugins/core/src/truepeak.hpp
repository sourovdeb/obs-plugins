#pragma once
#include "biquad.hpp"
#include <array>
#include <cstring>

/* 4x windowed-sinc interpolator, same construction as libebur128 (49-tap Hann).
 * FFmpeg ebur128 true peak resamples to 192 kHz with swresample and reads
 * hotter than this filter on fs/4 sines (~0.5 dB) and on noise once gain is
 * moving (~1 dB). The limiter therefore aims the detector at -3.2 dBTP so the
 * independent FFmpeg meter stays at or under the -2.0 dBTP engineering ceiling
 * on the regression set. -2.3 was measured and was not enough. This is not a
 * proof for arbitrary input.
 */
inline constexpr int kTpTaps = 49;
inline constexpr int kTpFactor = 4;
inline constexpr double kEngineeringCeilingDb = -2.0;
inline constexpr double kDetectorCeilingDb = -3.2;

struct TruePeakDesign {
	int len[kTpFactor]{};
	double branch[kTpFactor][13]{};
	int group_delay = 6; /* input samples */
	int hist_len = 13;
	TruePeakDesign()
	{
		double h[kTpTaps];
		for (int j = 0; j < kTpTaps; j++) {
			double m = j - (kTpTaps - 1) / 2.0;
			double c = std::fabs(m) < 1e-12 ? 1.0
							: std::sin(m * M_PI / kTpFactor) / (m * M_PI / kTpFactor);
			c *= 0.5 * (1.0 - std::cos(2.0 * M_PI * j / (kTpTaps - 1)));
			h[j] = c;
		}
		for (int p = 0; p < kTpFactor; p++) {
			int n = 0;
			for (int j = p; j < kTpTaps; j += kTpFactor)
				branch[p][n++] = h[j];
			len[p] = n;
		}
		group_delay = (int)std::llround(((kTpTaps - 1) / 2.0) / kTpFactor);
		hist_len = len[0];
	}
};

inline const TruePeakDesign &tp_design()
{
	static TruePeakDesign d;
	return d;
}

struct TruePeakMeter {
	int channels = 1;
	double hist[2][16]{};
	double max_abs = 0;
	void reset(int ch)
	{
		channels = ch;
		std::memset(hist, 0, sizeof hist);
		max_abs = 0;
	}
	/* Push one sample per channel. Returns the 4 interpolated magnitudes' max
	 * aligned to about (now - group_delay). */
	double push(const double *x)
	{
		const auto &d = tp_design();
		double peak = 0;
		for (int c = 0; c < channels; c++) {
			double *h = hist[c];
			for (int k = d.hist_len - 1; k > 0; --k)
				h[k] = h[k - 1];
			h[0] = x[c];
			for (int p = 0; p < kTpFactor; p++) {
				double acc = 0;
				const int n = d.len[p];
				const double *b = d.branch[p];
				for (int k = 0; k < n; k++)
					acc += b[k] * h[k];
				peak = std::max(peak, std::fabs(acc));
			}
		}
		max_abs = std::max(max_abs, peak);
		return peak;
	}
	double db() const { return lin_to_db(max_abs); }
};

struct Limiter {
	int channels = 1;
	int rate = 48000;
	int lookahead = 384;
	int gd = 6;
	double ceiling = 0;
	double release = 0;
	double gain = 1;
	double hist[2][16]{};
	static constexpr int kCap = 2048;
	float delay[2][kCap]{};
	int dpos = 0;
	int64_t n = 0;
	struct Item {
		int64_t idx;
		double g;
	};
	Item mq[kCap]{};
	int mh = 0, mt = 0;
	double gr_sum = 0;
	double gr_samples = 0;
	double gr_min = 0; /* most negative gain, dB */
	int64_t gr_hist_n = 0;
	double gr_hist[4096]{};
	int gr_hist_i = 0;

	void setup(int ch, int fs, double ceiling_db = kDetectorCeilingDb, double lookahead_ms = 8.0,
		   double release_ms = 60.0)
	{
		channels = ch;
		rate = fs;
		gd = tp_design().group_delay;
		lookahead = std::max(gd + 4, (int)std::llround(fs * lookahead_ms / 1000.0));
		if (lookahead >= kCap - 2)
			lookahead = kCap - 2;
		ceiling = db_to_lin(ceiling_db);
		release = std::exp(-1.0 / (fs * release_ms / 1000.0));
		gain = 1;
		std::memset(hist, 0, sizeof hist);
		std::memset(delay, 0, sizeof delay);
		dpos = 0;
		n = 0;
		mh = mt = 0;
		gr_sum = 0;
		gr_samples = 0;
		gr_min = 0;
		gr_hist_n = 0;
		gr_hist_i = 0;
	}

	int latency() const { return lookahead; }

	bool mq_empty() const { return mh == mt; }
	Item &mq_front() { return mq[mh]; }
	Item &mq_back() { return mq[(mt + kCap - 1) % kCap]; }
	void mq_pop_front() { mh = (mh + 1) % kCap; }
	void mq_pop_back() { mt = (mt + kCap - 1) % kCap; }
	void mq_push(Item it)
	{
		mq[mt] = it;
		mt = (mt + 1) % kCap;
	}

	double detect(const double *x)
	{
		const auto &d = tp_design();
		double peak = 0;
		for (int c = 0; c < channels; c++) {
			double *h = hist[c];
			for (int k = d.hist_len - 1; k > 0; --k)
				h[k] = h[k - 1];
			h[0] = x[c];
			peak = std::max(peak, std::fabs(h[std::min(gd, d.hist_len - 1)]));
			for (int p = 0; p < kTpFactor; p++) {
				double acc = 0;
				for (int k = 0; k < d.len[p]; k++)
					acc += d.branch[p][k] * h[k];
				peak = std::max(peak, std::fabs(acc));
			}
		}
		return peak;
	}

	/* One sample in, one delayed sample out. */
	void process_sample(const double *in, double *out)
	{
		double tp = detect(in);
		double req = tp > ceiling ? ceiling / std::max(tp, 1e-12) : 1.0;
		int64_t idx = n - gd;
		if (idx >= 0) {
			while (!mq_empty() && mq_back().g >= req)
				mq_pop_back();
			mq_push(Item{idx, req});
		}
		int64_t t_out = n - lookahead;
		while (!mq_empty() && mq_front().idx < t_out)
			mq_pop_front();
		double gmin = mq_empty() ? 1.0 : mq_front().g;
		if (gmin < gain)
			gain = gmin;
		else
			gain = gmin + (gain - gmin) * release;

		for (int c = 0; c < channels; c++) {
			float delayed = delay[c][dpos];
			delay[c][dpos] = (float)in[c];
			out[c] = (double)delayed * gain;
		}
		dpos++;
		if (dpos == lookahead)
			dpos = 0;
		double gr = 20.0 * std::log10(std::max(gain, 1e-12));
		gr_sum += gr;
		gr_samples += 1;
		gr_min = std::min(gr_min, gr);
		if (t_out >= 0) {
			gr_hist[gr_hist_i++ % 4096] = gr;
			gr_hist_n++;
		}
		n++;
	}

	double reduction_db() const { return 20.0 * std::log10(std::max(gain, 1e-12)); }
};
