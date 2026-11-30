-- Voice Engine 0.6
-- This script does not read PCM and cannot run the lav DSP.
-- If voice_match_h1n is installed, Apply creates that filter and, when asked,
-- voice_isolation_spectral. Stock OBS filters are an APPROXIMATE fallback
-- only, and the log says so. Do not stack RNNoise on the spectral isolator.
--
-- Reference ownership: obs_enum_sources and obs_source_enum_filters return
-- lists (release once). obs_get_source_by_name and obs_source_get_filter_by_name
-- each return one strong reference (release once).

local obs = obslua
local bitlib = require("bit")

local NATIVE_ISO = "voice_isolation_spectral"
local NATIVE_MATCH = "voice_match_h1n"
local NAME_ISO = "VE Native Isolation"
local NAME_MATCH = "VE Native Match"
local STOCK = {
	"VE 01 - Isolation",
	"VE 02 - Tone",
	"VE 03 - Control",
	"VE 04 - Gain",
	"VE 05 - Limiter",
}
local TARGET = -17.92
local AUDIO_FLAG = obs.OBS_SOURCE_AUDIO or 2

local cfg = {
	source = "",
	depth = 75,
	presence = 75,
	control = 45,
	isolation = true,
	measured = "",
}

local function log(text)
	obs.script_log(obs.LOG_INFO, "[Voice Engine] " .. text)
end

local function clamp(v, a, b)
	return math.max(a, math.min(b, v))
end

local function id_known(id)
	local name = obs.obs_source_get_display_name(id)
	return name ~= nil and name ~= ""
end

local function release_filter(filter)
	if filter ~= nil then
		obs.obs_source_release(filter)
	end
end

local function with_source(fn)
	if cfg.source == "" then
		log("Select a microphone first.")
		return false
	end
	local src = obs.obs_get_source_by_name(cfg.source)
	if src == nil then
		log("Source not found: " .. cfg.source)
		return false
	end
	local ok, err = pcall(fn, src)
	obs.obs_source_release(src)
	if not ok then
		log("ERROR: " .. tostring(err))
	end
	return false
end

local function remove_named(src, name)
	local filter = obs.obs_source_get_filter_by_name(src, name)
	if filter ~= nil then
		obs.obs_source_filter_remove(src, filter)
		release_filter(filter)
	end
end

local function native_iso_enabled(src)
	local on = false
	local filters = obs.obs_source_enum_filters(src)
	if filters ~= nil then
		for _, filter in ipairs(filters) do
			if obs.obs_source_get_id(filter) == NATIVE_ISO and obs.obs_source_enabled(filter) then
				on = true
			end
		end
		obs.source_list_release(filters)
	end
	return on
end

local function set_fields(settings, values)
	for k, v in pairs(values) do
		if type(v) == "string" then
			obs.obs_data_set_string(settings, k, v)
		elseif type(v) == "boolean" then
			obs.obs_data_set_bool(settings, k, v)
		elseif type(v) == "number" then
			if k == "depth" or k == "presence" or k == "control" or k == "attack_time" or k == "release_time" then
				obs.obs_data_set_int(settings, k, math.floor(v + 0.5))
			else
				obs.obs_data_set_double(settings, k, v)
			end
		end
	end
end

local function ensure(src, name, id, values, enabled)
	local filter = obs.obs_source_get_filter_by_name(src, name)
	if filter ~= nil and obs.obs_source_get_id(filter) ~= id then
		release_filter(filter)
		error("Name collision: " .. name)
	end
	local settings = obs.obs_data_create()
	set_fields(settings, values)
	if filter == nil then
		if not id_known(id) then
			obs.obs_data_release(settings)
			return nil
		end
		filter = obs.obs_source_create_private(id, name, settings)
		if filter == nil or obs.obs_source_get_id(filter) ~= id then
			release_filter(filter)
			obs.obs_data_release(settings)
			return nil
		end
		obs.obs_source_filter_add(src, filter)
	end
	obs.obs_source_update(filter, settings)
	obs.obs_data_release(settings)
	obs.obs_source_set_enabled(filter, enabled and true or false)
	if obs.obs_source_filter_set_order ~= nil and obs.OBS_ORDER_MOVE_BOTTOM ~= nil then
		obs.obs_source_filter_set_order(src, filter, obs.OBS_ORDER_MOVE_BOTTOM)
	end
	release_filter(filter)
	return true
end

local function must(src, name, id, values, enabled)
	if ensure(src, name, id, values, enabled) == nil then
		error("Filter unavailable: " .. name .. " (" .. id .. ")")
	end
end

local function apply_native(src)
	for _, name in ipairs(STOCK) do
		remove_named(src, name)
	end
	local iso_state = "off"
	if id_known(NATIVE_ISO) then
		must(src, NAME_ISO, NATIVE_ISO, {}, cfg.isolation)
		iso_state = cfg.isolation and "on" or "present, disabled"
	elseif cfg.isolation then
		iso_state = "native isolation missing"
	end
	must(src, NAME_MATCH, NATIVE_MATCH, {
		depth = cfg.depth,
		presence = cfg.presence,
		control = cfg.control,
	}, true)
	log(string.format(
		"Native chain on %s. Depth %d, Presence %d, Control %d. Isolation %s.",
		cfg.source, cfg.depth, cfg.presence, cfg.control, iso_state
	))
	log("Order should be isolation, then voice match, then nothing else. Lav guard is inside the DLL: plosive and expander follow Control, de-esser follows Presence. Not a Dolby product. The eye bypass skips the sync-offset update.")
end

local function apply_stock(src)
	log("APPROXIMATE. voice_match_h1n is not installed, so the lav DSP is not running. The 3-band EQ cannot put a mud cut at 320 Hz. The limiter is sample-peak at -2 dBFS, not -2 dBTP.")
	local measured = tonumber(cfg.measured)
	if measured ~= nil and (measured < -65 or measured > 0) then
		error("Measured LUFS must be between -65 and 0.")
	end
	local gain = 0
	if measured ~= nil then
		gain = clamp(TARGET - measured, -12, 12)
	end
	local spectral = native_iso_enabled(src)
	if cfg.isolation and not spectral then
		local id = id_known("noise_suppress_filter_v2") and "noise_suppress_filter_v2" or "noise_suppress_filter"
		must(src, STOCK[1], id, { method = "rnnoise" }, true)
		log("RNNoise is only the fallback. Do not also enable voice_isolation_spectral.")
	else
		local filter = obs.obs_source_get_filter_by_name(src, STOCK[1])
		if filter ~= nil then
			obs.obs_source_set_enabled(filter, false)
			release_filter(filter)
		end
		if cfg.isolation and spectral then
			log("Spectral isolation is already on. RNNoise was not added.")
		end
	end
	local depth_db = (cfg.depth / 100.0) * 4.5
	local presence_db = (cfg.presence / 100.0) * 4.5
	local ratio = 1.0 + (cfg.control / 100.0) * 2.0
	must(src, STOCK[2], "basic_eq_filter", { low = depth_db, mid = 0, high = presence_db }, true)
	must(src, STOCK[3], "compressor_filter", {
		ratio = ratio,
		threshold = -18,
		attack_time = 12,
		release_time = 120,
		output_gain = 0,
		sidechain_source = "none",
	}, cfg.control > 0)
	must(src, STOCK[4], "gain_filter", { db = gain }, measured ~= nil)
	must(src, STOCK[5], "limiter_filter", { threshold = -2, release_time = 60 }, true)
	log(string.format(
		"APPROXIMATE on %s: low %.2f dB, high %.2f dB, ratio %.2f, gain %.2f dB. Mid stays 0. Disable any other compressor or limiter on this source, then record a test.",
		cfg.source, depth_db, presence_db, ratio, gain
	))
end

local function apply()
	return with_source(function(src)
		if id_known(NATIVE_MATCH) then
			apply_native(src)
		else
			apply_stock(src)
		end
	end)
end

local function remove_filters()
	return with_source(function(src)
		remove_named(src, NAME_ISO)
		remove_named(src, NAME_MATCH)
		for _, name in ipairs(STOCK) do
			remove_named(src, name)
		end
		log("Voice Engine filters removed from " .. cfg.source)
	end)
end

function script_description()
	return table.concat({
		"Voice Engine 0.6",
		"Three sliders: Depth, Presence, Control. Defaults 75 / 75 / 45.",
		"Apply uses the native filters when voice_match_h1n is installed. The plosive duck, 6.8 kHz de-esser and gentle expander are inside that filter, not in this script.",
		"Without the plugin, Apply builds stock OBS filters and labels them APPROXIMATE. That path is not an H1n match and not true-peak safe.",
		"Chain: isolation, then voice match, then nothing that changes gain. Not a Dolby product. Not speaker separation.",
		"Drawbacks to listen for: dull S, shortened breaths, a thump on a low voice, and extra rumble if a noisy lav is matched before it is isolated.",
	}, "\n")
end

function script_defaults(settings)
	obs.obs_data_set_default_int(settings, "depth", 75)
	obs.obs_data_set_default_int(settings, "presence", 75)
	obs.obs_data_set_default_int(settings, "control", 45)
	obs.obs_data_set_default_bool(settings, "isolation", true)
	obs.obs_data_set_default_string(settings, "measured", "")
end

function script_update(settings)
	cfg.source = obs.obs_data_get_string(settings, "source")
	cfg.depth = clamp(obs.obs_data_get_int(settings, "depth"), 0, 100)
	cfg.presence = clamp(obs.obs_data_get_int(settings, "presence"), 0, 100)
	cfg.control = clamp(obs.obs_data_get_int(settings, "control"), 0, 100)
	cfg.isolation = obs.obs_data_get_bool(settings, "isolation")
	cfg.measured = obs.obs_data_get_string(settings, "measured")
end

function script_properties()
	local props = obs.obs_properties_create()
	local list = obs.obs_properties_add_list(
		props, "source", "Microphone / audio source", obs.OBS_COMBO_TYPE_EDITABLE, obs.OBS_COMBO_FORMAT_STRING
	)
	local sources = obs.obs_enum_sources()
	if sources ~= nil then
		for _, src in ipairs(sources) do
			local flags = obs.obs_source_get_output_flags(src)
			if bitlib.band(flags, AUDIO_FLAG) ~= 0 then
				local name = obs.obs_source_get_name(src)
				obs.obs_property_list_add_string(list, name, name)
			end
		end
		obs.source_list_release(sources)
	end
	obs.obs_properties_add_int_slider(props, "depth", "Depth", 0, 100, 1)
	obs.obs_properties_add_int_slider(props, "presence", "Presence", 0, 100, 1)
	obs.obs_properties_add_int_slider(props, "control", "Control", 0, 100, 1)
	obs.obs_properties_add_bool(props, "isolation", "Voice isolation (native if installed)")
	obs.obs_properties_add_text(props, "measured", "Measured LUFS, stock fallback only", obs.OBS_TEXT_DEFAULT)
	obs.obs_properties_add_button(props, "apply", "Apply / update", apply)
	obs.obs_properties_add_button(props, "remove", "Remove Voice Engine filters", remove_filters)
	return props
end
