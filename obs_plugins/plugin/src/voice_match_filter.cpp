/*
Voice Match — three sliders. DSP is the shared core, not a stock-filter approximation.
*/

#include <obs-module.h>
#include <plugin-support.h>

#include "vm_api.h"

#include <cmath>
#include <cstdio>
#include <cstring>

extern vm_log_fn vm_obs_log_fn(void);

struct VoiceMatch {
	obs_source_t *context = nullptr;
	vm_engine *engine = nullptr;
	int rate = 0;
	int channels = 0;
	uint64_t latency_ns = 0;
};

static int channel_count()
{
	audio_t *audio = obs_get_audio();
	if (!audio)
		return 0;
	return (int)audio_output_get_channels(audio);
}

static int sample_rate()
{
	audio_t *audio = obs_get_audio();
	if (!audio)
		return 0;
	return (int)audio_output_get_sample_rate(audio);
}

static void open_engine(VoiceMatch *vm)
{
	vm->rate = sample_rate();
	vm->channels = channel_count();
	vm->engine = vm_engine_create(vm->rate, vm->channels, nullptr, 0);
	if (vm->engine)
		vm_engine_set_log(vm->engine, vm_obs_log_fn());
	if (vm->channels != 1 && vm->channels != 2) {
		obs_log(LOG_WARNING, "Voice Match: unsupported channel count %d (need mono or stereo)", vm->channels);
	} else if (vm->rate != 44100 && vm->rate != 48000) {
		obs_log(LOG_WARNING, "Voice Match: unsupported sample rate %d (need 44100 or 48000)", vm->rate);
	} else {
		int samples = vm_engine_latency(vm->engine);
		vm->latency_ns = (uint64_t)std::llround(1e9 * samples / vm->rate);
		obs_log(LOG_INFO, "Voice Match: Listening at %d Hz, %d ch, with %.2f ms lookahead.",
			vm->rate, vm->channels, vm->latency_ns / 1e6);
	}
}

static const char *vm_name(void *)
{
	return obs_module_text("VoiceMatch");
}

static void *vm_create(obs_data_t *settings, obs_source_t *source)
{
	auto *vm = new VoiceMatch();
	vm->context = source;
	open_engine(vm);
	if (vm->engine) {
		vm_engine_set_sliders(vm->engine, (int)obs_data_get_int(settings, "depth"),
				      (int)obs_data_get_int(settings, "presence"),
				      (int)obs_data_get_int(settings, "control"));
	}
	return vm;
}

static void vm_destroy(void *data)
{
	auto *vm = static_cast<VoiceMatch *>(data);
	vm_engine_destroy(vm->engine);
	delete vm;
}

static void vm_update(void *data, obs_data_t *settings)
{
	auto *vm = static_cast<VoiceMatch *>(data);
	if (!vm->engine)
		return;
	vm_engine_set_sliders(vm->engine, (int)obs_data_get_int(settings, "depth"),
			      (int)obs_data_get_int(settings, "presence"),
			      (int)obs_data_get_int(settings, "control"));
	if (obs_data_get_bool(settings, "relearn")) {
		vm_engine_relearn(vm->engine);
		obs_data_set_bool(settings, "relearn", false);
		obs_log(LOG_INFO, "Voice Match: relearn requested");
	}
}

static obs_properties_t *vm_properties(void *data)
{
	auto *vm = static_cast<VoiceMatch *>(data);
	obs_properties_t *p = obs_properties_create();
	obs_properties_add_int_slider(p, "depth", obs_module_text("Depth"), 0, 100, 1);
	obs_properties_add_int_slider(p, "presence", obs_module_text("Presence"), 0, 100, 1);
	obs_properties_add_int_slider(p, "control", obs_module_text("Control"), 0, 100, 1);
	obs_properties_add_text(p, "note", obs_module_text("Note"), OBS_TEXT_INFO);
	obs_property_t *st = obs_properties_add_text(p, "status", obs_module_text("Status"), OBS_TEXT_INFO);
	if (vm && vm->engine) {
		vm_meters m{};
		vm_engine_meters(vm->engine, &m);
		char buf[192];
		snprintf(buf, sizeof buf, "%s  short %.1f LUFS  limiter %.1f dB  makeup %.1f dB", m.state,
			 m.short_term_lufs, m.limiter_gain_db, m.makeup_db);
		obs_data_t *settings = obs_source_get_settings(vm->context);
		obs_data_set_string(settings, "note", obs_module_text("LavNote"));
		obs_data_set_string(settings, "status", buf);
		obs_data_release(settings);
	}
	(void)st;
	return p;
}

static void vm_defaults(obs_data_t *s)
{
	obs_data_set_default_int(s, "depth", 75);
	obs_data_set_default_int(s, "presence", 75);
	obs_data_set_default_int(s, "control", 45);
	obs_data_set_default_bool(s, "relearn", false);
}

static struct obs_audio_data *vm_filter(void *data, struct obs_audio_data *audio)
{
	auto *vm = static_cast<VoiceMatch *>(data);
	if (!audio || !audio->frames || !audio->data[0])
		return audio;
	int rate = sample_rate();
	int ch = channel_count();
	// A mixer format change requires recreating the filter. Never rebuild a
	// worker or allocate a new engine from OBS's audio callback.
	if (!vm->engine || rate != vm->rate || ch != vm->channels)
		return audio;
	float *planes[2] = {reinterpret_cast<float *>(audio->data[0]), nullptr};
	if (ch > 1)
		planes[1] = reinterpret_cast<float *>(audio->data[1]);
	if (vm_engine_process(vm->engine, planes, (int)audio->frames) == 0) {
		// The output samples came from the lookahead delay. Preserve the
		// source's user-set sync offset and compensate in this packet only.
		audio->timestamp -= audio->timestamp < vm->latency_ns ? audio->timestamp : vm->latency_ns;
	}
	return audio;
}

void voice_match_register(void)
{
	obs_source_info info = {};
	info.id = "voice_match_h1n";
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_AUDIO;
	info.get_name = vm_name;
	info.create = vm_create;
	info.destroy = vm_destroy;
	info.update = vm_update;
	info.get_properties = vm_properties;
	info.get_defaults = vm_defaults;
	info.filter_audio = vm_filter;
	obs_register_source(&info);
}
