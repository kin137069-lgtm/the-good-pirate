#!/usr/bin/env python3
"""Bulk-seed vtable neighbourhoods of unknown indirect targets:
find .rdata slots holding the VA, seed text pointers +-32..64 slots.
Usage: bulk_seed.py 0xVA [0xVA...]  (appends build/boot/extra_seeds.txt)"""
import struct,sys,os
ROOT=os.path.join(os.path.dirname(__file__),'..')
d=open(os.path.join(ROOT,"game/Assassin's Creed IV Black Flag/AC4BFSP.exe"),'rb').read()
pe=struct.unpack_from('<I',d,0x3c)[0]; n=struct.unpack_from('<H',d,pe+6)[0]
opt=struct.unpack_from('<H',d,pe+20)[0]; secs=[]
for i in range(n):
 o=pe+24+opt+i*40; vs,va,rs,rp=struct.unpack_from('<IIII',d,o+8)
 secs.append((d[o:o+8],va,vs,rp,rs))
def r32(va):
 r=va-0x400000
 for name,sva,vs,rp,rs in secs:
  if sva<=r<sva+rs-4: return struct.unpack_from('<I',d,rp+r-sva)[0]
 return 0
targets={int(x,16) for x in sys.argv[1:]}; hits=[]
for name,sva,vs,rp,rs in secs:
 if name.startswith(b'.text'): continue
 for off in range(0,rs-4,4):
  v=struct.unpack_from('<I',d,rp+off)[0]
  if v in targets: hits.append((v,0x400000+sva+off))
seeds=set(targets)
for v,at in hits:
 for i in range(-32,64):
  x=r32(at+4*i)
  if 0x401000<=x<0x1e3a000: seeds.add(x)
path=os.path.join(ROOT,'build/boot/extra_seeds.txt')
existing=set(open(path).read().split())
new=[f'0x{v:08x}' for v in sorted(seeds) if f'0x{v:08x}' not in existing]
with open(path,'a') as f:
 f.write('# bulk seeds around '+','.join(hex(b) for a,b in hits)+'\n')
 if new: f.write('\n'.join(new)+'\n')
print('hits',[(hex(a),hex(b)) for a,b in hits],'added',len(new))
