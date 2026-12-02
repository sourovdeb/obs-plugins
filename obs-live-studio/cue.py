"""Call from a local macro runner; no third-party packages."""
import argparse,json,urllib.request
p=argparse.ArgumentParser();p.add_argument('action',choices=['next','prev','show','clear','mark','jump']);p.add_argument('index',type=int,nargs='?');p.add_argument('--port',type=int,default=8765);a=p.parse_args();base=f'http://127.0.0.1:{a.port}'
with urllib.request.urlopen(base+'/deck',timeout=2) as r: token=json.load(r)['token']
req=urllib.request.Request(base+'/cue',data=json.dumps({'action':a.action,'index':a.index}).encode(),headers={'Content-Type':'application/json','X-Cue-Token':token})
with urllib.request.urlopen(req,timeout=2) as r: print(r.read().decode())
