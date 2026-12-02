"""Loopback-only cue controller; standard library, no OBS dependency."""
import argparse, json, time, threading, secrets
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
ROOT = Path(__file__).resolve().parent
P = argparse.ArgumentParser(); P.add_argument('--episode', default='episodes/tutorial.json'); P.add_argument('--port', type=int, default=8765)
A = P.parse_args(); deck=json.loads((ROOT/A.episode).read_text(encoding='utf-8'))
KINDS={'chapter','keyword','definition','contrast','sequence','diagram','question','quote','character','location','result'}
assert deck['theme'] in {'tutorial','teaching','reading','travel'}
assert isinstance(deck['cues'],list) and deck['cues']
for c in deck['cues']:
    assert c['kind'] in KINDS and isinstance(c['title'],str) and len(c['title'])<=100
    assert isinstance(c.get('body',[]),list) and len(c.get('body',[]))<=4
    assert all(isinstance(s,str) and len(s)<=140 for s in c.get('body',[]))
    assert 0<=c.get('seconds',0)<=120
    assert c.get('side','left') in {'left','right','center'}
lock=threading.Lock(); start=time.monotonic(); run=secrets.token_hex(6); index=-1; revision=0; expires=0; visible=False; log=ROOT/'cue-events.jsonl'; token=secrets.token_urlsafe(24)
def snapshot():
    return {'run':run,'revision':revision,'index':index,'visible':visible and (not expires or time.monotonic()<expires),'cue':deck['cues'][index] if index>=0 else None,'theme':deck['theme']}
class Handler(BaseHTTPRequestHandler):
    def respond(self, status, data, mime='application/json'):
        if not isinstance(data,bytes): data=json.dumps(data,ensure_ascii=False).encode()
        self.send_response(status); self.send_header('Content-Type',mime); self.send_header('Content-Length',str(len(data))); self.send_header('Cache-Control','no-store'); self.send_header('X-Content-Type-Options','nosniff'); self.end_headers(); self.wfile.write(data)
    def host_ok(self): return self.headers.get('Host') in (f'127.0.0.1:{A.port}',f'localhost:{A.port}')
    def do_GET(self):
        if not self.host_ok(): return self.respond(403,{'error':'host'})
        path=self.path.split('?')[0]
        if path in ('/','/control','/overlay'):
            name='overlay.html' if path=='/overlay' else 'control.html'; return self.respond(200,(ROOT/name).read_bytes(),'text/html; charset=utf-8')
        if path=='/deck': return self.respond(200,{'title':deck['title'],'cues':deck['cues'],'token':token})
        if path=='/state':
            with lock: return self.respond(200,snapshot())
        return self.respond(404,{'error':'not found'})
    def do_POST(self):
        global index,revision,expires,visible
        if not self.host_ok() or self.headers.get('X-Cue-Token')!=token: return self.respond(403,{'error':'token/host'})
        if self.path!='/cue': return self.respond(404,{'error':'not found'})
        try:
            n=int(self.headers.get('Content-Length','0')); assert 0<n<=1024
            req=json.loads(self.rfile.read(n)); action=req['action']
            with lock:
                if action=='next': target=min(index+1,len(deck['cues'])-1)
                elif action=='prev': target=max(index-1,0)
                elif action=='show': target=max(index,0)
                elif action=='jump': target=req['index']; assert type(target) is int and 0<=target<len(deck['cues'])
                elif action in ('clear','mark'): target=index
                else: raise ValueError('action')
                if action!='mark':
                    index=target; revision+=1; visible=action!='clear'
                    sec=deck['cues'][index].get('seconds',0) if visible else 0; expires=time.monotonic()+sec if sec else 0
                with log.open('a',encoding='utf-8') as f: f.write(json.dumps({'run':run,'wall_epoch':time.time(),'controller_elapsed_s':round(time.monotonic()-start,3),'action':action,'index':index,'title':deck['cues'][index]['title'] if index>=0 else None},ensure_ascii=False)+'\n')
                return self.respond(200,snapshot())
        except (ValueError,TypeError,KeyError,AssertionError): return self.respond(400,{'error':'invalid action'})
    def log_message(self,fmt,*args): pass
if __name__=='__main__':
    print(f'Control: http://127.0.0.1:{A.port}/control\nOverlay: http://127.0.0.1:{A.port}/overlay',flush=True)
    ThreadingHTTPServer(('127.0.0.1',A.port),Handler).serve_forever()
