#pragma once
#include "biquad.hpp"
#include "dynamics.hpp"
#include "vm_api.h"
#include <cstdio>
#include <cstring>

enum class FiltKind { Peak, Shelf };

struct FiltSpec {
	FiltKind kind;
	double hz;
	double q;
	double cap; /* symmetric cap used as a starting bound; also clamped to -9..+6 for the 8-band fit */
	int group; /* 0 depth, 1 presence */
	double gain_db = 0;
};

struct Curve {
	FiltSpec f[10]{};
	int n = 0;
	double threshold_db = -20;
	double ratio = 1;
	double makeup_db = 0;
	int which = 4;
	double mae = 99;
	double r3200 = 99;
	double r4480 = 99;
	char name[32] = "cascade-4";
};

inline double cascade_db(const FiltSpec *f, int n, double fs, double freq)
{
	double db = 0;
	for (int i = 0; i < n; i++) {
		Biquad b;
		if (f[i].kind == FiltKind::Shelf)
			design_highshelf(b, fs, f[i].hz, f[i].q, f[i].gain_db);
		else
			design_peaking(b, fs, f[i].hz, f[i].q, f[i].gain_db);
		db += biquad_mag_db(b, fs, freq);
	}
	return db;
}

inline void project_gains(FiltSpec *f, int n, double lo, double hi, double boost_budget, bool air_cuts_only)
{
	for (int i = 0; i < n; i++) {
		double boost_cap = std::min(hi, f[i].cap);
		double cut_floor = std::max(lo, -f[i].cap);
		if (f[i].kind == FiltKind::Shelf && air_cuts_only)
			boost_cap = std::min(boost_cap, 0.0);
		f[i].gain_db = clampd(f[i].gain_db, cut_floor, boost_cap);
	}
	double pos = 0;
	for (int i = 0; i < n; i++)
		if (f[i].gain_db > 0)
			pos += f[i].gain_db;
	if (pos > boost_budget && pos > 1e-9) {
		double s = boost_budget / pos;
		for (int i = 0; i < n; i++)
			if (f[i].gain_db > 0)
				f[i].gain_db *= s;
	}
}

/* Weighted, regularized fit of a serial PEQ to d_i = ref - source, anchored
 * on 500–1750 Hz so EQ is not asked to be a gain stage. Jacobian is the
 * numerical derivative of the real cascade magnitude. */
inline void fit_filters(FiltSpec *f, int n, double fs, const double *bands, const double *target_shape,
			const double *weight, double lo, double hi, double budget, bool air_cuts_only)
{
	for (int i = 0; i < n; i++)
		f[i].gain_db = 0;
	const int B = VM_BANDS;
	double tgt[VM_BANDS];
	double w[VM_BANDS];
	double anchor = 0;
	double aw = 0;
	for (int i = 0; i < B; i++) {
		w[i] = weight ? weight[i] : 1;
		if (bands[i] >= 500 && bands[i] <= 1750 && w[i] > 0) {
			anchor += target_shape[i] * w[i];
			aw += w[i];
		}
	}
	if (aw > 0)
		anchor /= aw;
	for (int i = 0; i < B; i++)
		tgt[i] = clampd(target_shape[i] - anchor, -12, 12);

	const double lambda = 0.35;
	const double smooth = 0.15;
	const double bias = 0.04; /* slight preference for cuts */
	for (int iter = 0; iter < 8; iter++) {
		double H[VM_BANDS];
		for (int b = 0; b < B; b++)
			H[b] = cascade_db(f, n, fs, bands[b]);
		double J[VM_BANDS][10]{};
		for (int j = 0; j < n; j++) {
			double saved = f[j].gain_db;
			f[j].gain_db = saved + 0.5;
			for (int b = 0; b < B; b++)
				J[b][j] = (cascade_db(f, n, fs, bands[b]) - H[b]) / 0.5;
			f[j].gain_db = saved;
		}
		double A[10][10]{};
		double rhs[10]{};
		for (int j = 0; j < n; j++) {
			for (int k = 0; k < n; k++) {
				double s = 0;
				for (int b = 0; b < B; b++)
					s += w[b] * J[b][j] * J[b][k];
				A[j][k] = s;
			}
			A[j][j] += lambda;
			if (j + 1 < n) {
				A[j][j] += smooth;
				A[j + 1][j + 1] += smooth;
				A[j][j + 1] -= smooth;
				A[j + 1][j] -= smooth;
			}
			double r = 0;
			for (int b = 0; b < B; b++)
				r += w[b] * J[b][j] * (tgt[b] - H[b]);
			rhs[j] = r - bias;
		}
		/* Gaussian elimination, n <= 8. */
		double M[10][11];
		for (int r = 0; r < n; r++) {
			for (int c = 0; c < n; c++)
				M[r][c] = A[r][c];
			M[r][n] = rhs[r];
		}
		for (int col = 0; col < n; col++) {
			int piv = col;
			for (int r = col + 1; r < n; r++)
				if (std::fabs(M[r][col]) > std::fabs(M[piv][col]))
					piv = r;
			if (std::fabs(M[piv][col]) < 1e-12)
				continue;
			if (piv != col)
				for (int c = col; c <= n; c++)
					std::swap(M[piv][c], M[col][c]);
			double div = M[col][col];
			for (int c = col; c <= n; c++)
				M[col][c] /= div;
			for (int r = 0; r < n; r++)
				if (r != col) {
					double factor = M[r][col];
					for (int c = col; c <= n; c++)
						M[r][c] -= factor * M[col][c];
				}
		}
		for (int j = 0; j < n; j++)
			f[j].gain_db += clampd(M[j][n], -2.5, 2.5);
		project_gains(f, n, lo, hi, budget, air_cuts_only);
	}
	for (int j = 0; j < n; j++)
		f[j].gain_db = std::round(f[j].gain_db * 100.0) / 100.0;
}

inline void score_curve(const FiltSpec *f, int n, double fs, const double *bands, const double *shape,
			const double *weight, double &mae, double &r3200, double &r4480)
{
	double anchor = 0, aw = 0;
	for (int i = 0; i < VM_BANDS; i++)
		if (bands[i] >= 500 && bands[i] <= 1750 && weight[i] > 0) {
			anchor += shape[i] * weight[i];
			aw += weight[i];
		}
	if (aw > 0)
		anchor /= aw;
	double acc = 0, ww = 0;
	r3200 = 0;
	r4480 = 0;
	for (int i = 0; i < VM_BANDS; i++) {
		if (weight[i] <= 0)
			continue;
		double err = shape[i] - anchor - cascade_db(f, n, fs, bands[i]);
		acc += weight[i] * std::fabs(err);
		ww += weight[i];
		if (std::fabs(bands[i] - 3200) < 1)
			r3200 = err;
		if (std::fabs(bands[i] - 4480) < 1)
			r4480 = err;
	}
	mae = ww > 0 ? acc / ww : 99;
}

inline Curve solve_curve(double fs, const double *bands, const double *ref_db, const double *src_db,
			 const double *weight, double src_spread, double ref_spread, double src_p70,
			 double control)
{
	double shape[VM_BANDS];
	for (int i = 0; i < VM_BANDS; i++)
		shape[i] = ref_db[i] - src_db[i];
	bool air_dark = weight[13] <= 0 || weight[14] <= 0;

	FiltSpec four[4] = {
	    {FiltKind::Peak, 140, 0.8, 4.5, 0, 0},
	    {FiltKind::Peak, 320, 1.0, 4.5, 0, 0},
	    {FiltKind::Peak, 3200, 1.0, 4.5, 1, 0},
	    {FiltKind::Shelf, 10000, 0.7, 2.5, 1, 0},
	};
	fit_filters(four, 4, fs, bands, shape, weight, -4.5, 4.5, 4.98, air_dark);
	double mae4, a4, b4;
	score_curve(four, 4, fs, bands, shape, weight, mae4, a4, b4);

	FiltSpec eight[8] = {
	    {FiltKind::Peak, 140, 0.8, 9.0, 0, 0},  {FiltKind::Peak, 280, 0.9, 9.0, 0, 0},
	    {FiltKind::Peak, 500, 1.0, 9.0, 0, 0},  {FiltKind::Peak, 1000, 1.0, 9.0, 1, 0},
	    {FiltKind::Peak, 2200, 1.1, 9.0, 1, 0}, {FiltKind::Peak, 3200, 1.15, 9.0, 1, 0},
	    {FiltKind::Peak, 4480, 1.25, 9.0, 1, 0}, {FiltKind::Shelf, 10000, 0.7, 6.0, 1, 0},
	};
	fit_filters(eight, 8, fs, bands, shape, weight, -9.0, 6.0, 6.0, air_dark);
	double mae8, a8, b8;
	score_curve(eight, 8, fs, bands, shape, weight, mae8, a8, b8);

	Curve c{};
	/* Adopt the wider fit only when it actually reduces the 3.2–4.48 kHz
	 * error and does not inflate the weighted MAE. */
	bool use8 = (std::fabs(a8) + std::fabs(b8)) + 0.15 < (std::fabs(a4) + std::fabs(b4)) && mae8 <= mae4 + 0.4;
	if (use8) {
		c.n = 8;
		for (int i = 0; i < 8; i++)
			c.f[i] = eight[i];
		c.which = 8;
		c.mae = mae8;
		c.r3200 = a8;
		c.r4480 = b8;
		std::snprintf(c.name, sizeof c.name, "regularized-8");
	} else {
		c.n = 4;
		for (int i = 0; i < 4; i++)
			c.f[i] = four[i];
		c.which = 4;
		c.mae = mae4;
		c.r3200 = a4;
		c.r4480 = b4;
		std::snprintf(c.name, sizeof c.name, "cascade-4");
	}
	solve_dynamics(src_spread, ref_spread, src_p70, control, c.threshold_db, c.ratio);
	return c;
}

inline void apply_sliders(Curve &c, int depth, int presence)
{
	double d = clampd(depth, 0, 100) / 100.0;
	double p = clampd(presence, 0, 100) / 100.0;
	for (int i = 0; i < c.n; i++)
		c.f[i].gain_db *= c.f[i].group == 0 ? d : p;
}
