/* Voice Match / Voice Isolation core — C ABI shared by the CLI and the OBS plugin.
 * GPL-2.0-or-later. No OBS types in this header.
 */
#ifndef VM_API_H
#define VM_API_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VM_API_VERSION "0.5.1"
#define VM_MAX_CHANNELS 2
#define VM_BANDS 15

typedef struct vm_engine vm_engine;
typedef struct vm_isolator vm_isolator;

typedef struct vm_meters {
	double integrated_lufs; /* our BS.1770 meter; -70 if not enough audio */
	double short_term_lufs;
	double true_peak_dbtp; /* 4x Hann-sinc detector, not FFmpeg */
	double limiter_gain_db; /* 0 = no reduction, negative = reducing */
	double makeup_db;
	double sample_peak_dbfs;
	int latency_samples;
	int learning; /* 1 while the profile is not locked */
	int fit_bands; /* 4 or 8 */
	char state[32];
} vm_meters;

typedef struct vm_report {
	double lufs;
	double true_peak_dbtp;
	double ffmpeg_lufs; /* NaN if ffmpeg was not run */
	double ffmpeg_true_peak_dbtp;
	double mae_db;
	double residual_3200_db;
	double residual_4480_db;
	double speech_spread_db;
	double makeup_db;
	double limiter_gr_p50_db;
	double limiter_gr_p95_db;
	int fit_bands;
	int feasible; /* 1 if TP <= -2 and |LUFS error| <= 0.25 */
	int target_reached;
	char reason[160];
	char fit_name[32];
} vm_report;

/* Live engine. reference_json may be NULL to use the built-in H1n target.
 * user_measurement nonzero selects the -17.70 LUFS user figure. Output ceiling
 * uses the same detector target and engineering margin either way. */
vm_engine *vm_engine_create(int sample_rate, int channels, const char *reference_json,
			    int user_measurement);
void vm_engine_destroy(vm_engine *vm);

/* 0..100. Loudness and the ceiling stay active at 0. */
void vm_engine_set_sliders(vm_engine *vm, int depth, int presence, int control);
void vm_engine_relearn(vm_engine *vm);
typedef void (*vm_log_fn)(const char *message);
void vm_engine_set_log(vm_engine *vm, vm_log_fn fn);

/* In-place planar float. Returns 0, or -1 if the layout was rejected
 * (buffers left untouched). */
int vm_engine_process(vm_engine *vm, float *const *planes, int frames);
int vm_engine_latency(const vm_engine *vm);
void vm_engine_meters(vm_engine *vm, vm_meters *out);

/* Offline. Same DSP as the live engine. render trims the limiter delay so
 * the output length matches the input. report may be NULL. */
int vm_profile_wav(const char *wav_path, const char *reference_json, int user_measurement,
		   const char *profile_json_out);
int vm_plan_wav(const char *wav_path, const char *reference_json, int user_measurement,
		int depth, int presence, int control, const char *plan_json_out);
int vm_render_wav(const char *wav_path, const char *reference_json, int user_measurement,
		  int depth, int presence, int control, const char *wav_out,
		  const char *report_json_out, vm_report *report);
int vm_verify_wav(const char *wav_path, const char *reference_json, int user_measurement,
		  const char *report_json_out, vm_report *report);

vm_isolator *vm_iso_create(int sample_rate, int channels);
void vm_iso_destroy(vm_isolator *iso);
int vm_iso_process(vm_isolator *iso, float *const *planes, int frames);
int vm_iso_latency(const vm_isolator *iso);
void vm_iso_stats(const vm_isolator *iso, double *noise_floor_db, int *frames_processed);

const char *vm_version(void);

#ifdef __cplusplus
}
#endif

#endif
