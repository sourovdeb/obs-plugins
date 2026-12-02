-- API simulation only. This does not certify OBS rendering or Windows devices.
local root=arg[1] or './'
local sources, buttons, hooks={}, {}, {}
local collection='SD Studio Test'
local current=nil
local recording=false
local ns=0
local refs=0
local o={OBS_SOURCE_AUDIO=2,OBS_ALIGN_TOP=4,OBS_ALIGN_LEFT=1,OBS_BOUNDS_SCALE_INNER=2,LOG_INFO=1,LOG_WARNING=2,OBS_COMBO_TYPE_LIST=0,OBS_COMBO_FORMAT_STRING=0,OBS_TEXT_DEFAULT=0}
obslua=o
function script_path() return root end
local function ref(s) if s then refs=refs+1 end;return s end
function o.obs_get_source_by_name(n) return ref(sources[n]) end
function o.obs_source_release(s) refs=refs-1 end
function o.obs_data_create() return {} end
function o.obs_data_release() end
for _,k in ipairs({'string','int','bool','obj','array'}) do
 o['obs_data_set_'..k]=function(d,n,v) d[n]=v end
 o['obs_data_set_default_'..k]=function(d,n,v) if d[n]==nil then d[n]=v end end
end
function o.obs_data_get_string(d,n) return d[n] or '' end
function o.obs_data_get_int(d,n) return d[n] or 0 end
function o.obs_data_get_bool(d,n) return d[n] or false end
function o.obs_data_get_array(d,n) return d[n] or {} end
function o.obs_data_array_release() end
function o.obs_source_update(s,d) for k,v in pairs(d) do s.settings[k]=v end end
function o.obs_source_create(kind,n,d)
 local s={name=n,kind=kind,settings=d or {},muted=false,private={},flags=0}
 sources[n]=s;return ref(s)
end
function o.obs_source_get_output_flags(s) return s.flags end
function o.obs_source_get_name(s) return s.name end
function o.obs_source_muted(s) return s.muted end
function o.obs_source_set_muted(s,v) s.muted=v end
function o.obs_enum_sources() local a={} for _,s in pairs(sources) do a[#a+1]=s end;return a end
function o.source_list_release() end
function o.obs_get_output_source() return nil end
function o.obs_source_get_private_settings(s) return s.private end
function o.obs_scene_create(n) local s=o.obs_source_create('scene',n,{});s.items={};return s end
function o.obs_scene_release(s) o.obs_source_release(s) end
function o.obs_scene_from_source(s) return s.items and s or nil end
function o.obs_scene_get_source(s) return s end
function o.obs_scene_add(s,src) local i={source=src,visible=true};s.items[src.name]=i;return i end
function o.obs_scene_find_source(s,n) return s.items[n] end
for _,k in ipairs({'alignment','bounds','bounds_type','bounds_alignment','locked','visible'}) do
 o['obs_sceneitem_set_'..k]=function(i,v) i[k]=v end
end
function o.obs_sceneitem_set_pos(i,v) i.pos={x=v.x,y=v.y} end
function o.vec2() return {} end
function o.obs_video_info() return {} end
function o.obs_get_video_info(v) v.base_width=1920;v.base_height=1080;return true end
function o.obs_frontend_get_current_scene_collection() return collection end
function o.obs_frontend_set_current_scene(s) current=s end
function o.obs_frontend_get_current_scene() return ref(current) end
function o.obs_frontend_recording_active() return recording end
function o.obs_frontend_streaming_active() return false end
function o.obs_frontend_get_transitions() return {{name='Coupure',kind='cut_transition'}} end
function o.obs_source_get_id(s) return s.kind end
function o.obs_frontend_save() end
function o.obs_frontend_add_event_callback(fn) o.callback=fn end
function o.obs_frontend_remove_event_callback(fn) o.callback=nil end
function o.os_gettime_ns() return ns end
function o.script_log(_,msg) end
function o.obs_properties_create() return {} end
function o.obs_properties_add_list() return {} end
function o.obs_property_list_add_string() end
function o.obs_properties_add_text() end
function o.obs_properties_add_bool() end
function o.obs_properties_add_button(_,n,_,fn) buttons[n]=fn end
function o.obs_hotkey_register_frontend(n,_,fn) hooks[n]=fn;return n end
function o.obs_hotkey_load() end
function o.obs_hotkey_save() return {} end
function o.obs_hotkey_unregister(n) hooks[n]=nil end
local function input(n,audio)
 local s=o.obs_source_create('test',n,{});s.flags=audio and 2 or 0;o.obs_source_release(s);return s
end
local mic=input('SD Mic',true)
local camera=input('SD Camera',false)
local app=input('SD App',false)
local music=input('SD Music',true);music.muted=true
local hidden=input('Other hidden audio',true)
dofile(root..'studio.lua')
local d={};script_defaults(d);d.log_path='';script_load(d);script_properties()
local count=0
local function check(v,msg) assert(v,msg);count=count+1 end
buttons.build()
check(current.name=='SD · 00 Privacy','build enters slate')
check(mic.muted and hidden.muted,'build mutes all audio')
check(sources['SD · 00 Privacy'].items['SD · Graphics']==nil,'privacy excludes graphics')
check(sources['SD · 05 Compare'].items['SD · Graphics']~=nil,'compare graphic exists')
local total=0;for _ in pairs(sources) do total=total+1 end
buttons.build();local after=0;for _ in pairs(sources) do after=after+1 end
check(total==after,'build rerun creates nothing')
buttons.arm();buttons.resume();check(current.name=='SD · 00 Privacy','unchecked arm refused')
d.checked=true;script_update(d);buttons.arm();buttons.resume()
check(current.name=='SD · 06 Board','resume selects episode shot')
check(mic.muted,'resume keeps audio down')
buttons.open_mic();check(not mic.muted,'explicit mic opens')
buttons.next();check(sources['SD · Cue Title'].settings.text=='Present perfect','cue text')
ns=5000000000;script_tick(.033)
check(not sources['SD · 06 Board'].items['SD · Graphics'].visible,'timer hides graphic')
buttons.next();buttons.next();buttons.clear();buttons.next()
check(sources['SD · Cue Title'].settings.text=='Yes.','clear retains answer gate')
buttons.privacy();check(mic.muted and hidden.muted and music.muted,'privacy covers audio')
check(current.name=='SD · 00 Privacy','privacy cut')
check(current.private.transition=='Coupure','privacy override')
buttons.next();check(not sources['SD · 06 Board'].items['SD · Graphics'].visible,'no graphic during privacy')
current=sources['SD · 02 Screen'];script_tick(.033)
check(current.name=='SD · 00 Privacy','privacy latch defeats native scene change')
buttons.resume();check(mic.muted,'resume stays muted')
buttons.audio();check(not mic.muted and music.muted,'restore retains preexisting music mute')
collection='Other collection';local prev=current;buttons.privacy();check(current==prev,'collection scope')
collection='SD Studio Test';script_save(d);script_unload()
check(mic.muted,'unload mutes')
check(refs==0,'source references balanced: '..refs)
current=sources['SD · 01 Presenter'];mic.muted=false
script_load(d)
check(current.name=='SD · 00 Privacy' and mic.muted,'reload closes picture and microphone')
buttons.resume();check(current.name=='SD · 00 Privacy','reload requires Arm')
script_unload()
check(refs==0,'reload references balanced')
print(count..' adapter assertions passed (mock OBS)')
