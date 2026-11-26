-- Stock RNNoise benchmark for OBS (LuaJIT).
-- Not the native spectral enhancer (voice_isolation_spectral). Do not stack them.
-- This script does not read PCM. It only adds, updates, or removes one filter.
--
-- Reference ownership:
--   obs_enum_sources / obs_source_enum_filters return lists. Release each list
--   once with source_list_release, and do not keep source pointers after that.
--   obs_get_source_by_name and obs_source_get_filter_by_name each return one
--   strong reference. Release that reference once.

local obs = obslua
local bitlib = require("bit")

local RN_NAME = "RNNoise (benchmark)"
local NATIVE_ID = "voice_isolation_spectral"
local MATCH_ID = "voice_match_h1n"
local AUDIO_FLAG = obs.OBS_SOURCE_AUDIO or 2
local MOVE_TOP = obs.OBS_ORDER_MOVE_TOP or 2

local function log(level, text)
	obs.script_log(level, "[isolate_voice] " .. text)
end

local function audio_source(src)
	local flags = obs.obs_source_get_output_flags(src)
	return bitlib.band(flags, AUDIO_FLAG) ~= 0
end

-- Booleans only. The filter list is released before this returns.
local function inspect(src)
	local has_rn = false
	local native_on = false
	local filters = obs.obs_source_enum_filters(src)
	if filters ~= nil then
		for _, filter in ipairs(filters) do
			local id = obs.obs_source_get_id(filter)
			local name = obs.obs_source_get_name(filter)
			if name == RN_NAME then
				has_rn = true
			end
			if id == NATIVE_ID and obs.obs_source_enabled(filter) then
				native_on = true
			end
			if id == MATCH_ID then
				-- presence is noted only so the log can say where RNNoise sits
			end
		end
		obs.source_list_release(filters)
	end
	return has_rn, native_on
end

local function release_filter(filter)
	if filter ~= nil then
		obs.obs_source_release(filter)
	end
end

local function remove_rn(src)
	local filter = obs.obs_source_get_filter_by_name(src, RN_NAME)
	if filter == nil then
		return
	end
	obs.obs_source_filter_remove(src, filter)
	release_filter(filter)
	log(obs.LOG_INFO, "removed " .. RN_NAME)
end

local function ensure_rn(src)
	local filter = obs.obs_source_get_filter_by_name(src, RN_NAME)
	if filter == nil then
		local settings = obs.obs_data_create()
		obs.obs_data_set_string(settings, "method", "rnnoise")
		filter = obs.obs_source_create("noise_suppress_filter", RN_NAME, settings, nil)
		obs.obs_data_release(settings)
		if filter == nil then
			log(obs.LOG_ERROR, "OBS did not create noise_suppress_filter")
			return
		end
		obs.obs_source_filter_add(src, filter)
		log(obs.LOG_INFO, "added stock RNNoise benchmark (not the spectral enhancer)")
	else
		local settings = obs.obs_source_get_settings(filter)
		obs.obs_data_set_string(settings, "method", "rnnoise")
		obs.obs_source_update(filter, settings)
		obs.obs_data_release(settings)
		obs.obs_source_set_enabled(filter, true)
	end
	-- Top of the list is applied first by current OBS, so this sits above Voice Match.
	obs.obs_source_filter_set_order(src, filter, MOVE_TOP)
	release_filter(filter)
end

-- Always honours the checkbox, including a second click on the same source.
local function apply(name, enable)
	if name == nil or name == "" then
		return
	end
	local src = obs.obs_get_source_by_name(name)
	if src == nil then
		log(obs.LOG_WARNING, "no source named " .. name)
		return
	end
	local has_rn, native_on = inspect(src)
	if enable and native_on then
		log(obs.LOG_WARNING, "Voice Isolation is enabled on this source. RNNoise will not be stacked.")
		if has_rn then
			remove_rn(src)
		end
		obs.obs_source_release(src)
		return
	end
	if enable then
		ensure_rn(src)
	elseif has_rn then
		remove_rn(src)
	end
	obs.obs_source_release(src)
end

function script_description()
	return "Adds OBS's stock RNNoise filter above other filters on one source. " ..
		"Benchmark only. Do not enable it together with Voice Isolation. " ..
		"The native enhancer is the Voice Isolation filter, which has no sliders."
end

function script_defaults(settings)
	obs.obs_data_set_default_string(settings, "source", "")
	obs.obs_data_set_default_bool(settings, "enable", false)
end

function script_properties()
	local props = obs.obs_properties_create()
	local list = obs.obs_properties_add_list(
		props, "source", "Audio source", obs.OBS_COMBO_TYPE_LIST, obs.OBS_COMBO_FORMAT_STRING)
	local sources = obs.obs_enum_sources()
	if sources ~= nil then
		for _, src in ipairs(sources) do
			if audio_source(src) then
				local name = obs.obs_source_get_name(src)
				obs.obs_property_list_add_string(list, name, name)
			end
		end
		obs.source_list_release(sources)
	end
	obs.obs_properties_add_bool(props, "enable", "Enable RNNoise benchmark")
	return props
end

function script_update(settings)
	local name = obs.obs_data_get_string(settings, "source")
	local enable = obs.obs_data_get_bool(settings, "enable")
	apply(name, enable)
end
