-- Run from obs_plugins with lua or texlua.
local owner = "sourovdeb.voice_engine.stage"
local ids = {
    noise_suppress_filter_v2 = true, basic_eq_filter = true,
    compressor_filter = true, gain_filter = true, limiter_filter = true,
}
local mic = { name = "Lav", uuid = "lav", filters = {}, flags = 2 }
local camera = { name = "Cam", uuid = "cam", filters = {}, flags = 1 }
local spare = { name = "Spare", uuid = "spare", filters = {}, flags = 3 }
local held, data_handles, lists = 0, 0, 0
local deny_attach, create_fail, noise_method
local function handle(obj)
    held = held + 1
    return obj
end
local function index(src, filter)
    for i, current in ipairs(src.filters) do
        if current == filter then return i end
    end
    return 0
end
local function enumerated(items)
    lists = lists + 1
    local result = {}
    for i, item in ipairs(items) do result[i] = handle(item) end
    return result
end
local function data(t)
    data_handles = data_handles + 1
    return t or {}
end
local function prop(props, name, label, value)
    local p = { description = label, value = value }
    props[name] = p
    return p
end
local function put(t, k, v) t[k] = v end
local function get(t, k) return t[k] end
local function filter(name, id)
    return { name = name, id = id, enabled = true, marker = {}, values = {} }
end
obslua = {
    LOG_INFO = 300, LOG_WARNING = 200, OBS_SOURCE_AUDIO = 2, OBS_SOURCE_TYPE_INPUT = 0,
    OBS_ORDER_MOVE_BOTTOM = 3, OBS_TEXT_INFO = 3, OBS_COMBO_TYPE_LIST = 2, OBS_COMBO_FORMAT_STRING = 3,
    obs_data_create = data, obs_data_release = function() data_handles = data_handles - 1 end,
    obs_data_set_string = put, obs_data_set_int = put, obs_data_set_double = put,
    obs_data_get_string = function(t, k) return t[k] or "" end,
    obs_data_get_double = get, obs_data_get_bool = get,
    obs_data_set_default_string = put, obs_data_set_default_bool = put, obs_data_set_default_double = put,
    obs_enum_sources = function() return enumerated({ camera, spare, mic }) end,
    obs_get_source_by_uuid = function(id)
        for _, src in ipairs({ camera, mic, spare }) do
            if src.uuid == id then return handle(src) end
        end
    end,
    source_list_release = function(items) lists = lists - 1; held = held - #items end,
    obs_source_release = function() held = held - 1 end,
    obs_source_get_id = function(f) return f.id end,
    obs_source_get_type = function() return 0 end,
    obs_source_get_output_flags = function(src) return src.flags end,
    obs_source_get_name = function(src) return src.name end,
    obs_source_get_uuid = function(src) return src.uuid end,
    obs_source_get_private_settings = function(f) return data(f.marker) end,
    obs_source_enum_filters = function(src) return enumerated(src.filters) end,
    obs_source_enabled = function(f) return f.enabled end,
    obs_source_set_enabled = function(f, active) f.enabled = active end,
    obs_source_get_display_name = function(id) if ids[id] then return id end end,
    obs_get_source_defaults = function() return data({ method = noise_method }) end,
    obs_source_create_private = function(id, name, settings)
        if id == create_fail then return nil end
        local f = filter(name, id)
        f.values = settings
        return handle(f)
    end,
    obs_source_filter_get_index = function(src, f) return index(src, f) - 1 end,
    obs_source_filter_add = function(src, f)
        if f.id ~= deny_attach then table.insert(src.filters, f) end
    end,
    obs_source_filter_remove = function(src, f) table.remove(src.filters, index(src, f)) end,
    obs_source_filter_set_order = function(src, f)
        table.remove(src.filters, index(src, f))
        table.insert(src.filters, f)
    end,
    obs_source_update = function(f, settings)
        for key, value in pairs(settings) do f.values[key] = value end
    end,
    obs_properties_create = function() return {} end,
    obs_properties_add_list = function(p, k, label) return prop(p, k, label, {}) end,
    obs_property_list_add_string = function(p, label, value) p.value[#p.value + 1] = { label, value } end,
    obs_properties_add_float_slider = prop, obs_properties_add_bool = prop,
    obs_properties_add_button = prop, obs_properties_add_text = prop,
    obs_properties_get = get,
    obs_property_set_description = function(p, label) p.description = label end,
    script_log = function() end,
}

dofile(arg[1] or "scripts/voice_engine.lua")
local cfg = {}
script_defaults(cfg)
script_update(cfg)
local ui = script_properties()
local function press(key, want)
    script_update(cfg)
    assert(ui[key].value(ui))
    assert(ui.status.description:find(want, 1, true), ui.status.description)
    assert(held == 0 and data_handles == 0 and lists == 0, "OBS handles leaked")
end
local function chain(src, expected)
    local names = {}
    for _, f in ipairs(src.filters) do names[#names + 1] = f.marker[owner] or "external" end
    assert(table.concat(names, " ") == expected, table.concat(names, " "))
end

assert(#ui.source_uuid.value == 3, "list shows two audio sources")
assert(#mic.filters == 0, "load never changes filters")
press("apply", "Choose your lav")
cfg.source_uuid = "cam"
press("apply", "unavailable")
cfg.source_uuid = "lav"
local vst = filter("High-pass", "vst_filter")
mic.filters = { vst }
press("apply", "Applied to Lav")
chain(mic, "external tone comp limit")
assert(mic.filters[2].values.low == 1.5)
assert(mic.filters[3].values.ratio == 2 and mic.filters[3].values.attack_time == 12)

cfg.noise = true
press("apply", "lacks RNNoise")
noise_method, cfg.trim = "rnnoise", 3
deny_attach = "gain_filter"
press("apply", "could not attach")
chain(mic, "external tone comp limit")
deny_attach = nil
create_fail = "gain_filter"
press("apply", "could not create")
chain(mic, "external tone comp limit")
create_fail = nil

press("apply", "Trim +3.0")
chain(mic, "external noise tone comp trim limit")
assert(mic.filters[2].values.method == "rnnoise")
press("apply", "Applied")
chain(mic, "external noise tone comp trim limit")
press("bypass", "Bypassed")
assert(vst.enabled)
for i = 2, 6 do assert(not mic.filters[i].enabled) end
cfg.noise, cfg.ratio, cfg.trim = false, 1, 0
press("apply", "Noise suppression off")
assert(not mic.filters[2].enabled and not mic.filters[4].enabled and not mic.filters[5].enabled)

local foreign = filter("Voice Engine | 01 Noise Suppression", "noise_suppress_filter_v2")
mic.filters[2].name = "Renamed by the user"
table.insert(mic.filters, foreign)
press("apply", "Filter name in use")
press("remove", "Removed")
chain(mic, "external external")
assert(mic.filters[2] == foreign and foreign.enabled)
foreign.name = "External RNNoise"
cfg.noise = true
press("apply", "before enabling Voice Engine noise suppression")
cfg.noise = false
table.insert(mic.filters, filter("VE 03 - Control", "compressor_filter"))
press("apply", "Disable the existing filter")
chain(mic, "external external external")
cfg.source_uuid = "spare"
press("apply", "Applied to Spare")
chain(spare, "tone limit")
chain(mic, "external external external")
press("remove", "Removed")
chain(spare, "")
print("Voice Engine controller checks passed")
