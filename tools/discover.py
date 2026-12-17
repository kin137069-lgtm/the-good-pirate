import struct,sys,collections
sys.path.insert(0,'/home/hatch/workspace/ac4-ios/tools/pylibs')
from capstone import Cs,CS_ARCH_X86,CS_MODE_32,CS_GRP_JUMP,CS_GRP_RET
from capstone.x86 import *
p="/home/hatch/workspace/ac4-ios/game/Assassin's Creed IV Black Flag/AC4BFSP.exe"
d=open(p,'rb').read()
pe=struct.unpack_from('<I',d,0x3c)[0]
nsec=struct.unpack_from('<H',d,pe+6)[0]
optsz=struct.unpack_from('<H',d,pe+20)[0]
opt=pe+24
entry=struct.unpack_from('<I',d,opt+16)[0]
base=struct.unpack_from('<I',d,opt+28)[0]
secs=[]
for i in range(nsec):
    o=opt+optsz+i*40
    name=d[o:o+8].rstrip(b'\0').decode()
    vs,va,rs,rp=struct.unpack_from('<IIII',d,o+8)
    secs.append((name,va,vs,rp,rs))
text=[s for s in secs if s[0]=='.text'][0]
_,tva,tvs,trp,trs=text
code=d[trp:trp+trs]
def rva2off(rva):
    for name,va,vs,rp,rs in secs:
        if va<=rva<va+max(vs,rs): return rp+(rva-va)
print('sections',[(s[0],hex(s[1]),round(s[2]/1e6,1)) for s in secs])
dd=opt+96
for i,label in enumerate(['export','import','resource','exception','security','reloc','debug','arch','globalptr','tls','loadcfg']):
    rva,sz=struct.unpack_from('<II',d,dd+i*8)
    if rva: print('dir',label,hex(rva),sz)
# seeds: entry + vtable-like pointers in .rdata/.data pointing into .text
seeds={entry}
ptr_targets=collections.Counter()
for name,va,vs,rp,rs in secs:
    if name not in ('.rdata','.data'): continue
    raw=d[rp:rp+rs]
    for off in range(0,len(raw)-4,4):
        v=struct.unpack_from('<I',raw,off)[0]-base
        if tva<=v<tva+trs:
            ptr_targets[v]+=1
print('pointer targets into .text (unique):',len(ptr_targets))
seeds.update(ptr_targets.keys())

# Pass 2 seeds: exports, TLS callbacks, prologues after padding
exp_rva,exp_sz=struct.unpack_from('<II',d,dd+0)
eo=rva2off(exp_rva)
if eo:
    nfunc=struct.unpack_from('<I',d,eo+20)[0]
    addr_funcs=struct.unpack_from('<I',d,eo+28)[0]
    fo=rva2off(addr_funcs)
    for i in range(nfunc):
        v=struct.unpack_from('<I',d,fo+i*4)[0]
        if tva<=v<tva+trs: seeds.add(v)
    print('export seeds',nfunc)
tls_rva,tls_sz=struct.unpack_from('<II',d,dd+9*8)
to=rva2off(tls_rva)
if to:
    cb_va=struct.unpack_from('<I',d,to+12)[0]-base
    co=rva2off(cb_va)
    if co:
        i=0
        while True:
            v=struct.unpack_from('<I',d,co+i*4)[0]
            if not v: break
            seeds.add(v-base); i+=1
        print('tls callbacks',i)
pro=0
for off in range(1,trs-3):
    if code[off-1] in (0xCC,0x90) and code[off:off+3]==b'\x55\x8b\xec':
        seeds.add(tva+off); pro+=1
print('prologue seeds',pro)

md=Cs(CS_ARCH_X86,CS_MODE_32); md.detail=True
visited=bytearray(trs)
functions=set(); call_targets=set(); indirect_call=0; indirect_jmp=0; insn_count=0
work=list(seeds)
# recursive descent per seed as function start; follow direct jumps/calls
while work:
    start=work.pop()
    if start in functions: continue
    if not (tva<=start<tva+trs): continue
    functions.add(start)
    stack=[start]
    while stack:
        rva=stack.pop()
        while tva<=rva<tva+trs:
            off=rva-tva
            if visited[off]: break
            insns=list(md.disasm(code[off:off+16],base+rva,count=1))
            if not insns: break
            ins=insns[0]; insn_count+=1
            for k in range(ins.size):
                if off+k<trs: visited[off+k]=1
            nxt=rva+ins.size
            if ins.id==X86_INS_CALL:
                if ins.operands and ins.operands[0].type==X86_OP_IMM:
                    tgt=ins.operands[0].imm-base
                    if tva<=tgt<tva+trs:
                        call_targets.add(tgt)
                        if tgt not in functions: work.append(tgt)
                else: indirect_call+=1
                rva=nxt; continue
            if ins.id==X86_INS_JMP:
                if ins.operands and ins.operands[0].type==X86_OP_IMM:
                    tgt=ins.operands[0].imm-base
                    if tva<=tgt<tva+trs: stack.append(tgt)
                else: indirect_jmp+=1
                break
            if ins.group(CS_GRP_JUMP):  # conditional
                if ins.operands and ins.operands[0].type==X86_OP_IMM:
                    tgt=ins.operands[0].imm-base
                    if tva<=tgt<tva+trs: stack.append(tgt)
                rva=nxt; continue
            if ins.id in (X86_INS_RET,X86_INS_RETF) or ins.group(CS_GRP_RET):
                break
            rva=nxt
cov=sum(visited)
print(f"functions (seeds+call targets reached): {len(functions)}")
print(f"direct call targets: {len(call_targets)}")
print(f"instructions decoded: {insn_count}")
print(f".text coverage: {cov}/{trs} = {cov/trs*100:.1f}%")
print(f"indirect calls: {indirect_call}, indirect jumps: {indirect_jmp}")
import json
json.dump(sorted(functions),open('/home/hatch/workspace/ac4-ios/functions.json','w'))
