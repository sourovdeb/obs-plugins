/*
Voice Isolation — one filter, no sliders. Spectral enhancer, not speaker separation.
Stock RNNoise remains available through scripts/isolate_voice.lua. Do not stack them.
*/

#include <obs-module.h>
#include <plugin-support.h>

#include "vm_api.h"

#include <cmath>

struct VoiceIso {
	obs_source_t *context = nullptr;
	vm_isolator *iso = nullptr;
	int rate = 0;
	int channels = 0;
	int64_t applied_offset = 0;
	bool offset_set = false;
	bool logged = false;
};

static int channel_count()
{
	audio_t *audio = obs_get_audio();
	return audio ? (int)audio_output_get_channels(audio) : 0;
}
static int sample_rate()
{
	audio_t *audio = obs_get_audio();
	return audio ? (int)audio_output_get_sample_rate(audio) : 0;
}

static void clear_offset(VoiceIso *vm)
{
	obs_source_t *parent = obs_filter_get_parent(vm->context);
	if (!parent || !vm->offset_set)
		return;
	if (obs_source_get_sync_offset(parent) == vm->applied_offset)
		obs_source_set_sync_offset(parent, 0);
	vm->offset_set = false;
}

static void open_iso(VoiceIso *vm)
{
	vm_iso_destroy(vm->iso);
	vm->iso = nullptr;
	vm->rate = sample_rate();
	vm->channels = channel_count();
	vm->iso = vm_iso_create(vm->rate, vm->channels);
	if (!vm->iso) {
		obs_log(LOG_WARNING, "Voice Isolation: unsupported rate %d or channels %d", vm->rate, vm->channels);
		return;
	}
	int lat = vm_iso_latency(vm->iso);
	obs_log(LOG_INFO,
		"Voice Isolation: spectral enhancer, fixed strength, latency %d samples (%.2f ms). Not speaker separation. Do not stack with RNNoise.",
		lat, 1000.0 * lat / vm->rate);
	obs_source_t *parent = obs_filter_get_parent(vm->context);
	if (parent) {
		int64_t ns = (int64_t)std::llround(1e9 * (double)lat / (double)vm->rate);
		int64_t cur = obs_source_get_sync_offset(parent);
		if (cur == 0 || cur == vm->applied_offset) {
			obs_source_set_sync_offset(parent, ns);
			vm->applied_offset = ns;
			vm->offset_set = true;
		}
	}
	vm->logged = true;
}

static const char *iso_name(void *)
{
	return obs_module_text("VoiceIsolation");
}

static void *iso_create(obs_data_t *, obs_source_t *source)
{
	auto *vm = new VoiceIso();
	vm->context = source;
	open_iso(vm);
	return vm;
}

static void iso_destroy(void *data)
{
	auto *vm = static_cast<VoiceIso *>(data);
	clear_offset(vm);
	vm_iso_destroy(vm->iso);
	delete vm;
}

static obs_properties_t *iso_properties(void *)
{
	obs_properties_t *p = obs_properties_create();
	obs_properties_add_text(p, "note", obs_module_text("IsolationNote"), OBS_TEXT_INFO);
	return p;
}

static struct obs_audio_data *iso_filter(void *data, struct obs_audio_data *audio)
{
	auto *vm = static_cast<VoiceIso *>(data);
	if (!audio || !audio->data[0])
		return audio;
	int rate = sample_rate();
	int ch = channel_count();
	if (!vm->iso || rate != vm->rate || ch != vm->channels)
		open_iso(vm);
	if (!vm->iso)
		return audio;
	float *planes[2] = {reinterpret_cast<float *>(audio->data[0]), nullptr};
	if (ch > 1)
		planes[1] = reinterpret_cast<float *>(audio->data[1]);
	vm_iso_process(vm->iso, planes, (int)audio->frames);
	return audio;
}

void voice_isolation_register(void)
{
	obs_source_info info = {};
	info.id = "voice_isolation_spectral";
	info.type = OBS_SOURCE_TYPE_FILTER;
	info.output_flags = OBS_SOURCE_AUDIO;
	info.get_name = iso_name;
	info.create = iso_create;
	info.destroy = iso_destroy;
	info.get_properties = iso_properties;
	info.filter_audio = iso_filter;
	obs_register_source(&info);
}
