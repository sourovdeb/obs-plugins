#include "obs-module.h"

#include <cstring>
#include <cstdio>

struct obs_data {
	int refs;
	bool has_depth, has_presence, has_control, has_relearn, has_status;
	long long depth, presence, control;
	bool relearn;
	char status[192];
	long long def_depth, def_presence, def_control;
	bool def_relearn;
};

struct obs_source {
	obs_data settings;
	int64_t sync;
};

struct obs_properties {
	int n;
};
struct obs_property {
	int kind;
};

static obs_source g_parent;
static audio_t *const g_audio = reinterpret_cast<audio_t *>(1);
static int g_rate = 48000;
static int g_channels = 2;
static host_filter g_filters[4];
static int g_nfilters = 0;

static obs_data *as_data(obs_data_t *d)
{
	return d;
}

int host_filter_count(void)
{
	return g_nfilters;
}
const host_filter *host_filter_at(int index)
{
	return &g_filters[index];
}
obs_source_t *host_parent(void)
{
	return &g_parent;
}
obs_data_t *host_settings(obs_source_t *source)
{
	return &source->settings;
}
void host_set_audio(int rate, int channels)
{
	g_rate = rate;
	g_channels = channels;
}
int64_t host_sync(void)
{
	return g_parent.sync;
}
void host_set_sync(int64_t offset)
{
	g_parent.sync = offset;
}

const char *obs_module_text(const char *lookup)
{
	return lookup ? lookup : "";
}

void obs_register_source(obs_source_info *info)
{
	if (g_nfilters >= 4 || !info)
		return;
	host_filter &dst = g_filters[g_nfilters++];
	dst.id = info->id;
	dst.type = info->type;
	dst.output_flags = info->output_flags;
	dst.get_name = info->get_name;
	dst.create = info->create;
	dst.destroy = info->destroy;
	dst.update = info->update;
	dst.get_properties = info->get_properties;
	dst.get_defaults = info->get_defaults;
	dst.filter_audio = info->filter_audio;
}

audio_t *obs_get_audio(void)
{
	return g_audio;
}
uint32_t audio_output_get_channels(const audio_t *)
{
	return (uint32_t)g_channels;
}
uint32_t audio_output_get_sample_rate(const audio_t *)
{
	return (uint32_t)g_rate;
}

obs_source_t *obs_filter_get_parent(const obs_source_t *)
{
	return &g_parent;
}
int64_t obs_source_get_sync_offset(const obs_source_t *source)
{
	return source ? source->sync : 0;
}
void obs_source_set_sync_offset(obs_source_t *source, int64_t offset)
{
	if (source)
		source->sync = offset;
}

static long long *slot_int(obs_data *d, const char *name, bool &has, long long &def)
{
	if (!std::strcmp(name, "depth")) {
		has = d->has_depth;
		def = d->def_depth;
		return &d->depth;
	}
	if (!std::strcmp(name, "presence")) {
		has = d->has_presence;
		def = d->def_presence;
		return &d->presence;
	}
	if (!std::strcmp(name, "control")) {
		has = d->has_control;
		def = d->def_control;
		return &d->control;
	}
	has = false;
	def = 0;
	return nullptr;
}

long long obs_data_get_int(obs_data_t *data, const char *name)
{
	obs_data *d = as_data(data);
	bool has = false;
	long long def = 0;
	long long *slot = slot_int(d, name, has, def);
	if (!slot)
		return 0;
	return has ? *slot : def;
}
bool obs_data_get_bool(obs_data_t *data, const char *name)
{
	obs_data *d = as_data(data);
	if (!std::strcmp(name, "relearn"))
		return d->has_relearn ? d->relearn : d->def_relearn;
	return false;
}
void obs_data_set_bool(obs_data_t *data, const char *name, bool val)
{
	obs_data *d = as_data(data);
	if (!std::strcmp(name, "relearn")) {
		d->has_relearn = true;
		d->relearn = val;
	}
}
void obs_data_set_string(obs_data_t *data, const char *name, const char *val)
{
	obs_data *d = as_data(data);
	if (!std::strcmp(name, "status")) {
		d->has_status = true;
		std::snprintf(d->status, sizeof d->status, "%s", val ? val : "");
	}
}
void obs_data_set_default_int(obs_data_t *data, const char *name, long long val)
{
	obs_data *d = as_data(data);
	if (!std::strcmp(name, "depth"))
		d->def_depth = val;
	else if (!std::strcmp(name, "presence"))
		d->def_presence = val;
	else if (!std::strcmp(name, "control"))
		d->def_control = val;
}
void obs_data_set_default_bool(obs_data_t *data, const char *name, bool val)
{
	if (!std::strcmp(name, "relearn"))
		as_data(data)->def_relearn = val;
}
obs_data_t *obs_source_get_settings(const obs_source_t *source)
{
	obs_data *d = const_cast<obs_data *>(&source->settings);
	d->refs++;
	return d;
}
void obs_data_release(obs_data_t *data)
{
	if (data && data->refs > 0)
		data->refs--;
}

obs_properties_t *obs_properties_create(void)
{
	static obs_properties props;
	props.n = 0;
	return &props;
}
obs_property_t *obs_properties_add_int_slider(obs_properties_t *props, const char *, const char *, int, int, int)
{
	static obs_property prop;
	if (props)
		props->n++;
	return &prop;
}
obs_property_t *obs_properties_add_text(obs_properties_t *props, const char *, const char *, int)
{
	static obs_property prop;
	if (props)
		props->n++;
	return &prop;
}
void blogva(int, const char *, va_list) {}
