"""Offline checks on the finished image. No access to a device."""
from pathlib import Path as P
import sys,stat,hashlib,re,base64,gzip,json
sys.path.insert(0,str(P(__file__).resolve().parents[1]/'dev'))
from image import firmware,check_product,PRODUCT,WEB,sha
from build import base,digest
old,new=[P(n).read_bytes() for n in sys.argv[1:]]
m=json.loads((P(__file__).resolve().parents[1]/'evidence/build.json').read_text())
assert __debug__ and sha(old)==base==m['source'] and len(old)==len(new)==33554432
assert m['sha256']==sha(new)
r,w=firmware(old);r2,z=firmware(new)
assert r.nodes==r2.nodes
assert len(w.data)==len(z.data)
www=0x14a0000
for start,end in [(0,www),(www+64,WEB),(WEB+len(z.data),PRODUCT),(PRODUCT+64,len(old))]:
 assert new[start:end]==old[start:end]
for off in [www,PRODUCT]:
 delta=[k for k in range(64) if new[off+k]!=old[off+k]]
 assert delta and set(delta)<={23,50,51,52,53}
 print('PASS',hex(off),'modified FMH checksum fields only',delta)
for candidate in (old[:www]+new[www:PRODUCT]+old[PRODUCT:],old[:PRODUCT]+new[PRODUCT:]):
 try:check_product(candidate)
 except Exception as e:assert 'whole-file' in str(e),e
 else:raise AssertionError('expected incompatible pair')
print('PASS both single-section mixes fail whole-image CRC, exact RC12 needs both www and ast2400e')
for k,t in w.nodes.items():
 if not k.endswith('.gz') or k.startswith(('rpc/','certs/')):assert z.nodes[k]==t,k
print('PASS boot/root/osimage unchanged. All web RPC templates, certificates and uncompressed resources unchanged.')
a=m['assets'];main='page/main.html'
d={k[:-3]:gzip.decompress(v) for k,(mode,g,v) in z.nodes.items() if k.endswith('.gz') and stat.S_ISREG(mode)}
for ref in ['aliases','compat','legacy']:
 for k,n in a[ref].items():
  assert d[k]==d[n],n
  if ref=='aliases':assert digest(d[k] if k!=main else d[k].replace(a['id'].encode(),b'22r13-BUILD_ID')) in n,n
assert a['id'].encode() in d[main]
print('PASS gzip contents',len(d),'aliases current, RC12, legacy',*[len(a[k]) for k in ['aliases','compat','legacy']])
h=d['page/h5_kvm_22r13.html']
assert all(v==h for k,v in d.items() if k.startswith('page/h5_kvm_') or k=='page/jviewer_launch.html')
script=h.split(b'<script>')[1].split(b'</script>')[0]
assert b"script-src 'sha256-"+base64.b64encode(hashlib.sha256(script).digest())+b"'" in h
for name in a['files']:
 assert b'192.168.' not in d[name] and b'2.2 RC12' not in d[name],name
for k in ('index.html','page/h5_kvm_22r13.html'):assert b'rel="icon" href="data:image/svg+xml' in d[k]
assert not re.search(br'setRequestHeader\(["\'](Content-length|Connection)["\']',d['lib/xmit.js'],re.I)
assert b'logout.asp' not in d['impl/login_imp.js']
assert b"sessionRPC('logout')" not in d['index_imp.js'].split(b'function application_exit()')[1].split(b'/* end application')[0]
assert not re.search(br'\b(?:localStorage|sessionStorage|setInterval)\b',(P(__file__).resolve().parents[1]/'src/session.js').read_bytes())
print('PASS KVM aliases, inline script CSP, icons, fixed asset checks and logout handlers')
print('PASS',a['id'],sha(new))
