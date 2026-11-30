#include "vm_api.h"

#include "analyzer.hpp"
#include "curve.hpp"
#include "isolation.hpp"
#include "lav.hpp"
#include "loudness.hpp"
#include "resample.hpp"
#include "truepeak.hpp"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>
#ifndef _WIN32
#include <unistd.h>
#endif

namespace {

struct Reference {
	double bands[VM_BANDS];
	double spec[VM_BANDS];
	double lufs = -17.92;
	double user_lufs = -17.70;
	double spread = 11.96;
	double p70 = -17.4;
	bool from_file = false;
};

const double kDefaultSpec[VM_BANDS] = {-4.792, -10.898, -9.616, -7.045, -10.799, -13.431, -20.293, -21.599,
					-17.472, -17.852, -19.992, -16.201, -14.436, -16.115, -21.818};

Reference builtin_ref()
{
	Reference r;
	for (int i = 0; i < VM_BANDS; i++) {
		r.bands[i] = kBandsHz[i];
		r.spec[i] = kDefaultSpec[i];
	}
	return r;
}

bool extract_number(const std::string &js, const char *key, double &out)
{
	std::string pat = std::string("\"") + key + "\"";
	size_t p = js.find(pat);
	if (p == std::string::npos)
		return false;
	p = js.find(':', p + pat.size());
	if (p == std::string::npos)
		return false;
	out = std::strtod(js.c_str() + p + 1, nullptr);
	return true;
}

bool extract_array(const std::string &js, const char *key, double *dst, int n)
{
	std::string pat = std::string("\"") + key + "\"";
	size_t p = js.find(pat);
	if (p == std::string::npos)
		return false;
	p = js.find('[', p);
	if (p == std::string::npos)
		return false;
	const char *s = js.c_str() + p + 1;
	for (int i = 0; i < n; i++) {
		char *end = nullptr;
		dst[i] = std::strtod(s, &end);
		if (end == s)
			return false;
		s = end;
		while (*s && (*s == ',' || *s == ' ' || *s == '\n' || *s == '\r' || *s == '\t'))
			s++;
	}
	return true;
}

Reference load_ref(const char *path)
{
	Reference r = builtin_ref();
	if (!path || !path[0])
		return r;
	std::ifstream in(path);
	if (!in)
		return r;
	std::stringstream buf;
	buf << in.rdbuf();
	std::string js = buf.str();
	double spec[VM_BANDS], bands[VM_BANDS];
	if (!extract_array(js, "spectrumDb", spec, VM_BANDS))
		return r;
	if (!extract_array(js, "bandsHz", bands, VM_BANDS))
		for (int i = 0; i < VM_BANDS; i++)
			bands[i] = kBandsHz[i];
	for (int i = 0; i < VM_BANDS; i++) {
		r.spec[i] = spec[i];
		r.bands[i] = bands[i];
	}
	extract_number(js, "loudness", r.lufs);
	extract_number(js, "speechSpread", r.spread);
	extract_number(js, "speechRms70", r.p70);
	r.from_file = true;
	return r;
}

double target_lufs(const Reference &r, int user) { return user ? r.user_lufs : r.lufs; }

struct Wav {
	int rate = 0;
	int ch = 0;
	int frames = 0;
	std::vector<float> p[2];
};

uint32_t rd_u32(const uint8_t *b)
{
	return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}
uint16_t rd_u16(const uint8_t *b) { return (uint16_t)b[0] | ((uint16_t)b[1] << 8); }

bool read_wav(const char *path, Wav &w, std::string &err)
{
	std::ifstream in(path, std::ios::binary);
	if (!in) {
		err = "cannot open wav";
		return false;
	}
	std::vector<uint8_t> b((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
	if (b.size() < 44 || std::memcmp(b.data(), "RIFF", 4) || std::memcmp(b.data() + 8, "WAVE", 4)) {
		err = "not a RIFF wave";
		return false;
	}
	int rate = 0, ch = 0, bits = 0, format = 1;
	size_t data_off = 0, data_n = 0;
	for (size_t i = 12; i + 8 <= b.size();) {
		uint32_t sz = rd_u32(b.data() + i + 4);
		if (sz > b.size() - i - 8) {
			err = "truncated WAV chunk";
			return false;
		}
		const uint8_t *chunk = b.data() + i;
		if (!std::memcmp(chunk, "fmt ", 4) && sz >= 16) {
			format = rd_u16(chunk + 8);
			ch = rd_u16(chunk + 10);
			rate = (int)rd_u32(chunk + 12);
			bits = rd_u16(chunk + 22);
		} else if (!std::memcmp(chunk, "data", 4)) {
			data_off = i + 8;
			data_n = sz;
		}
		i += 8 + (size_t)sz + (sz & 1);
	}
	if (rate < 8000 || (ch != 1 && ch != 2) || data_off == 0) {
		err = "unsupported wav layout";
		return false;
	}
	int bytes = bits / 8;
	const bool supported_format = (format == 3 && bits == 32) ||
		(format == 1 && (bits == 16 || bits == 24 || bits == 32));
	if (!supported_format || data_n < (size_t)(bytes * ch) || data_n % (bytes * ch)) {
		err = "unsupported or incomplete WAV audio";
		return false;
	}
	int frames = (int)(data_n / (bytes * ch));
	w.rate = rate;
	w.ch = ch;
	w.frames = frames;
	w.p[0].assign(frames, 0);
	w.p[1].assign(frames, 0);
	const uint8_t *d = b.data() + data_off;
	for (int i = 0; i < frames; i++) {
		for (int c = 0; c < ch; c++) {
			const uint8_t *s = d + (i * ch + c) * bytes;
			float v = 0;
			if (format == 3 && bits == 32) {
				float f;
				std::memcpy(&f, s, 4);
				v = f;
			} else if (format == 1 && bits == 16) {
				int16_t x;
				std::memcpy(&x, s, 2);
				v = x / 32768.0f;
			} else if (format == 1 && bits == 24) {
				int32_t x = (int32_t)s[0] | ((int32_t)s[1] << 8) | ((int32_t)s[2] << 16);
				if (x & 0x800000)
					x |= ~0xFFFFFF;
				v = x / 8388608.0f;
			} else if (format == 1 && bits == 32) {
				int32_t x;
				std::memcpy(&x, s, 4);
				v = x / 2147483648.0f;
			} else {
				err = "unsupported sample format";
				return false;
			}
			w.p[c][i] = std::isfinite(v) ? v : 0;
		}
	}
	return true;
}

bool write_wav_f32(const char *path, int rate, int ch, const float *const *planes, int frames)
{
	std::ofstream out(path, std::ios::binary);
	if (!out)
		return false;
	uint32_t data_bytes = (uint32_t)frames * ch * 4;
	uint32_t riff = 36 + data_bytes;
	auto w16 = [&](uint16_t v) {
		char b[2] = {(char)(v & 255), (char)(v >> 8)};
		out.write(b, 2);
	};
	auto w32 = [&](uint32_t v) {
		char b[4] = {(char)(v & 255), (char)((v >> 8) & 255), (char)((v >> 16) & 255), (char)((v >> 24) & 255)};
		out.write(b, 4);
	};
	out.write("RIFF", 4);
	w32(riff);
	out.write("WAVE", 4);
	out.write("fmt ", 4);
	w32(16);
	w16(3); /* IEEE float */
	w16((uint16_t)ch);
	w32((uint32_t)rate);
	w32((uint32_t)rate * ch * 4);
	w16((uint16_t)(ch * 4));
	w16(32);
	out.write("data", 4);
	w32(data_bytes);
	for (int i = 0; i < frames; i++)
		for (int c = 0; c < ch; c++) {
			float v = planes[c][i];
			out.write(reinterpret_cast<const char *>(&v), 4);
		}
	return true;
}

bool ffmpeg_meter(const float *const *planes, int ch, int frames, int rate, double &lufs, double &tp)
{
	lufs = tp = std::nan("");
#ifndef _WIN32
	char raw[] = "/tmp/vm_meter_XXXXXX";
	int fd = mkstemp(raw);
	if (fd < 0)
		return false;
	FILE *f = fdopen(fd, "wb");
	if (!f)
		return false;
	for (int i = 0; i < frames; i++)
		for (int c = 0; c < ch; c++) {
			float v = planes[c][i];
			std::fwrite(&v, 4, 1, f);
		}
	std::fclose(f);
	std::string cmd = "ffmpeg -hide_banner -f f32le -ac " + std::to_string(ch) + " -ar " + std::to_string(rate) +
			  " -i '" + raw + "' -af ebur128=peak=true -f null - 2>&1";
	FILE *p = popen(cmd.c_str(), "r");
	if (!p) {
		std::remove(raw);
		return false;
	}
	char line[512];
	while (std::fgets(line, sizeof line, p)) {
		const char *is = std::strstr(line, "I:");
		if (is && std::strstr(line, "LUFS") && !std::strstr(line, "Threshold"))
			lufs = std::strtod(is + 2, nullptr);
		const char *ps = std::strstr(line, "Peak:");
		if (ps)
			tp = std::strstr(ps, "-inf") ? -120.0 : std::strtod(ps + 5, nullptr);
	}
	pclose(p);
	std::remove(raw);
	return std::isfinite(lufs) && std::isfinite(tp);
#else
	(void)planes;
	(void)ch;
	(void)frames;
	(void)rate;
	return false;
#endif
}

struct Profile {
	bool ok = false;
	double spec[VM_BANDS]{};
	double weight[VM_BANDS]{};
	double spread = 0;
	double p70 = -30;
	double lufs = -70;
	int gated = 0;
	std::string reason;
};

Profile analyse_buffer(const float *const *planes, int ch, int frames, int rate)
{
	Profile pr;
	Resampler rs[2];
	for (int c = 0; c < ch; c++)
		rs[c].setup(rate, 24000);
	std::vector<float> a24[2];
	const int cap = frames + 8192;
	std::vector<float> tmp(cap);
	for (int c = 0; c < ch; c++) {
		int n = rs[c].push(planes[c], frames, tmp.data(), cap);
		int n2 = rs[c].flush(tmp.data() + n, cap - n);
		a24[c].assign(tmp.begin(), tmp.begin() + n + n2);
	}
	int n24 = (int)a24[0].size();
	if (ch > 1)
		n24 = std::min(n24, (int)a24[1].size());
	// The frame reservoir exceeds the default Windows thread stack.
	auto analyzer = std::make_unique<Analyzer>();
	auto &an = *analyzer;
	an.reset();
	std::vector<float> block((size_t)Analyzer::STEP * ch);
	int pos = 0;
	while (pos + Analyzer::STEP <= n24) {
		for (int i = 0; i < Analyzer::STEP; i++)
			for (int c = 0; c < ch; c++)
				block[i * ch + c] = a24[c][pos + i];
		an.push_block(block.data(), ch);
		pos += Analyzer::STEP;
	}
	if (!an.finish()) {
		pr.reason = "insufficient speech for a tonal profile";
		return pr;
	}
	pr.ok = true;
	for (int i = 0; i < VM_BANDS; i++) {
		pr.spec[i] = an.spectrum_db[i];
		pr.weight[i] = an.weight[i];
	}
	pr.spread = an.speech_spread;
	pr.p70 = an.speech_rms70;
	pr.gated = an.gated;
	const float *pl[2] = {planes[0], ch > 1 ? planes[1] : nullptr};
	pr.lufs = measure_integrated(nullptr, pl, ch, frames, rate, nullptr, nullptr);
	return pr;
}

struct Rendered {
	std::vector<float> y[2];
	double lufs = -70;
	double tp = -70;
	double sp = -70;
	double makeup = 0;
	Curve curve{};
};

void design_eq(Biquad eq[][10], Biquad hp[], const Curve &c, int ch, int rate)
{
	for (int ci = 0; ci < ch; ci++) {
		design_hpf(hp[ci], rate, 70);
		hp[ci].reset();
		for (int i = 0; i < c.n; i++) {
			if (c.f[i].kind == FiltKind::Shelf)
				design_highshelf(eq[ci][i], rate, c.f[i].hz, c.f[i].q, c.f[i].gain_db);
			else
				design_peaking(eq[ci][i], rate, c.f[i].hz, c.f[i].q, c.f[i].gain_db);
			eq[ci][i].reset();
		}
	}
}

Rendered render_once(const float *const *in, int ch, int frames, int rate, const Curve &curve, double makeup_db,
		     double depth_amt = 0, double presence_amt = 0, double control_amt = 0)
{
	Rendered r;
	r.curve = curve;
	r.makeup = makeup_db;
	r.y[0].assign(frames, 0);
	r.y[1].assign(frames, 0);
	Biquad hp[2], eq[2][10];
	design_eq(eq, hp, curve, ch, rate);
	LavGuard lav;
	lav.setup(rate, ch);
	Compressor comp;
	comp.setup(rate, curve.threshold_db, curve.ratio);
	Limiter lim;
	lim.setup(ch, rate);
	const int L = lim.latency();
	double g = db_to_lin(makeup_db);
	const double d_amt = clampd(depth_amt, 0, 1);
	const double p_amt = clampd(presence_amt, 0, 1);
	const double c_amt = clampd(control_amt, 0, 1);
	(void)d_amt; /* Depth still scales the solved EQ curve, not a fifth colour stage. */
	std::vector<double> dump_l, dump_r;
	dump_l.reserve(frames + L);
	dump_r.reserve(frames + L);
	auto consume = [&](const double *x) {
		double s[2] = {x[0], ch > 1 ? x[1] : 0};
		for (int c = 0; c < ch; c++)
			s[c] = hp[c].process(s[c]);
		lav.plosive(s, c_amt);
		for (int c = 0; c < ch; c++) {
			for (int i = 0; i < curve.n; i++)
				s[c] = eq[c][i].process(s[c]);
		}
		lav.deess(s, p_amt);
		lav.expand(s, c_amt);
		double cg = comp.process(s, ch);
		for (int c = 0; c < ch; c++)
			s[c] *= cg * g;
		double o[2];
		lim.process_sample(s, o);
		dump_l.push_back(o[0]);
		dump_r.push_back(o[1]);
	};
	for (int i = 0; i < frames; i++) {
		double x[2] = {in[0][i], ch > 1 ? in[1][i] : 0};
		consume(x);
	}
	for (int i = 0; i < L; i++) {
		double z[2] = {0, 0};
		consume(z);
	}
	for (int i = 0; i < frames; i++) {
		r.y[0][i] = (float)dump_l[L + i];
		if (ch > 1)
			r.y[1][i] = (float)dump_r[L + i];
	}
	const float *pl[2] = {r.y[0].data(), r.y[1].data()};
	r.lufs = measure_integrated(nullptr, pl, ch, frames, rate, &r.tp, &r.sp);
	return r;
}

void fill_report(vm_report *rep, const Rendered &r, double target, const float *const *planes, int ch, int frames,
		 int rate, bool run_ffmpeg)
{
	if (!rep)
		return;
	std::memset(rep, 0, sizeof(*rep));
	rep->lufs = r.lufs;
	rep->true_peak_dbtp = r.tp;
	rep->mae_db = r.curve.mae;
	rep->residual_3200_db = r.curve.r3200;
	rep->residual_4480_db = r.curve.r4480;
	rep->makeup_db = r.makeup;
	rep->fit_bands = r.curve.which;
	std::snprintf(rep->fit_name, sizeof rep->fit_name, "%s", r.curve.name);
	rep->ffmpeg_lufs = std::nan("");
	rep->ffmpeg_true_peak_dbtp = std::nan("");
	double fl = 0, ft = 0;
	if (run_ffmpeg && ffmpeg_meter(planes, ch, frames, rate, fl, ft)) {
		rep->ffmpeg_lufs = fl;
		rep->ffmpeg_true_peak_dbtp = ft;
	}
	double tp_check = std::isfinite(rep->ffmpeg_true_peak_dbtp) ? rep->ffmpeg_true_peak_dbtp : r.tp;
	double lu_check = std::isfinite(rep->ffmpeg_lufs) ? rep->ffmpeg_lufs : r.lufs;
	bool tp_ok = tp_check <= kEngineeringCeilingDb + 0.05;
	bool lu_ok = std::fabs(lu_check - target) <= 0.25;
	rep->target_reached = lu_ok ? 1 : 0;
	rep->feasible = (tp_ok && lu_ok) ? 1 : 0;
	if (rep->feasible)
		std::snprintf(rep->reason, sizeof rep->reason, "within 0.25 LU and at or under -2.0 dBTP");
	else if (!tp_ok)
		std::snprintf(rep->reason, sizeof rep->reason,
			      "true peak %.2f dBTP exceeds -2.0; loudness error %.2f LU", tp_check, lu_check - target);
	else
		std::snprintf(rep->reason, sizeof rep->reason,
			      "loudness error %.2f LU exceeds 0.25 (limiter or program material). achieved %.2f LUFS, target %.2f",
			      lu_check - target, lu_check, target);
}

bool write_report_json(const char *path, const vm_report &r, double target)
{
	if (!path || !path[0])
		return true;
	FILE *f = std::fopen(path, "w");
	if (!f)
		return false;
	std::fprintf(f,
		     "{\n  \"version\": \"%s\",\n  \"targetLufs\": %.3f,\n  \"lufs\": %.3f,\n  \"truePeakDbtp\": %.3f,\n"
		     "  \"ffmpegLufs\": %.3f,\n  \"ffmpegTruePeakDbtp\": %.3f,\n  \"maeDb\": %.3f,\n"
		     "  \"residual3200Db\": %.3f,\n  \"residual4480Db\": %.3f,\n  \"makeupDb\": %.3f,\n"
		     "  \"fit\": \"%s\",\n  \"fitBands\": %d,\n  \"feasible\": %s,\n  \"reason\": \"%s\"\n}\n",
		     VM_API_VERSION, target, r.lufs, r.true_peak_dbtp,
		     std::isfinite(r.ffmpeg_lufs) ? r.ffmpeg_lufs : -999.0,
		     std::isfinite(r.ffmpeg_true_peak_dbtp) ? r.ffmpeg_true_peak_dbtp : -999.0, r.mae_db,
		     r.residual_3200_db, r.residual_4480_db, r.makeup_db, r.fit_name, r.fit_bands,
		     r.feasible ? "true" : "false", r.reason);
	std::fclose(f);
	return true;
}

Curve curve_from_profile(const Profile &pr, const Reference &ref, int rate, int depth, int presence, int control)
{
	Curve c = solve_curve(rate, ref.bands, ref.spec, pr.spec, pr.weight, pr.spread, ref.spread, pr.p70, control);
	/* solve_curve bakes Control into the ratio. Depth/Presence scale gains. */
	apply_sliders(c, depth, presence);
	return c;
}

} // namespace

enum class LearnState { Listening, Insufficient, Locked, Unsupported };

static const char *state_label(LearnState state)
{
	switch (state) {
	case LearnState::Listening: return "Listening";
	case LearnState::Insufficient: return "Insufficient speech";
	case LearnState::Locked: return "Locked";
	case LearnState::Unsupported: return "Unsupported";
	}
	return "Unknown";
}

struct LiveProfile {
	Curve curve{};
	double gate_db = -55;
};

struct vm_engine {
	int rate = 48000;
	int channels = 1;
	bool supported = false;
	Reference ref;
	int user = 0;
	std::atomic<int> depth{75};
	std::atomic<int> presence{75};
	std::atomic<int> control{45};
	std::atomic<int> relearn{0};
	std::atomic<int> lav_reset{0};
	std::atomic<bool> run{true};
	std::atomic<LearnState> state{LearnState::Listening};
	// Single worker writes the mailbox while empty. Audio reads while full.
	LiveProfile mailbox;
	std::atomic<bool> mailbox_full{false};
	LiveProfile pending, active;
	bool has_pending = false;

	static constexpr int Q = 1 << 16;
	float qL[Q]{};
	float qR[Q]{};
	std::atomic<int> qw{0};
	std::atomic<int> qr{0};
	std::atomic<int> overruns{0};
	std::atomic<vm_log_fn> log_fn{nullptr};

	Biquad hp[2], eq[2][10];
	LavGuard lav;
	double applied[10]{};
	int nf = 0;
	Compressor comp;
	Limiter lim;
	LoudnessMeter in_meter, out_meter;
	TruePeakMeter out_peak;
	double makeup_db = 0;
	double makeup_gain = 1;
	int agc_count = 0;
	double input_power = 0;
	double min_limiter_gain = 1;
	int eq_count = 0;
	std::atomic<double> integrated{-70}, short_term{-70}, detected_peak{-70}, sample_peak{-70};
	std::atomic<double> limiter_gain{0}, reported_makeup{0};
	std::atomic<int> reported_bands{0};
	std::thread worker;

	void flush_profile()
	{
		if (has_pending && !mailbox_full.load(std::memory_order_acquire)) {
			mailbox = pending;
			mailbox_full.store(true, std::memory_order_release);
			has_pending = false;
		}
	}

	void publish(const LiveProfile &profile, LearnState next)
	{
		pending = profile;
		has_pending = true;
		flush_profile();
		state.store(next, std::memory_order_release);
		if (auto log = log_fn.load()) {
			char buf[160];
			std::snprintf(buf, sizeof buf, "Voice Match state: %s", state_label(next));
			log(buf);
		}
	}

	void accept_profile()
	{
		if (!mailbox_full.load(std::memory_order_acquire))
			return;
		active = mailbox;
		mailbox_full.store(false, std::memory_order_release);
		nf = active.curve.n;
		reported_bands.store(nf, std::memory_order_relaxed);
		out_meter.reset_live();
		out_peak.reset(channels);
		if (!nf) {
			in_meter.reset_live();
			makeup_db = 0;
			agc_count = 0;
			input_power = 0;
			min_limiter_gain = 1;
			eq_count = 0;
			comp.ratio = 1;
			for (int k = 0; k < 10; k++) {
				applied[k] = 0;
				for (int c = 0; c < channels; c++)
					eq[c][k].reset();
			}
		} else {
			double est = in_meter.learn_lufs();
			if (est > -69)
				makeup_db = clampd(target_lufs(ref, user) - est, -12, 12);
		}
	}

	void worker_main()
	{
		Resampler rs[2];
		rs[0].setup(rate, 24000);
		rs[1].setup(rate, 24000);
		std::vector<float> a24[2];
		auto analyzer = std::make_unique<Analyzer>();
		auto &an = *analyzer;
		an.reset();
		int64_t got = 0;
		int64_t next_fit = 30 * 24000;
		std::vector<float> batchL, batchR, tmp(8192), block;
		while (run.load(std::memory_order_acquire)) {
			if (relearn.exchange(0)) {
				an.reset();
				rs[0].setup(rate, 24000);
				rs[1].setup(rate, 24000);
				a24[0].clear();
				a24[1].clear();
				got = 0;
				next_fit = 30 * 24000;
				qr.store(qw.load(std::memory_order_acquire), std::memory_order_release);
				publish({}, LearnState::Listening);
			}
			flush_profile();
			if (state.load(std::memory_order_relaxed) == LearnState::Locked) {
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
				continue;
			}
			batchL.clear();
			batchR.clear();
			int r = qr.load(std::memory_order_relaxed);
			int w = qw.load(std::memory_order_acquire);
			while (r != w && batchL.size() < 4096) {
				batchL.push_back(qL[r]);
				batchR.push_back(qR[r]);
				r = (r + 1) & (Q - 1);
			}
			if (batchL.empty()) {
				std::this_thread::sleep_for(std::chrono::milliseconds(5));
				continue;
			}
			qr.store(r, std::memory_order_release);
			int n = (int)batchL.size();
			int n0 = rs[0].push(batchL.data(), n, tmp.data(), (int)tmp.size());
			a24[0].insert(a24[0].end(), tmp.begin(), tmp.begin() + n0);
			if (channels > 1) {
				int n1 = rs[1].push(batchR.data(), n, tmp.data(), (int)tmp.size());
				a24[1].insert(a24[1].end(), tmp.begin(), tmp.begin() + n1);
			}
			int avail = (int)a24[0].size();
			if (channels > 1)
				avail = std::min(avail, (int)a24[1].size());
			while (avail >= Analyzer::STEP) {
				block.assign((size_t)Analyzer::STEP * channels, 0);
				for (int i = 0; i < Analyzer::STEP; i++) {
					block[i * channels] = a24[0][i];
					if (channels > 1)
						block[i * channels + 1] = a24[1][i];
				}
				an.push_block(block.data(), channels);
				a24[0].erase(a24[0].begin(), a24[0].begin() + Analyzer::STEP);
				if (channels > 1)
					a24[1].erase(a24[1].begin(), a24[1].begin() + Analyzer::STEP);
				avail -= Analyzer::STEP;
				got += Analyzer::STEP;
			}
			if (got >= next_fit) {
				next_fit = got + 5 * 24000;
				if (an.finish() && an.gated >= 24) {
					Curve curve = solve_curve(rate, ref.bands, ref.spec, an.spectrum_db, an.weight,
								 an.speech_spread, ref.spread, an.speech_rms70, 100.0);
					publish({curve, clampd(an.speech_rms70 - 16, -55, -28)}, LearnState::Locked);
				} else if (got >= 60 * 24000 && state.load() == LearnState::Listening) {
					// Keep accumulating, but avoid resetting gain or repeating the log.
					state.store(LearnState::Insufficient, std::memory_order_release);
					if (auto log = log_fn.load())
						log("Voice Match state: Insufficient speech");
				}
			}
		}
	}
};

const char *vm_version(void) { return VM_API_VERSION; }

vm_engine *vm_engine_create(int sample_rate, int channels, const char *reference_json, int user_measurement)
{
	auto *vm = new vm_engine();
	vm->rate = sample_rate;
	vm->channels = channels;
	vm->user = user_measurement ? 1 : 0;
	vm->ref = load_ref(reference_json);
	vm->supported = (channels == 1 || channels == 2) && (sample_rate == 44100 || sample_rate == 48000);
	if (!vm->supported) {
		vm->state.store(LearnState::Unsupported);
		return vm;
	}
	vm->lim.setup(channels, sample_rate);
	vm->comp.setup(sample_rate, -20, 1);
	vm->lav.setup(sample_rate, channels);
	vm->in_meter.setup(channels, sample_rate);
	vm->out_meter.setup(channels, sample_rate);
	vm->out_peak.reset(channels);
	for (int c = 0; c < channels; c++) {
		design_hpf(vm->hp[c], sample_rate, 70);
		vm->hp[c].reset();
	}
	vm->worker = std::thread([vm] { vm->worker_main(); });
	return vm;
}

void vm_engine_destroy(vm_engine *vm)
{
	if (!vm)
		return;
	vm->run.store(false);
	if (vm->worker.joinable())
		vm->worker.join();
	delete vm;
}

void vm_engine_set_sliders(vm_engine *vm, int depth, int presence, int control)
{
	if (!vm)
		return;
	vm->depth.store(std::max(0, std::min(100, depth)));
	vm->presence.store(std::max(0, std::min(100, presence)));
	vm->control.store(std::max(0, std::min(100, control)));
}

void vm_engine_relearn(vm_engine *vm)
{
	if (!vm)
		return;
	vm->relearn.store(1);
	vm->lav_reset.store(1);
}

void vm_engine_set_log(vm_engine *vm, vm_log_fn fn)
{
	if (vm)
		vm->log_fn = fn;
}

int vm_engine_latency(const vm_engine *vm) { return vm && vm->supported ? vm->lim.latency() : 0; }

void vm_engine_meters(vm_engine *vm, vm_meters *out)
{
	if (!out)
		return;
	std::memset(out, 0, sizeof(*out));
	if (!vm)
		return;
	out->integrated_lufs = vm->integrated.load(std::memory_order_relaxed);
	out->short_term_lufs = vm->short_term.load(std::memory_order_relaxed);
	out->true_peak_dbtp = vm->detected_peak.load(std::memory_order_relaxed);
	out->limiter_gain_db = vm->limiter_gain.load(std::memory_order_relaxed);
	out->makeup_db = vm->reported_makeup.load(std::memory_order_relaxed);
	out->sample_peak_dbfs = vm->sample_peak.load(std::memory_order_relaxed);
	out->latency_samples = vm_engine_latency(vm);
	const auto state = vm->state.load(std::memory_order_acquire);
	out->learning = state == LearnState::Listening || state == LearnState::Insufficient;
	out->fit_bands = vm->reported_bands.load(std::memory_order_relaxed);
	std::snprintf(out->state, sizeof out->state, "%s", state_label(state));
}

int vm_engine_process(vm_engine *vm, float *const *planes, int frames)
{
	if (!vm || !vm->supported || !planes || !planes[0] || frames < 0)
		return -1;
	if (vm->lav_reset.exchange(0))
		vm->lav.reset();
	const int ch = vm->channels;
	float *left = planes[0];
	float *right = ch > 1 ? planes[1] : nullptr;
	vm->accept_profile();
	const Curve &solved = vm->active.curve;
	const bool is_locked = vm->nf > 0;
	const double dscale = vm->depth.load() / 100.0;
	const double pscale = vm->presence.load() / 100.0;
	const double ctrl = vm->control.load() / 100.0;
	if (is_locked) {
		vm->comp.ratio = 1.0 + (solved.ratio - 1.0) * ctrl;
		vm->comp.threshold_db = solved.threshold_db;
	}

	const double target = target_lufs(vm->ref, vm->user);
	const int agc_hop = std::max(1, vm->rate / 10);
	constexpr int eq_hop = 32;
	const double eq_ramp = 1.0 - std::exp(-eq_hop / (vm->rate * 0.05));
	const double makeup_ramp = 1.0 - std::exp(-1.0 / (vm->rate * 0.05));
	double trim = db_to_lin(vm->makeup_db);
	int w = vm->qw.load(std::memory_order_relaxed);
	const int r = vm->qr.load(std::memory_order_acquire);

	for (int i = 0; i < frames; i++) {
		double x[2] = {std::isfinite(left[i]) ? left[i] : 0, right && std::isfinite(right[i]) ? right[i] : 0};
		if (!is_locked) {
			const int next = (w + 1) & (vm_engine::Q - 1);
			if (next != r) {
				vm->qL[w] = (float)x[0];
				vm->qR[w] = (float)x[1];
				w = next;
			} else {
				vm->overruns.fetch_add(1, std::memory_order_relaxed);
			}
			vm->in_meter.push(x);
		}
		if (is_locked && vm->eq_count-- == 0) {
			vm->eq_count = eq_hop - 1;
			for (int k = 0; k < vm->nf; k++) {
				double tgt = solved.f[k].gain_db * (solved.f[k].group == 0 ? dscale : pscale);
				vm->applied[k] += (tgt - vm->applied[k]) * eq_ramp;
				for (int c = 0; c < ch; c++)
					if (solved.f[k].kind == FiltKind::Shelf)
						design_highshelf(vm->eq[c][k], vm->rate, solved.f[k].hz, solved.f[k].q, vm->applied[k]);
					else
						design_peaking(vm->eq[c][k], vm->rate, solved.f[k].hz, solved.f[k].q, vm->applied[k]);
			}
		}
		vm->input_power += std::max(x[0] * x[0], x[1] * x[1]);
		for (int c = 0; c < ch; c++)
			x[c] = vm->hp[c].process(x[c]);
		vm->lav.plosive(x, ctrl);
		for (int c = 0; c < ch; c++) {
			double y = x[c];
			for (int k = 0; k < vm->nf; k++)
				y = vm->eq[c][k].process(y);
			x[c] = y;
		}
		vm->lav.deess(x, pscale);
		vm->lav.expand(x, ctrl);
		double cg = vm->comp.process(x, ch);
		vm->makeup_gain += (trim - vm->makeup_gain) * makeup_ramp;
		for (int c = 0; c < ch; c++)
			x[c] *= cg * vm->makeup_gain;
		double o[2];
		vm->lim.process_sample(x, o);
		vm->out_meter.push(o);
		vm->out_peak.push(o);
		left[i] = (float)o[0];
		if (right)
			right[i] = (float)o[1];
		vm->min_limiter_gain = std::min(vm->min_limiter_gain, vm->lim.gain);
		if (++vm->agc_count == agc_hop) {
			double input_db = power_to_db(vm->input_power / agc_hop);
			double st = vm->out_meter.short_term_lufs();
			double roll = vm->out_meter.rolling_lufs();
			double reduction_db = lin_to_db(vm->min_limiter_gain);
			if (is_locked && input_db > vm->active.gate_db && st > -55.0) {
				double err = target - st;
				if (roll > -55.0)
					err = 0.5 * err + 0.5 * (target - roll);
				if (std::fabs(err) >= 0.3 && (err < 0 || reduction_db >= -1.0)) {
					vm->makeup_db = clampd(vm->makeup_db + clampd(err, -0.3, 0.1), -12, 12);
					trim = db_to_lin(vm->makeup_db);
				}
			}
			vm->short_term.store(st, std::memory_order_relaxed);
			vm->integrated.store(roll, std::memory_order_relaxed);
			vm->detected_peak.store(vm->out_peak.db(), std::memory_order_relaxed);
			vm->sample_peak.store(lin_to_db(vm->out_meter.max_sample), std::memory_order_relaxed);
			vm->limiter_gain.store(reduction_db, std::memory_order_relaxed);
			vm->reported_makeup.store(vm->makeup_db, std::memory_order_relaxed);
			vm->input_power = 0;
			vm->min_limiter_gain = 1;
			vm->agc_count = 0;
		}
	}
	if (!is_locked)
		vm->qw.store(w, std::memory_order_release);
	return 0;
}

static int render_common(const Wav &w, const Reference &ref, int user, int depth, int presence, int control,
			 const char *wav_out, const char *report_path, vm_report *report, bool ffmpeg)
{
	const float *in[2] = {w.p[0].data(), w.p[1].data()};
	Profile pr = analyse_buffer(in, w.ch, w.frames, w.rate);
	Curve curve;
	double tgt = target_lufs(ref, user);
	if (!pr.ok) {
		curve.n = 0;
		curve.ratio = 1;
		curve.threshold_db = -20;
		std::snprintf(curve.name, sizeof curve.name, "none");
	} else {
		curve = curve_from_profile(pr, ref, w.rate, depth, presence, control);
	}
	/* Coarse search, then a local refinement. The limiter owns the ceiling,
	 * so every candidate is kept; we do not abort when the ceiling is touched. */
	double best_g = 0;
	const double d_amt = clampd(depth, 0, 100) / 100.0;
	const double p_amt = clampd(presence, 0, 100) / 100.0;
	const double c_amt = clampd(control, 0, 100) / 100.0;
	Rendered best = render_once(in, w.ch, w.frames, w.rate, curve, 0, d_amt, p_amt, c_amt);
	best_g = 0;
	auto consider = [&](double g) {
		Rendered r = render_once(in, w.ch, w.frames, w.rate, curve, g, d_amt, p_amt, c_amt);
		if (std::fabs(r.lufs - tgt) < std::fabs(best.lufs - tgt)) {
			best = std::move(r);
			best_g = g;
		}
	};
	for (double g = -12; g <= 12.0001; g += 1.0)
		consider(g);
	for (double g = best_g - 1.0; g <= best_g + 1.0 + 1e-9; g += 0.25)
		consider(g);
	const float *outp[2] = {best.y[0].data(), best.y[1].data()};
	vm_report local{};
	fill_report(&local, best, tgt, outp, w.ch, w.frames, w.rate, ffmpeg);
	local.speech_spread_db = pr.spread;
	if (!pr.ok)
		std::snprintf(local.reason, sizeof local.reason, "%s", pr.reason.c_str());
	if (report)
		*report = local;
	if (report_path && !write_report_json(report_path, local, tgt))
		return -1;
	if (wav_out && !write_wav_f32(wav_out, w.rate, w.ch, outp, w.frames))
		return -1;
	return 0;
}

int vm_profile_wav(const char *wav_path, const char *reference_json, int user_measurement, const char *profile_json_out)
{
	Wav w;
	std::string err;
	if (!read_wav(wav_path, w, err))
		return -1;
	const float *in[2] = {w.p[0].data(), w.p[1].data()};
	Profile pr = analyse_buffer(in, w.ch, w.frames, w.rate);
	Reference ref = load_ref(reference_json);
	FILE *f = std::fopen(profile_json_out, "w");
	if (!f)
		return -1;
	std::fprintf(f, "{\n  \"type\": \"voice-match-source-profile\",\n  \"schema\": 1,\n  \"ok\": %s,\n",
		     pr.ok ? "true" : "false");
	std::fprintf(f, "  \"sampleRate\": %d,\n  \"channels\": %d,\n  \"loudness\": %.3f,\n", w.rate, w.ch, pr.lufs);
	std::fprintf(f, "  \"speechSpread\": %.3f,\n  \"speechRms70\": %.3f,\n  \"gatedFrames\": %d,\n", pr.spread,
		     pr.p70, pr.gated);
	std::fprintf(f, "  \"referenceLoudness\": %.3f,\n  \"bandsHz\": [", target_lufs(ref, user_measurement));
	for (int i = 0; i < VM_BANDS; i++)
		std::fprintf(f, "%s%.0f", i ? ", " : "", ref.bands[i]);
	std::fprintf(f, "],\n  \"spectrumDb\": [");
	for (int i = 0; i < VM_BANDS; i++)
		std::fprintf(f, "%s%.3f", i ? ", " : "", pr.ok ? pr.spec[i] : -100.0);
	std::fprintf(f, "]\n}\n");
	std::fclose(f);
	return pr.ok ? 0 : 2;
}

int vm_plan_wav(const char *wav_path, const char *reference_json, int user_measurement, int depth, int presence,
		int control, const char *plan_json_out)
{
	Wav w;
	std::string err;
	if (!read_wav(wav_path, w, err))
		return -1;
	const float *in[2] = {w.p[0].data(), w.p[1].data()};
	Profile pr = analyse_buffer(in, w.ch, w.frames, w.rate);
	Reference ref = load_ref(reference_json);
	FILE *f = std::fopen(plan_json_out, "w");
	if (!f)
		return -1;
	if (!pr.ok) {
		std::fprintf(f, "{\"ok\": false, \"reason\": \"%s\"}\n", pr.reason.c_str());
		std::fclose(f);
		return 2;
	}
	Curve c = curve_from_profile(pr, ref, w.rate, depth, presence, control);
	std::fprintf(f,
		     "{\n  \"ok\": true,\n  \"fit\": \"%s\",\n  \"maeDb\": %.3f,\n  \"residual3200Db\": %.3f,\n"
		     "  \"residual4480Db\": %.3f,\n  \"thresholdDb\": %.2f,\n  \"ratio\": %.3f,\n"
		     "  \"targetLufs\": %.3f,\n  \"ceilingDbtp\": %.2f,\n  \"detectorCeilingDbtp\": %.2f,\n"
		     "  \"filters\": [\n",
		     c.name, c.mae, c.r3200, c.r4480, c.threshold_db, c.ratio, target_lufs(ref, user_measurement),
		     kEngineeringCeilingDb, kDetectorCeilingDb);
	for (int i = 0; i < c.n; i++) {
		std::fprintf(f, "    {\"kind\": \"%s\", \"hz\": %.1f, \"q\": %.2f, \"db\": %.2f, \"group\": \"%s\"}%s\n",
			     c.f[i].kind == FiltKind::Shelf ? "shelf" : "peak", c.f[i].hz, c.f[i].q, c.f[i].gain_db,
			     c.f[i].group == 0 ? "depth" : "presence", i + 1 < c.n ? "," : "");
	}
	std::fprintf(f, "  ]\n}\n");
	std::fclose(f);
	return 0;
}

int vm_render_wav(const char *wav_path, const char *reference_json, int user_measurement, int depth, int presence,
		  int control, const char *wav_out, const char *report_json_out, vm_report *report)
{
	Wav w;
	std::string err;
	if (!read_wav(wav_path, w, err))
		return -1;
	if (!((w.rate == 44100 || w.rate == 48000) && (w.ch == 1 || w.ch == 2)))
		return -2;
	return render_common(w, load_ref(reference_json), user_measurement, depth, presence, control, wav_out,
			     report_json_out, report, true);
}

int vm_verify_wav(const char *wav_path, const char *reference_json, int user_measurement, const char *report_json_out,
		  vm_report *report)
{
	Wav w;
	std::string err;
	if (!read_wav(wav_path, w, err))
		return -1;
	Reference ref = load_ref(reference_json);
	double tgt = target_lufs(ref, user_measurement);
	const float *pl[2] = {w.p[0].data(), w.p[1].data()};
	double tp = 0, sp = 0;
	double lufs = measure_integrated(nullptr, pl, w.ch, w.frames, w.rate, &tp, &sp);
	vm_report local{};
	local.lufs = lufs;
	local.true_peak_dbtp = tp;
	local.ffmpeg_lufs = std::nan("");
	local.ffmpeg_true_peak_dbtp = std::nan("");
	double fl, ft;
	if (ffmpeg_meter(pl, w.ch, w.frames, w.rate, fl, ft)) {
		local.ffmpeg_lufs = fl;
		local.ffmpeg_true_peak_dbtp = ft;
	}
	double tp_check = std::isfinite(local.ffmpeg_true_peak_dbtp) ? local.ffmpeg_true_peak_dbtp : tp;
	double lu_check = std::isfinite(local.ffmpeg_lufs) ? local.ffmpeg_lufs : lufs;
	local.feasible = (tp_check <= -2.0 + 0.05 && std::fabs(lu_check - tgt) <= 0.25) ? 1 : 0;
	local.target_reached = std::fabs(lu_check - tgt) <= 0.25;
	std::snprintf(local.reason, sizeof local.reason, "verify lufs %.2f (target %.2f) tp %.2f", lu_check, tgt,
		      tp_check);
	std::snprintf(local.fit_name, sizeof local.fit_name, "verify");
	if (report)
		*report = local;
	if (report_json_out)
		write_report_json(report_json_out, local, tgt);
	return 0;
}

vm_isolator *vm_iso_create(int sample_rate, int channels)
{
	if (!((channels == 1 || channels == 2) && (sample_rate == 44100 || sample_rate == 48000)))
		return nullptr;
	auto *iso = new vm_isolator();
	iso->setup(channels, sample_rate);
	return iso;
}

void vm_iso_destroy(vm_isolator *iso) { delete iso; }

int vm_iso_process(vm_isolator *iso, float *const *planes, int frames)
{
	if (!iso)
		return -1;
	iso->process(planes, frames);
	return 0;
}

int vm_iso_latency(const vm_isolator *iso) { return iso ? iso->latency() : 0; }

void vm_iso_stats(const vm_isolator *iso, double *noise_floor_db, int *frames_processed)
{
	if (!iso)
		return;
	if (noise_floor_db)
		*noise_floor_db = lin_to_db(iso->noise_rms);
	if (frames_processed)
		*frames_processed = (int)iso->samples_in;
}
