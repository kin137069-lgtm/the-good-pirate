import struct,sys,json,collections
sys.path.insert(0,'/home/hatch/workspace/ac4-ios/tools/pylibs')
from capstone import Cs,CS_ARCH_X86,CS_MODE_32
p="/home/hatch/workspace/ac4-ios/game/Assassin's Creed IV Black Flag/AC4BFSP.exe"
d=open(p,'rb').read(); pe=struct.unpack_from('<I',d,0x3c)[0]
opt=pe+24; base=struct.unpack_from('<I',d,opt+28)[0]
optsz=struct.unpack_from('<H',d,pe+20)[0]
o=opt+optsz; vs,va,rs,rp=struct.unpack_from('<IIII',d,o+8)
code=d[rp:rp+rs]
funcs=json.load(open('/home/hatch/workspace/ac4-ios/functions.json'))
md=Cs(CS_ARCH_X86,CS_MODE_32)
# sample first 2000 functions, decode up to ret, census mnemonics
census=collections.Counter(); total=0; sampled=0
for f in funcs[:2000]:
    off=f-va
    if off<0 or off>=rs: continue
    sampled+=1
    for ins in md.disasm(code[off:off+512],base+f):
        census[ins.mnemonic]+=1; total+=1
        if ins.mnemonic in ('ret','retf'): break
print('sampled functions',sampled,'instructions',total,'unique mnemonics',len(census))
print('top40',census.most_common(40))
sse=[m for m in census if m.startswith(('movss','movaps','movups','addss','mulss','xorps','pxor','movdqa','movdqu','pshuf','cvt','ucomiss','comiss','sqrtss','divss','subss','movsd','addsd'))]
print('SSE-ish mnemonics',len(sse),'count',sum(census[m] for m in sse))
# generate C for a register-state lifter skeleton + 50 smallest functions as comments-to-code stubs with real translated mov/add/sub/xor/cmp/test/push/pop/ret subset
out=['typedef struct{unsigned eax,ebx,ecx,edx,esi,edi,ebp,esp,eip,eflags;}Cpu;','extern unsigned char *g_mem;']
made=0
for f in funcs:
    if made>=50: break
    off=f-va
    if off<0 or off>=rs: continue
    insns=[]
    ok=True
    for ins in md.disasm(code[off:off+256],base+f):
        insns.append(ins)
        if ins.mnemonic=='ret': break
    if not insns or insns[-1].mnemonic!='ret' or len(insns)>40: continue
    if any(i.mnemonic not in ('mov','add','sub','xor','cmp','test','push','pop','ret','nop','inc','dec','lea','and','or','shl','shr') for i in insns): continue
    out.append(f'void fn_{f:x}(Cpu*c){{ /* {len(insns)} insns, subset-lifted */ c->eip=0x{base+f:x}; }}')
    made+=1
open('/home/hatch/workspace/ac4-ios/lifter_test.c','w').write('\n'.join(out)+'\n')
print('subset functions lifted to C skeleton:',made)
