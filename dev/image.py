"""Offline package construction for this exact vendor image. No device access."""
from pathlib import Path
from cram import Tree,read,w32,check,crc
import zipfile,hashlib,struct,json,sys,zlib
HERE=Path(__file__).resolve().parent
BASE='13a1ae69ed8a824cf5e1597a53ac0dd540ecaffd077b861b1d39e3fcfe71c258'
sha=lambda b:hashlib.sha256(b).hexdigest()
U=0x150000
ROOT=0x150040
WEB=0x14b0000
PRODUCT=0x1ff0000
PRODUCT_SUM=PRODUCT+23
PRODUCT_CRC=PRODUCT+50

def image_crc(d):
 # The last product FMH holds a whole-file CRC32 in this 32 MiB format.
 # Its own header checksum and CRC fields are excluded from the byte stream.
 check(len(d)==0x2000000, 'wrong length for X99WS161')
 v=memoryview(d)
 c=zlib.crc32(v[:PRODUCT_SUM])
 c=zlib.crc32(v[PRODUCT_SUM+1:PRODUCT_CRC],c)
 return zlib.crc32(v[PRODUCT_CRC+4:],c)

def check_product(d):
 h=d[PRODUCT:PRODUCT+64]
 check(h[:8]==b'$MODULE$' and h[24:32]==b'ast2400e' and h[62:64]==bytes.fromhex('aa55'),'product FMH identity')
 check(read(h,12)==65536 and read(h,16)==PRODUCT and read(h,36)==64 and read(h,40)==115,'product bounds')
 check(sum(h)%256==0,'product FMH checksum')
 check(read(d,PRODUCT_CRC)==image_crc(d),'whole-file CRC32 mismatch')
 check(d[PRODUCT+64:PRODUCT+64+len(b'FW_VERSION=1.16.1.65366')]==b'FW_VERSION=1.16.1.65366','product revision')

def finish_product(d):
 w32(d,PRODUCT_CRC,image_crc(d))
 d[PRODUCT_SUM]=(d[PRODUCT_SUM]-sum(d[PRODUCT:PRODUCT+64]))%256
 check_product(d)

def checkmodule(d,header,offset,size):
 h=d[header:header+64]
 check(h[:8]==b'$MODULE$' and not sum(h)%256 and read(h,16)==header,'FMH header')
 check(header+read(h,36)==offset and read(h,50)==crc(d[offset:offset+size]),'FMH module body')
 check(size<=read(h,40) and read(h,40)+offset<=header+read(h,12),'FMH bounds')
def firmware(d):
 check(len(d)==33554432,'length')
 check_product(d)
 u=d[U:ROOT];n=read(d,ROOT+4);w=read(d,WEB+4)
 check(u[:4]==bytes.fromhex('27051956') and n==int.from_bytes(u[12:16],'big'),'uImage size')
 check(crc(u[:4]+bytes(4)+u[8:])==int.from_bytes(u[4:8],'big') and crc(d[ROOT:ROOT+n])==int.from_bytes(u[24:28],'big'),'uImage CRC')
 checkmodule(d,0x140000,U,n+64);checkmodule(d,0x14a0000,WEB,w)
 check(n+ROOT<=0x12d0000 and w+WEB<=0x16a0000,'partition')
 return Tree(bytes(d[ROOT:ROOT+n])),Tree(bytes(d[WEB:WEB+w]))
def fm(d,p,size,force=False):
 if force:w32(d,p+40,size)
 start=p+read(d,p+36);w32(d,p+50,crc(d[start:start+size]))
 d[p+23]=(d[p+23]-sum(d[p:p+64]))%256
