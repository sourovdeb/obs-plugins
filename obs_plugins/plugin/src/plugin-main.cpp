/*
Voice Match H1n and Voice Isolation for OBS.
Copyright (C) 2026 Sourov Deb

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#include <obs-module.h>
#include <plugin-support.h>

#include "vm_api.h"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE(PLUGIN_NAME, "en-US")

void voice_match_register();
void voice_isolation_register();

static void core_log(const char *message)
{
	obs_log(LOG_INFO, "%s", message);
}

/* Exposed for the filters, which share this translation unit's log hook. */
vm_log_fn vm_obs_log_fn(void)
{
	return core_log;
}

bool obs_module_load(void)
{
	voice_match_register();
	voice_isolation_register();
	obs_log(LOG_INFO, "Voice Match H1n %s loaded (core %s)", PLUGIN_VERSION, vm_version());
	return true;
}

void obs_module_unload(void)
{
	obs_log(LOG_INFO, "Voice Match H1n unloaded");
}
