local root=arg[1] or './'
local C=dofile(root..'core.lua')
local decks=dofile(root..'decks.lua')
local n=0
local function check(v,msg) assert(v,msg); n=n+1 end
local s=C.new(decks.teaching)
check(not C.next(s,0),'privacy blocks cues')
C.resume(s)
check(not C.prev(s,0) and s.index==0,'previous at start')
check(not C.take(s,4,0),'answer before question')
check(C.next(s,0) and s.index==1,'chapter')
check(not C.tick(s,3.9),'hold duration')
check(C.tick(s,4) and not s.visible and s.index==1,'expiry does not advance')
check(C.next(s,5),'example')
check(C.next(s,6) and s.gate=='living','question opens gate')
C.clear(s)
check(s.gate=='living','clear preserves gate')
check(C.next(s,7) and s.gate==nil,'answer consumes gate')
check(C.repeat_cue(s,8),'repeat accepted answer')
check(C.next(s,9),'contrast')
local r=s.revision
check(not C.next(s,10) and s.revision==r,'end does not replay')
C.privacy(s)
check(not s.visible and not C.repeat_cue(s,11),'privacy clears and locks')
C.resume(s)
check(not s.visible and s.index==5,'resume does not resurrect graphic')
s=C.new(decks.reading);C.resume(s)
check(not C.repeat_cue(s,0),'repeat before start')
for _,deck in pairs(decks) do
 for _,c in ipairs(deck) do
  check(#c.title<=70,'title length')
  check(not c.requires or c.kind=='answer','answer gate contract')
  check((c.seconds or 0)>=0,'duration')
 end
end
print(n..' policy assertions passed')
