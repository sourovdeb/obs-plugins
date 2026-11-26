# Voice Match OBS helper.
#
# APPROXIMATE path only. This file is not the DSP. Loudness, EQ, dynamics and
# the true-peak limiter live in the C++ core (voice-match CLI and the
# voice_match_h1n filter). Do not send live PCM through a Python tick.
#
# Loaded inside OBS, the button below installs a neutral stock
# equalizer/compressor/gain/limiter chain ONLY when voice_match_h1n is absent.
# Those stock filters are sample-peak devices. They do not match the H1n
# profile and they are not a -2.0 dBTP true-peak guarantee.
#
# Offline, from a shell:
#   voice-match render --input in.wav --output out.wav --report report.json
#   voice-match verify --input out.wav --report report.json

try:
    import obspython as obs
except ImportError:
    obs = None

MATCH_ID = "voice_match_h1n"
PREFIX = "APPROXIMATE Voice Match"
CHAIN = (
    ("basic_eq_filter", PREFIX + " EQ", {}),
    ("compressor_filter", PREFIX + " compressor", {
        "ratio": 1.5, "threshold": -18.0, "attack_time": 12, "release_time": 120,
    }),
    ("gain_filter", PREFIX + " gain", {"db": 0.0}),
    ("limiter_filter", PREFIX + " limiter", {"threshold": -2.0, "release_time": 60}),
)


def _log(text):
    if obs is not None:
        obs.script_log(obs.LOG_INFO, "[voice_match.py] " + text)


def _filters(src):
    return obs.obs_source_enum_filters(src)


def _ids(src):
    found = []
    filters = _filters(src)
    if filters is None:
        return found
    for item in filters:
        found.append(obs.obs_source_get_id(item))
    obs.source_list_release(filters)
    return found


def _selected_source(settings):
    if settings is None:
        _log("script settings are not ready")
        return None
    name = obs.obs_data_get_string(settings, "source")
    if not name:
        _log("pick a source first")
        return None
    src = obs.obs_get_source_by_name(name)
    if src is None:
        _log("no source named " + name)
    return src


def install_approximate(props, prop, settings=None):
    del props, prop
    src = _selected_source(settings if settings is not None else _BUTTON_SETTINGS[0])
    if src is None:
        return False
    try:
        ids = _ids(src)
        if MATCH_ID in ids:
            _log("voice_match_h1n is already on this source. Not adding an APPROXIMATE stack.")
            return False
        for fid, name, values in CHAIN:
            existing = obs.obs_source_get_filter_by_name(src, name)
            if existing is not None:
                obs.obs_source_release(existing)
                continue
            data = obs.obs_data_create()
            for key, value in values.items():
                if isinstance(value, bool):
                    obs.obs_data_set_bool(data, key, value)
                elif isinstance(value, int) and not isinstance(value, bool):
                    obs.obs_data_set_int(data, key, value)
                elif isinstance(value, float):
                    obs.obs_data_set_double(data, key, value)
                else:
                    obs.obs_data_set_string(data, key, str(value))
            filt = obs.obs_source_create(fid, name, data, None)
            obs.obs_data_release(data)
            if filt is None:
                _log("OBS did not create " + fid + ". Nothing was claimed.")
                continue
            obs.obs_source_filter_add(src, filt)
            obs.obs_source_release(filt)
            _log("added " + name + " (" + fid + "). APPROXIMATE, not true-peak, not an H1n match.")
    finally:
        obs.obs_source_release(src)
    return True


def remove_approximate(props, prop, settings=None):
    del props, prop
    src = _selected_source(settings if settings is not None else _BUTTON_SETTINGS[0])
    if src is None:
        return False
    try:
        for _fid, name, _values in CHAIN:
            filt = obs.obs_source_get_filter_by_name(src, name)
            if filt is None:
                continue
            obs.obs_source_filter_remove(src, filt)
            obs.obs_source_release(filt)
            _log("removed " + name)
    finally:
        obs.obs_source_release(src)
    return True


_BUTTON_SETTINGS = [None]


def _install_button(props, prop):
    install_approximate(props, prop, _BUTTON_SETTINGS[0])
    return True


def _remove_button(props, prop):
    remove_approximate(props, prop, _BUTTON_SETTINGS[0])
    return True


def script_description():
    return (
        "APPROXIMATE stock filters, used only when the native Voice Match "
        "plugin is not on the source. Neutral EQ, mild compressor, 0 dB gain, "
        "stock limiter at -2 dB sample peak. Not a true-peak limiter and not "
        "the H1n match. Offline rendering is the voice-match CLI."
    )


def script_defaults(settings):
    obs.obs_data_set_default_string(settings, "source", "")


def script_load(settings):
    _BUTTON_SETTINGS[0] = settings


def script_update(settings):
    _BUTTON_SETTINGS[0] = settings


def script_properties():
    props = obs.obs_properties_create()
    sources = obs.obs_properties_add_list(
        props, "source", "Audio source", obs.OBS_COMBO_TYPE_LIST, obs.OBS_COMBO_FORMAT_STRING
    )
    listed = obs.obs_enum_sources()
    if listed is not None:
        for src in listed:
            flags = obs.obs_source_get_output_flags(src)
            if flags & obs.OBS_SOURCE_AUDIO:
                name = obs.obs_source_get_name(src)
                obs.obs_property_list_add_string(sources, name, name)
        obs.source_list_release(listed)
    obs.obs_properties_add_button(props, "install", "Install APPROXIMATE stock chain", _install_button)
    obs.obs_properties_add_button(props, "remove", "Remove APPROXIMATE stock chain", _remove_button)
    return props


if __name__ == "__main__":
    print(
        "voice_match.py is an OBS script, not the renderer.\n"
        "Use the voice-match CLI: profile | plan | render | verify.\n"
        "Output ceiling is -2.0 dBTP. --user-measurement selects -17.70 LUFS "
        "and does not relax that ceiling."
    )
