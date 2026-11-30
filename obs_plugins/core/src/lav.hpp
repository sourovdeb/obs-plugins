#pragma once
#include "biquad.hpp"

/* Lav guard for a close microphone.
 *
 * Caller order, after the 70 Hz high-pass and before the compressor:
 *   plosive duck → EQ cascade → de-ess → downward expander
 * then the existing compressor, makeup, and true-peak limiter.
 *
 * control (0..1) scales the plosive duck and the expander.
 * presence (0..1) scales the de-esser.
 * 0 is unity for that stage. Makeup and the ceiling are not in this file.
 *
 * A cloth-rustle detector was rejected: fricatives trip it.
 * This is not RNNoise, not speaker separation, and not a Dolby decoder.
 * Dolby on Android is the functional reference only: level the voice,
 * take the edge off plosives and sibilance, and drop the noise between words.
 */

struct LavEnvelope {
	double env = 1e-12;
	double atk = 0;
	double rel = 0;
	void setup(int fs, double attack_ms, double release_ms)
	{
		atk = std::exp(-1.0 / (fs * std::max(attack_ms, 0.05) / 1000.0));
		rel = std::exp(-1.0 / (fs * std::max(release_ms, 0.05) / 1000.0));
		env = 1e-12;
	}
	double push(double sample)
	{
		double p = sample * sample;
		double c = p > env ? atk : rel;
		env = p + (env - p) * c;
		if (env < 1e-12)
			env = 1e-12;
		return env;
	}
	void reset() { env = 1e-12; }
};

struct LavGuard {
	int rate = 48000;
	int channels = 1;
	Biquad low_bp[2];
	Biquad ess_bp[2];
	Biquad ess_cut[2];
	LavEnvelope low_fast, low_slow, full_env;
	LavEnvelope ess_fast, ess_slow;
	LavEnvelope exp_env;
	double duck = 1;
	double duck_atk = 0;
	double duck_rel = 0;
	double ess_db = 0;
	double ess_atk = 0;
	double ess_rel = 0;
	double exp_gain = 1;
	double exp_open = 0;
	double exp_close = 0;
	int hold = 0;
	int hang = 0;
	int hang_samples = 0;
	double strength = 0;

	void setup(int fs, int ch)
	{
		rate = fs > 0 ? fs : 48000;
		channels = ch == 2 ? 2 : 1;
		for (int c = 0; c < channels; c++) {
			design_bandpass(low_bp[c], rate, 110.0, 1.2);
			low_bp[c].reset();
			design_bandpass(ess_bp[c], rate, 6800.0, 2.2);
			ess_bp[c].reset();
			design_peaking(ess_cut[c], rate, 6800.0, 1.4, 0);
			ess_cut[c].reset();
		}
		low_fast.setup(rate, 1.5, 25);
		low_slow.setup(rate, 40, 80);
		full_env.setup(rate, 5, 40);
		ess_fast.setup(rate, 2.0, 30);  /* high band */
		ess_slow.setup(rate, 8.0, 40);  /* broadband, for the de-esser ratio */
		exp_env.setup(rate, 5, 20);
		duck_atk = std::exp(-1.0 / (rate * 0.002));
		duck_rel = std::exp(-1.0 / (rate * 0.060));
		ess_atk = std::exp(-1.0 / (rate * 0.003));
		ess_rel = std::exp(-1.0 / (rate * 0.040));
		exp_open = std::exp(-1.0 / (rate * 0.005));
		exp_close = std::exp(-1.0 / (rate * 0.050));
		hang_samples = (int)(0.090 * rate);
		duck = 1;
		ess_db = 0;
		exp_gain = 1;
		hold = 0;
		hang = 0;
		strength = 0;
	}

	void reset() { setup(rate, channels); }

	/* In place. x has `channels` samples, post high-pass, pre EQ. */
	void plosive(double *x, double control)
	{
		double ctrl = clampd(control, 0, 1);
		double low_s = 0, full_s = 0;
		for (int c = 0; c < channels; c++) {
			double lf = low_bp[c].process(x[c]);
			low_s = std::max(low_s, std::fabs(lf));
			full_s = std::max(full_s, std::fabs(x[c]));
		}
		double fast = low_fast.push(low_s);
		double slow = low_slow.push(low_s);
		double full = full_env.push(full_s);
		double ratio = fast / (full + 1e-18);
		bool onset = fast > slow * 2.5 && power_to_db(fast) > -24.0 && ratio > 0.55;
		if (onset) {
			hold = (int)(0.040 * rate);
			strength = clampd((ratio - 0.55) / 0.35, 0.4, 1.0);
		}
		double target_db = 0;
		if (hold > 0) {
			hold--;
			target_db = -8.0 * strength * ctrl;
		}
		double target = db_to_lin(target_db);
		double coef = target < duck ? duck_atk : duck_rel;
		duck = target + (duck - target) * coef;
		for (int c = 0; c < channels; c++)
			x[c] *= duck;
	}

	/* In place. x is post EQ. Sustained energy near 6.8 kHz, not an onset. */
	void deess(double *x, double presence)
	{
		double pres = clampd(presence, 0, 1);
		double hi = 0, broad = 0;
		for (int c = 0; c < channels; c++) {
			double band = ess_bp[c].process(x[c]);
			hi = std::max(hi, std::fabs(band));
			broad = std::max(broad, std::fabs(x[c]));
		}
		double hf = ess_fast.push(hi);
		double br = ess_slow.push(broad);
		double share = hf / (br + 1e-18);
		double cut = 0;
		if (pres > 0 && power_to_db(hf) > -36.0 && share > 0.35) {
			double depth = clampd((share - 0.35) / 0.45, 0.4, 1.0);
			cut = -10.0 * depth * pres;
		}
		double coef = cut < ess_db ? ess_atk : ess_rel;
		ess_db = cut + (ess_db - cut) * coef;
		for (int c = 0; c < channels; c++) {
			design_peaking(ess_cut[c], rate, 6800.0, 1.4, ess_db);
			x[c] = ess_cut[c].process(x[c]);
		}
	}

	/* In place. Gentle downward expander. Max 8 dB, 90 ms hang. */
	void expand(double *x, double control)
	{
		double ctrl = clampd(control, 0, 1);
		double s = 0;
		for (int c = 0; c < channels; c++)
			s = std::max(s, std::fabs(x[c]));
		double p = exp_env.push(s);
		double db = power_to_db(p);
		const double thresh = -42.0;
		if (db >= thresh)
			hang = hang_samples;
		else if (hang > 0)
			hang--;
		double red = 0;
		if (hang == 0 && db < thresh && ctrl > 0) {
			double under = thresh - db;
			red = under * (1.0 - 1.0 / 1.8);
			if (red > 8.0)
				red = 8.0;
			red *= ctrl;
		}
		double target = db_to_lin(-red);
		double coef = target > exp_gain ? exp_open : exp_close;
		exp_gain = target + (exp_gain - target) * coef;
		for (int c = 0; c < channels; c++)
			x[c] *= exp_gain;
	}
};
