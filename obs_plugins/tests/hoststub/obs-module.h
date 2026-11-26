/* Host-only stand-in for obs-module.h. Not an OBS SDK. Used to compile and
 * call the filter translation units on a machine without libobs. */
#pragma once

#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OBS_DECLARE_MODULE()
#define OBS_MODULE_USE_DEFAULT_LOCALE(module_name, locale)

#define LOG_ERROR 100
#define LOG_WARNING 200
#define LOG_INFO 300
#define LOG_DEBUG 400

typedef struct obs_source obs_source_t;
typedef struct obs_data obs_data_t;
typedef struct obs_properties obs_properties_t;
typedef struct obs_property obs_property_t;
typedef struct audio_output audio_t;

enum obs_source_type {
	OBS_SOURCE_TYPE_INPUT,
	OBS_SOURCE_TYPE_FILTER,
	OBS_SOURCE_TYPE_TRANSITION,
	OBS_SOURCE_TYPE_SCENE
};

#define OBS_SOURCE_VIDEO (1 << 0)
#define OBS_SOURCE_AUDIO (1 << 1)
#define OBS_SOURCE_ASYNC (1 << 2)

enum obs_text_type { OBS_TEXT_DEFAULT, OBS_TEXT_PASSWORD, OBS_TEXT_MULTILINE, OBS_TEXT_INFO };

struct obs_audio_data {
	uint8_t *data[8];
	uint32_t frames;
	uint64_t timestamp;
};

struct obs_source_info {
	const char *id;
	enum obs_source_type type;
	uint32_t output_flags;
	const char *(*get_name)(void *type_data);
	void *(*create)(obs_data_t *settings, obs_source_t *source);
	void (*destroy)(void *data);
	void (*update)(void *data, obs_data_t *settings);
	obs_properties_t *(*get_properties)(void *data);
	void (*get_defaults)(obs_data_t *settings);
	struct obs_audio_data *(*filter_audio)(void *data, struct obs_audio_data *audio);
	void *type_data;
};

bool obs_module_load(void);
void obs_module_unload(void);
const char *obs_module_text(const char *lookup);
void obs_register_source(struct obs_source_info *info);

audio_t *obs_get_audio(void);
uint32_t audio_output_get_channels(const audio_t *audio);
uint32_t audio_output_get_sample_rate(const audio_t *audio);

obs_source_t *obs_filter_get_parent(const obs_source_t *filter);
int64_t obs_source_get_sync_offset(const obs_source_t *source);
void obs_source_set_sync_offset(obs_source_t *source, int64_t offset);

long long obs_data_get_int(obs_data_t *data, const char *name);
bool obs_data_get_bool(obs_data_t *data, const char *name);
void obs_data_set_bool(obs_data_t *data, const char *name, bool val);
void obs_data_set_string(obs_data_t *data, const char *name, const char *val);
void obs_data_set_default_int(obs_data_t *data, const char *name, long long val);
void obs_data_set_default_bool(obs_data_t *data, const char *name, bool val);
obs_data_t *obs_source_get_settings(const obs_source_t *source);
void obs_data_release(obs_data_t *data);

obs_properties_t *obs_properties_create(void);
obs_property_t *obs_properties_add_int_slider(obs_properties_t *props, const char *name, const char *desc, int min,
					     int max, int step);
obs_property_t *obs_properties_add_text(obs_properties_t *props, const char *name, const char *desc, int type);

void blogva(int log_level, const char *format, va_list args);

struct host_filter {
	const char *id;
	enum obs_source_type type;
	uint32_t output_flags;
	const char *(*get_name)(void *type_data);
	void *(*create)(obs_data_t *settings, obs_source_t *source);
	void (*destroy)(void *data);
	void (*update)(void *data, obs_data_t *settings);
	obs_properties_t *(*get_properties)(void *data);
	void (*get_defaults)(obs_data_t *settings);
	struct obs_audio_data *(*filter_audio)(void *data, struct obs_audio_data *audio);
};

int host_filter_count(void);
const struct host_filter *host_filter_at(int index);
obs_source_t *host_parent(void);
obs_data_t *host_settings(obs_source_t *source);
void host_set_audio(int rate, int channels);
int64_t host_sync(void);
void host_set_sync(int64_t offset);

#ifdef __cplusplus
}
#endif
