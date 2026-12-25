"""Reproduce the RC13 Web-only update from the archived RC12 release."""
import sys,hashlib,stat,json,gzip,zlib,re
from pathlib import Path as P
import image as fw
from ui13 import ui,once
root=P(__file__).resolve().parents[1]
base='8fe7bc9ea6f25acbea54dce200ce46f1d67a141296b6b7bcbcad3d8f54af7eba'
def digest(b):return fw.sha(b)[:12]
def gz(b):
 out=gzip.compress(b,compresslevel=9,mtime=0)
 return out[:9]+b'\xff'+out[10:]
def web(w):
 cfg=json.loads((root/'dev/base.json').read_text())
 before={k[:-3]:gzip.decompress(v) for k,(m,g,v) in w.nodes.items() if k.endswith('.gz') and stat.S_ISREG(m)}
 old=cfg['aliases'];main='page/main.html'
 shadow=set(old.values())|set(cfg['compat'].values())
 for k,n in old.items():assert before[k]==before[n]
 d={k:v for k,v in before.items() if k not in shadow}
 d[main]=once(d[main],cfg['id'].encode(),b'22r13-BUILD_ID')
 ui(d)
 names={}
 for k,n in old.items():
  h=digest(d[k]);alias=re.sub(r'[a-f0-9]{12}(?=\.(html|css|js)$)',h,n)
  assert h in alias
  if k==main:
   marker='22r13-'+h;d[k]=once(d[k],b'22r13-BUILD_ID',marker.encode())
  if n!=alias:
   for j in list(d):d[j]=d[j].replace(n.rsplit('/',1)[1].encode(),alias.rsplit('/',1)[1].encode())
  names[k]=alias
 for k,b in d.items():
  if k=='page/h5_kvm_22r13.html':
   w.add(k+'.gz',gz(b),mode=w.nodes['page/h5_kvm_22r12.html.gz'][0])
  elif before[k]!=b:w.replace(k+'.gz',gz(b))
 for k,n in names.items():
  assert digest(d[k] if k!=main else d[k].replace(marker.encode(),b'22r13-BUILD_ID')) in n,k
  w.nodes[n+'.gz']=w.nodes[k+'.gz']
 compat={}
 for k,n in old.items():
  if n!=names[k] and k!=main:compat[k]=n
 for k,n in cfg['compat'].items():
  if n not in names.values():w.nodes[n+'.gz']=w.nodes[k+'.gz']
 for k,n in compat.items():w.nodes[n+'.gz']=w.nodes[k+'.gz']
 del w.nodes[old[main]+'.gz']
 assert before['lib/ns_inc.js']==d['lib/ns_inc.js']
 return dict(aliases=names,compat=compat,legacy=cfg['compat'],id=marker,fixed=cfg['fixed'],
    files=sorted(k for k in d if before.get(k)!=d[k]))
def build(source):
 assert __debug__ and fw.sha(source)==base
 r,w=fw.firmware(source)
 original=len(w.build());assets=web(w)
 neww=w.build(len(w.data))
 d=bytearray(source)
 d[fw.WEB:fw.WEB+len(neww)]=neww
 fw.fm(d,0x14a0000,len(neww));fw.finish_product(d)
 out=bytes(d)
 r2,w2=fw.firmware(out)
 assert r.nodes==r2.nodes and w.nodes==w2.nodes
 assert source[:0x14a0000]==out[:0x14a0000]
 assert source[0x16a0000:fw.PRODUCT]==out[0x16a0000:fw.PRODUCT]
 assert source[fw.PRODUCT+64:]==out[fw.PRODUCT+64:]
 return out,dict(sha256=fw.sha(out),source=base,length=len(out),crc32=f'{fw.image_crc(out):08X}',assets=assets,
  www_min=[original,len(w.build())],www_size=len(neww),webgo=fw.sha(r.get('usr/local/bin/webgo')),bridge=fw.sha(r.get('usr/local/bin/asmb8-h5')))
if __name__=='__main__':
 if not __debug__:raise RuntimeError()
 d,m=build(P(sys.argv[1]).read_bytes())
 if sys.argv[2]=='--check':assert d==P(sys.argv[3]).read_bytes()
 else:P(sys.argv[2]).write_bytes(d)
 print(json.dumps(m,indent=2))
