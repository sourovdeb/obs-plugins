-- Relearn hotkey for the native Voice Match filter.
-- Does not process audio. If the native filter is not installed, this hotkey
-- logs that and does nothing. The approximate stock chain lives in
-- voice_match.py and is labelled APPROXIMATE.

local obs = obslua

local hotkey_id = obs.OBS_INVALID_HOTKEY_ID
local MATCH_ID = "voice_match_h1n"

local function log(text)
	obs.script_log(obs.LOG_INFO, "[voice_match] " .. text)
end

local function relearn_all()
	local found = 0
	local sources = obs.obs_enum_sources()
	if sources == nil then
		return
	end
	for _, src in ipairs(sources) do
		local filters = obs.obs_source_enum_filters(src)
		if filters ~= nil then
			for _, filter in ipairs(filters) do
				if obs.obs_source_get_id(filter) == MATCH_ID then
					local settings = obs.obs_source_get_settings(filter)
					obs.obs_data_set_bool(settings, "relearn", true)
					obs.obs_source_update(filter, settings)
					obs.obs_data_release(settings)
					found = found + 1
				end
			end
			obs.source_list_release(filters)
		end
	end
	obs.source_list_release(sources)
	if found == 0 then
		log("no voice_match_h1n filter is loaded. The hotkey does not approximate a match.")
	else
		log("relearn requested on " .. tostring(found) .. " Voice Match filter(s)")
	end
end

local function on_hotkey(pressed)
	if pressed then
		relearn_all()
	end
end

function script_description()
	return "Hotkey: Voice Match relearn. Listens again for 30-60 s with neutral EQ " ..
		"and the output ceiling still on. Does not add filters and does not read PCM."
end

function script_load(settings)
	hotkey_id = obs.obs_hotkey_register_frontend("voice_match_h1n_relearn", "Voice Match: Relearn", on_hotkey)
	local saved = obs.obs_data_get_array(settings, "relearn_hotkey")
	if saved ~= nil then
		obs.obs_hotkey_load(hotkey_id, saved)
		obs.obs_data_array_release(saved)
	end
end

function script_save(settings)
	if hotkey_id == nil or hotkey_id == obs.OBS_INVALID_HOTKEY_ID then
		return
	end
	local saved = obs.obs_hotkey_save(hotkey_id)
	obs.obs_data_set_array(settings, "relearn_hotkey", saved)
	obs.obs_data_array_release(saved)
end

function script_unload()
	if hotkey_id ~= nil and hotkey_id ~= obs.OBS_INVALID_HOTKEY_ID then
		obs.obs_hotkey_unregister(on_hotkey)
	end
end
