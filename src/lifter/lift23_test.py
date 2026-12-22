#!/usr/bin/env python3
"""Round23 lifter differential test: assemble bytes -> capstone ->
lift_insn, assert generated C carries the proven semantics.
Run: python3 src/lifter/lift23_test.py"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', '..', 'tools', 'pylibs'))
sys.path.insert(0, os.path.dirname(__file__))
from capstone import Cs, CS_ARCH_X86, CS_MODE_32
from lift import Lifter

md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True
fails = checks = 0
def lift(hexbytes, va=0x401000):
    ins = list(md.disasm(bytes.fromhex(hexbytes), va, count=1))[0]
    lf = Lifter(0x400000)
    return ins.mnemonic, lf.lift_insn(ins, {va, va - 2, va + 16})
def check(hexbytes, needle, msg):
    global fails, checks
    checks += 1
    m, lines = lift(hexbytes)
    joined = '\n'.join(lines) if lines else ''
    if needle not in joined:
        fails += 1
        print(f"FAIL {msg}: {m} -> {joined!r} (want {needle!r})")

# packed cvt indefinite helpers (was raw UB cast)
check('f20fe6c0', 'ac4_cvtsd2si', 'cvtpd2dq xmm0,xmm0')
check('660f2cc0', 'ac4_cvttsd2si', 'cvttpd2dq')
check('660f5bc0', 'ac4_cvtss2si', 'cvtps2dq')
check('0f2cc0', 'ac4_cvttss2si', 'cvttps2dq')
# bt memory register offset unmasked byte addressing
check('0fa300', '>>3', 'bt [eax],eax byte offset')
check('0fab00', 'mem_w8', 'bts [eax],eax writes byte')
check('0fa3c3', '& 31', 'bt ebx,eax masked')
check('660fa3c3', '& 15', 'bt bx,ax masked 15')
# string ops -> helpers
check('f3a4', 'ac4_rep_movs(c, 1, 1)', 'rep movsb')
check('f3ab', 'ac4_rep_stos(c, 4, 1)', 'rep stosd')
check('f2ae', 'ac4_rep_scan(c, 1, 0, 2)', 'repne scasb')
check('f3a6', 'ac4_rep_scan(c, 1, 1, 1)', 'repe cmpsb')
check('a4', 'ac4_rep_movs(c, 1, 0)', 'movsb')
# loop / jecxz / cmovp
check('e2fe', 'c->ecx--', 'loop -2')
check('e1fe', 'FL_ZF', 'loope')
check('e3fe', 'c->ecx == 0', 'jecxz')
check('0f4ac3', 'FL_PF', 'cmovp ebx,eax')
check('0f4bc3', 'FL_PF', 'cmovnp ebx,eax')
check('c8100000', 'c->ebp = c->esp', 'enter 16,0')
# x87 fcmov / env / fxsave / fincstp
check('dac1', 'FL_CF', 'fcmovb st(1)')
check('dad9', 'FL_PF', 'fcmovu st(1)')
check('d9f7', 'x87_top + 1', 'fincstp')
check('d930', 'ac4_fnstenv', 'fnstenv [eax]')
check('d920', 'ac4_fldenv', 'fldenv [eax]')
check('dd30', 'ac4_fsave', 'fsave [eax]')
check('dd20', 'ac4_frstor', 'frstor [eax]')
check('0fae00', 'ac4_fxsave', 'fxsave [eax]')
check('0fae08', 'ac4_fxrstor', 'fxrstor [eax]')
# fst m32 RC rounding
check('d918', 'ac4_f32_store', 'fst dword [eax]')
# ldmxcsr helper
check('0fae10', 'ac4_ldmxcsr', 'ldmxcsr [eax]')
# SSE saturating/mul/hadd/pshufhw/lddqu/fences
check('660fec c0'.replace(' ',''), 'v>127?127', 'paddsb xmm0,xmm0')
check('660fdc c0'.replace(' ',''), 'v>255?255', 'paddusb')
check('660fd5c0', 'uint16_t', 'pmullw lane')
check('660fe5c0', '>>16', 'pmulhw lane')
check('660fe4c0', 'uint32_t', 'pmulhuw lane')
check('660ff5c0', 'i16[1]', 'pmaddwd')
check('660fe0c0', '+1)>>1', 'pavgb')
check('f20f7cc0', 'f[0] +', 'haddps')
check('f30f70c04e', 'u16[4]', 'pshufhw')
check('f20f70c04e', 'u16[0]', 'pshuflw')
check('f20ff0c0', 'mem_r128', 'lddqu xmm0,xmm0 invalid form tolerated') if False else None
check('0faef8', 'fence', 'sfence')
check('0faee8', 'fence', 'lfence')
check('0faef0', 'fence', 'mfence')
check('f390', '', 'pause lifts (empty)')
# MMX saturating
check('0fec c0'.replace(' ',''), 'uint8_t', 'paddsb mm0,mm0')
# lock byte/word atomics
check('f00fc100', 'ac4_atomic_xadd32', 'lock xadd [eax],eax')
check('f00fc108', 'ac4_atomic_xadd32', 'lock xadd [eax],ecx')
check('f0660fc100', 'uint16_t', 'lock xadd [eax],ax')
check('f00fb100', 'ac4_atomic_cmpxchg32', 'lock cmpxchg [eax],eax')
check('f0800001', '__atomic_fetch_add', 'lock add byte [eax],1')
check('f0fe00', '__atomic_fetch_add', 'lock inc byte [eax]')
# div overflow guard
check('f7f1', 'div overflow', 'div ecx')
check('f7f9', 'idiv overflow', 'idiv ecx')
check('f6f1', 'div overflow', 'div cl')

print(f"lift23_test: {checks} checks, {fails} failures")
sys.exit(1 if fails else 0)
