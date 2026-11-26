#pragma once
#include "biquad.hpp"
#include <vector>

/* Polyphase-ish windowed-sinc resampler. Decimation by 2 (48 kHz -> 24 kHz)
 * uses a halfband-style lowpass. Any other ratio uses a fractional sinc with
 * a 32-sample radius. State is kept across chunks, including a short tail
 * flushed with zeros. */
struct Resampler {
	double in_rate = 48000;
	double out_rate = 24000;
	int radius = 32;
	std::vector<float> hist;
	int hist_fill = 0;
	double pos = 0; /* next output position in input-sample units, relative to hist[0] being the oldest */
	int consumed = 0;

	void setup(double fs_in, double fs_out)
	{
		in_rate = fs_in;
		out_rate = fs_out;
		radius = 32;
		hist.assign(radius * 4 + 8, 0);
		hist_fill = radius;
		pos = radius; /* first outputs align to the first real sample once it reaches the centre */
		consumed = 0;
	}

	static double sinc_kernel(double x)
	{
		if (std::fabs(x) < 1e-8)
			return 1;
		double y = M_PI * x;
		return std::sin(y) / y;
	}

	/* Push input and emit as many output samples as the history supports.
	 * Returns the number written to dst (capacity cap). */
	int push(const float *src, int n, float *dst, int cap)
	{
		int written = 0;
		int i = 0;
		const double step = in_rate / out_rate;
		while (i < n || (src == nullptr && i == 0)) {
			if (src) {
				if (hist_fill >= (int)hist.size()) {
					/* drop oldest half, adjust pos */
					int drop = hist_fill / 2;
					std::move(hist.begin() + drop, hist.begin() + hist_fill, hist.begin());
					hist_fill -= drop;
					pos -= drop;
				}
				hist[hist_fill++] = src[i++];
			}
			while (written < cap && pos + radius < hist_fill) {
				int centre = (int)std::floor(pos);
				double frac = pos - centre;
				double acc = 0, wsum = 0;
				/* Cutoff just under the lower Nyquist, in input samples. */
				double nyquist_out = out_rate * 0.5;
				double cutoff_cycles = (nyquist_out * 0.92) / in_rate; /* cycles per input sample */
				for (int k = -radius + 1; k <= radius; k++) {
					int idx = centre + k;
					if (idx < 0 || idx >= hist_fill)
						continue;
					double x = k - frac;
					double w = sinc_kernel(2.0 * cutoff_cycles * x) * (2.0 * cutoff_cycles);
					double hann = 0.5 * (1.0 - std::cos(2.0 * M_PI * (k + radius) / (2.0 * radius)));
					w *= hann;
					acc += w * hist[idx];
					wsum += w;
				}
				dst[written++] = (float)(wsum != 0 ? acc / wsum : 0);
				pos += step;
			}
			if (!src)
				break;
		}
		return written;
	}

	int flush(float *dst, int cap)
	{
		/* Feed radius*2 zeros so the last real samples reach the kernel centre. */
		std::vector<float> z(radius * 2, 0);
		return push(z.data(), (int)z.size(), dst, cap);
	}
};
