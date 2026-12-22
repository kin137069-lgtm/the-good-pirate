#!/usr/bin/env python3
"""AC4 x86 -> C lifter (phase 3: integer + SSE + x87 + atomics + fs:/TEB
+ import-IAT calls + jump-table switches + reachable-set extents).

Decodes functions from functions.json (RVA list) in AC4BFSP.exe and lifts a
solid integer/control-flow subset to C with explicit Cpu state. Unsupported
instructions become ac4_todo() markers (counted, abort at runtime) - never
silently wrong code. Generated code is derived from the original executable:
local/private only, never publish.
"""
import argparse, collections, json, struct, sys, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', '..', 'tools', 'pylibs'))
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from capstone.x86 import *

EXE = os.path.join(os.path.dirname(__file__), '..', '..', 'game',
                   "Assassin's Creed IV Black Flag", 'AC4BFSP.exe')
FUNCS = os.path.join(os.path.dirname(__file__), '..', '..', 'functions.json')

REG32 = {X86_REG_EAX:'eax',X86_REG_EBX:'ebx',X86_REG_ECX:'ecx',X86_REG_EDX:'edx',
         X86_REG_ESI:'esi',X86_REG_EDI:'edi',X86_REG_EBP:'ebp',X86_REG_ESP:'esp'}
REG16 = {X86_REG_AX:'eax',X86_REG_BX:'ebx',X86_REG_CX:'ecx',X86_REG_DX:'edx',
         X86_REG_SI:'esi',X86_REG_DI:'edi',X86_REG_BP:'ebp',X86_REG_SP:'esp'}
REG8LO = {X86_REG_AL:'eax',X86_REG_BL:'ebx',X86_REG_CL:'ecx',X86_REG_DL:'edx'}
REG8HI = {X86_REG_AH:'eax',X86_REG_BH:'ebx',X86_REG_CH:'ecx',X86_REG_DH:'edx'}

def load_pe(path):
    d = open(path,'rb').read()
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe+6)[0]
    optsz = struct.unpack_from('<H', d, pe+20)[0]
    opt = pe+24
    base = struct.unpack_from('<I', d, opt+28)[0]
    secs = []
    for i in range(nsec):
        o = opt+optsz+i*40
        name = d[o:o+8].rstrip(b'\0').decode('latin1')
        vs,va,rs,rp = struct.unpack_from('<IIII', d, o+8)
        secs.append((name,va,vs,rp,rs))
    text = [s for s in secs if s[0]=='.text'][0]
    return d, base, text, secs

SEGREG = {X86_REG_CS:'seg_cs',X86_REG_DS:'seg_ds',X86_REG_ES:'seg_es',
          X86_REG_SS:'seg_ss',X86_REG_FS:'seg_fs',X86_REG_GS:'seg_gs'}
# TEB offsets lifted (phase 3 census: game reads fs:[0] SEH, fs:[0x2c] TLS;
# standard fields also modeled). Unknown fs: offsets stay counted TODOs.
TEB_KNOWN = {0x00,0x04,0x08,0x0c,0x10,0x14,0x18,0x1c,0x20,0x24,0x28,0x2c,0x30,0x34}

class Lifter:
    def __init__(self, base, imports=None, pe_data=None, secs=None, funcs=None):
        self.base = base
        self.todo = collections.Counter()
        self.tmp = 0
        self.imports = imports or {}      # iat_va -> [dll,name]
        self.pe_data = pe_data; self.secs = secs or []
        self.funcs = funcs or set()       # known function-start RVAs
        self.jumptables = 0; self.jumptable_targets = 0
    def pe_r32va(self, va):
        rva = va - self.base
        for n,sva,vs,rp,rs in self.secs:
            if sva <= rva < sva+rs:
                return struct.unpack_from('<I', self.pe_data, rp+(rva-sva))[0]
        return None
    def jump_table_targets(self, ins):
        """jmp dword ptr [idx*4 + table] -> list of target VAs in .text."""
        if ins.mnemonic!='jmp' or not ins.operands: return None
        op = ins.operands[0]
        if op.type!=X86_OP_MEM: return None
        m = op.mem
        if not (m.index and m.scale==4 and m.disp and not m.base): return None
        text = [x for x in self.secs if x[0]=='.text']
        if not text: return None
        _,tva,_,_,trs = text[0]
        targets = []
        for i in range(1024):
            v = self.pe_r32va(m.disp + i*4)
            if v is None or not (self.base+tva <= v < self.base+tva+trs): break
            targets.append(v)
        return targets or None
    def fresh(self):
        self.tmp += 1
        return f't{self.tmp}'
    # ---- operand rendering ----
    def reg_read(self, reg):
        if reg in REG32: return f'c->{REG32[reg]}'
        if reg in REG16: return f'ac4_get_lo16(c->{REG16[reg]})'
        if reg in REG8LO: return f'ac4_get_lo8(c->{REG8LO[reg]})'
        if reg in REG8HI: return f'ac4_get_hi8(c->{REG8HI[reg]})'
        if reg == X86_REG_EIP: return 'c->eip'
        if reg in SEGREG: return f'c->{SEGREG[reg]}'
        return None
    def reg_write(self, reg, expr):
        if reg in REG32: return f'c->{REG32[reg]} = (uint32_t)({expr});'
        if reg in REG16: return f'c->{REG16[reg]} = ac4_set_lo16(c->{REG16[reg]}, {expr});'
        if reg in REG8LO: return f'c->{REG8LO[reg]} = ac4_set_lo8(c->{REG8LO[reg]}, {expr});'
        if reg in REG8HI: return f'c->{REG8HI[reg]} = ac4_set_hi8(c->{REG8HI[reg]}, {expr});'
        if reg in SEGREG: return f'c->{SEGREG[reg]} = (uint16_t)({expr});'
        return None
    def fs_disp(self, op):
        """Known fs:[disp] TEB offset, else None (counted TODO upstream)."""
        if op.type!=X86_OP_MEM: return None
        m = op.mem
        if m.segment!=X86_REG_FS or m.base or m.index: return None
        disp = m.disp & 0xffffffff
        if disp in TEB_KNOWN or 0xe10 <= disp < 0xf10: return disp
        return None
    def addr_expr(self, op):
        m = op.mem
        if m.segment == X86_REG_FS:
            disp = self.fs_disp(op)
            return f'(ac4_teb_base(c) + 0x{disp:x}u)' if disp is not None else None
        if m.segment not in (0, X86_REG_DS, X86_REG_SS, X86_REG_ES):
            return None  # gs etc: TODO
        parts = []
        if m.base:
            r = self.reg_read(m.base)
            if r is None: return None
            parts.append(r)
        if m.index:
            r = self.reg_read(m.index)
            if r is None: return None
            parts.append(f'({r} * {m.scale})')
        if m.disp:
            parts.append(f'({m.disp & 0xffffffff}u)')
        if not parts: parts.append('0u')
        return '(uint32_t)(' + ' + '.join(parts) + ')'
    def op_read(self, op):
        if op.type == X86_OP_REG:
            return self.reg_read(op.reg)
        if op.type == X86_OP_IMM:
            return f'({op.imm & 0xffffffff}u)'
        if op.type == X86_OP_MEM:
            disp = self.fs_disp(op)
            if disp is not None:
                if op.size in (1,2,4): return f'ac4_teb_r{op.size*8}(c, 0x{disp:x}u)'
                return None
            if op.mem.segment == X86_REG_FS: return None
            a = self.addr_expr(op)
            if a is None: return None
            if op.size == 1: return f'mem_r8(c, {a})'
            if op.size == 2: return f'mem_r16(c, {a})'
            if op.size == 4: return f'mem_r32(c, {a})'
            return None
        return None
    def op_write(self, op, expr):
        if op.type == X86_OP_REG:
            return self.reg_write(op.reg, expr)
        if op.type == X86_OP_MEM:
            disp = self.fs_disp(op)
            if disp is not None:
                if op.size in (1,2,4):
                    cast = {1:'uint8_t',2:'uint16_t',4:'uint32_t'}[op.size]
                    return f'ac4_teb_w{op.size*8}(c, 0x{disp:x}u, ({cast})({expr}));'
                return None
            if op.mem.segment == X86_REG_FS: return None
            a = self.addr_expr(op)
            if a is None: return None
            if op.size == 1: return f'mem_w8(c, {a}, (uint8_t)({expr}));'
            if op.size == 2: return f'mem_w16(c, {a}, (uint16_t)({expr}));'
            if op.size == 4: return f'mem_w32(c, {a}, (uint32_t)({expr}));'
            return None
        return None

    COND = {
        'je':'(c->eflags & FL_ZF)', 'jz':'(c->eflags & FL_ZF)',
        'jne':'!(c->eflags & FL_ZF)', 'jnz':'!(c->eflags & FL_ZF)',
        'jb':'(c->eflags & FL_CF)', 'jc':'(c->eflags & FL_CF)', 'jnae':'(c->eflags & FL_CF)',
        'jae':'!(c->eflags & FL_CF)', 'jnc':'!(c->eflags & FL_CF)', 'jnb':'!(c->eflags & FL_CF)',
        'jbe':'((c->eflags & FL_CF) || (c->eflags & FL_ZF))',
        'ja':'!((c->eflags & FL_CF) || (c->eflags & FL_ZF))',
        'jl':'(((c->eflags & FL_SF)!=0) != ((c->eflags & FL_OF)!=0))',
        'jnge':'(((c->eflags & FL_SF)!=0) != ((c->eflags & FL_OF)!=0))',
        'jge':'(((c->eflags & FL_SF)!=0) == ((c->eflags & FL_OF)!=0))',
        'jnl':'(((c->eflags & FL_SF)!=0) == ((c->eflags & FL_OF)!=0))',
        'jle':'((c->eflags & FL_ZF) || (((c->eflags & FL_SF)!=0) != ((c->eflags & FL_OF)!=0)))',
        'jng':'((c->eflags & FL_ZF) || (((c->eflags & FL_SF)!=0) != ((c->eflags & FL_OF)!=0)))',
        'jg':'(!(c->eflags & FL_ZF) && (((c->eflags & FL_SF)!=0) == ((c->eflags & FL_OF)!=0)))',
        'jnle':'(!(c->eflags & FL_ZF) && (((c->eflags & FL_SF)!=0) == ((c->eflags & FL_OF)!=0)))',
        'jo':'(c->eflags & FL_OF)', 'jno':'!(c->eflags & FL_OF)',
        'js':'(c->eflags & FL_SF)', 'jns':'!(c->eflags & FL_SF)',
        'jp':'(c->eflags & FL_PF)', 'jpe':'(c->eflags & FL_PF)',
        'jnp':'!(c->eflags & FL_PF)', 'jpo':'!(c->eflags & FL_PF)',
    }


    # ---- phase 2: SSE / x87 / atomics ----
    def xmm_idx(self, op):
        if op.type==X86_OP_REG and X86_REG_XMM0 <= op.reg <= X86_REG_XMM7:
            return op.reg - X86_REG_XMM0
        return None
    def xmm_src128(self, op):
        n = self.xmm_idx(op)
        if n is not None: return f'c->xmm[{n}]'
        if op.type==X86_OP_MEM and op.size==16:
            a = self.addr_expr(op)
            return f'mem_r128(c, {a})' if a else None
        return None
    def f32_src(self, op):
        n = self.xmm_idx(op)
        if n is not None: return f'c->xmm[{n}].f[0]'
        if op.type==X86_OP_MEM and op.size in (4,16):
            a = self.addr_expr(op)
            return f'mem_rf32(c, {a})' if a else None
        return None
    def f64_src(self, op):
        n = self.xmm_idx(op)
        if n is not None: return f'c->xmm[{n}].d[0]'
        if op.type==X86_OP_MEM and op.size in (8,16):
            a = self.addr_expr(op)
            return f'mem_rf64(c, {a})' if a else None
        return None
    def st_idx(self, op):
        if op.type==X86_OP_REG and X86_REG_ST0 <= op.reg <= X86_REG_ST7:
            return op.reg - X86_REG_ST0
        return None

    def lift_sse(self, ins):
        m, ops = ins.mnemonic, ins.operands
        # moves 128-bit (alignment faults of movaps/movdqa not modeled)
        if m in ('movaps','movups','movdqa','movdqu','movapd','movupd') and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is not None:
                s = self.xmm_src128(ops[1])
                return [f'c->xmm[{n}] = {s};'] if s else None
            n = self.xmm_idx(ops[1])
            if n is not None and ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                return [f'mem_w128(c, {a}, c->xmm[{n}]);'] if a else None
            return None
        if m in ('movss','movsd') and len(ops)==2:
            lane = 'f[0]' if m=='movss' else 'd[0]'
            srcf = self.f32_src if m=='movss' else self.f64_src
            n = self.xmm_idx(ops[0])
            if n is not None:
                s = srcf(ops[1])
                if s is None: return None
                lines = [f'c->xmm[{n}].{lane} = {s};']
                if ops[1].type==X86_OP_MEM:
                    # movss/movsd from memory zero the upper lanes;
                    # register source merges (difftest-verified)
                    if m=='movss':
                        lines += [f'c->xmm[{n}].u[{i}] = 0;' for i in (1,2,3)]
                    else:
                        lines.append(f'c->xmm[{n}].q[1] = 0;')
                return lines
            n = self.xmm_idx(ops[1])
            if n is not None and ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                w = 'mem_wf32' if m=='movss' else 'mem_wf64'
                return [f'{w}(c, {a}, c->xmm[{n}].{lane});'] if a else None
            return None
        if m == 'movq' and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is not None:
                s = self.xmm_idx(ops[1])
                if s is not None:
                    return [f'c->xmm[{n}].q[0] = c->xmm[{s}].q[0];', f'c->xmm[{n}].q[1] = 0;']
                if ops[1].type==X86_OP_MEM and ops[1].size==8:
                    a = self.addr_expr(ops[1])
                    return [f'c->xmm[{n}].q[0] = mem_r64(c, {a});', f'c->xmm[{n}].q[1] = 0;'] if a else None
                return None
            n = self.xmm_idx(ops[1])
            if n is not None and ops[0].type==X86_OP_MEM and ops[0].size==8:
                a = self.addr_expr(ops[0])
                return [f'mem_w64(c, {a}, c->xmm[{n}].q[0]);'] if a else None
            return None
        if m == 'movd' and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is not None:
                s = self.op_read(ops[1])
                if s is None: return None
                return [f'c->xmm[{n}].u[0] = {s};', f'c->xmm[{n}].u[1] = 0;',
                        f'c->xmm[{n}].u[2] = 0;', f'c->xmm[{n}].u[3] = 0;']
            n = self.xmm_idx(ops[1])
            if n is not None:
                w = self.op_write(ops[0], f'c->xmm[{n}].u[0]')
                return [w] if w else None
            return None
        # packed/scalar float arithmetic
        arith = {'add':'+','sub':'-','mul':'*','div':'/'}
        for suf, lane, cnt, typ in (('ps','f',4,'float'),('pd','d',2,'double')):
            for name,oper in arith.items():
                if m == name+suf and len(ops)==2:
                    n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
                    if n is None or s is None: return None
                    t = self.fresh()
                    lines = [f'Ac4Xmm {t} = {s};']
                    lines += [f'c->xmm[{n}].{lane}[{i}] = c->xmm[{n}].{lane}[{i}] {oper} {t}.{lane}[{i}];'
                              for i in range(cnt)]
                    return lines
            if m in ('min'+suf,'max'+suf) and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
                if n is None or s is None: return None
                t = self.fresh(); cmpop = '<' if m.startswith('min') else '>'
                lines = [f'Ac4Xmm {t} = {s};']
                lines += [f'c->xmm[{n}].{lane}[{i}] = (c->xmm[{n}].{lane}[{i}] {cmpop} {t}.{lane}[{i}]) '
                          f'? c->xmm[{n}].{lane}[{i}] : {t}.{lane}[{i}];' for i in range(cnt)]
                return lines
            if m == 'sqrt'+suf and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
                if n is None or s is None: return None
                t = self.fresh(); fn = '__builtin_sqrtf' if suf=='ps' else '__builtin_sqrt'
                lines = [f'Ac4Xmm {t} = {s};']
                lines += [f'c->xmm[{n}].{lane}[{i}] = {fn}({t}.{lane}[{i}]);' for i in range(cnt)]
                return lines
        for suf, lane, srcf in (('ss','f[0]',self.f32_src),('sd','d[0]',self.f64_src)):
            for name,oper in arith.items():
                if m == name+suf and len(ops)==2:
                    n = self.xmm_idx(ops[0]); s = srcf(ops[1])
                    if n is None or s is None: return None
                    return [f'c->xmm[{n}].{lane} = c->xmm[{n}].{lane} {oper} ({s});']
            if m in ('min'+suf,'max'+suf) and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = srcf(ops[1])
                if n is None or s is None: return None
                t = self.fresh(); cmpop = '<' if m.startswith('min') else '>'
                return [f'{ "float" if suf=="ss" else "double"} {t} = {s};',
                        f'c->xmm[{n}].{lane} = (c->xmm[{n}].{lane} {cmpop} {t}) ? c->xmm[{n}].{lane} : {t};']
            if m == 'sqrt'+suf and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = srcf(ops[1])
                if n is None or s is None: return None
                fn = '__builtin_sqrtf' if suf=='ss' else '__builtin_sqrt'
                return [f'c->xmm[{n}].{lane} = {fn}({s});']
        # packed logic
        logic = {'xorps':'^','xorpd':'^','pxor':'^','andps':'&','andpd':'&','pand':'&',
                 'orps':'|','orpd':'|','por':'|'}
        if m in logic and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh()
            return [f'Ac4Xmm {t} = {s};'] +                    [f'c->xmm[{n}].u[{i}] {logic[m]}= {t}.u[{i}];' for i in range(4)]
        if m in ('andnps','andnpd','pandn') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh()
            return [f'Ac4Xmm {t} = {s};'] +                    [f'c->xmm[{n}].u[{i}] = ~c->xmm[{n}].u[{i}] & {t}.u[{i}];' for i in range(4)]
        # packed integer add/sub
        for name,oper,lane,cnt in (('paddd','+','u',4),('psubd','-','u',4),
                                   ('paddq','+','q',2),('psubq','-','q',2)):
            if m==name and len(ops)==2:
                n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
                if n is None or s is None: return None
                t = self.fresh()
                return [f'Ac4Xmm {t} = {s};'] +                        [f'c->xmm[{n}].{lane}[{i}] {oper}= {t}.{lane}[{i}];' for i in range(cnt)]
        if m in ('paddb','psubb','paddw','psubw') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh(); oper = '+' if 'add' in m else '-'
            cnt = 16 if m.endswith('b') else 8
            cast = 'uint8_t' if m.endswith('b') else 'uint16_t'
            lines = [f'Ac4Xmm {t} = {s};']
            for i in range(cnt):
                off = i if cnt==16 else i*2
                lines.append(f'{{ {cast} v; memcpy(&v,&c->xmm[{n}].b[{off}],sizeof v); '
                             f'{cast} w; memcpy(&w,&{t}.b[{off}],sizeof w); '
                             f'v = ({cast})(v {oper} w); memcpy(&c->xmm[{n}].b[{off}],&v,sizeof v); }}')
            return lines

        # packed compares / min-max / movmskb / float cmp predicates
        if m in ('pcmpeqb','pcmpeqw','pcmpeqd','pcmpgtb','pcmpgtw','pcmpgtd',
                 'pmaxsw','pminsw','pmaxub','pminub') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh(); lines = [f'Ac4Xmm {t} = {s};']
            if m.endswith('b') or m in ('pmaxub','pminub'):
                cnt, lane, cast = 16, 'b', 'uint8_t'
                if m=='pcmpgtb': cast='int8_t'
            elif m.endswith('w') or m in ('pmaxsw','pminsw'):
                cnt, lane, cast = 8, 'u16', 'int16_t'
            else:
                cnt, lane, cast = 4, 'u', 'int32_t'
            for i in range(cnt):
                a = f'({cast})c->xmm[{n}].{lane}[{i}]'
                b = f'({cast}){t}.{lane}[{i}]'
                if m.startswith('pcmpeq'):
                    expr = f'({a}=={b}) ? ~0u : 0u'
                elif m.startswith('pcmpgt'):
                    expr = f'({a}>{b}) ? ~0u : 0u'
                elif m.startswith('pmax'):
                    expr = f'({a}>{b}) ? {a} : {b}'
                else:
                    expr = f'({a}<{b}) ? {a} : {b}'
                lines.append(f'c->xmm[{n}].{lane}[{i}] = ({cast})({expr});')
            return lines
        if m == 'pmovmskb' and len(ops)==2:
            sidx = self.xmm_idx(ops[1])
            if sidx is None: return None
            expr = ' | '.join(f'((c->xmm[{sidx}].b[{i}]>>7)<<{i})' for i in range(16))
            w = self.op_write(ops[0], f'({expr})')
            return [w] if w else None
        cmp_pred = {'eq':'==','lt':'<','le':'<=','neq':'!=','nlt':'!<','nle':'!<'}
        for suf,lane,cnt in (('ps','f',4),('pd','d',2),('ss','f',1),('sd','d',1)):
            for pred in ('eq','lt','le','unord','neq','nlt','nle','ord'):
                if m == 'cmp'+pred+suf and len(ops)==2:
                    n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
                    if n is None or s is None: return None
                    t = self.fresh(); lines = [f'Ac4Xmm {t} = {s};']
                    for i in range(cnt):
                        a = f'c->xmm[{n}].{lane}[{i}]'; b = f'{t}.{lane}[{i}]'
                        if pred=='unord': cond = f'({a}!={a}||{b}!={b})'
                        elif pred=='ord': cond = f'({a}=={a}&&{b}=={b})'
                        elif pred=='nlt': cond = f'!({a}<{b})'
                        elif pred=='nle': cond = f'!({a}<={b})'
                        else: cond = f'({a}{cmp_pred[pred]}{b})'
                        if lane=='f':
                            lines.append(f'c->xmm[{n}].u[{i}] = {cond} ? 0xffffffffu : 0u;')
                        else:
                            lines.append(f'c->xmm[{n}].q[{i}] = {cond} ? ~0ull : 0ull;')
                    return lines
        if m in ('cvtdq2pd','cvtpd2dq','cvttpd2dq','cvtdq2ps','cvtps2dq','cvttps2dq') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh(); lines = [f'Ac4Xmm {t} = {s};']
            if m=='cvtdq2pd':
                lines += [f'c->xmm[{n}].d[{i}] = (double){t}.i[{i}];' for i in range(2)]
            elif m in ('cvtpd2dq','cvttpd2dq'):
                # round23: raw (int32_t)rint cast was UB on NaN/overflow
                # (ARM saturates to INT_MAX / 0 for NaN); x86 gives the
                # indefinite 0x80000000 via the scalar helpers.
                fn = 'ac4_cvtsd2si' if m=='cvtpd2dq' else 'ac4_cvttsd2si'
                lines += [f'c->xmm[{n}].i[{i}] = {fn}({t}.d[{i}]);' for i in range(2)]
                lines += ['c->xmm[%d].q[1] = 0;' % n]
            elif m=='cvtdq2ps':
                lines += [f'c->xmm[{n}].f[{i}] = (float){t}.i[{i}];' for i in range(4)]
            else:
                fn = 'ac4_cvtss2si' if m=='cvtps2dq' else 'ac4_cvttss2si'
                lines += [f'c->xmm[{n}].i[{i}] = {fn}({t}.f[{i}]);' for i in range(4)]
            return lines
        # shuffles
        if m == 'shufps' and len(ops)==3 and ops[2].type==X86_OP_IMM:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            imm = ops[2].imm; ta, tb = self.fresh(), self.fresh()
            sel = [f'{ta}.f[{imm&3}]', f'{ta}.f[{(imm>>2)&3}]',
                   f'{tb}.f[{(imm>>4)&3}]', f'{tb}.f[{(imm>>6)&3}]']
            return [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {s};'] +                    [f'c->xmm[{n}].f[{i}] = {sel[i]};' for i in range(4)]
        if m == 'pshufd' and len(ops)==3 and ops[2].type==X86_OP_IMM:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            imm = ops[2].imm; t = self.fresh()
            return [f'Ac4Xmm {t} = {s};'] +                    [f'c->xmm[{n}].u[{i}] = {t}.u[{(imm>>(2*i))&3}];' for i in range(4)]
        if m in ('unpcklps','unpckhps','unpcklpd','unpckhpd') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            ta, tb = self.fresh(), self.fresh()
            if m.endswith('ps'):
                base = 0 if 'unpckl' in m else 2
                sel = [f'{ta}.f[{base}]', f'{tb}.f[{base}]', f'{ta}.f[{base+1}]', f'{tb}.f[{base+1}]']
                return [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {s};'] +                        [f'c->xmm[{n}].f[{i}] = {sel[i]};' for i in range(4)]
            base = 0 if 'unpckl' in m else 1
            return [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {s};',
                    f'c->xmm[{n}].d[0] = {ta}.d[{base}];', f'c->xmm[{n}].d[1] = {tb}.d[{base}];']
        if m == 'movhlps' and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_idx(ops[1])
            if n is None or s is None: return None
            return [f'c->xmm[{n}].f[0] = c->xmm[{s}].f[2];', f'c->xmm[{n}].f[1] = c->xmm[{s}].f[3];']
        if m == 'movlhps' and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_idx(ops[1])
            if n is None or s is None: return None
            return [f'c->xmm[{n}].f[2] = c->xmm[{s}].f[0];', f'c->xmm[{n}].f[3] = c->xmm[{s}].f[1];']
        if m == 'movmskps' and len(ops)==2:
            s = self.xmm_idx(ops[1])
            if s is None: return None
            expr = ' | '.join(f'((c->xmm[{s}].u[{i}]>>31)<<{i})' for i in range(4))
            w = self.op_write(ops[0], f'({expr})')
            return [w] if w else None

        # ---- phase 26 SSE tail: movmskpd/punpck/pack/pslldq/dup/addsub/
        # shufpd/psadbw/movnt/cvt*2pi (census-driven, difftest-verified) ----
        if m == 'movmskpd' and len(ops)==2:
            si = self.xmm_idx(ops[1])
            if si is None: return None
            expr = f'((uint32_t)(c->xmm[{si}].q[0]>>63) | ((uint32_t)(c->xmm[{si}].q[1]>>63)<<1))'
            w = self.op_write(ops[0], f'({expr})')
            return [w] if w else None
        if m in ('punpcklbw','punpckhbw','punpcklwd','punpckhwd',
                 'punpckldq','punpckhdq','punpcklqdq','punpckhqdq') and len(ops)==2:
            n = self.xmm_idx(ops[0]); src = self.xmm_src128(ops[1])
            if n is None or src is None: return None
            lane, cnt = {'bw':('b',8),'wd':('u16',4),'dq':('u',2),'qdq':('q',1)}[m[7:]]
            base = 0 if m[6]=='l' else cnt
            ta, tb = self.fresh(), self.fresh()
            lines = [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {src};']
            for i in range(cnt):
                lines.append(f'c->xmm[{n}].{lane}[{2*i}] = {ta}.{lane}[{base+i}];')
                lines.append(f'c->xmm[{n}].{lane}[{2*i+1}] = {tb}.{lane}[{base+i}];')
            return lines
        if m in ('packsswb','packssdw','packuswb') and len(ops)==2:
            n = self.xmm_idx(ops[0]); src = self.xmm_src128(ops[1])
            if n is None or src is None: return None
            ta, tb = self.fresh(), self.fresh()
            lines = [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {src};']
            if m=='packssdw':
                for half,t in ((0,ta),(1,tb)):
                    for i in range(4):
                        lines.append(f'{{ int32_t v = {t}.i[{i}]; '
                                     f'c->xmm[{n}].i16[{half*4+i}] = (int16_t)(v>32767?32767:(v<-32768?-32768:v)); }}')
            else:
                lo,hi,cast = (0,255,'uint8_t') if m=='packuswb' else (-128,127,'int8_t')
                for half,t in ((0,ta),(1,tb)):
                    for i in range(8):
                        lines.append(f'{{ int32_t v = {t}.i16[{i}]; '
                                     f'c->xmm[{n}].b[{half*8+i}] = (uint8_t)({cast})(v>{hi}?{hi}:(v<{lo}?{lo}:v)); }}')
            return lines
        if m in ('pslldq','psrldq') and len(ops)==2 and ops[1].type==X86_OP_IMM:
            n = self.xmm_idx(ops[0])
            if n is None: return None
            imm = ops[1].imm & 0xff; t = self.fresh()
            lines = [f'Ac4Xmm {t} = c->xmm[{n}];']
            for i in range(16):
                j = i-imm if m=='pslldq' else i+imm
                lines.append(f'c->xmm[{n}].b[{i}] = {t}.b[{j}];' if 0<=j<16
                             else f'c->xmm[{n}].b[{i}] = 0;')
            return lines
        if m in ('movsldup','movshdup','movddup') and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is None: return None
            if m=='movddup' and ops[1].type==X86_OP_MEM and ops[1].size==8:
                a = self.addr_expr(ops[1])
                if a is None: return None
                t = self.fresh()
                return [f'uint64_t {t} = mem_r64(c, {a});',
                        f'c->xmm[{n}].q[0] = {t};', f'c->xmm[{n}].q[1] = {t};']
            src = self.xmm_src128(ops[1])
            if src is None: return None
            t = self.fresh(); lines = [f'Ac4Xmm {t} = {src};']
            if m=='movddup':
                lines += [f'c->xmm[{n}].q[0] = {t}.q[0];', f'c->xmm[{n}].q[1] = {t}.q[0];']
            else:
                base = 0 if m=='movsldup' else 1
                lines += [f'c->xmm[{n}].f[{i}] = {t}.f[{base + (2 if i>=2 else 0)}];'
                          for i in range(4)]
            return lines
        if m in ('addsubps','addsubpd') and len(ops)==2:
            n = self.xmm_idx(ops[0]); src = self.xmm_src128(ops[1])
            if n is None or src is None: return None
            lane, cnt = ('f',4) if m=='addsubps' else ('d',2)
            t = self.fresh(); lines = [f'Ac4Xmm {t} = {src};']
            for i in range(cnt):
                oper = '-' if i%2==0 else '+'
                lines.append(f'c->xmm[{n}].{lane}[{i}] = c->xmm[{n}].{lane}[{i}] {oper} {t}.{lane}[{i}];')
            return lines
        if m == 'shufpd' and len(ops)==3 and ops[2].type==X86_OP_IMM:
            n = self.xmm_idx(ops[0]); src = self.xmm_src128(ops[1])
            if n is None or src is None: return None
            imm = ops[2].imm; ta, tb = self.fresh(), self.fresh()
            return [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {src};',
                    f'c->xmm[{n}].d[0] = {ta}.d[{imm&1}];',
                    f'c->xmm[{n}].d[1] = {tb}.d[{(imm>>1)&1}];']
        if m == 'psadbw' and len(ops)==2:
            n = self.xmm_idx(ops[0]); src = self.xmm_src128(ops[1])
            if n is None or src is None: return None
            ta, tb = self.fresh(), self.fresh()
            lines = [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {src};',
                     f'c->xmm[{n}].q[0] = 0;', f'c->xmm[{n}].q[1] = 0;']
            for half in (0,1):
                terms = '+'.join(
                    f'({ta}.b[{half*8+i}]>{tb}.b[{half*8+i}]'
                    f'?{ta}.b[{half*8+i}]-{tb}.b[{half*8+i}]'
                    f':{tb}.b[{half*8+i}]-{ta}.b[{half*8+i}])' for i in range(8))
                lines.append(f'c->xmm[{n}].u16[{half*4}] = (uint16_t)({terms});')
            return lines
        if m in ('movntps','movntpd','movntdq') and len(ops)==2:
            si = self.xmm_idx(ops[1])
            if si is None or ops[0].type!=X86_OP_MEM: return None
            a = self.addr_expr(ops[0])
            return [f'mem_w128(c, {a}, c->xmm[{si}]);'] if a else None
        if m in ('cvtps2pi','cvttps2pi','cvtpd2pi','cvttpd2pi') and len(ops)==2:
            n = self.mm_idx(ops[0])
            if n is None: return None
            si = self.xmm_idx(ops[1])
            if si is not None:
                src = f'c->xmm[{si}]'
            elif ops[1].type==X86_OP_MEM and ops[1].size in (8,16):
                a = self.addr_expr(ops[1])
                if a is None: return None
                src = f'mem_r128(c, {a})' if ops[1].size==16 else None
                if src is None:
                    t = self.fresh()
                    lane = 'f' if 'ps2pi' in m else 'd'
                    fn = ('ac4_cvtss2si' if m=='cvtps2pi' else 'ac4_cvttss2si'
                          if m=='cvttps2pi' else 'ac4_cvtsd2si' if m=='cvtpd2pi'
                          else 'ac4_cvttsd2si')
                    # mem64 holds f[0..1] or d[0] only; pd mem form is 128-bit
                    if lane=='d': return None
                    t2 = self.fresh()
                    return [f'Ac4Xmm {t} = {{0}};', f'{t}.q[0] = mem_r64(c, {a});',
                            f'c->mm[{n}] = (uint64_t)(uint32_t){fn}({t}.f[0]) | '
                            f'((uint64_t)(uint32_t){fn}({t}.f[1]) << 32);']
            else:
                return None
            t = self.fresh()
            if 'ps2pi' in m:
                fn = 'ac4_cvtss2si' if m=='cvtps2pi' else 'ac4_cvttss2si'
                vals = [f'{fn}({t}.f[0])', f'{fn}({t}.f[1])']
            else:
                fn = 'ac4_cvtsd2si' if m=='cvtpd2pi' else 'ac4_cvttsd2si'
                vals = [f'{fn}({t}.d[0])', f'{fn}({t}.d[1])']
            return [f'Ac4Xmm {t} = {src};',
                    f'c->mm[{n}] = (uint64_t)(uint32_t)({vals[0]}) | '
                    f'((uint64_t)(uint32_t)({vals[1]}) << 32);']
        # compares
        if m in ('comiss','ucomiss') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.f32_src(ops[1])
            if n is None or s is None: return None
            return [f'c->eflags = ac4_flags_comiss(c->eflags, c->xmm[{n}].f[0], {s});']
        if m in ('comisd','ucomisd') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.f64_src(ops[1])
            if n is None or s is None: return None
            return [f'c->eflags = ac4_flags_comisd(c->eflags, c->xmm[{n}].d[0], {s});']
        # conversions
        if m in ('cvtsi2ss','cvtsi2sd') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.op_read(ops[1])
            if n is None or s is None: return None
            lane = 'f[0]' if m=='cvtsi2ss' else 'd[0]'
            cast = 'float' if m=='cvtsi2ss' else 'double'
            return [f'c->xmm[{n}].{lane} = ({cast})(int32_t)({s});']
        if m in ('cvttss2si','cvttsd2si','cvtss2si','cvtsd2si') and len(ops)==2:
            srcf = self.f32_src if 'ss' in m else self.f64_src
            s = srcf(ops[1])
            if s is None: return None
            helper = 'ac4_cvttss2si' if 'ss' in m else 'ac4_cvttsd2si'
            rnd = '__builtin_rintf' if m=='cvtss2si' else '__builtin_rint'
            expr = f'{helper}({s})' if m.startswith('cvtt') else f'{helper}({rnd}({s}))'
            w = self.op_write(ops[0], f'(uint32_t){expr}')
            return [w] if w else None
        if m == 'cvtss2sd' and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.f32_src(ops[1])
            if n is None or s is None: return None
            return [f'c->xmm[{n}].d[0] = (double)({s});']
        if m == 'cvtsd2ss' and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.f64_src(ops[1])
            if n is None or s is None: return None
            return [f'c->xmm[{n}].f[0] = (float)({s});']
        if m in ('cvtps2pd','cvttpd2dq','cvtpd2ps','cvttps2dq','cvtdq2ps') and len(ops)==2:
            n = self.xmm_idx(ops[0]); s = self.xmm_src128(ops[1])
            if n is None or s is None: return None
            t = self.fresh(); lines = [f'Ac4Xmm {t} = {s};']
            if m=='cvtps2pd':
                lines += [f'c->xmm[{n}].d[0] = (double){t}.f[0];', f'c->xmm[{n}].d[1] = (double){t}.f[1];']
            elif m=='cvtpd2ps':
                lines += [f'c->xmm[{n}].f[0] = (float){t}.d[0];', f'c->xmm[{n}].f[1] = (float){t}.d[1];',
                          f'c->xmm[{n}].f[2] = 0;', f'c->xmm[{n}].f[3] = 0;']
            elif m=='cvttps2dq':
                lines += [f'c->xmm[{n}].i[{i}] = ac4_cvttss2si({t}.f[{i}]);' for i in range(4)]
            elif m=='cvttpd2dq':
                lines += [f'c->xmm[{n}].i[0] = ac4_cvttsd2si({t}.d[0]);',
                          f'c->xmm[{n}].i[1] = ac4_cvttsd2si({t}.d[1]);',
                          f'c->xmm[{n}].i[2] = 0;', f'c->xmm[{n}].i[3] = 0;']
            else:
                lines += [f'c->xmm[{n}].f[{i}] = (float){t}.i[{i}];' for i in range(4)]
            return lines
        if m == 'ldmxcsr' and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            return [f'ac4_ldmxcsr(c, mem_r32(c, {a}));'] if a else None
        if m == 'stmxcsr' and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            return [f'mem_w32(c, {a}, c->mxcsr);'] if a else None

        if m in ('movlpd','movhpd','movlps','movhps') and len(ops)==2:
            hi = 'h' in m[3:5]
            n = self.xmm_idx(ops[0])
            if n is not None and ops[1].type==X86_OP_MEM:
                a = self.addr_expr(ops[1])
                if a is None: return None
                lane = 1 if hi else 0
                return [f'c->xmm[{n}].q[{lane}] = mem_r64(c, {a});']
            n = self.xmm_idx(ops[1])
            if n is not None and ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                if a is None: return None
                lane = 1 if hi else 0
                return [f'mem_w64(c, {a}, c->xmm[{n}].q[{lane}]);']
            return None
        if m in ('rsqrtps','rcpps','rsqrtss','rcpss') and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is None: return None
            if m.endswith('ps'):
                s = self.xmm_src128(ops[1])
                if s is None: return None
                t = self.fresh()
                expr = (lambda i: f'(1.0f/__builtin_sqrtf({t}.f[{i}]))') if 'rsqrt' in m else (lambda i: f'(1.0f/{t}.f[{i}])')
                return [f'Ac4Xmm {t} = {s};'] + [f'c->xmm[{n}].f[{i}] = {expr(i)};' for i in range(4)]
            s = self.f32_src(ops[1])
            if s is None: return None
            expr = f'(1.0f/__builtin_sqrtf({s}))' if 'rsqrt' in m else f'(1.0f/({s}))'
            return [f'c->xmm[{n}].f[0] = {expr};']
        # cmpps family: cmpeqps/cmpltps/cmpleps/cmpunordps/cmpneqps/cmpnltps/cmpnleps/cmpordps (+ss)
        if m.startswith('cmp') and (m.endswith('ps') or m.endswith('ss')) and len(ops)==2:
            pred = m[3:-2]
            conds = {'eq':'==','lt':'<','le':'<=','neq':'!=','nlt':'>=','nle':'>'}
            n = self.xmm_idx(ops[0])
            if n is None: return None
            if m.endswith('ps'):
                s = self.xmm_src128(ops[1])
                if s is None: return None
                t = self.fresh(); lines = [f'Ac4Xmm {t} = {s};']
                for i in range(4):
                    if pred=='unord': cnd = f'(c->xmm[{n}].f[{i}]!=c->xmm[{n}].f[{i}] || {t}.f[{i}]!={t}.f[{i}])'
                    elif pred=='ord': cnd = f'(c->xmm[{n}].f[{i}]==c->xmm[{n}].f[{i}] && {t}.f[{i}]=={t}.f[{i}])'
                    elif pred in conds: cnd = f'(c->xmm[{n}].f[{i}] {conds[pred]} {t}.f[{i}])'
                    else: return None
                    lines.append(f'c->xmm[{n}].u[{i}] = {cnd} ? 0xffffffffu : 0u;')
                return lines
            s = self.f32_src(ops[1])
            if s is None: return None
            t = self.fresh()
            if pred=='unord': cnd = f'(c->xmm[{n}].f[0]!=c->xmm[{n}].f[0] || {t}!={t})'
            elif pred=='ord': cnd = f'(c->xmm[{n}].f[0]==c->xmm[{n}].f[0] && {t}=={t})'
            elif pred in conds: cnd = f'(c->xmm[{n}].f[0] {conds[pred]} {t})'
            else: return None
            return [f'float {t} = {s};', f'c->xmm[{n}].u[0] = {cnd} ? 0xffffffffu : 0u;']
        if m in ('pslld','psrld','psrad','psllq','psrlq','psllw','psrlw','psraw') and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is None: return None
            if ops[1].type==X86_OP_IMM:
                cnt = str(ops[1].imm & 0xff)
            else:
                src = self.xmm_idx(ops[1])
                if src is None and ops[1].type==X86_OP_MEM and ops[1].size==8:
                    a = self.addr_expr(ops[1])
                    if a is None: return None
                    cnt = f'(mem_r64(c, {a}) > 63 ? 64u : (uint32_t)mem_r64(c, {a}))'
                elif src is not None:
                    cnt = f'(c->xmm[{src}].q[0] > 63 ? 64u : (uint32_t)c->xmm[{src}].q[0])'
                else:
                    return None
            width = 16 if m.endswith('w') else 64 if m.endswith('q') else 32
            lanes = 128 // width
            ut = {16:'uint16_t',32:'uint32_t',64:'uint64_t'}[width]
            it = {16:'int16_t',32:'int32_t',64:'int64_t'}[width]
            t = self.fresh(); lines = [f'uint32_t {t} = {cnt};']
            for i in range(lanes):
                off = i * (width // 8)
                if 'psll' in m:
                    expr = f'({t} >= {width}) ? 0 : (({ut})(v << {t}))'
                elif 'psra' in m:
                    expr = (f'({t} >= {width}) ? ({ut})((({it})v < 0) ? -1 : 0) '
                            f': ({ut})((({it})v) >> {t})')
                else:
                    expr = f'({t} >= {width}) ? 0 : (({ut})(v >> {t}))'
                lines.append(
                    f'{{ {ut} v; memcpy(&v,&c->xmm[{n}].b[{off}],sizeof v); '
                    f'v = {expr}; memcpy(&c->xmm[{n}].b[{off}],&v,sizeof v); }}')
            return lines
        # ---- round23 SSE tail: saturating/mul packed, hadd/hsub,
        # pshufhw/lw, lddqu, movq2dq/movdq2q, movnti, fences ----
        if m in ('paddsb','paddusb','psubsb','psubusb','paddsw','paddusw',
                 'psubsw','psubusw','pmullw','pmulhw','pmulhuw','pmaddwd',
                 'pavgb','pavgw') and len(ops)==2:
            n = self.xmm_idx(ops[0]); src = self.xmm_src128(ops[1])
            if n is None or src is None: return None
            ta, tb = self.fresh(), self.fresh()
            lines = [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {src};']
            if m=='pmaddwd':
                for i in range(4):
                    lines.append(f'c->xmm[{n}].i[{i}] = (int32_t)'
                        f'((int32_t){ta}.i16[{2*i}]*{tb}.i16[{2*i}] + '
                        f'(int32_t){ta}.i16[{2*i+1}]*{tb}.i16[{2*i+1}]);')
                return lines
            width = 8 if m.endswith('b') else 16
            cnt = 128//width
            lane = 'b' if width==8 else 'u16'
            for i in range(cnt):
                a = f'(int32_t)(int{width}_t){ta}.{lane}[{i}]'
                b = f'(int32_t)(int{width}_t){tb}.{lane}[{i}]'
                au = f'(int32_t){ta}.{lane}[{i}]'
                bu = f'(int32_t){tb}.{lane}[{i}]'
                if m.startswith('padd') or m.startswith('psub'):
                    oper = '+' if m.startswith('padd') else '-'
                    if 'us' in m:  # unsigned saturating
                        lo, hi, expr = 0, (1<<width)-1, f'({au} {oper} {bu})'
                    else:          # signed saturating
                        lo, hi, expr = -(1<<(width-1)), (1<<(width-1))-1, f'({a} {oper} {b})'
                    lines.append(f'{{ int32_t v = {expr}; '
                        f'c->xmm[{n}].{lane}[{i}] = (uint{width}_t)'
                        f'(v>{hi}?{hi}:(v<{lo}?{lo}:v)); }}')
                elif m=='pmullw':
                    lines.append(f'c->xmm[{n}].u16[{i}] = (uint16_t)({a}*{b});')
                elif m=='pmulhw':
                    lines.append(f'c->xmm[{n}].u16[{i}] = (uint16_t)(({a}*{b})>>16);')
                elif m=='pmulhuw':
                    lines.append(f'c->xmm[{n}].u16[{i}] = (uint16_t)'
                        f'(((uint32_t){au}*(uint32_t){bu})>>16);')
                else:  # pavgb/pavgw: (a+b+1)>>1 unsigned
                    lines.append(f'c->xmm[{n}].{lane}[{i}] = (uint{width}_t)'
                        f'((({au})+({bu})+1)>>1);')
            return lines
        if m in ('haddps','hsubps','haddpd','hsubpd') and len(ops)==2:
            n = self.xmm_idx(ops[0]); src = self.xmm_src128(ops[1])
            if n is None or src is None: return None
            ta, tb = self.fresh(), self.fresh()
            oper = '+' if 'add' in m else '-'
            lines = [f'Ac4Xmm {ta} = c->xmm[{n}];', f'Ac4Xmm {tb} = {src};']
            if m.endswith('ps'):
                lines += [f'c->xmm[{n}].f[0] = {ta}.f[0] {oper} {ta}.f[1];',
                          f'c->xmm[{n}].f[1] = {ta}.f[2] {oper} {ta}.f[3];',
                          f'c->xmm[{n}].f[2] = {tb}.f[0] {oper} {tb}.f[1];',
                          f'c->xmm[{n}].f[3] = {tb}.f[2] {oper} {tb}.f[3];']
            else:
                lines += [f'c->xmm[{n}].d[0] = {ta}.d[0] {oper} {ta}.d[1];',
                          f'c->xmm[{n}].d[1] = {tb}.d[0] {oper} {tb}.d[1];']
            return lines
        if m in ('pshufhw','pshuflw') and len(ops)==3 and ops[2].type==X86_OP_IMM:
            n = self.xmm_idx(ops[0]); src = self.xmm_src128(ops[1])
            if n is None or src is None: return None
            imm = ops[2].imm; t = self.fresh()
            base = 4 if m=='pshufhw' else 0
            lines = [f'Ac4Xmm {t} = {src};']
            for i in range(4):
                lines.append(f'c->xmm[{n}].u16[{base+i}] = '
                             f'{t}.u16[{base+((imm>>(2*i))&3)}];')
            return lines
        if m == 'lddqu' and len(ops)==2:
            n = self.xmm_idx(ops[0])
            if n is None or ops[1].type!=X86_OP_MEM: return None
            a = self.addr_expr(ops[1])
            return [f'c->xmm[{n}] = mem_r128(c, {a});'] if a else None
        if m == 'movq2dq' and len(ops)==2:
            n = self.xmm_idx(ops[0]); sm = self.mm_idx(ops[1])
            if n is None or sm is None: return None
            return [f'c->xmm[{n}].q[0] = c->mm[{sm}];', f'c->xmm[{n}].q[1] = 0;']
        if m == 'movdq2q' and len(ops)==2:
            nm = self.mm_idx(ops[0]); si = self.xmm_idx(ops[1])
            if nm is None or si is None: return None
            return [f'c->mm[{nm}] = c->xmm[{si}].q[0];']
        if m == 'movnti' and len(ops)==2 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0]); src = self.op_read(ops[1])
            if a is None or src is None: return None
            return [f'mem_w32(c, {a}, (uint32_t)({src}));']
        if m in ('sfence','lfence','mfence','clflush','pause'):
            return ['__atomic_thread_fence(__ATOMIC_SEQ_CST);'] \
                if m.endswith('fence') else []
        return None

    def x87_mem_src(self, op):
        if op.type!=X86_OP_MEM: return None
        a = self.addr_expr(op)
        if a is None: return None
        if op.size==4: return f'(double)mem_rf32(c, {a})'
        if op.size==8: return f'mem_rf64(c, {a})'
        if op.size==2: return f'(double)(int16_t)mem_r16(c, {a})'
        return None
    def lift_x87(self, ins):
        m, ops = ins.mnemonic, ins.operands
        consts = {'fldz':'0.0','fld1':'1.0','fldpi':'3.141592653589793',
                  'fldl2t':'3.321928094887362','fldl2e':'1.4426950408889634',
                  'fldlg2':'0.3010299956639812','fldln2':'0.6931471805599453'}
        if m in ('wait','fwait'):
            return []
        if m in consts:
            return [f'ac4_fpush(c, {consts[m]});']
        if m in ('fninit','finit'):
            return ['c->x87_top = 0;', 'c->x87_cw = 0x037f;', 'c->x87_sw = 0;']
        if m in ('fnclex','fclex'):
            return ['c->x87_sw &= ~0x80ff;']
        if m == 'fld' and len(ops)==1 and ops[0].type==X86_OP_MEM and ops[0].size==10:
            a = self.addr_expr(ops[0])
            return [f'ac4_fpush(c, ac4_f80_to_double(c, {a}));'] if a else None
        if m == 'fld' and len(ops)==1:
            i = self.st_idx(ops[0])
            if i is not None: return [f'ac4_fpush(c, ac4_st(c,{i}));']
            s = self.x87_mem_src(ops[0])
            return [f'ac4_fpush(c, {s});'] if s else None
        if m == 'fild' and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            if a is None: return None
            if ops[0].size==2: return [f'ac4_fpush(c, (double)(int16_t)mem_r16(c, {a}));']
            if ops[0].size==4: return [f'ac4_fpush(c, (double)(int32_t)mem_r32(c, {a}));']
            if ops[0].size==8: return [f'ac4_fpush(c, (double)(int64_t)mem_r64(c, {a}));']
            return None
        if m in ('fst','fstp') and len(ops)==1:
            pop = (m=='fstp')
            i = self.st_idx(ops[0])
            if i is not None:
                lines = [f'ac4_st_set(c,{i}, ac4_st(c,0));']
                if pop: lines.append('ac4_fpop(c);')
                return lines
            if ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                if a is None: return None
                if ops[0].size==4: lines = [f'mem_wf32(c, {a}, ac4_f32_store(c, ac4_st(c,0)));']
                elif ops[0].size==8: lines = [f'mem_wf64(c, {a}, ac4_st(c,0));']
                elif ops[0].size==10: lines = [f'ac4_double_to_f80(c, {a}, ac4_st(c,0));']
                else: return None
                if pop: lines.append('ac4_fpop(c);')
                return lines
            return None
        if m in ('fist','fistp') and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            if a is None: return None
            if ops[0].size==2: lines = [f'mem_w16(c, {a}, (uint16_t)ac4_fist16(c, ac4_st(c,0)));']
            elif ops[0].size==4: lines = [f'mem_w32(c, {a}, (uint32_t)ac4_fist32(c, ac4_st(c,0)));']
            elif ops[0].size==8: lines = [f'mem_w64(c, {a}, (uint64_t)ac4_fist64(c, ac4_st(c,0)));']
            else: return None
            if m=='fistp': lines.append('ac4_fpop(c);')
            return lines
        if m == 'fisttp' and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            if a is None: return None
            if ops[0].size==2: lines = [f'mem_w16(c, {a}, (uint16_t)ac4_fisttp16(ac4_st(c,0)));']
            elif ops[0].size==4: lines = [f'mem_w32(c, {a}, (uint32_t)ac4_fisttp32(ac4_st(c,0)));']
            elif ops[0].size==8: lines = [f'mem_w64(c, {a}, (uint64_t)ac4_fisttp64(ac4_st(c,0)));']
            else: return None
            lines.append('ac4_fpop(c);')
            return lines
        if m == 'fxch':
            i = self.st_idx(ops[-1]) if ops else 1
            if i is None: i = 1
            t = self.fresh()
            return [f'double {t} = ac4_st(c,0);', f'ac4_st_set(c,0, ac4_st(c,{i}));',
                    f'ac4_st_set(c,{i}, {t});']
        if m in ('fsin','fcos','fptan','fsincos'):
            # C2 defined (clear reduced / set+unchanged if |x|>2^63):
            # cpu.h ac4_ftrig, phase 25 audit.
            kind = {'fsin':0,'fcos':1,'fptan':2,'fsincos':3}[m]
            return [f'ac4_ftrig(c,{kind});']
        if m == 'fxtract':
            return ['ac4_fxtract(c);']
        if m == 'frndint':
            # rounds per x87 CW RC field, not always nearest-even
            # (phase 25: __builtin_rint ignored fldcw truncate).
            return ['ac4_st_set(c,0, ac4_x87_round(c,ac4_st(c,0)));']
        if m == 'f2xm1':
            # expm1 keeps tiny results pow(2,x)-1 rounds to 0.
            return ['ac4_st_set(c,0, __builtin_expm1(ac4_st(c,0)*0.6931471805599453));']
        if m in ('fpatan','fyl2x','fyl2xp1','fprem','fprem1','fscale'):
            if m=='fpatan':
                lines = ['ac4_st_set(c,1, __builtin_atan2(ac4_st(c,1), ac4_st(c,0)));']
            elif m=='fyl2x':
                lines = ['ac4_st_set(c,1, ac4_st(c,1)*__builtin_log2(ac4_st(c,0)));']
            elif m=='fyl2xp1':
                # log1p keeps tiny results log2(1+x) rounds to 0.
                lines = ['ac4_st_set(c,1, ac4_st(c,1)*(__builtin_log1p(ac4_st(c,0))*1.4426950408889634));']
            elif m in ('fprem','fprem1'):
                lines = ['ac4_fprem(c,%d);' % (1 if m=='fprem1' else 0)]
            else:
                lines = ['ac4_fscale(c);']  # scalbn+clamp, phase 25
            if m not in ('fprem','fprem1','fscale'):
                lines.append('ac4_fpop(c);')
            return lines
        if m == 'fxam':
            # cpu.h ac4_fxam: inf=011, C1=sign incl. -0/-NaN (phase 25;
            # old code gave inf=010 and C1=0 for -0/-NaN).
            return ['ac4_fxam(c);']
        if m in ('fucompp','fcompp'):
            return ['c->x87_sw &= ~0x4500; /* C0/C2/C3; C1 preserved */',
                    'if(ac4_st(c,0)!=ac4_st(c,0)||ac4_st(c,1)!=ac4_st(c,1)) c->x87_sw |= 0x4500;',
                    'else if(ac4_st(c,0)<ac4_st(c,1)) c->x87_sw |= 0x0100;',
                    'else if(ac4_st(c,0)==ac4_st(c,1)) c->x87_sw |= 0x4000;',
                    'ac4_fpop(c);', 'ac4_fpop(c);']
        if m == 'fchs': return ['ac4_st_set(c,0, -ac4_st(c,0));']
        if m == 'fabs': return ['ac4_st_set(c,0, __builtin_fabs(ac4_st(c,0)));']
        if m == 'fsqrt': return ['ac4_st_set(c,0, __builtin_sqrt(ac4_st(c,0)));']
        # integer-memory arithmetic: fiadd/fisub/fisubr/fimul/fidiv/fidivr
        if m in ('fiadd','fisub','fisubr','fimul','fidiv','fidivr',
                 'ficom','ficomp') and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            if a is None: return None
            if ops[0].size==2: src = f'(double)(int16_t)mem_r16(c, {a})'
            elif ops[0].size==4: src = f'(double)(int32_t)mem_r32(c, {a})'
            else: return None
            if m in ('ficom','ficomp'):
                t = self.fresh()
                lines = [f'double {t} = {src};', 'c->x87_sw &= ~0x4500; /* C0/C2/C3; C1 preserved */',
                         f'if(ac4_st(c,0)!=ac4_st(c,0) || {t}!={t}) c->x87_sw |= 0x4500;',
                         f'else if(ac4_st(c,0) < {t}) c->x87_sw |= 0x0100;',
                         f'else if(ac4_st(c,0) == {t}) c->x87_sw |= 0x4000;']
                if m=='ficomp': lines.append('ac4_fpop(c);')
                return lines
            base = m[2:].rstrip('r'); rev = m.endswith('r')
            oper = {'add':'+','sub':'-','mul':'*','div':'/'}[base]
            if rev: return [f'ac4_st_set(c,0, ({src}) {oper} ac4_st(c,0));']
            return [f'ac4_st_set(c,0, ac4_st(c,0) {oper} ({src}));']
        # arithmetic: fadd/fsub/fmul/fdiv (+r reverse, +p pop-to-st(i)).
        # Destination/source resolution (phase 4A difftest bug: the old
        # code computed st(0)=st(0)-st(0) for 'fsub st(1),st(0)'):
        #   1 op  st(i)   : st(0) = st(0) op st(i)   (r: st(i) op st(0))
        #   1 op  st(i) p : st(i) = st(i) op st(0)   (r: st(0) op st(i)), pop
        #   2 ops st(i),st(0): st(i) = st(i) op st(0) (r: st(0) op st(i))
        base = m.rstrip('p')
        rev = base.endswith('r')
        if rev: base = base[:-1]
        if base in ('fadd','fsub','fmul','fdiv'):
            oper = {'fadd':'+','fsub':'-','fmul':'*','fdiv':'/'}[base]
            pop = m.endswith('p')
            if len(ops)==1 and ops[0].type==X86_OP_MEM and not pop:
                src = self.x87_mem_src(ops[0])
                if src is None: return None
                if rev: return [f'ac4_st_set(c,0, ({src}) {oper} ac4_st(c,0));']
                return [f'ac4_st_set(c,0, ac4_st(c,0) {oper} ({src}));']
            if len(ops)==1:
                idx = self.st_idx(ops[0])
                if idx is None: return None
                dest, src_i = (idx, 0) if pop else (0, idx)
            elif len(ops)==2:
                dest, src_i = self.st_idx(ops[0]), self.st_idx(ops[1])
                if dest is None or src_i is None: return None
            else:
                return None
            if rev:
                lines = [f'ac4_st_set(c,{dest}, ac4_st(c,{src_i}) {oper} ac4_st(c,{dest}));']
            else:
                lines = [f'ac4_st_set(c,{dest}, ac4_st(c,{dest}) {oper} ac4_st(c,{src_i}));']
            if pop: lines.append('ac4_fpop(c);')
            return lines
        if m in ('fcom','fcomp','fucom','fucomp','ftst'):
            if m=='ftst':
                src = '0.0'; pop = False
            elif len(ops)==1 and self.st_idx(ops[0]) is not None:
                src = f'ac4_st(c,{self.st_idx(ops[0])})'; pop = m.endswith('p')
            elif len(ops)==1:
                src = self.x87_mem_src(ops[0]); pop = m.endswith('p')
                if src is None: return None
            else:
                return None
            t = self.fresh()
            lines = [f'double {t} = {src};',
                     'c->x87_sw &= ~0x4500; /* C0/C2/C3; C1 preserved */',
                     f'if(ac4_st(c,0)!=ac4_st(c,0) || {t}!={t}) c->x87_sw |= 0x4500;',
                     f'else if(ac4_st(c,0) < {t}) c->x87_sw |= 0x0100;',
                     f'else if(ac4_st(c,0) == {t}) c->x87_sw |= 0x4000;']
            if pop: lines.append('ac4_fpop(c);')
            return lines
        if m in ('fucomip','fcompi','fucompi','fucomi','fcomi') and len(ops)>=1:
            i = self.st_idx(ops[-1])
            if i is None: return None
            lines = [f'c->eflags = ac4_flags_fucomip(c->eflags, ac4_st(c,0), ac4_st(c,{i}));']
            if m in ('fucomip','fcompi','fucompi'): lines.append('ac4_fpop(c);')
            return lines
        if m in ('fnstsw','fstsw') and len(ops)==1:
            sw = '((c->x87_sw & ~0x3800) | (c->x87_top << 11))'
            if ops[0].type==X86_OP_REG and ops[0].reg==X86_REG_AX:
                return [f'c->eax = ac4_set_lo16(c->eax, {sw});']
            if ops[0].type==X86_OP_MEM:
                a = self.addr_expr(ops[0])
                return [f'mem_w16(c, {a}, (uint16_t){sw});'] if a else None
            return None
        if m == 'sahf':
            return ['{ uint32_t ah = ac4_get_hi8(c->eax);',
                    '  c->eflags = (c->eflags & ~(FL_SF|FL_ZF|FL_AF|FL_PF|FL_CF)) | (ah & (FL_SF|FL_ZF|FL_AF|FL_PF|FL_CF)); }']
        if m == 'fldcw' and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            return [f'c->x87_cw = mem_r16(c, {a});'] if a else None
        if m in ('fcmovb','fcmove','fcmovbe','fcmovu','fcmovnb','fcmovne',
                 'fcmovnbe','fcmovnu') and len(ops)>=1:
            i = self.st_idx(ops[-1])
            if i is None: return None
            cond = {'fcmovb':'(c->eflags & FL_CF)',
                    'fcmove':'(c->eflags & FL_ZF)',
                    'fcmovbe':'((c->eflags & FL_CF) || (c->eflags & FL_ZF))',
                    'fcmovu':'(c->eflags & FL_PF)',
                    'fcmovnb':'!(c->eflags & FL_CF)',
                    'fcmovne':'!(c->eflags & FL_ZF)',
                    'fcmovnbe':'!((c->eflags & FL_CF) || (c->eflags & FL_ZF))',
                    'fcmovnu':'!(c->eflags & FL_PF)'}[m]
            return [f'if({cond}) ac4_st_set(c,0, ac4_st(c,{i}));']
        if m == 'ffree':
            return []  # tag-word only; stack values independent here
        if m == 'fincstp':
            return ['c->x87_top = (c->x87_top + 1) & 7;']
        if m == 'fdecstp':
            return ['c->x87_top = (c->x87_top - 1) & 7;']
        if m in ('fnstenv','fstenv','fldenv','fnsave','fsave','frstor',
                 'fxsave','fxrstor') and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            if a is None: return None
            fn = {'fnstenv':'ac4_fnstenv','fstenv':'ac4_fnstenv',
                  'fldenv':'ac4_fldenv','fnsave':'ac4_fsave',
                  'fsave':'ac4_fsave','frstor':'ac4_frstor',
                  'fxsave':'ac4_fxsave','fxrstor':'ac4_fxrstor'}[m]
            return [f'{fn}(c, {a});']
        if m in ('fnstcw','fstcw') and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            return [f'mem_w16(c, {a}, c->x87_cw);'] if a else None
        return None

    def lift_atomic(self, ins):
        m, ops = ins.mnemonic, ins.operands
        if m in ('lock cmpxchg8b','cmpxchg8b') and len(ops)==1 and ops[0].type==X86_OP_MEM:
            a = self.addr_expr(ops[0])
            if a is None: return None
            t = self.fresh()
            return [f'uint32_t {t} = {a};',
                    f'uint64_t exp64 = ((uint64_t)c->edx<<32)|c->eax;',
                    f'uint64_t new64 = ((uint64_t)c->ecx<<32)|c->ebx;',
                    f'uint64_t old64 = mem_r64(c,{t});',
                    f'if(old64==exp64){{ mem_w64(c,{t},new64); c->eflags |= FL_ZF; }}',
                    f'else{{ c->eax = (uint32_t)old64; c->edx = (uint32_t)(old64>>32); c->eflags &= ~FL_ZF; }}']
        if m in ('lock xadd','xadd') and len(ops)==2 and ops[0].type==X86_OP_MEM and ops[0].size in (1,2,4):
            a = self.addr_expr(ops[0]); src = self.op_read(ops[1])
            if a is None or src is None: return None
            ta, tv, told = self.fresh(), self.fresh(), self.fresh()
            w = self.op_write(ops[1], told)
            if w is None: return None
            sz = ops[0].size
            if sz==4:
                return [f'uint32_t {ta} = {a};', f'uint32_t {tv} = {src};',
                        f'uint32_t {told} = ac4_atomic_xadd32(c, {ta}, {tv});',
                        f'c->eflags = ac4_flags_add(c->eflags, {told}, {tv}, {told}+{tv}, 4);', w]
            ut = 'uint8_t' if sz==1 else 'uint16_t'
            return [f'uint32_t {ta} = {a};', f'uint32_t {tv} = ({src}) & {hex((1<<(sz*8))-1)}u;',
                    f'uint32_t {told} = __atomic_fetch_add(({ut}*)(c->mem+{ta}), ({ut}){tv}, __ATOMIC_SEQ_CST);',
                    f'c->eflags = ac4_flags_add(c->eflags, {told}, {tv}, {told}+{tv}, {sz});', w]
        if m in ('lock cmpxchg','cmpxchg') and len(ops)==2 and ops[0].type==X86_OP_MEM and ops[0].size in (1,2,4):
            a = self.addr_expr(ops[0]); src = self.op_read(ops[1])
            if a is None or src is None: return None
            ta, texp = self.fresh(), self.fresh()
            sz = ops[0].size
            if sz==4:
                return [f'uint32_t {ta} = {a};', f'uint32_t {texp} = c->eax;',
                        f'if(ac4_atomic_cmpxchg32(c, {ta}, &{texp}, {src})){{',
                        f'  c->eflags = ac4_flags_sub(c->eflags, c->eax, c->eax, 0, 4);',
                        f'}} else {{',
                        f'  c->eflags = ac4_flags_sub(c->eflags, c->eax, {texp}, c->eax-{texp}, 4);',
                        f'  c->eax = {texp};', '}']
            ut = 'uint8_t' if sz==1 else 'uint16_t'
            acc = 'ac4_get_lo8(c->eax)' if sz==1 else 'ac4_get_lo16(c->eax)'
            setw = ('c->eax = ac4_set_lo8(c->eax, %s);' if sz==1
                    else 'c->eax = ac4_set_lo16(c->eax, %s);')
            return [f'uint32_t {ta} = {a};', f'{ut} {texp} = ({ut})({acc});',
                    f'if(__atomic_compare_exchange_n(({ut}*)(c->mem+{ta}), &{texp}, '
                    f'({ut})({src}), 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)){{',
                    f'  c->eflags = ac4_flags_sub(c->eflags, {acc}, {acc}, 0, {sz});',
                    f'}} else {{',
                    f'  c->eflags = ac4_flags_sub(c->eflags, {acc}, {texp}, {acc}-{texp}, {sz});',
                    '  ' + (setw % texp), '}']
        # lock add/sub/inc/dec/and/or/xor on dword memory
        lm = m[5:] if m.startswith('lock ') else None
        if lm in ('add','sub','and','or','xor') and len(ops)==2 and ops[0].type==X86_OP_MEM and ops[0].size in (1,2,4):
            a = self.addr_expr(ops[0]); src = self.op_read(ops[1])
            if a is None or src is None: return None
            fn = {'add':'__atomic_fetch_add','sub':'__atomic_fetch_sub','and':'__atomic_fetch_and',
                  'or':'__atomic_fetch_or','xor':'__atomic_fetch_xor'}[lm]
            ta, tv, told = self.fresh(), self.fresh(), self.fresh()
            oper = {'add':'+','sub':'-','and':'&','or':'|','xor':'^'}[lm]
            sz = ops[0].size
            ut = {1:'uint8_t',2:'uint16_t',4:'uint32_t'}[sz]
            flag = (f'c->eflags = ac4_flags_add(c->eflags,{told},{tv},{told}+{tv},{sz});' if lm=='add'
                    else f'c->eflags = ac4_flags_sub(c->eflags,{told},{tv},{told}-{tv},{sz});' if lm=='sub'
                    else f'c->eflags = ac4_flags_logic(c->eflags,{told}{oper}{tv},{sz});')
            return [f'uint32_t {ta} = {a};', f'uint32_t {tv} = {src};',
                    f'uint32_t {told} = {fn}(({ut}*)(c->mem+{ta}), ({ut}){tv}, __ATOMIC_SEQ_CST);', flag]
        if lm in ('inc','dec') and len(ops)==1 and ops[0].type==X86_OP_MEM and ops[0].size in (1,2,4):
            a = self.addr_expr(ops[0])
            if a is None: return None
            fn = '__atomic_fetch_add' if lm=='inc' else '__atomic_fetch_sub'
            ta, told = self.fresh(), self.fresh()
            sz = ops[0].size
            ut = {1:'uint8_t',2:'uint16_t',4:'uint32_t'}[sz]
            return [f'uint32_t {ta} = {a};',
                    f'uint32_t {told} = {fn}(({ut}*)(c->mem+{ta}), 1, __ATOMIC_SEQ_CST);',
                    f'c->eflags = ac4_flags_incdec(c->eflags,{told},{told}{"+" if lm=="inc" else "-"}1,{sz},{1 if lm=="inc" else 0});']
        return None


    def mm_idx(self, op):
        if op.type==X86_OP_REG and X86_REG_MM0 <= op.reg <= X86_REG_MM7:
            return op.reg - X86_REG_MM0
        return None
    def lift_mmx(self, ins):
        """MMX tail (phase 4): mm regs are separate uint64 state in Cpu."""
        m, ops = ins.mnemonic, ins.operands
        if m in ('emms','femms'):
            return []  # x87 tag reset only; our x87 stack is independent
        if m == 'rdtsc':
            t=self.fresh()
            return [f'uint64_t {t} = ac4_rdtsc();',
                    f'c->eax = (uint32_t){t};', f'c->edx = (uint32_t)({t} >> 32);']
        if m == 'movq' and len(ops)==2:
            n=self.mm_idx(ops[0])
            if n is not None:
                s=self.mm_idx(ops[1])
                if s is not None: return [f'c->mm[{n}] = c->mm[{s}];']
                if ops[1].type==X86_OP_MEM and ops[1].size==8:
                    a=self.addr_expr(ops[1])
                    return [f'c->mm[{n}] = mem_r64(c, {a});'] if a else None
                return None
            n=self.mm_idx(ops[1])
            if n is not None and ops[0].type==X86_OP_MEM and ops[0].size==8:
                a=self.addr_expr(ops[0])
                return [f'mem_w64(c, {a}, c->mm[{n}]);'] if a else None
            return None
        if m == 'movd' and len(ops)==2:
            n=self.mm_idx(ops[0])
            if n is not None:
                s=self.op_read(ops[1])
                return [f'c->mm[{n}] = (uint32_t)({s});'] if s else None
            n=self.mm_idx(ops[1])
            if n is not None:
                w=self.op_write(ops[0], f'(uint32_t)c->mm[{n}]')
                return [w] if w else None
            return None
        if m in ('psrad','psrld','pslld','psraw','psrlw','psllw','psrlq','psllq') and len(ops)==2:
            n=self.mm_idx(ops[0])
            if n is None: return None
            if ops[1].type==X86_OP_IMM: cnt=str(ops[1].imm & 0xff)
            else:
                s=self.mm_idx(ops[1])
                if s is not None: cnt=f'(c->mm[{s}] > 63 ? 64u : (uint32_t)c->mm[{s}])'
                elif ops[1].type==X86_OP_MEM and ops[1].size==8:
                    a=self.addr_expr(ops[1])
                    if a is None: return None
                    cnt=f'(mem_r64(c, {a}) > 63 ? 64u : (uint32_t)mem_r64(c, {a}))'
                else: return None
            width=16 if m.endswith('w') else 64 if m.endswith('q') else 32
            lanes=64//width
            ut={16:'uint16_t',32:'uint32_t',64:'uint64_t'}[width]
            it={16:'int16_t',32:'int32_t',64:'int64_t'}[width]
            t=self.fresh(); lines=[f'uint32_t {t} = {cnt};']
            for i in range(lanes):
                sh=i*width
                if 'psll' in m: expr=f'({t} >= {width}) ? 0 : (({ut})(v << {t}))'
                elif 'psra' in m: expr=f'({t} >= {width}) ? ({ut})((({it})v < 0) ? -1 : 0) : ({ut})((({it})v) >> {t})'
                else: expr=f'({t} >= {width}) ? 0 : (({ut})(v >> {t}))'
                lines.append(f'{{ {ut} v = ({ut})(c->mm[{n}] >> {sh}); v = {expr}; '
                             f'c->mm[{n}] = (c->mm[{n}] & ~((uint64_t)0xffffffffffffffffull >> {64-width} << {sh})) | ((uint64_t)v << {sh}); }}')
            return lines
        if m == 'cvtpi2ps' and len(ops)==2:
            n=self.xmm_idx(ops[0])
            if n is None: return None
            s=self.mm_idx(ops[1])
            if s is not None: src=f'c->mm[{s}]'
            elif ops[1].type==X86_OP_MEM and ops[1].size==8:
                a=self.addr_expr(ops[1])
                if a is None: return None
                src=f'mem_r64(c, {a})'
            else: return None
            t=self.fresh()
            return [f'uint64_t {t} = {src};',
                    f'c->xmm[{n}].f[0] = (float)(int32_t)(uint32_t){t};',
                    f'c->xmm[{n}].f[1] = (float)(int32_t)(uint32_t)({t} >> 32);']
        if m == 'pextrw' and len(ops)==3:
            s=self.xmm_idx(ops[1]); sm=self.mm_idx(ops[1])
            if ops[2].type!=X86_OP_IMM: return None
            imm=ops[2].imm & 7
            if s is not None: expr=f'(uint32_t)(uint16_t)(c->xmm[{s}].q[{imm//4}] >> {(imm%4)*16})'
            elif sm is not None: expr=f'(uint32_t)(uint16_t)(c->mm[{sm}] >> {(imm%4)*16})'
            else: return None
            w=self.op_write(ops[0], expr)
            return [w] if w else None
        if m in ('pxor','pand','por','pandn','paddd','psubd','paddw','psubw','paddb','psubb') and len(ops)==2:
            n=self.mm_idx(ops[0])
            if n is None: return None
            s=self.mm_idx(ops[1])
            if s is not None: src=f'c->mm[{s}]'
            elif ops[1].type==X86_OP_MEM and ops[1].size==8:
                a=self.addr_expr(ops[1])
                if a is None: return None
                src=f'mem_r64(c, {a})'
            else: return None
            if m=='pxor': return [f'c->mm[{n}] ^= {src};']
            if m=='pand': return [f'c->mm[{n}] &= {src};']
            if m=='por': return [f'c->mm[{n}] |= {src};']
            if m=='pandn': return [f'c->mm[{n}] = ~c->mm[{n}] & {src};']
            width=8 if m.endswith('b') else 16 if m.endswith('w') else 32
            oper='+' if 'padd' in m else '-'
            t=self.fresh(); lines=[f'uint64_t {t} = {src};']
            for i in range(64//width):
                sh=i*width; mask=(1<<width)-1
                lines.append(f'c->mm[{n}] = (c->mm[{n}] & ~(0x{mask:x}ull << {sh})) | '
                             f'((uint64_t)((uint32_t)((c->mm[{n}] >> {sh}) & 0x{mask:x}) {oper} '
                             f'(uint32_t)(({t} >> {sh}) & 0x{mask:x})) & 0x{mask:x}ull) << {sh};')
            return lines

        # ---- phase 26 MMX tail: punpck/pack/psadbw/pcmp/pmax/pmin/movntq ----
        def mm_src(op):
            si = self.mm_idx(op)
            if si is not None: return f'c->mm[{si}]'
            if op.type==X86_OP_MEM and op.size==8:
                a = self.addr_expr(op)
                return f'mem_r64(c, {a})' if a else None
            return None
        if m in ('punpcklbw','punpckhbw','punpcklwd','punpckhwd',
                 'punpckldq','punpckhdq') and len(ops)==2:
            n = self.mm_idx(ops[0]); src = mm_src(ops[1])
            if n is None or src is None: return None
            width, cnt = {'bw':(8,4),'wd':(16,2),'dq':(32,1)}[m[7:]]
            base = 0 if m[6]=='l' else cnt
            mask = (1<<width)-1
            ta, tb, tr = self.fresh(), self.fresh(), self.fresh()
            lines = [f'uint64_t {ta} = c->mm[{n}];', f'uint64_t {tb} = {src};',
                     f'uint64_t {tr} = 0;']
            for i in range(cnt):
                lines.append(f'{tr} |= (({ta} >> {(base+i)*width}) & 0x{mask:x}ull) << {2*i*width};')
                lines.append(f'{tr} |= (({tb} >> {(base+i)*width}) & 0x{mask:x}ull) << {(2*i+1)*width};')
            lines.append(f'c->mm[{n}] = {tr};')
            return lines
        if m in ('packsswb','packssdw','packuswb') and len(ops)==2:
            n = self.mm_idx(ops[0]); src = mm_src(ops[1])
            if n is None or src is None: return None
            ta, tb, tr = self.fresh(), self.fresh(), self.fresh()
            lines = [f'uint64_t {ta} = c->mm[{n}];', f'uint64_t {tb} = {src};',
                     f'uint64_t {tr} = 0;']
            if m=='packssdw':
                for half,t in ((0,ta),(1,tb)):
                    for i in range(2):
                        lines.append(f'{{ int32_t v = (int32_t)(uint32_t)({t} >> {i*32}); '
                                     f'uint64_t w = (uint16_t)(int16_t)(v>32767?32767:(v<-32768?-32768:v)); '
                                     f'{tr} |= w << {(half*2+i)*16}; }}')
            else:
                lo,hi = (0,255) if m=='packuswb' else (-128,127)
                for half,t in ((0,ta),(1,tb)):
                    for i in range(4):
                        lines.append(f'{{ int32_t v = (int16_t)(uint16_t)({t} >> {i*16}); '
                                     f'uint64_t w = (uint8_t)(v>{hi}?{hi}:(v<{lo}?{lo}:v)); '
                                     f'{tr} |= w << {(half*4+i)*8}; }}')
            lines.append(f'c->mm[{n}] = {tr};')
            return lines
        if m == 'psadbw' and len(ops)==2:
            n = self.mm_idx(ops[0]); src = mm_src(ops[1])
            if n is None or src is None: return None
            ta, tb = self.fresh(), self.fresh()
            terms = '+'.join(
                f'((uint8_t)({ta}>>{i*8})>(uint8_t)({tb}>>{i*8})'
                f'?(uint8_t)({ta}>>{i*8})-(uint8_t)({tb}>>{i*8})'
                f':(uint8_t)({tb}>>{i*8})-(uint8_t)({ta}>>{i*8}))' for i in range(8))
            return [f'uint64_t {ta} = c->mm[{n}];', f'uint64_t {tb} = {src};',
                    f'c->mm[{n}] = (uint16_t)({terms});']
        if m in ('pcmpeqb','pcmpeqw','pcmpeqd','pcmpgtb','pcmpgtw','pcmpgtd',
                 'pmaxsw','pminsw','pmaxub','pminub') and len(ops)==2:
            n = self.mm_idx(ops[0]); src = mm_src(ops[1])
            if n is None or src is None: return None
            if m.endswith('b') or m in ('pmaxub','pminub'):
                width, cast = 8, ('int8_t' if m=='pcmpgtb' else 'uint8_t')
            elif m.endswith('w') or m in ('pmaxsw','pminsw'):
                width, cast = 16, 'int16_t'
            else:
                width, cast = 32, 'int32_t'
            mask = (1<<width)-1
            ta, tb, tr = self.fresh(), self.fresh(), self.fresh()
            lines = [f'uint64_t {ta} = c->mm[{n}];', f'uint64_t {tb} = {src};',
                     f'uint64_t {tr} = 0;']
            for i in range(64//width):
                a = f'({cast})(uint{width}_t)({ta} >> {i*width})'
                b = f'({cast})(uint{width}_t)({tb} >> {i*width})'
                if m.startswith('pcmpeq'): expr = f'({a}=={b}) ? 0x{mask:x}ull : 0ull'
                elif m.startswith('pcmpgt'): expr = f'({a}>{b}) ? 0x{mask:x}ull : 0ull'
                elif m.startswith('pmax'): expr = f'(uint64_t)(uint{width}_t)(({a}>{b}) ? {a} : {b})'
                else: expr = f'(uint64_t)(uint{width}_t)(({a}<{b}) ? {a} : {b})'
                lines.append(f'{tr} |= ({expr}) << {i*width};')
            lines.append(f'c->mm[{n}] = {tr};')
            return lines
        if m in ('paddsb','paddusb','psubsb','psubusb','paddsw','paddusw',
                 'psubsw','psubusw','pmullw','pmulhw','pmulhuw','pmaddwd',
                 'pavgb','pavgw') and len(ops)==2:
            n = self.mm_idx(ops[0]); src = mm_src(ops[1])
            if n is None or src is None: return None
            ta, tb, tr = self.fresh(), self.fresh(), self.fresh()
            lines = [f'uint64_t {ta} = c->mm[{n}];', f'uint64_t {tb} = {src};',
                     f'uint64_t {tr} = 0;']
            if m=='pmaddwd':
                for i in range(2):
                    lines.append(f'{tr} |= (uint64_t)(uint32_t)(int32_t)'
                        f'((int32_t)(int16_t)({ta}>>{32*i})*(int16_t)({tb}>>{32*i}) + '
                        f'(int32_t)(int16_t)({ta}>>{32*i+16})*(int16_t)({tb}>>{32*i+16}))'
                        f' << {32*i};')
                lines.append(f'c->mm[{n}] = {tr};')
                return lines
            width = 8 if m.endswith('b') else 16
            for i in range(64//width):
                sh = i*width
                a = f'(int32_t)(int{width}_t)({ta}>>{sh})'
                b = f'(int32_t)(int{width}_t)({tb}>>{sh})'
                au = f'(int32_t)(uint{width}_t)({ta}>>{sh})'
                bu = f'(int32_t)(uint{width}_t)({tb}>>{sh})'
                if m.startswith('padd') or m.startswith('psub'):
                    oper = '+' if m.startswith('padd') else '-'
                    if 'us' in m:
                        lo, hi, expr = 0, (1<<width)-1, f'({au} {oper} {bu})'
                    else:
                        lo, hi, expr = -(1<<(width-1)), (1<<(width-1))-1, f'({a} {oper} {b})'
                    lines.append(f'{{ int32_t v = {expr}; {tr} |= '
                        f'(uint64_t)(uint{width}_t)(v>{hi}?{hi}:(v<{lo}?{lo}:v)) << {sh}; }}')
                elif m=='pmullw':
                    lines.append(f'{tr} |= (uint64_t)(uint16_t)({a}*{b}) << {sh};')
                elif m=='pmulhw':
                    lines.append(f'{tr} |= (uint64_t)(uint16_t)(({a}*{b})>>16) << {sh};')
                elif m=='pmulhuw':
                    lines.append(f'{tr} |= (uint64_t)(uint16_t)'
                        f'(((uint32_t){au}*(uint32_t){bu})>>16) << {sh};')
                else:
                    lines.append(f'{tr} |= (uint64_t)(uint{width}_t)'
                        f'((({au})+({bu})+1)>>1) << {sh};')
            lines.append(f'c->mm[{n}] = {tr};')
            return lines
        if m == 'movntq' and len(ops)==2:
            si = self.mm_idx(ops[1])
            if si is None or ops[0].type!=X86_OP_MEM: return None
            a = self.addr_expr(ops[0])
            return [f'mem_w64(c, {a}, c->mm[{si}]);'] if a else None
        return None

    def lift_insn(self, ins, labels):
        """Return list of C lines, or None if unsupported."""
        m = ins.mnemonic
        if m == 'repz ret': m = 'ret'  # F3 C3 AMD branch-predict hint
        if m == 'cpuid':
            return ['ac4_cpuid(c);']
        if m in ('bsf','bsr') and len(ins.operands)==2:
            src = self.op_read(ins.operands[1])
            if src is None: return None
            t = self.fresh()
            w = self.op_write(ins.operands[0], t)
            if w is None: return None
            fn = '__builtin_ctz' if m=='bsf' else '31-__builtin_clz'
            return [f'uint32_t {t} = {src};',
                    f'c->eflags = ({t}==0) ? (c->eflags|FL_ZF) : (c->eflags&~FL_ZF);',
                    f'if({t}) {t} = (uint32_t)({fn}({t}));', w]
        if m == 'pinsrw' and len(ins.operands)==3:
            n = self.xmm_idx(ins.operands[0])
            src = self.op_read(ins.operands[1])
            if n is None or src is None: return None
            lane = ins.operands[2].imm & 7
            return [f'c->xmm[{n}].u16[{lane}] = (uint16_t)({src});']
        ops = ins.operands
        va = ins.address
        if m in ('bts','btr','btc','bt') and len(ins.operands)==2:
            # Round23: memory bit base + register offset is NOT masked:
            # byte address = base + (offset>>3) (sign-extended), bit =
            # offset&7 (CRT bitsets with index>=32 hit wrong dword).
            # Register base masks offset to operand width; imm8 masks.
            dst_op, src_op = ins.operands[0], ins.operands[1]
            src = self.op_read(src_op)
            if src is None: return None
            sz = dst_op.size
            if sz not in (2,4): return None
            t, tb = self.fresh(), self.fresh()
            if dst_op.type==X86_OP_MEM and src_op.type!=X86_OP_IMM:
                a = self.addr_expr(dst_op)
                if a is None: return None
                ta = self.fresh()
                lines = [f'int32_t {tb} = (int32_t)({src});',
                         f'uint32_t {ta} = (uint32_t)((int32_t)({a}) + ({tb}>>3));',
                         f'uint32_t {t} = mem_r8(c, {ta});',
                         f'c->eflags = ({t}>>({tb}&7))&1 ? (c->eflags|FL_CF) : (c->eflags&~FL_CF);']
                if m=='bts': lines.append(f'{t} |= (1u<<({tb}&7));')
                if m=='btr': lines.append(f'{t} &= ~(1u<<({tb}&7));')
                if m=='btc': lines.append(f'{t} ^= (1u<<({tb}&7));')
                if m!='bt': lines.append(f'mem_w8(c, {ta}, (uint8_t){t});')
                return lines
            dst = self.op_read(dst_op)
            if dst is None: return None
            lines = [f'uint32_t {t} = {dst};',
                     f'uint32_t {tb} = ({src}) & {sz*8-1};',
                     f'c->eflags = ({t}>>{tb})&1 ? (c->eflags|FL_CF) : (c->eflags&~FL_CF);']
            if m=='bts': lines.append(f'{t} |= (1u<<{tb});')
            if m=='btr': lines.append(f'{t} &= ~(1u<<{tb});')
            if m=='btc': lines.append(f'{t} ^= (1u<<{tb});')
            if m!='bt':
                w = self.op_write(dst_op, t)
                if w is None: return None
                lines.append(w)
            return lines
        if m == 'clc': return ['c->eflags &= ~FL_CF;']
        if m == 'stc': return ['c->eflags |= FL_CF;']
        if m == 'cmc': return ['c->eflags ^= FL_CF;']
        if m == 'pushfd':
            return ['ac4_push32(c, c->eflags);']
        if m == 'popfd':
            return ['c->eflags = mem_r32(c, c->esp);', 'c->esp += 4;']
        if m == 'xlatb':
            return ['c->eax = ac4_set_lo8(c->eax, mem_r8(c, c->ebx + ac4_get_lo8(c->eax)));']
        if m == 'lahf':
            return ['c->eax = ac4_set_hi8(c->eax, (uint8_t)((c->eflags & (FL_SF|FL_ZF|FL_AF|FL_PF|FL_CF)) | 0x02)); /* bit1 always 1 */']
        if m.startswith(('movaps','movups','movapd','movupd','movdqa','movdqu','movss','movsd',
                         'movq','movd','addp','subp','mulp','divp','adds','subs','muls','divs',
                         'minp','maxp','mins','maxs','sqrt','xorps','xorpd','pxor','andps','andpd',
                         'pand','orps','orpd','por','andnp','padd','psub','shufps','pshufd','pshufhw','pshuflw',
                         'pmul','pmaddwd','pavg','hadd','hsub','lddqu','movq2dq','movdq2q','movnti',
                         'sfence','lfence','mfence','clflush','pause',
                         'unpck','movhlps','movlpd','movhpd','movlps','movhps','rsqrt','rcp','cmp','psll','psrl','psra','movlhps','movmsk','comis','ucomis','cvt','ldmxcsr','stmxcsr','pcmp','pmovmskb','pmax','pmin','punpck','pack','psadbw','addsub','shufpd','movnt','movsldup','movshdup','movddup')):
            r = self.lift_sse(ins)
            if r is not None: return r
        if m in ('rdtsc','emms','femms','cvtpi2ps','pextrw','punpcklbw','punpckhbw','punpcklwd','punpckhwd','punpckldq','punpckhdq','packsswb','packssdw','packuswb','psadbw','movntq') or \
           any(self.mm_idx(o) is not None for o in ops):
            r = self.lift_mmx(ins)
            if r is not None: return r
        if m.startswith('f') or m == 'sahf':
            r = self.lift_x87(ins)
            if r is not None: return r
        if m.startswith('lock ') or m in ('xadd','cmpxchg','cmpxchg8b'):
            r = self.lift_atomic(ins)
            if r is not None: return r
        if m in ('nop','int3','wait','fwait') or m.startswith('prefetch'):
            return []
        if m == 'mov' and len(ops)==2:
            src = self.op_read(ops[1]); 
            if src is None: return None
            w = self.op_write(ops[0], src)
            return [w] if w else None
        if m == 'lea' and len(ops)==2 and ops[1].type==X86_OP_MEM:
            a = self.addr_expr(ops[1])
            if a is None: return None
            w = self.op_write(ops[0], a)
            return [w] if w else None
        if m in ('movzx','movsx') and len(ops)==2:
            src = self.op_read(ops[1])
            if src is None: return None
            sz = ops[1].size
            if m=='movsx' and sz==1: src = f'(uint32_t)(int32_t)(int8_t)({src})'
            elif m=='movsx' and sz==2: src = f'(uint32_t)(int32_t)(int16_t)({src})'
            w = self.op_write(ops[0], src)
            return [w] if w else None
        if m == 'push' and len(ops)==1:
            src = self.op_read(ops[0])
            if src is None: return None
            if ops[0].size == 2:
                # push r/m16: ESP -= 2 (difftest-verified)
                t = self.fresh()
                return [f'uint32_t {t} = {src};', 'c->esp -= 2;',
                        f'mem_w16(c, c->esp, (uint16_t){t});']
            if ops[0].size != 4: return None
            return [f'ac4_push32(c, {src});']
        if m == 'pop' and len(ops)==1:
            t = self.fresh()
            w = self.op_write(ops[0], t)
            if w is None: return None
            if ops[0].size == 2:
                return [f'uint32_t {t} = mem_r16(c, c->esp);',
                        'c->esp += 2;', w]
            return [f'uint32_t {t} = ac4_pop32(c);', w]
        if m in ('add','sub','and','or','xor') and len(ops)==2:
            a = self.op_read(ops[0]); b = self.op_read(ops[1])
            if a is None or b is None: return None
            sz = ops[0].size
            if sz not in (1,2,4): return None
            ta, tb, tr = self.fresh(), self.fresh(), self.fresh()
            oper = {'add':'+','sub':'-','and':'&','or':'|','xor':'^'}[m]
            lines = [f'uint32_t {ta} = {a};', f'uint32_t {tb} = {b};',
                     f'uint32_t {tr} = ({ta} {oper} {tb}) & ac4_mask({sz});']
            if m=='add': lines.append(f'c->eflags = ac4_flags_add(c->eflags,{ta},{tb},{tr},{sz});')
            elif m=='sub': lines.append(f'c->eflags = ac4_flags_sub(c->eflags,{ta},{tb},{tr},{sz});')
            else: lines.append(f'c->eflags = ac4_flags_logic(c->eflags,{tr},{sz});')
            w = self.op_write(ops[0], tr)
            if w is None: return None
            lines.append(w)
            return lines
        if m in ('cmp','test') and len(ops)==2:
            a = self.op_read(ops[0]); b = self.op_read(ops[1])
            if a is None or b is None: return None
            sz = ops[0].size
            if sz not in (1,2,4): return None
            ta, tb, tr = self.fresh(), self.fresh(), self.fresh()
            if m=='cmp':
                return [f'uint32_t {ta} = {a};', f'uint32_t {tb} = {b};',
                        f'uint32_t {tr} = ({ta} - {tb}) & ac4_mask({sz});',
                        f'c->eflags = ac4_flags_sub(c->eflags,{ta},{tb},{tr},{sz});']
            return [f'uint32_t {tr} = ({a} & {b}) & ac4_mask({sz});',
                    f'c->eflags = ac4_flags_logic(c->eflags,{tr},{sz});']
        if m in ('inc','dec') and len(ops)==1:
            a = self.op_read(ops[0])
            if a is None: return None
            sz = ops[0].size
            if sz not in (1,2,4): return None
            ta, tr = self.fresh(), self.fresh()
            delta = '+ 1' if m=='inc' else '- 1'
            w = self.op_write(ops[0], tr)
            if w is None: return None
            return [f'uint32_t {ta} = {a};',
                    f'uint32_t {tr} = ({ta} {delta}) & ac4_mask({sz});',
                    f'c->eflags = ac4_flags_incdec(c->eflags,{ta},{tr},{sz},{1 if m=="inc" else 0});', w]
        if m in ('neg','not') and len(ops)==1:
            a = self.op_read(ops[0])
            if a is None: return None
            sz = ops[0].size
            if sz not in (1,2,4): return None
            ta, tr = self.fresh(), self.fresh()
            expr = f'(0u - {ta})' if m=='neg' else f'(~{ta})'
            w = self.op_write(ops[0], tr)
            if w is None: return None
            lines = [f'uint32_t {ta} = {a};', f'uint32_t {tr} = {expr} & ac4_mask({sz});']
            if m=='neg':
                lines.append(f'c->eflags = ac4_flags_sub(c->eflags,0,{ta},{tr},{sz});')
            lines.append(w)
            return lines
        if m in ('shl','sal','shr','sar','rol','ror','rcl','rcr') and len(ops)==2:
            a = self.op_read(ops[0])
            if a is None: return None
            sz = ops[0].size
            if sz not in (1,2,4): return None
            if ops[1].type==X86_OP_IMM: cnt = f'({ops[1].imm & 31}u)'
            elif ops[1].type==X86_OP_REG and ops[1].reg==X86_REG_CL:
                cnt = '(ac4_get_lo8(c->ecx) & 31u)'
            else: return None
            kind = {'shl':0,'sal':0,'shr':1,'sar':2,'rol':3,'ror':4,'rcl':5,'rcr':6}[m]
            ta, tr = self.fresh(), self.fresh()
            w = self.op_write(ops[0], tr)
            if w is None: return None
            return [f'uint32_t {ta} = {a};',
                    f'uint32_t {tr} = ac4_shift(c, {kind}, {ta}, {cnt}, {sz});', w]
        if m == 'imul' and len(ops) in (2,3):
            if len(ops)==2:
                a = self.op_read(ops[0]); b = self.op_read(ops[1])
            else:
                a = self.op_read(ops[1]); b = self.op_read(ops[2])
            if a is None or b is None: return None
            sz = ops[0].size
            if sz not in (2,4): return None
            cast = 'int16_t' if sz==2 else 'int32_t'
            ta, tb, tp = self.fresh(), self.fresh(), self.fresh()
            w = self.op_write(ops[0], f'(uint32_t){tp}')
            if w is None: return None
            lo = '-32768' if sz==2 else '-2147483648ll'
            hi = '32767' if sz==2 else '2147483647ll'
            return [f'int64_t {ta} = ({cast})({a});',
                    f'int64_t {tb} = ({cast})({b});',
                    f'int64_t {tp} = {ta} * {tb};',
                    f'c->eflags &= ~(FL_CF|FL_OF);',
                    f'if({tp} < {lo} || {tp} > {hi}) c->eflags |= FL_CF|FL_OF;',
                    w]
        if m == 'xchg' and len(ops)==2:
            # address temp first: xchg eax,[eax] must not recompute the
            # address after eax is overwritten (phase 4A)
            mem_op = ops[0] if ops[0].type==X86_OP_MEM else \
                ops[1] if ops[1].type==X86_OP_MEM else None
            if mem_op is not None and mem_op.size in (1,2,4):
                a = self.addr_expr(mem_op)
                other = ops[1] if mem_op is ops[0] else ops[0]
                src = self.op_read(other)
                if a is None or src is None: return None
                sz = mem_op.size
                ta, tv, to = self.fresh(), self.fresh(), self.fresh()
                w = self.op_write(other, tv)
                if w is None: return None
                return [f'uint32_t {ta} = {a};',
                        f'uint32_t {tv} = mem_r{sz*8}(c, {ta});',
                        f'uint32_t {to} = {src};',
                        f'mem_w{sz*8}(c, {ta}, {to});', w]
            a = self.op_read(ops[0]); b = self.op_read(ops[1])
            if a is None or b is None: return None
            t = self.fresh()
            w1 = self.op_write(ops[0], b); w2 = self.op_write(ops[1], t)
            if w1 is None or w2 is None: return None
            return [f'uint32_t {t} = {a};', w1, w2]

        if m in ('adc','sbb') and len(ops)==2:
            a = self.op_read(ops[0]); b = self.op_read(ops[1])
            if a is None or b is None: return None
            sz = ops[0].size
            if sz not in (1,2,4): return None
            ta, tb, tr = self.fresh(), self.fresh(), self.fresh()
            w = self.op_write(ops[0], tr)
            if w is None: return None
            return [f'uint32_t {ta} = {a};', f'uint32_t {tb} = {b};',
                    f'uint32_t {tr} = ac4_{m}(c, {ta}, {tb}, {sz});', w]
        if m in ('mul','imul') and len(ops)==1:
            s = self.op_read(ops[0])
            if s is None: return None
            sz = ops[0].size; t = self.fresh()
            if sz==4:
                if m=='mul':
                    return [f'uint64_t {t} = (uint64_t)c->eax * (uint32_t)({s});',
                            f'c->eax = (uint32_t){t};', f'c->edx = (uint32_t)({t}>>32);',
                            f'c->eflags &= ~(FL_CF|FL_OF);',
                            f'if(c->edx) c->eflags |= FL_CF|FL_OF;']
                return [f'int64_t {t} = (int64_t)(int32_t)c->eax * (int32_t)({s});',
                        f'c->eax = (uint32_t){t};', f'c->edx = (uint32_t)((uint64_t){t}>>32);',
                        f'c->eflags &= ~(FL_CF|FL_OF);',
                        f'if({t} < -2147483648ll || {t} > 2147483647ll) c->eflags |= FL_CF|FL_OF;']
            if sz==2:
                if m=='mul':
                    return [f'uint32_t {t} = ac4_get_lo16(c->eax) * ac4_get_lo16({s});',
                            f'c->eax = ac4_set_lo16(c->eax, {t});',
                            f'c->edx = ac4_set_lo16(c->edx, {t}>>16);',
                            f'c->eflags &= ~(FL_CF|FL_OF);',
                            f'if({t}>>16) c->eflags |= FL_CF|FL_OF;']
                return [f'int32_t {t} = (int32_t)(int16_t)ac4_get_lo16(c->eax) * (int16_t)ac4_get_lo16({s});',
                        f'c->eax = ac4_set_lo16(c->eax, (uint32_t){t});',
                        f'c->edx = ac4_set_lo16(c->edx, (uint32_t){t}>>16);',
                        f'c->eflags &= ~(FL_CF|FL_OF);',
                        f'if({t} < -32768 || {t} > 32767) c->eflags |= FL_CF|FL_OF;']
            if sz==1:
                if m=='mul':
                    return [f'uint32_t {t} = ac4_get_lo8(c->eax) * ac4_get_lo8({s});',
                            f'c->eax = ac4_set_lo16(c->eax, {t});',
                            f'c->eflags &= ~(FL_CF|FL_OF);',
                            f'if({t}>>8) c->eflags |= FL_CF|FL_OF;']
                return [f'int32_t {t} = (int32_t)(int8_t)ac4_get_lo8(c->eax) * (int8_t)ac4_get_lo8({s});',
                        f'c->eax = ac4_set_lo16(c->eax, (uint32_t){t});',
                        f'c->eflags &= ~(FL_CF|FL_OF);',
                        f'if({t} < -128 || {t} > 127) c->eflags |= FL_CF|FL_OF;']
            return None
        if m in ('div','idiv') and len(ops)==1:
            s = self.op_read(ops[0])
            if s is None: return None
            sz = ops[0].size; t = self.fresh()
            guard = f'if(!{t}) ac4_todo(c, 0x{va:08x}u, "{m} by zero");'
            if sz==4:
                if m=='div':
                    return [f'uint32_t {t} = {s};', guard,
                            f'{{ uint64_t dvd = ((uint64_t)c->edx<<32) | c->eax;',
                            f'  if(dvd / {t} > 0xffffffffull) ac4_todo(c, 0x{va:08x}u, "div overflow");',
                            f'  c->eax = (uint32_t)(dvd / {t}); c->edx = (uint32_t)(dvd % {t}); }}']
                return [f'int32_t {t} = (int32_t)({s});', guard,
                        f'{{ int64_t dvd = (int64_t)(((uint64_t)c->edx<<32) | c->eax);',
                        f'  int64_t q = dvd / {t};',
                        f'  if(q > 2147483647ll || q < -2147483648ll) ac4_todo(c, 0x{va:08x}u, "idiv overflow");',
                        f'  c->eax = (uint32_t)q; c->edx = (uint32_t)(dvd % {t}); }}']
            if sz==2:
                if m=='div':
                    return [f'uint32_t {t} = ac4_get_lo16({s});', guard,
                            f'{{ uint32_t dvd = (ac4_get_lo16(c->edx)<<16) | ac4_get_lo16(c->eax);',
                            f'  if(dvd / {t} > 0xffffu) ac4_todo(c, 0x{va:08x}u, "div overflow");',
                            f'  c->eax = ac4_set_lo16(c->eax, dvd / {t});',
                            f'  c->edx = ac4_set_lo16(c->edx, dvd % {t}); }}']
                return [f'int32_t {t} = (int16_t)ac4_get_lo16({s});', guard,
                        f'{{ int32_t dvd = (int32_t)((ac4_get_lo16(c->edx)<<16) | ac4_get_lo16(c->eax));',
                        f'  if(dvd / {t} > 32767 || dvd / {t} < -32768) ac4_todo(c, 0x{va:08x}u, "idiv overflow");',
                        f'  c->eax = ac4_set_lo16(c->eax, (uint32_t)(dvd / {t}));',
                        f'  c->edx = ac4_set_lo16(c->edx, (uint32_t)(dvd % {t})); }}']
            if sz==1:
                if m=='div':
                    return [f'uint32_t {t} = ac4_get_lo8({s});', guard,
                            f'{{ uint32_t dvd = ac4_get_lo16(c->eax);',
                            f'  if(dvd / {t} > 0xffu) ac4_todo(c, 0x{va:08x}u, "div overflow");',
                            f'  c->eax = ac4_set_lo8(c->eax, dvd / {t});',
                            f'  c->eax = ac4_set_hi8(c->eax, dvd % {t}); }}']
                return [f'int32_t {t} = (int8_t)ac4_get_lo8({s});', guard,
                        f'{{ int32_t dvd = (int16_t)ac4_get_lo16(c->eax);',
                        f'  if(dvd / {t} > 127 || dvd / {t} < -128) ac4_todo(c, 0x{va:08x}u, "idiv overflow");',
                        f'  c->eax = ac4_set_lo8(c->eax, (uint32_t)(dvd / {t}));',
                        f'  c->eax = ac4_set_hi8(c->eax, (uint32_t)(dvd % {t})); }}']
            return None
        if m == 'lahf':
            return ['c->eax = ac4_set_hi8(c->eax, (c->eflags & (FL_SF|FL_ZF|FL_AF|FL_PF|FL_CF)) | 0x02u);']
        if m in ('shld','shrd') and len(ops)==3:
            a = self.op_read(ops[0]); b = self.op_read(ops[1])
            if a is None or b is None: return None
            sz = ops[0].size
            if sz not in (2,4): return None
            if ops[2].type==X86_OP_IMM: cnt = f'({ops[2].imm & 31}u)'
            elif ops[2].type==X86_OP_REG and ops[2].reg==X86_REG_CL:
                cnt = '(ac4_get_lo8(c->ecx) & 31u)'
            else: return None
            ta, tb, tr = self.fresh(), self.fresh(), self.fresh()
            w = self.op_write(ops[0], tr)
            if w is None: return None
            kind = 0 if m=='shld' else 1
            return [f'uint32_t {ta} = {a};', f'uint32_t {tb} = {b};',
                    f'uint32_t {tr} = ac4_shld_shrd(c, {kind}, {ta}, {tb}, {cnt}, {sz});', w]
        if m in ('rep movsd','rep movsb','rep movsw','rep stosd','rep stosb','rep stosw',
                 'movsd','movsb','movsw','stosd','stosb','stosw','lodsd','lodsb','lodsw',
                 'rep lodsb','rep lodsw','rep lodsd'):
            # plain movsd reaching here is the string op (SSE handled
            # earlier). Round23: cpu.h helpers, byte-exact DF/overlap
            # pattern semantics + memmove/memset fast paths (CRT
            # memcpy/memset intrinsics were element loops).
            rep = m.startswith('rep ')
            base_m = m[4:] if rep else m
            sz = {'b':1,'w':2,'d':4}[base_m[-1]]
            if base_m.startswith('movs'):
                return [f'ac4_rep_movs(c, {sz}, {1 if rep else 0});']
            if base_m.startswith('stos'):
                return [f'ac4_rep_stos(c, {sz}, {1 if rep else 0});']
            if rep:  # rep lods: only last load observable
                return [f'if(c->ecx){{ c->esi += ((c->eflags & FL_DF) ? '
                        f'-(int32_t)({sz}*(c->ecx-1)) : (int32_t)({sz}*(c->ecx-1))); '
                        f'ac4_rep_lods(c, {sz}); c->ecx = 0; }}']
            return [f'ac4_rep_lods(c, {sz});']
        if m in ('scasb','scasw','scasd','cmpsb','cmpsw','cmpsd',
                 'repne scasb','repne scasw','repne scasd',
                 'repe scasb','repe scasw','repe scasd',
                 'repne cmpsb','repne cmpsw','repne cmpsd',
                 'repe cmpsb','repe cmpsw','repe cmpsd',
                 'rep scasb','rep scasw','rep scasd',
                 'rep cmpsb','rep cmpsw','rep cmpsd'):
            base_m = m.split()[-1]
            sz = {'b':1,'w':2,'d':4}[base_m[-1]]
            kind = 0 if base_m.startswith('scas') else 1
            rep = 2 if m.startswith('repne ') else \
                  1 if (m.startswith('repe ') or m.startswith('rep ')) else 0
            return [f'ac4_rep_scan(c, {sz}, {kind}, {rep});']
        if m in ('cld','std'):
            return ['c->eflags &= ~FL_DF;'] if m=='cld' else ['c->eflags |= FL_DF;']
        if m == 'cbw':
            return ['c->eax = ac4_set_lo16(c->eax, (uint32_t)(int32_t)(int8_t)ac4_get_lo8(c->eax));']
        if m == 'cwd':
            return ['c->edx = ac4_set_lo16(c->edx, (c->eax & 0x8000u) ? 0xffffu : 0u);']
        if m == 'bswap' and len(ops)==1:
            a = self.op_read(ops[0])
            if a is None: return None
            t = self.fresh()
            w = self.op_write(ops[0], t)
            if w is None: return None
            return [f'uint32_t {t} = __builtin_bswap32({a});', w]
        if m == 'cdq':
            return ['c->edx = (c->eax & 0x80000000u) ? 0xffffffffu : 0u;']
        if m == 'cwde':
            return ['c->eax = (uint32_t)(int32_t)(int16_t)ac4_get_lo16(c->eax);']
        if m == 'leave':
            return ['c->esp = c->ebp;', 'c->ebp = ac4_pop32(c);']
        if m == 'call' and len(ops)==1:
            if ops[0].type==X86_OP_IMM:
                return [f'ac4_push32(c, 0x{va+ins.size:08x}u);',
                        f'ac4_call(c, 0x{ops[0].imm & 0xffffffff:08x}u);']
            # call dword ptr [IAT slot] -> generated import thunk dispatch
            if ops[0].type==X86_OP_MEM and not ops[0].mem.base and not ops[0].mem.index:
                iat = ops[0].mem.disp & 0xffffffff
                if iat in self.imports:
                    dll,name = self.imports[iat]
                    return [f'ac4_push32(c, 0x{va+ins.size:08x}u);',
                            f'ac4_call_import(c, 0x{iat:08x}u); /* {dll}!{name} */']
            src = self.op_read(ops[0])
            if src is None: return None
            t = self.fresh()
            return [f'uint32_t {t} = {src};',
                    f'ac4_push32(c, 0x{va+ins.size:08x}u);',
                    f'ac4_call_indirect(c, {t});']
        if m == 'ret':
            if ops and ops[0].type==X86_OP_IMM:
                return [f'c->esp += {4 + ops[0].imm};', 'return;']
            return ['c->esp += 4;', 'return;']
        if m == 'jmp' and len(ops)==1:
            if ops[0].type==X86_OP_IMM:
                tgt = ops[0].imm & 0xffffffff
                if tgt in labels: return [f'goto L_{tgt:x};']
                # tail jump out of function: dispatch like a call without return addr
                return [f'ac4_call(c, 0x{tgt:08x}u);', 'return;']
            if ops[0].type==X86_OP_MEM and not ops[0].mem.base and not ops[0].mem.index:
                iat = ops[0].mem.disp & 0xffffffff
                if iat in self.imports:
                    dll,name = self.imports[iat]
                    return [f'ac4_call_import(c, 0x{iat:08x}u); /* tail {dll}!{name} */', 'return;']
            targets = self.jump_table_targets(ins)
            if targets:
                inside = sorted({t for t in targets if t in labels})
                if inside:
                    self.jumptables += 1; self.jumptable_targets += len(inside)
                    t = self.fresh()
                    lines = [f'uint32_t {t} = {self.op_read(ops[0])};',
                             f'switch({t}){{']
                    for tgt in inside:
                        lines.append(f'  case 0x{tgt:08x}u: goto L_{tgt:x};')
                    lines += ['  default: ac4_call_indirect(c, '+t+'); return;', '}']
                    return lines
            src = self.op_read(ops[0])
            if src is None: return None
            return [f'ac4_call_indirect(c, {src});', 'return;']
        if m in self.COND and len(ops)==1 and ops[0].type==X86_OP_IMM:
            tgt = ops[0].imm & 0xffffffff
            if tgt in labels:
                return [f'if({self.COND[m]}) goto L_{tgt:x};']
            return [f'if({self.COND[m]}){{ ac4_call(c, 0x{tgt:08x}u); return; }}']
        if m in ('setne','sete','seta','setae','setb','setbe','setg','setge','setl','setle',
                 'seto','setno','sets','setns','setp','setnp') and len(ops)==1:
            cond = self.COND.get('j'+m[3:])
            if cond is None: return None
            w = self.op_write(ops[0], f'({cond} ? 1u : 0u)')
            return [w] if w else None
        if m in ('loop','loope','loopne','loopz','loopnz','jecxz') and \
                len(ops)==1 and ops[0].type==X86_OP_IMM:
            tgt = ops[0].imm & 0xffffffff
            if m=='jecxz':
                cond = '(c->ecx == 0)'
                pre = []
            else:
                pre = ['c->ecx--;']
                cond = '(c->ecx != 0)'
                if m in ('loope','loopz'): cond += ' && (c->eflags & FL_ZF)'
                if m in ('loopne','loopnz'): cond += ' && !(c->eflags & FL_ZF)'
            if tgt in labels:
                return pre + [f'if({cond}) goto L_{tgt:x};']
            return pre + [f'if({cond}){{ ac4_call(c, 0x{tgt:08x}u); return; }}']
        if m == 'enter' and len(ops)==2:
            # nesting level 0 only (CRT frame setup); level>0 = todo
            if ops[1].imm & 31: return None
            return ['ac4_push32(c, c->ebp);', 'c->ebp = c->esp;',
                    f'c->esp -= {ops[0].imm & 0xffff};']
        if m in ('cmove','cmovne','cmova','cmovae','cmovb','cmovbe','cmovg','cmovge',
                 'cmovl','cmovle','cmovo','cmovno','cmovs','cmovns','cmovp','cmovnp') and len(ops)==2:
            cond = self.COND.get('j'+m[4:])
            src = self.op_read(ops[1])
            if cond is None or src is None: return None
            w = self.op_write(ops[0], src)
            return [f'if({cond}){{ {w} }}'] if w else None
        return None

    def decode_reachable(self, md, code, text_va, rva, max_bytes):
        """Exact extent via control-flow reachability (phase 3): follow
        fallthrough/jcc/direct jmp/jump-table targets from entry; ret ends a
        path; a direct jump to another known function start is a tail call,
        not part of this function. Unreachable bytes (padding, jump-table
        data, neighbour functions, false-boundary decodes like in/bound/
        iretd after ret) are excluded. Returns (insns dict va->ins, old_count)
        where old_count is the phase-2 decode-to-int3 count for comparison."""
        base_va = self.base + rva
        limit_va = base_va + max_bytes
        # old heuristic count
        old = 0
        off0 = rva - text_va
        for ins in md.disasm(code[off0:off0+max_bytes], base_va):
            old += 1
            if ins.mnemonic == 'int3' and old > 1:
                old -= 1; break
        insns = {}
        work = [base_va]
        while work:
            va = work.pop()
            while base_va <= va < limit_va and va not in insns:
                off = va - self.base - text_va
                if off < 0 or off >= len(code): break
                decoded = list(md.disasm(code[off:off+16], va, count=1))
                if not decoded: break
                ins = decoded[0]
                if ins.mnemonic == 'int3': break
                insns[va] = ins
                nxt = va + ins.size
                m = ins.mnemonic
                if m in ('ret','retf','iretd','iret'):
                    break
                if m == 'jmp' and ins.operands:
                    op = ins.operands[0]
                    if op.type == X86_OP_IMM:
                        tgt = op.imm & 0xffffffff
                        if base_va <= tgt < limit_va and (tgt-self.base) not in self.funcs:
                            work.append(tgt)
                        elif tgt == base_va:
                            work.append(tgt)
                        break
                    targets = self.jump_table_targets(ins)
                    if targets:
                        for tgt in targets:
                            if base_va <= tgt < limit_va:
                                work.append(tgt)
                    break
                if (m in self.COND or m in ('loop','loope','loopne','loopz','loopnz','jecxz')) and ins.operands and ins.operands[0].type == X86_OP_IMM:
                    tgt = ins.operands[0].imm & 0xffffffff
                    if base_va <= tgt < limit_va and (tgt-self.base) not in self.funcs:
                        work.append(tgt)
                    va = nxt; continue
                va = nxt
        return insns, old

    def lift_function(self, md, code, text_va, rva, max_bytes):
        self.tmp = 0  # deterministic temp names per function (phase 12:
                      # global counter made re-lifted chunks hash-change
                      # every run, recompiling all 64 chunks each iterate)
        insns_map, old_count = self.decode_reachable(md, code, text_va, rva, max_bytes)
        if not insns_map:
            return None, 0, 0, old_count
        insns = [insns_map[va] for va in sorted(insns_map)]
        labels = set(insns_map.keys())
        lines = [f'void fn_{rva:x}(Cpu*c){{']
        todos = 0
        for ins in insns:
            lines.append(f'L_{ins.address:x}:;')
            lifted = self.lift_insn(ins, labels)
            if lifted is None:
                self.todo[ins.mnemonic] += 1
                todos += 1
                lines.append(f'  ac4_todo(c, 0x{ins.address:08x}u, "{ins.mnemonic}"); /* {ins.mnemonic} {ins.op_str} */')
            else:
                lines.extend('  ' + l for l in lifted)
        lines.append('}')
        return '\n'.join(lines), len(insns), todos, old_count

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--sample', type=int, default=5000)
    ap.add_argument('--out', default=os.path.join(os.path.dirname(__file__),'..','..','build','sample.c'))
    args = ap.parse_args()
    d, base, text, secs = load_pe(EXE)
    _, tva, tvs, trp, trs = text
    code = d[trp:trp+trs]
    funcs = sorted(json.load(open(FUNCS)))
    stride = max(1, len(funcs)//args.sample)
    sample = funcs[::stride][:args.sample]
    md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True
    imp_path = os.path.join(os.path.dirname(__file__),'..','..','build','imports.json')
    imports = {}
    if os.path.exists(imp_path):
        imports = {int(k):v for k,v in json.load(open(imp_path)).items()}
    lifter = Lifter(base, imports=imports, pe_data=d, secs=secs, funcs=set(funcs))
    chunks = ['/* Generated by src/lifter/lift.py - derived from AC4BFSP.exe, private/local only. */',
              '#include "../src/runtime/cpu.h"', '']
    full = with_todo = total_insns = total_todo = 0
    old_insns = extent_changed = 0
    for i, rva in enumerate(sample):
        nxt = sample[i+1] if i+1 < len(sample) else rva+4096
        # extent: to next known function overall, capped
        idx = funcs.index(rva) if False else None
        max_bytes = 8192
        src, n, todos, old_n = lifter.lift_function(md, code, tva, rva, max_bytes)
        if src is None: continue
        chunks.append(src)
        total_insns += n; total_todo += todos; old_insns += old_n
        if n != old_n: extent_changed += 1
        if todos == 0: full += 1
        else: with_todo += 1
    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    open(args.out,'w').write('\n\n'.join(chunks)+'\n')
    print(f'sample functions: {full+with_todo} (stride {stride} of {len(funcs)})')
    print(f'fully lifted: {full} ({full/(full+with_todo)*100:.1f}%)')
    print(f'with TODOs: {with_todo}')
    print(f'instructions: {total_insns}, todo insns: {total_todo} ({total_todo/total_insns*100:.1f}%)')
    print('top unsupported:', lifter.todo.most_common(25))
    print(f'extent: reachable insns {total_insns} vs old decode-to-int3 {old_insns}; '
          f'functions with changed extent: {extent_changed}')
    print(f'jump tables lifted as switch: {lifter.jumptables} '
          f'({lifter.jumptable_targets} in-function targets)')
    print(f'generated C: {os.path.getsize(args.out)} bytes -> {args.out}')

if __name__ == '__main__':
    main()
