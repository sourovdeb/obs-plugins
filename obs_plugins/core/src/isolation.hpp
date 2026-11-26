#pragma once
#include "analyzer.hpp"
#include <cstring>
#include <complex>

/* Fixed-strength spectral enhancer. Not a speaker separator and not RNNoise.
 * 1024-point FFT, 512-sample hop, sqrt-Hann, 50% overlap-add. One gain curve
 * is applied to every channel so a stereo pair is not summed and cannot cancel.
 * Reported latency is N samples (1024, 21.3 ms at 48 kHz): prime starts at N
 * so the overlap-add queue is not read before the first hop is written.
 * Under the 60 ms isolation budget. DeepFilterNet weights are not bundled. */
struct vm_isolator {
	static constexpr int N = 1024;
	static constexpr int HOP = 512;
	static constexpr int BINS = N / 2 + 1;
	int channels = 1;
	int rate = 48000;
	float hist[2][N]{};
	int hist_n = 0;
	float ola[2][N]{};
	float win[N]{};
	double noise_mag[BINS]{};
	double noise_rms = 1e-4;
	bool noise_ready = false;
	int64_t hops = 0;
	int64_t samples_in = 0;
	float q[2][8192]{};
	int qh = 0, qt = 0, qc = 0;
	int prime = N;
	double dry_ref = 0; /* unused, kept for stats */
	int64_t noise_frames = 0;

	void setup(int ch, int fs)
	{
		channels = std::min(ch, 2);
		rate = fs;
		hist_n = 0;
		qh = qt = qc = 0;
		hops = 0;
		samples_in = 0;
		prime = N;
		noise_ready = false;
		noise_rms = 1e-4;
		std::memset(hist, 0, sizeof hist);
		std::memset(ola, 0, sizeof ola);
		std::memset(noise_mag, 0, sizeof noise_mag);
		for (int i = 0; i < N; i++) {
			double h = 0.5 * (1.0 - std::cos(2.0 * M_PI * i / N));
			win[i] = (float)std::sqrt(std::max(0.0, h));
		}
	}

	int latency() const { return N; }

	void enqueue(int c, float s)
	{
		q[c][qt] = s;
		if (c == channels - 1) {
			qt = (qt + 1) % 8192;
			qc++;
		}
	}

	void process_frame()
	{
		std::complex<double> spec[2][N];
		double mag[BINS];
		double frame_p = 0;
		for (int c = 0; c < channels; c++) {
			for (int i = 0; i < N; i++) {
				spec[c][i] = std::complex<double>(hist[c][i] * win[i], 0);
				frame_p += (double)hist[c][i] * hist[c][i];
			}
			fft_radix2(spec[c], N);
		}
		frame_p /= (N * channels);
		double frame_rms = std::sqrt(std::max(frame_p, 1e-20));
		for (int k = 0; k < BINS; k++) {
			double m = 0;
			for (int c = 0; c < channels; c++)
				m = std::max(m, std::abs(spec[c][k]));
			mag[k] = m;
		}
		bool pause = !noise_ready || frame_rms < noise_rms * 1.8;
		if (!noise_ready) {
			for (int k = 0; k < BINS; k++)
				noise_mag[k] = mag[k] + 1e-8;
			noise_rms = frame_rms;
			noise_ready = true;
		} else if (pause) {
			noise_rms = noise_rms * 0.85 + frame_rms * 0.15;
			for (int k = 0; k < BINS; k++)
				noise_mag[k] = noise_mag[k] * 0.75 + mag[k] * 0.25;
			noise_frames++;
		} else {
			noise_rms = noise_rms * 0.999 + std::min(frame_rms, noise_rms * 1.2) * 0.001;
			for (int k = 0; k < BINS; k++)
				if (mag[k] < noise_mag[k])
					noise_mag[k] = noise_mag[k] * 0.9 + mag[k] * 0.1;
				else
					noise_mag[k] = noise_mag[k] * 0.998 + mag[k] * 0.002;
		}
		double g[BINS];
		const double floor_g = db_to_lin(-18.0);
		for (int k = 0; k < BINS; k++) {
			double den = std::max(mag[k], 1e-12);
			double gi = 1.0 - 1.15 * noise_mag[k] / den;
			g[k] = clampd(gi, floor_g, 1.0);
		}
		/* 3-bin smooth to cut musical noise. */
		double gs[BINS];
		for (int k = 0; k < BINS; k++) {
			double s = g[k];
			int n = 1;
			if (k > 0) {
				s += g[k - 1];
				n++;
			}
			if (k + 1 < BINS) {
				s += g[k + 1];
				n++;
			}
			gs[k] = s / n;
		}
		for (int c = 0; c < channels; c++) {
			for (int k = 0; k < BINS; k++)
				spec[c][k] *= gs[k];
			/* Hermitian symmetry for a real IFFT. */
			for (int k = 1; k < N / 2; k++)
				spec[c][N - k] = std::conj(spec[c][k]);
			for (int i = 0; i < N; i++)
				spec[c][i] = std::conj(spec[c][i]);
			fft_radix2(spec[c], N);
			for (int i = 0; i < N; i++) {
				double y = std::conj(spec[c][i]).real() / N;
				ola[c][i] += (float)(y * win[i]);
			}
		}
		for (int i = 0; i < HOP; i++) {
			for (int c = 0; c < channels; c++)
				enqueue(c, ola[c][i]);
		}
		for (int c = 0; c < channels; c++) {
			std::memmove(ola[c], ola[c] + HOP, (N - HOP) * sizeof(float));
			std::memset(ola[c] + (N - HOP), 0, HOP * sizeof(float));
			std::memmove(hist[c], hist[c] + HOP, (N - HOP) * sizeof(float));
		}
		hist_n = N - HOP;
		hops++;
	}

	void process(float *const *planes, int frames)
	{
		for (int i = 0; i < frames; i++) {
			for (int c = 0; c < channels; c++)
				hist[c][hist_n] = planes[c][i];
			hist_n++;
			samples_in++;
			if (hist_n == N)
				process_frame();
			for (int c = 0; c < channels; c++) {
				if (prime > 0) {
					planes[c][i] = 0;
				} else {
					planes[c][i] = q[c][qh];
				}
			}
			if (prime > 0)
				prime--;
			else {
				qh = (qh + 1) % 8192;
				qc--;
			}
		}
	}
};
