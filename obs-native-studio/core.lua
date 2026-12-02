-- OBS-independent cue policy. Times are monotonic show seconds.
local M={}
function M.new(deck)
 return {deck=deck,index=0,revision=0,visible=false,expires=0,gate=nil,privacy=true}
end
function M.clear(s)
 s.visible=false; s.expires=0; s.revision=s.revision+1
end
function M.take(s,i,now)
 if s.privacy or i<1 or i>#s.deck then return false end
 local c=s.deck[i]
 if c.requires and s.gate~=c.requires then return false end
 if c.gate then s.gate=c.gate elseif c.requires then s.gate=nil end
 s.index=i; s.revision=s.revision+1; s.visible=true
 s.expires=(c.seconds or 0)>0 and now+c.seconds or 0
 return true
end
function M.next(s,t) return M.take(s,s.index+1,t) end
function M.prev(s,t) return M.take(s,s.index-1,t) end
function M.repeat_cue(s,t)
 if s.index==0 or s.privacy then return false end
 -- Repeat does not reopen or bypass a question gate.
 local c=s.deck[s.index]
 s.visible=true; s.revision=s.revision+1
 s.expires=(c.seconds or 0)>0 and t+c.seconds or 0
 return true
end
function M.tick(s,t)
 if s.visible and s.expires>0 and t>=s.expires then M.clear(s); return true end
 return false
end
function M.privacy(s) M.clear(s); s.privacy=true end
function M.resume(s) M.clear(s); s.privacy=false end
return M
