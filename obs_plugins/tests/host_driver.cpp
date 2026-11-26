/* Compiles the OBS filter sources against a stub libobs and runs their
 * callbacks on the shared core. This is not an OBS plugin binary. */
#include "obs-module.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

static int g_fails = 0;
#define CHECK(cond, msg)                                                                                               \
	do {                                                                                                           \
		if (!(cond)) {                                                                                         \
			std::fprintf(stderr, "FAIL %s\n", msg);                                                        \
			g_fails++;                                                                                     \
		}                                                                                                      \
	} while (0)

static const host_filter *find_id(const char *id)
{
	for (int i = 0; i < host_filter_count(); i++)
		if (!std::strcmp(host_filter_at(i)->id, id))
			return host_filter_at(i);
	return nullptr;
}

static void pump(const host_filter *f, void *inst, int callbacks, float amp, float hz)
{
	const int frames = 480;
	std::vector<float> L(frames), R(frames);
	obs_audio_data ad{};
	ad.frames = frames;
	ad.data[0] = reinterpret_cast<uint8_t *>(L.data());
	ad.data[1] = reinterpret_cast<uint8_t *>(R.data());
	double phase = 0;
	const double step = 2.0 * std::acos(-1.0) * hz / 48000.0;
	for (int n = 0; n < callbacks; n++) {
		for (int i = 0; i < frames; i++) {
			float s = (float)(amp * std::sin(phase));
			phase += step;
			L[i] = s;
			R[i] = s * 0.8f;
		}
		obs_audio_data *out = f->filter_audio(inst, &ad);
		CHECK(out == &ad, "filter returns the same buffer");
		for (int i = 0; i < frames; i++) {
			CHECK(std::isfinite(L[i]) && std::isfinite(R[i]), "finite output");
			CHECK(std::fabs(L[i]) < 4.0f && std::fabs(R[i]) < 4.0f, "output not exploding");
		}
	}
}

int main()
{
	host_set_audio(48000, 2);
	CHECK(obs_module_load(), "module load");
	CHECK(host_filter_count() == 2, "two filters registered");
	const host_filter *match = find_id("voice_match_h1n");
	const host_filter *iso = find_id("voice_isolation_spectral");
	CHECK(match && iso, "filter ids");
	CHECK(match && match->type == OBS_SOURCE_TYPE_FILTER, "match is a filter");
	CHECK(match && (match->output_flags & OBS_SOURCE_AUDIO), "match is audio");

	obs_source_t *parent = host_parent();
	obs_data_t *settings = host_settings(parent);
	match->get_defaults(settings);
	CHECK(obs_data_get_int(settings, "depth") == 75, "default depth");
	CHECK(obs_data_get_int(settings, "presence") == 75, "default presence");
	CHECK(obs_data_get_int(settings, "control") == 45, "default control");

	void *a = match->create(settings, parent);
	void *b = match->create(settings, parent);
	CHECK(a && b && a != b, "two match instances");
	CHECK(host_sync() > 0, "sync offset installed from a zero offset");
	int64_t sync_after_match = host_sync();
	/* 8 ms at 48 kHz is 384 samples. Allow the limiter's exact rounding. */
	CHECK(sync_after_match > 5 * 1000000LL && sync_after_match < 15 * 1000000LL, "match latency under 15 ms");

	obs_properties_t *props = match->get_properties(a);
	CHECK(props != nullptr, "properties");
	obs_data_set_bool(settings, "relearn", true);
	match->update(a, settings);
	CHECK(!obs_data_get_bool(settings, "relearn"), "relearn flag consumed");

	pump(match, a, 8, 0.5f, 1000.0f);
	match->destroy(a);
	CHECK(host_sync() == 0, "destroy clears an offset this filter wrote");
	/* Second instance still alive; its offset was cleared by the first
	 * destroy because both share one parent offset. Recreate the offset
	 * the way a single live filter would, then confirm isolation does not
	 * steal a foreign offset. */
	host_set_sync(sync_after_match);
	void *iso_inst = iso->create(settings, parent);
	CHECK(iso_inst != nullptr, "isolation instance");
	CHECK(host_sync() == sync_after_match, "isolation does not replace a foreign sync offset");
	pump(iso, iso_inst, 6, 0.2f, 200.0f);
	iso->destroy(iso_inst);
	match->destroy(b);

	host_set_audio(22050, 2);
	host_set_sync(0);
	void *bad = match->create(settings, parent);
	CHECK(bad != nullptr, "unsupported rate still constructs");
	obs_audio_data ad{};
	float one = 0.25f;
	ad.frames = 1;
	ad.data[0] = reinterpret_cast<uint8_t *>(&one);
	ad.data[1] = reinterpret_cast<uint8_t *>(&one);
	match->filter_audio(bad, &ad);
	CHECK(one == 0.25f, "unsupported layout leaves samples untouched");
	match->destroy(bad);

	obs_module_unload();
	if (g_fails) {
		std::fprintf(stderr, "%d host checks failed\n", g_fails);
		return 1;
	}
	std::printf("HOST CHECKS PASSED (stub libobs, not an OBS plugin binary)\n");
	return 0;
}
