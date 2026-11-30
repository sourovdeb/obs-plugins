-- Voice Engine 1.1. Stock OBS filters only. This file does not run the lav DSP.
-- The native filter voice_match_h1n on branch lav-clean-0.6 does: plosive duck,
-- 6.8 kHz de-esser, and a gentle expander, on Depth / Presence / Control.
-- Use this script only when that DLL is not installed. Do not stack it on the DLL.

-- Voice Engine 1.1. Uses OBS's built-in filters.
local obs = obslua
local owner_key = "sourovdeb.voice_engine.stage"
local status = "Choose your lav source and click Apply."
local cfg

local stages = {
    { key = "noise", name = "Voice Engine | 01 Noise Suppression", id = "noise_suppress_filter_v2" },
    { key = "tone", name = "Voice Engine | 02 Tone", id = "basic_eq_filter" },
    { key = "comp", name = "Voice Engine | 03 Compressor", id = "compressor_filter" },
    { key = "trim", name = "Voice Engine | 04 Output Trim", id = "gain_filter" },
    { key = "limit", name = "Voice Engine | 05 Limiter", id = "limiter_filter" },
}

local controls = {
    { key = "body", label = "Body / lows (dB)", default = 1.5, min = -4, max = 4, step = 0.5 },
    { key = "mid", label = "Midrange (dB)", default = 0, min = -3, max = 3, step = 0.5 },
    { key = "high", label = "Highs (dB)", default = 0, min = -4, max = 4, step = 0.5 },
    { key = "ratio", label = "Compression ratio (1 = off)", default = 2, min = 1, max = 4, step = 0.1 },
    { key = "threshold", label = "Compression threshold (dBFS)", default = -18, min = -36, max = -8, step = 1 },
    { key = "trim", label = "Output trim (dB)", default = 0, min = -12, max = 6, step = 0.5 },
}

local by_key = {}
local reserved_names = {}
local conflicts = {
    noise_suppress_filter = true, noise_gate_filter = true,
    expander_filter = true, upward_compressor_filter = true,
    voice_match_h1n = true, voice_isolation_spectral = true,
}
for _, stage in ipairs(stages) do
    by_key[stage.key] = stage
    reserved_names[stage.name] = stage
    conflicts[stage.id] = true
end

local function fail(message)
    error(message, 0)
end

local function is_audio_input(source)
    local flag = obs.OBS_SOURCE_AUDIO
    return obs.obs_source_get_type(source) == obs.OBS_SOURCE_TYPE_INPUT
        and math.floor(obs.obs_source_get_output_flags(source) / flag) % 2 == 1
end

local function owned_stage(filter)
    local settings = obs.obs_source_get_private_settings(filter)
    if not settings then return nil end
    local stage = by_key[obs.obs_data_get_string(settings, owner_key)]
    obs.obs_data_release(settings)
    if stage and obs.obs_source_get_id(filter) == stage.id then
        return stage
    end
end

local function inspect(filters)
    local existing = {}
    local external_noise
    for _, filter in ipairs(filters) do
        local stage = owned_stage(filter)
        local name = obs.obs_source_get_name(filter)
        local id = obs.obs_source_get_id(filter)
        if reserved_names[name] and reserved_names[name] ~= stage then
            fail("Filter name in use: " .. name .. ". Rename it in OBS Filters.")
        elseif stage then
            if existing[stage.key] then
                fail("Duplicate Voice Engine stages. Remove Voice Engine filters and apply again.")
            end
            existing[stage.key] = filter
        elseif obs.obs_source_enabled(filter) then
            if id == "noise_suppress_filter" or id == by_key.noise.id then
                external_noise = name
            elseif conflicts[id] then
                fail("Disable the existing filter “" .. name .. "” in OBS Filters, then apply again.")
            end
        end
    end
    if cfg.noise and external_noise then
        fail("Disable “" .. external_noise .. "” before enabling Voice Engine noise suppression.")
    end
    return existing
end

local function settings_for_stage(values)
    local settings = obs.obs_data_create()
    for key, value in pairs(values) do
        if type(value) == "string" then
            obs.obs_data_set_string(settings, key, value)
        elseif key == "attack_time" or key == "release_time" then
            obs.obs_data_set_int(settings, key, value)
        else
            obs.obs_data_set_double(settings, key, value)
        end
    end
    return settings
end

local function has_rnnoise()
    local defaults = obs.obs_get_source_defaults(by_key.noise.id)
    if not defaults then return false end
    -- OBS v2 defaults to RNNoise on builds that include it, including RNNoise-only builds.
    local available = obs.obs_data_get_string(defaults, "method") == "rnnoise"
    obs.obs_data_release(defaults)
    return available
end

local function add_filters(source, plan)
    for _, item in ipairs(plan) do
        if item.created then
            obs.obs_source_filter_add(source, item.created)
            item.attached = obs.obs_source_filter_get_index(source, item.created) >= 0
            if not item.attached then
                fail("OBS could not attach " .. item.stage.name .. ".")
            end
        end
    end
end

local function apply(source, filters)
    local existing = inspect(filters)
    if cfg.noise and not has_rnnoise() then
        fail("This OBS build lacks RNNoise. Uncheck Noise suppression and click Apply.")
    end

    local values = {
        noise = { method = "rnnoise" },
        tone = { low = cfg.body, mid = cfg.mid, high = cfg.high },
        comp = { ratio = cfg.ratio, threshold = cfg.threshold, attack_time = 12,
            release_time = 120, output_gain = 0, sidechain_source = "none" },
        trim = { db = cfg.trim },
        limit = { threshold = -4, release_time = 60 },
    }
    local enabled = {
        noise = cfg.noise,
        tone = cfg.body ~= 0 or cfg.mid ~= 0 or cfg.high ~= 0,
        comp = cfg.ratio > 1,
        trim = cfg.trim ~= 0,
        limit = true,
    }

    local plan = {}
    local ok, err = pcall(function()
        for _, stage in ipairs(stages) do
            local filter = existing[stage.key]
            if enabled[stage.key] or filter then
                local item = { stage = stage, filter = filter }
                plan[#plan + 1] = item
                if enabled[stage.key] then
                    item.settings = settings_for_stage(values[stage.key])
                end
                if not filter then
                    if not obs.obs_source_get_display_name(stage.id) then
                        fail("OBS filter unavailable: " .. stage.id .. ".")
                    end
                    filter = obs.obs_source_create_private(stage.id, stage.name, item.settings)
                    item.created = filter
                    item.filter = filter
                    if not filter or obs.obs_source_get_id(filter) ~= stage.id then
                        fail("OBS could not create " .. stage.name .. ".")
                    end
                    obs.obs_source_set_enabled(filter, false)
                    local marker = obs.obs_source_get_private_settings(filter)
                    if not marker then fail("OBS could not mark " .. stage.name .. ".") end
                    obs.obs_data_set_string(marker, owner_key, stage.key)
                    obs.obs_data_release(marker)
                end
            end
        end
        -- Build and attach disabled stages before touching the previous chain.
        add_filters(source, plan)
    end)
    if ok then
        for _, item in ipairs(plan) do
            local key = item.stage.key
            if item.settings and not item.created then
                obs.obs_source_update(item.filter, item.settings)
            end
            -- OBS applies audio in filter-list order. Moving each stage down
            -- in plan order puts the limiter after trim and other filters.
            obs.obs_source_filter_set_order(source, item.filter, obs.OBS_ORDER_MOVE_BOTTOM)
            obs.obs_source_set_enabled(item.filter, enabled[key])
        end
    end
    for _, item in ipairs(plan) do
        if item.settings then obs.obs_data_release(item.settings) end
        if item.created then
            if not ok and item.attached then obs.obs_source_filter_remove(source, item.created) end
            obs.obs_source_release(item.created)
        end
    end
    if not ok then fail(err) end

    return string.format("Applied to %s. Trim %+.1f dB. Noise suppression %s.",
        obs.obs_source_get_name(source), cfg.trim, cfg.noise and "on" or "off")
end

local function change_owned(source, filters, remove)
    local count = 0
    for _, filter in ipairs(filters) do
        if owned_stage(filter) then
            if remove then
                obs.obs_source_filter_remove(source, filter)
            else
                obs.obs_source_set_enabled(filter, false)
            end
            count = count + 1
        end
    end
    local name = obs.obs_source_get_name(source)
    if count == 0 then return "No Voice Engine filters on " .. name .. "." end
    if remove then return "Removed Voice Engine filters from " .. name .. "." end
    return "Bypassed on " .. name .. ". Click Apply to restore processing."
end

local function run(props, action)
    local source, filters
    local ok, message = pcall(function()
        if not cfg or cfg.source == "" then fail("Choose your lav source first.") end
        source = obs.obs_get_source_by_uuid(cfg.source)
        if not source or not is_audio_input(source) then
            fail("Audio source unavailable. Reopen Tools > Scripts and select your lav.")
        end
        filters = obs.obs_source_enum_filters(source) or {}
        return action(source, filters)
    end)
    if filters then obs.source_list_release(filters) end
    if source then obs.obs_source_release(source) end
    status = ok and message or ("Voice Engine: " .. tostring(message))
    obs.script_log(ok and obs.LOG_INFO or obs.LOG_WARNING, status)
    obs.obs_property_set_description(obs.obs_properties_get(props, "status"), status)
    return true
end

function script_description()
    return "Voice Engine 1.1 | Lav microphone processing\n"
        .. "Choose the mic and click Apply. Click Bypass to compare, then Apply to restore.\n"
        .. "OBS filters do the processing. Settings take effect when you click Apply."
end

function script_defaults(settings)
    obs.obs_data_set_default_string(settings, "source_uuid", "")
    obs.obs_data_set_default_bool(settings, "noise", false)
    for _, control in ipairs(controls) do
        obs.obs_data_set_default_double(settings, control.key, control.default)
    end
end

function script_update(settings)
    cfg = {
        source = obs.obs_data_get_string(settings, "source_uuid"),
        noise = obs.obs_data_get_bool(settings, "noise"),
    }
    for _, control in ipairs(controls) do
        local value = obs.obs_data_get_double(settings, control.key)
        if value ~= value then value = control.default end
        cfg[control.key] = math.max(control.min, math.min(control.max, value))
    end
end

function script_properties()
    local props = obs.obs_properties_create()
    local list = obs.obs_properties_add_list(props, "source_uuid", "Microphone / audio input",
        obs.OBS_COMBO_TYPE_LIST, obs.OBS_COMBO_FORMAT_STRING)
    obs.obs_property_list_add_string(list, "Choose an audio input", "")
    local sources = obs.obs_enum_sources()
    local choices = {}
    if sources then
        for _, source in ipairs(sources) do
            if is_audio_input(source) then
                choices[#choices + 1] = {
                    name = obs.obs_source_get_name(source), uuid = obs.obs_source_get_uuid(source),
                }
            end
        end
        obs.source_list_release(sources)
    end
    table.sort(choices, function(a, b) return a.name:lower() < b.name:lower() end)
    for _, choice in ipairs(choices) do
        obs.obs_property_list_add_string(list, choice.name, choice.uuid)
    end

    for _, control in ipairs(controls) do
        obs.obs_properties_add_float_slider(props, control.key, control.label,
            control.min, control.max, control.step)
    end
    obs.obs_properties_add_bool(props, "noise", "Noise suppression (RNNoise)")
    obs.obs_properties_add_button(props, "apply", "Apply / restore", function(p) return run(p, apply) end)
    obs.obs_properties_add_button(props, "bypass", "Bypass for comparison", function(p)
        return run(p, function(source, filters) return change_owned(source, filters, false) end)
    end)
    obs.obs_properties_add_button(props, "remove", "Remove Voice Engine filters", function(p)
        return run(p, function(source, filters) return change_owned(source, filters, true) end)
    end)
    obs.obs_properties_add_text(props, "status", status, obs.OBS_TEXT_INFO)
    return props
end
