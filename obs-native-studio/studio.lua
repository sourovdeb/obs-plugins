-- OBS Windows Lua automation. No external process, server, or binary plugin.
local obs=obslua
local root=script_path()
local Core=dofile(root..'core.lua')
local decks=dofile(root..'decks.lua')
local P='SD · '
local names={'00 Privacy','01 Presenter','02 Screen','03 Screen Camera','04 Detail','05 Compare','06 Board','07 Reading','08 Travel','09 End'}
local state=Core.new(decks.teaching)
local episode='teaching'
local config={}
local hotkeys={}
local callbacks={}
local armed=false
local owned_collection=nil
local return_scene='01 Presenter'
local saved_mutes={}
local start_ns=0
local animation=1
local reduced_motion=false
local log_path=''
local function clock() return (obs.os_gettime_ns()-start_ns)/1000000000 end
local function active()
 return owned_collection~=nil and obs.obs_frontend_get_current_scene_collection()==owned_collection
end
local function with_source(name,fn)
 local s=obs.obs_get_source_by_name(name)
 if not s then return false end
 fn(s); obs.obs_source_release(s); return true
end
local function log(action)
 obs.script_log(obs.LOG_INFO,'Studio: '..action)
 if log_path=='' then return end
 local f=io.open(log_path,'a')
 if f then
  f:write(string.format('%s\t%.3f\t%s\t%d\t%s\n',os.date('!%Y-%m-%dT%H:%M:%SZ'),clock(),action,state.index,tostring(obs.obs_frontend_recording_active())))
  f:close()
 else obs.script_log(obs.LOG_WARNING,'Cannot write Studio log') end
end
local function scene_item(scene_name,source_name,fn)
 return with_source(P..scene_name,function(s)
  local sc=obs.obs_scene_from_source(s)
  local item=sc and obs.obs_scene_find_source(sc,source_name)
  if item then fn(item) end
 end)
end
local function visibility(scene_name,source_name,show)
 scene_item(scene_name,source_name,function(i) obs.obs_sceneitem_set_visible(i,show) end)
end
local function graphics(show)
 for i=2,#names do visibility(names[i],P..'Graphics',show) end
end
local function text(name,value)
 with_source(P..name,function(s)
  local d=obs.obs_data_create(); obs.obs_data_set_string(d,'text',value or '')
  obs.obs_source_update(s,d); obs.obs_data_release(d)
 end)
end
local function clear()
 if not active() then return end
 Core.clear(state); graphics(false); animation=1; log('clear')
end
local function mute_all(snapshot)
 local function mute(s)
  if bit.band(obs.obs_source_get_output_flags(s),obs.OBS_SOURCE_AUDIO)~=0 then
   local n=obs.obs_source_get_name(s)
   if snapshot and saved_mutes[n]==nil then saved_mutes[n]=obs.obs_source_muted(s) end
   obs.obs_source_set_muted(s,true)
  end
 end
 local sources=obs.obs_enum_sources()
 if sources then for _,s in ipairs(sources) do mute(s) end; obs.source_list_release(sources) end
 -- Explicitly cover global audio channels.
 for channel=1,5 do
  local s=obs.obs_get_output_source(channel)
  if s then mute(s); obs.obs_source_release(s) end
 end
end
local function cut_transition_name()
 local transitions=obs.obs_frontend_get_transitions()
 local found=nil
 if transitions then
  for _,s in ipairs(transitions) do
   if obs.obs_source_get_id(s)=='cut_transition' then found=obs.obs_source_get_name(s);break end
  end
  obs.source_list_release(transitions)
 end
 return found
end
local function cut_to(name)
 local cut_name=cut_transition_name()
 if not cut_name then log('Cut transition missing; audio stays muted');return false end
 local target=obs.obs_get_source_by_name(P..name)
 if not target then log('missing scene: '..name); return false end
 -- Scene-specific override also covers Studio Mode program cuts.
 local settings=obs.obs_source_get_private_settings(target)
 local old=obs.obs_data_get_string(settings,'transition')
 local duration=obs.obs_data_get_int(settings,'transition_duration')
 obs.obs_data_set_string(settings,'transition',cut_name)
 obs.obs_data_set_int(settings,'transition_duration',0)
 obs.obs_frontend_set_current_scene(target)
 -- Privacy retains Cut for native scene hotkeys too.
 if name~='00 Privacy' then
  obs.obs_data_set_string(settings,'transition',old)
  obs.obs_data_set_int(settings,'transition_duration',duration)
 end
 obs.obs_data_release(settings); obs.obs_source_release(target); return true
end
local function current_name()
 local s=obs.obs_frontend_get_current_scene()
 if not s then return '' end
 local n=obs.obs_source_get_name(s); obs.obs_source_release(s); return n
end
local function privacy()
 if not active() then return end
 if not state.privacy then
  local n=current_name()
  if n:sub(1,#P)==P and n~=P..'00 Privacy' then return_scene=n:sub(#P+1) end
  saved_mutes={}; mute_all(true)
 else mute_all(false) end
 Core.privacy(state); graphics(false); cut_to('00 Privacy'); log('privacy')
end
local function resume_picture()
 if not active() or not armed then return end
 if not state.privacy then return end
 if not cut_to(return_scene) then return end
 Core.resume(state); graphics(false); log('resume picture; audio remains muted')
end
local function restore_audio()
 if not active() or not armed or state.privacy then return end
 for n,m in pairs(saved_mutes) do with_source(n,function(s) obs.obs_source_set_muted(s,m) end) end
 saved_mutes={}; log('restore previous audio states')
end
local function open_mic()
 if not active() or not armed or state.privacy then return end
 with_source(config.mic,function(s) obs.obs_source_set_muted(s,false) end)
 log('microphone opened deliberately')
end
local function choose_scene(name)
 if not active() or not armed or state.privacy then return end
 clear()
 with_source(P..name,function(s) obs.obs_frontend_set_current_scene(s) end)
 log('scene '..name)
end
local function render()
 local c=state.deck[state.index]
 text('Cue Title',c.title); text('Cue Left',c.left); text('Cue Right',c.right)
 visibility('Graphics',P..'Divider',c.kind=='contrast')
 visibility('Graphics',P..'Cue Right',c.kind=='contrast')
 if config.follow then with_source(P..c.scene,function(s) obs.obs_frontend_set_current_scene(s) end) end
 graphics(true); animation=0; log('cue '..state.index)
end
local function cue(action)
 if not active() or not armed then return end
 local ok=Core[action](state,clock())
 if ok then render() else log('cue refused: '..action) end
end
local function make_source(kind,name,settings)
 local s=obs.obs_source_create(kind,P..name,settings,nil)
 if not s then error('Cannot create source: '..kind..' / '..name) end
 return s
end
local function add(sc,s,x,y,w,h)
 local item=obs.obs_scene_add(sc,s)
 if w then
  obs.obs_sceneitem_set_alignment(item,bit.bor(obs.OBS_ALIGN_TOP,obs.OBS_ALIGN_LEFT))
  local v=obs.vec2(); v.x=x;v.y=y;obs.obs_sceneitem_set_pos(item,v)
  v.x=w;v.y=h;obs.obs_sceneitem_set_bounds(item,v)
  obs.obs_sceneitem_set_bounds_type(item,obs.OBS_BOUNDS_SCALE_INNER)
  obs.obs_sceneitem_set_bounds_alignment(item,bit.bor(obs.OBS_ALIGN_TOP,obs.OBS_ALIGN_LEFT))
 end
 obs.obs_sceneitem_set_locked(item,true)
 return item
end
local function color(name,w,h,c)
 local d=obs.obs_data_create()
 obs.obs_data_set_int(d,'width',w);obs.obs_data_set_int(d,'height',h);obs.obs_data_set_int(d,'color',c)
 local s=make_source('color_source_v3',name,d);obs.obs_data_release(d);return s
end
local function label(name,value,size,width,height)
 local d=obs.obs_data_create();local font=obs.obs_data_create()
 obs.obs_data_set_string(font,'face','Arial');obs.obs_data_set_int(font,'size',size)
 obs.obs_data_set_obj(d,'font',font);obs.obs_data_release(font)
 obs.obs_data_set_string(d,'text',value);obs.obs_data_set_int(d,'color',0xFFFFFF)
 obs.obs_data_set_bool(d,'extents',true);obs.obs_data_set_bool(d,'extents_wrap',true)
 obs.obs_data_set_int(d,'extents_cx',width);obs.obs_data_set_int(d,'extents_cy',height)
 local s=make_source('text_gdiplus',name,d);obs.obs_data_release(d);return s
end
local function attach(sc,name,x,y,w,h)
 return with_source(name,function(s) add(sc,s,x,y,w,h) end)
end
local function build()
 if not obs.obs_frontend_get_current_scene_collection():match('^SD Studio') then log('Create a separate SD Studio collection first');return end
 if obs.obs_frontend_recording_active() or obs.obs_frontend_streaming_active() then log('Stop outputs before building');return end
 local vi=obs.obs_video_info()
 if not obs.obs_get_video_info(vi) or vi.base_width~=1920 or vi.base_height~=1080 then log('Set canvas to 1920x1080');return end
 -- Refuse collisions; reruns never overwrite an existing collection.
 for _,n in ipairs(names) do if with_source(P..n,function() end) then log('Already built; use Arm or another collection');return end end
 for _,n in ipairs({'Graphics','Background','Card','Divider','Cue Title','Cue Left','Cue Right','Slate','End Text'}) do
  if with_source(P..n,function() end) then log('Name collision: '..n);return end
 end
 if not cut_transition_name() then log('Add the built-in Cut transition first');return end
 local sources={}; local scenes={}
 local function keep(s) sources[#sources+1]=s;return s end
 local ok,err=pcall(function()
  local bg=keep(color('Background',1920,1080,0xFF171717))
  local card=keep(color('Card',1760,340,0xFF242424))
  local divider=keep(color('Divider',2,170,0xFFAAAAAA))
  local title=keep(label('Cue Title','',54,1640,80))
  local left=keep(label('Cue Left','',42,790,190))
  local right=keep(label('Cue Right','',42,790,190))
  local slate=keep(label('Slate','PAUSED\nAudio muted',60,1200,240))
  local ending=keep(label('End Text','Thank you',72,1400,240))
  local gfx=obs.obs_scene_create(P..'Graphics');scenes[#scenes+1]=gfx
  add(gfx,card,80,540,1760,340);add(gfx,title,120,565,1640,80)
  add(gfx,left,120,665,790,190);add(gfx,right,1010,665,790,190);add(gfx,divider,959,665,2,170)
  for _,n in ipairs(names) do
   local sc=obs.obs_scene_create(P..n);scenes[#scenes+1]=sc
   add(sc,bg,0,0,1920,1080)
   if n=='00 Privacy' then add(sc,slate,360,400,1200,240)
   else
    attach(sc,config.mic)
    attach(sc,config.app_audio)
    attach(sc,config.music)
    if n=='01 Presenter' then attach(sc,config.camera,0,0,1920,1080)
    elseif n=='02 Screen' or n=='04 Detail' then attach(sc,config.app,0,0,1920,1080)
    elseif n=='03 Screen Camera' then
     attach(sc,config.app,0,0,1920,1080);attach(sc,config.camera,1440,60,400,225)
    elseif n=='05 Compare' then
     attach(sc,config.before,80,80,850,450);attach(sc,config.after,990,80,850,450)
    elseif n=='06 Board' or n=='07 Reading' then attach(sc,config.camera,1320,60,520,390)
    elseif n=='08 Travel' then attach(sc,config.travel,0,0,1920,1080)
    elseif n=='09 End' then add(sc,ending,260,200,1400,240) end
    add(sc,obs.obs_scene_get_source(gfx),0,0,1920,1080)
   end
  end
 end)
 for _,sc in ipairs(scenes) do obs.obs_scene_release(sc) end
 for _,s in ipairs(sources) do obs.obs_source_release(s) end
 if not ok then log('Build failed: '..tostring(err));return end
 owned_collection=obs.obs_frontend_get_current_scene_collection()
 state=Core.new(decks[episode]);armed=false;saved_mutes={}
 mute_all(true);graphics(false);cut_to('00 Privacy')
 obs.obs_frontend_save();log('Built; bind hotkeys and run checks before Arm')
end
local function arm()
 if obs.obs_frontend_recording_active() or obs.obs_frontend_streaming_active() then log('Arm before starting outputs');return end
 if not with_source(P..'00 Privacy',function() end) then log('Build scenes first');return end
 if not config.checked then log('Complete acceptance checklist; tick checks completed');return end
 -- Bindings must exist in the intended scenes, not just the source registry.
 local required={{'mic','01 Presenter'},{'camera','01 Presenter'}}
 if episode=='tutorial' then
  required[#required+1]={'app','02 Screen'}
  required[#required+1]={'before','05 Compare'}
  required[#required+1]={'after','05 Compare'}
 elseif episode=='travel' then required[#required+1]={'travel','08 Travel'} end
 for _,binding in ipairs(required) do
  local found=false
  scene_item(binding[2],config[binding[1]],function() found=true end)
  if not found then log('Missing scene binding: '..binding[1]);return end
 end
 for _,n in ipairs(names) do
  if not with_source(P..n,function() end) then log('Missing scene: '..n);return end
 end
 owned_collection=obs.obs_frontend_get_current_scene_collection()
 state=Core.new(decks[episode]);start_ns=obs.os_gettime_ns();armed=true
 return_scene=decks[episode][1].scene
 mute_all(true);graphics(false);cut_to('00 Privacy');log('armed; show clock restarted')
end
function script_tick(seconds)
 if not active() then return end
 if state.privacy then
  mute_all(false)
  -- Native scene selection cannot silently defeat the privacy latch.
  if current_name()~=P..'00 Privacy' then cut_to('00 Privacy') end
  return
 end
 if Core.tick(state,clock()) then graphics(false);log('cue expired') end
 if state.visible and animation<1 then
  animation=reduced_motion and 1 or math.min(1,animation+seconds/0.25)
  local y=24*(1-animation)^3
  for i=2,#names do scene_item(names[i],P..'Graphics',function(item)
   local v=obs.vec2();v.x=0;v.y=y;obs.obs_sceneitem_set_pos(item,v)
  end) end
 end
end
local actions={
 {'next','Next cue',function() cue('next') end},
 {'prev','Previous cue',function() cue('prev') end},
 {'repeat','Repeat cue',function() cue('repeat_cue') end},
 {'clear','Clear graphic',clear},
 {'privacy','PRIVACY: cut and mute',privacy},
 {'resume','Resume picture (muted)',resume_picture},
 {'open_mic','Open microphone',open_mic},
 {'audio','Restore previous audio states',restore_audio},
 {'mark','Mark correction',function() if active() then log('MARK') end end},
}
for i=2,#names do
 local n=names[i]
 actions[#actions+1]={'scene'..(i-1),'Scene: '..n,function() choose_scene(n) end}
end
function script_description()
 return 'Studio v0.2 — Windows OBS. Build scenes, then complete SETUP.md. Arm before recording. Privacy latches until Resume picture. Audio restoration is separate. Show-clock marks are not recording timecodes.'
end
function script_defaults(d)
 local defaults={mic='SD Mic',camera='SD Camera',app='SD App',app_audio='SD App Audio',music='SD Music',before='SD Before',after='SD After',travel='SD Travel'}
 for k,v in pairs(defaults) do obs.obs_data_set_default_string(d,k,v) end
 obs.obs_data_set_default_string(d,'episode','teaching')
 obs.obs_data_set_default_bool(d,'follow',true)
 obs.obs_data_set_default_string(d,'log_path',root..'show-marks.tsv')
end
function script_update(d)
 for _,k in ipairs({'mic','camera','app','app_audio','music','before','after','travel'}) do config[k]=obs.obs_data_get_string(d,k) end
 config.follow=obs.obs_data_get_bool(d,'follow');config.checked=obs.obs_data_get_bool(d,'checked')
 reduced_motion=obs.obs_data_get_bool(d,'reduced_motion');log_path=obs.obs_data_get_string(d,'log_path')
 local ep=obs.obs_data_get_string(d,'episode')
 if decks[ep] and ep~=episode then
  if armed then privacy();armed=false end
  episode=ep;state=Core.new(decks[episode])
 end
end
function script_properties()
 local p=obs.obs_properties_create()
 local list=obs.obs_properties_add_list(p,'episode','Episode',obs.OBS_COMBO_TYPE_LIST,obs.OBS_COMBO_FORMAT_STRING)
 for _,n in ipairs({'teaching','tutorial','reading','travel'}) do obs.obs_property_list_add_string(list,n,n) end
 for _,k in ipairs({'mic','camera','app','app_audio','music','before','after','travel'}) do obs.obs_properties_add_text(p,k,'Existing source: '..k,obs.OBS_TEXT_DEFAULT) end
 obs.obs_properties_add_bool(p,'follow','Cues select scenes')
 obs.obs_properties_add_bool(p,'reduced_motion','Disable cue movement')
 obs.obs_properties_add_bool(p,'checked','Acceptance checks completed on this computer')
 obs.obs_properties_add_text(p,'log_path','Show-clock TSV path',obs.OBS_TEXT_DEFAULT)
 obs.obs_properties_add_button(p,'build','1. Build scenes once',function() build();return false end)
 obs.obs_properties_add_button(p,'arm','2. Arm show (mutes audio)',function() arm();return false end)
 for _,a in ipairs(actions) do
  local fn=a[3];obs.obs_properties_add_button(p,a[1],a[2],function() fn();return false end)
 end
 return p
end
local function bootstrap()
 local name=obs.obs_frontend_get_current_scene_collection()
 if name:match('^SD Studio') and with_source(P..'00 Privacy',function() end) then
  owned_collection=name; armed=false; state=Core.new(decks[episode]); saved_mutes={}
  mute_all(true); graphics(false); cut_to('00 Privacy'); log('collection loaded into privacy; Arm required')
 else owned_collection=nil; armed=false end
end
local function frontend_event(event)
 if event==obs.OBS_FRONTEND_EVENT_FINISHED_LOADING or event==obs.OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED then bootstrap() end
end
function script_load(d)
 start_ns=obs.os_gettime_ns();script_update(d)
 for _,a in ipairs(actions) do
  local fn=a[3];local cb=function(pressed) if pressed then fn() end end
  callbacks[#callbacks+1]=cb
  local id=obs.obs_hotkey_register_frontend('sd.studio.'..a[1],'Studio: '..a[2],cb)
  hotkeys[a[1]]=id;local arr=obs.obs_data_get_array(d,'key_'..a[1]);obs.obs_hotkey_load(id,arr);obs.obs_data_array_release(arr)
 end
 obs.obs_frontend_add_event_callback(frontend_event)
 bootstrap()
 log('loaded; not armed')
end
function script_save(d)
 for name,id in pairs(hotkeys) do
  local arr=obs.obs_hotkey_save(id);obs.obs_data_set_array(d,'key_'..name,arr);obs.obs_data_array_release(arr)
 end
end
function script_unload()
 obs.obs_frontend_remove_event_callback(frontend_event)
 if active() then privacy() end
 for _,id in pairs(hotkeys) do obs.obs_hotkey_unregister(id) end
end
