"""Loopback-only cue controller; standard library, no OBS dependency."""
import argparse, json, time, threading, secrets
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
ROOT = Path(__file__).resolve().parent
P = argparse.ArgumentParser(); P.add_argument('--episode', default='episodes/tutorial.json'); P.add_argument('--port', type=int, default=8765)
A = P.parse_args(); deck=json.loads((ROOT/A.episode).read_text(encoding='utf-8'))
KINDS={'chapter','keyword','fact','question','answer','diagram','clear','title','move','privacy'}
state={'i':-1,'token':secrets.token_hex(16),'start':time.time(),'log':ROOT/'cue-events.jsonl'}
lock=threading.Lock()
def log(e):
 with lock:
  with state['log'].open('a',encoding='utf-8') as f: f.write(json.dumps({'t':time.time(),'wall':round(time.time()-state['start'],3),**e})+'\n')
def apply(act,idx=None):
 with lock:
  n=len(deck['cues']); i=state['i']
  if act=='next': i=min(i+1,n-1)
  elif act=='prev': i=max(i-1,-1)
  elif act=='clear': i=-1
  elif act=='show': i=min(max(idx or 0,0),n-1)
  elif act=='jump': i=min(max(idx or 0,0),n-1)
  elif act=='mark': log({'action':'mark','i':i}); return {'ok':True,'i':i}
  else: return {'ok':False}
  state['i']=i; c=deck['cues'][i] if i>=0 else None
  log({'action':act,'i':i,'kind':c.get('kind') if c else None}); return {'ok':True,'i':i,'cue':c}
class H(BaseHTTPRequestHandler):
 def _send(self,code,body,ctype='application/json'):
  b=body.encode() if isinstance(body,str) else json.dumps(body).encode(); self.send_response(code); self.send_header('Content-Type',ctype); self.send_header('Content-Length',str(len(b))); self.send_header('Cache-Control','no-store'); self.end_headers(); self.wfile.write(b)
 def do_GET(self):
  if self.path=='/deck': self._send(200,{'token':state['token'],'title':deck.get('title'),'cues':deck['cues'],'i':state['i']})
  elif self.path=='/overlay': self._send(200,(ROOT/'overlay.html').read_text(encoding='utf-8'),'text/html')
  elif self.path=='/control': self._send(200,(ROOT/'control.html').read_text(encoding='utf-8'),'text/html')
  else: self._send(404,{'ok':False})
 def do_POST(self):
  if self.path!='/cue': self._send(404,{'ok':False}); return
  if self.headers.get('X-Cue-Token')!=state['token']: self._send(403,{'ok':False}); return
  ln=int(self.headers.get('Content-Length',0)); data=json.loads(self.rfile.read(ln) or b'{}')
  self._send(200,apply(data.get('action'),data.get('index')))
 def log_message(self,*_): pass
print(f'OBS cue deck on http://127.0.0.1:{A.port}  episode={A.episode}  cues={len(deck["cues"])}'); ThreadingHTTPServer(('127.0.0.1',A.port),H).serve_forever()
