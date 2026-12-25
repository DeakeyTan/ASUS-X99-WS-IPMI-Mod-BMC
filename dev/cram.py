"""CramFS v2 little-endian for the two pinned filesystems. No mounts."""
import struct,stat,zlib
from pathlib import Path
def check(ok,label):
 if not ok:raise ValueError(label)
def align(n,k):return (n+k-1)//k*k
def crc(b):return zlib.crc32(b)
def read(b,n=0):return struct.unpack_from('<I',b,n)[0]
def w32(d,n,v):struct.pack_into('<I',d,n,v)
class Tree:
 def __init__(self,source):
  self.data=source
  self.nodes={};self.blobs={};self.blocks=0
  check(source[:4]==b'E=\xcd(' and read(source,4)==len(source) and read(source,8)==3,'CramFS format')
  check(read(source,32)==crc(source[:32]+bytes(4)+source[36:]),'CramFS CRC')
  self.walk(64,'')
  check(self.blocks==read(source,40) and len(self.nodes)==read(source,44),'count')
 def walk(self,pos,base):
  b=self.data
  meta,size,ptr=struct.unpack_from('<III',b,pos);n=4*(ptr&63);data=(ptr>>6)*4
  length=size&0xffffff;name=b[pos+12:pos+12+n].rstrip(b'\0').decode()
  check('/' not in name and name not in ('.','..') and (name or pos==64),'unsafe name')
  key=(base+'/'+name).lstrip('/')
  check(key not in self.nodes,'duplicate')
  kind=stat.S_IFMT(meta)
  self.nodes[key]=(meta,size>>24,b'')
  if kind==stat.S_IFDIR:
   i=data
   while i<data+length:i=self.walk(i,key)
   check(i==data+length,'directory')
  elif kind in (stat.S_IFREG,stat.S_IFLNK):
   pages=(length+4095)//4096;start=data+4*pages;plain=bytearray();chunks=[]
   for stop in struct.unpack_from('<%dI'%pages,b,data):
    check(start<stop<=len(b),'block')
    chunks.append(b[start:stop]);part=zlib.decompress(chunks[-1]);start=stop
    check(len(part)==min(4096,length-len(plain)),'page length')
    plain+=part
   check(len(plain)==length,'file length')
   value=bytes(plain)
   if value not in self.blobs:self.blocks+=pages;self.blobs[value]=chunks
   self.nodes[key]=(meta,size>>24,value)
  else:self.nodes[key]=(meta,size>>24,length)
  return pos+12+n
 def get(self,key):return self.nodes[key][2]
 def replace(self,key,value):
  m,g,_=self.nodes[key]
  check(stat.S_ISREG(m),'replace file')
  self.nodes[key]=(m,g,value)
 def add(self,key,value,mode=0o100755):
  check(key not in self.nodes,'new file')
  self.nodes[key]=(mode,0,value)
 def build(self,pad_to=0):
  children={k:[] for k,(m,g,b) in self.nodes.items() if stat.S_ISDIR(m)}
  for k in self.nodes:
   if k:children[k.rpartition('/')[0]].append(k)
  out=bytearray(self.data[:64]);index={};order=[]
  def record(key):
   m,g,v=self.nodes[key];name=key.rpartition('/')[2].encode()
   n=align(len(name),4);index[key]=len(out)
   size=0 if stat.S_ISDIR(m) else (len(v) if isinstance(v,bytes) else v)
   check(size<1<<24 and n<=252,'size')
   out.extend(struct.pack('<III',m,(g<<24)|size,n//4)+name+bytes(n-len(name)))
  def set_offset(key):
   i=index[key]+8
   check(len(out)%4==0 and len(out)<(1<<28),'offset')
   w32(out,i,read(out,i)|(len(out)<<4))
  def directory(key):
   order.append(key)
   if key not in children or not children[key]:return
   start=len(out);set_offset(key)
   names=sorted(children[key],key=lambda k:k.encode())
   for k in names:record(k)
   w32(out,index[key]+4,(self.nodes[key][1]<<24)|(len(out)-start))
   for k in names:directory(k)
  record('');directory('')
  blocks=0;done={}
  for key in order:
   m,g,v=self.nodes[key]
   if not isinstance(v,bytes) or not v:continue
   if v in done:
    i=index[key]+8;w32(out,i,read(out,i)|(done[v]<<4));continue
   set_offset(key);pos=done[v]=len(out)
   chunks=self.blobs.get(v)
   if chunks is None:chunks=[zlib.compress(v[i:i+4096],6) for i in range(0,len(v),4096)]
   blocks+=len(chunks);out+=bytes(4*len(chunks))
   for chunk in chunks:out+=chunk;w32(out,pos,len(out));pos+=4
   out+=bytes(-len(out)%4)
  size=align(len(out),4096)
  if pad_to:check(size<=pad_to,'reserved length');size=pad_to
  out.extend(bytes(size-len(out)))
  for p,v in [(4,size),(32,0),(40,blocks),(44,len(self.nodes))]:w32(out,p,v)
  w32(out,32,crc(out));return bytes(out)
