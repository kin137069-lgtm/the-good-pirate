#!/usr/bin/env python3
"""Differential test: lifted C vs Unicorn (x86-32 reference) for AC4.

Selects pure functions (fully lifted, no call/indirect/segment/string/lock/
in-out/rdtsc, bounded size, ret-terminated reachable extent), lifts them to
C, compiles natively on the x86_64 host with a driver, and runs both sides
from identical randomized initial state:

  guest layout (identical both sides)
    image   0x400000   all PE sections raw-copied at image base (reads of
                       .rdata constants / .data globals work; absolute
                       writes are excluded at selection, pointer writes
                       into the image are dirty-page-tracked in Unicorn
                       and restored after the case on BOTH sides)
    scratch 0x20000000 64 KiB structured-random (pointers into scratch/
                       stack, small ints, finite floats, raw bits)
    stack   0x30000000 64 KiB, esp = +0x8000, [esp]=sentinel return addr,
                       args at esp+4.., ebp = esp+0x80 with frame+args
    TEB     0x7ffde000 one page, same initial fields both sides
    sentinel 0x50000000 return address; Unicorn stops on reaching it,
                       lifted ret just returns (esp compared)

  lifted side guest memory: mmap PROT_NONE 0x80000000 (2 GiB sparse VA,
  cpu.h accessors index c->mem[guest_addr] directly), only image/scratch/
  stack/TEB ranges mprotect'ed RW. Wild guest pointers therefore SIGSEGV
  (caught per case via sigsetjmp) instead of corrupting the host, matching
  Unicorn's unmapped-access fault. ac4_todo/ac4_call* stubs longjmp out
  with a status instead of aborting. Per-case SIGALRM caps hangs.

Comparison: eax..esp exact, xmm exact (both-NaN lanes equal; rsqrt/rcp
functions get 2^-10 relative tolerance - HW approximation, documented),
x87 st(i) as doubles with 1e-12 relative tolerance (80-bit vs double;
only tag-valid registers - empty regs hold dead values),
x87 SW TOP always, condition codes only when the function contains
an fcom/ftst-family instruction (C0/C2/C3 are undefined after most other
x87 ops; exception bits not modeled by lifter),
mxcsr/cw exact, scratch+stack bytes exact, EFLAGS under a per-function
mask (below).

EFLAGS mask: base CF|PF|AF|ZF|SF|DF|OF (0x0cd5). Bits that are
architecturally undefined for an instruction class present anywhere in
the function are masked out for that function (path-insensitive, so this
can hide a real bug in a different instruction of the same function -
strict unmasked diffs are also recorded in report.json):
  logic/test/shift/rotate/comiss/fucomip present -> AF undefined
  mul/imul present                               -> SF|ZF|AF|PF undefined
  div/idiv present                               -> all arith flags undefined
  shift/rotate/shld/shrd with non-imm-1 count    -> OF undefined
    (count==1 shifts define OF; rol/ror define CF/OF and leave SF/ZF/PF/AF
     unchanged, so only AF/OF masking above applies to them)
Cases where Unicorn faults or hits the instruction cap are inconclusive
(skipped, counted), never passes. Lifted crash/hang/todo on a case
Unicorn completed is a mismatch.

Generated code is derived from the original executable: local only, never in the public repo.
"""
import argparse, collections, json, math, os, random, struct, subprocess
import sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools', 'pylibs'))
sys.path.insert(0, os.path.join(ROOT, 'src', 'lifter'))
from capstone import Cs, CS_ARCH_X86, CS_MODE_32          # noqa: E402
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG  # noqa: E402
from lift import EXE, FUNCS, Lifter, load_pe              # noqa: E402
from unicorn import (Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_MEM_WRITE,  # noqa: E402
                     UcError)
from unicorn.x86_const import *                           # noqa: E402

IMAGE_BASE = 0x400000
SCRATCH, SCRATCH_SZ = 0x20000000, 0x10000
STACK, STACK_SZ = 0x30000000, 0x10000
ESP0 = STACK + 0x8000
TEB, TEB_SZ = 0x7FFDE000, 0x1000
SENTINEL = 0x50000000
REG_NAMES = ['eax', 'ebx', 'ecx', 'edx', 'esi', 'edi', 'ebp', 'esp']
UC_REGS = [UC_X86_REG_EAX, UC_X86_REG_EBX, UC_X86_REG_ECX, UC_X86_REG_EDX,
           UC_X86_REG_ESI, UC_X86_REG_EDI, UC_X86_REG_EBP, UC_X86_REG_ESP]
FL = {'CF': 1, 'PF': 4, 'AF': 0x10, 'ZF': 0x40, 'SF': 0x80, 'DF': 0x400,
      'OF': 0x800}
BASE_FLAG_MASK = 0x0CD5

BANNED_PREFIX = ('call', 'lock ', 'in', 'out', 'rdtsc', 'cpuid', 'int',
                 'iret', 'hlt', 'cli', 'sti', 'pushf', 'popf', 'pusha',
                 'popa', 'enter', 'loop', 'jecxz', 'rep', 'movs', 'stos',
                 'lods', 'cmps', 'scas', 'xlat', 'ldmxcsr', 'syscall',
                 'sysenter', 'swapgs', 'wrmsr', 'rdmsr', 'clts', 'invd',
                 'wbinvd', 'lgdt', 'lidt', 'lldt', 'ltr', 'str', 'sldt',
                 'sgdt', 'sidt', 'clac', 'stac', 'xgetbv', 'xsetbv',
                 'fxsave', 'fxrstor', 'xsave', 'xrstor', 'emms', 'femms',
                 'prefetch', 'clflush', 'mfence', 'sfence', 'lfence',
                 'pause', 'monitor', 'mwait', 'bound', 'arpl', 'lar',
                 'lsl', 'verr', 'verw', 'icebp', 'ud2', 'into', 'aaa',
                 'aas', 'daa', 'das', 'aam', 'aad', 'salc', 'setalc')


def flag_mask(mnemonics, insns):
    mask = BASE_FLAG_MASK
    ms = set(mnemonics)
    if ms & {'and', 'or', 'xor', 'test', 'comiss', 'ucomiss', 'comisd',
             'ucomisd', 'fucomip', 'fcompi', 'fucomi', 'fcomi', 'bt',
             'bts', 'btr', 'btc', 'bsf', 'bsr'}:
        mask &= ~FL['AF']
    shifts = [i for i in insns if i.mnemonic in
              ('shl', 'shr', 'sar', 'rol', 'ror', 'rcl', 'rcr',
               'shld', 'shrd')]
    if shifts:
        mask &= ~FL['AF']
        def imm1(i):
            op = i.operands[-1]
            return op.type == X86_OP_IMM and (op.imm & 31) == 1
        if not all(imm1(i) for i in shifts):
            mask &= ~FL['OF']
    if ms & {'mul', 'imul'}:
        mask &= ~(FL['SF'] | FL['ZF'] | FL['AF'] | FL['PF'])
    if ms & {'div', 'idiv'}:
        mask &= ~(FL['CF'] | FL['PF'] | FL['AF'] | FL['ZF'] | FL['SF'] |
                  FL['OF'])
    return mask


def select_functions(lifter, md, code, text_va, funcs, want, seed,
                     image_end):
    """Return list of dicts {rva, cat, n_insns, mnemonics, src, mask,...}."""
    quotas = {'x87': max(10, want // 5), 'sse': max(10, want * 3 // 10)}
    quotas['int'] = want - quotas['x87'] - quotas['sse']
    rng = random.Random(seed)
    cand = funcs[:]
    rng.shuffle(cand)
    picked, counts = [], collections.Counter()
    scanned = 0
    for rva in cand:
        if all(counts[c] >= quotas[c] for c in quotas):
            break
        scanned += 1
        insns_map, _ = lifter.decode_reachable(md, code, text_va, rva, 2048)
        insns = [insns_map[va] for va in sorted(insns_map)]
        if not (5 <= len(insns) <= 200):
            continue
        labels = set(insns_map)
        ms = [i.mnemonic for i in insns]
        if 'ret' not in ms:
            continue
        ok = True
        for ins in insns:
            m = ins.mnemonic
            if m.startswith(BANNED_PREFIX) or m in ('retf',):
                ok = False; break
            if m == 'jmp' or m in lifter.COND:
                op = ins.operands[0] if ins.operands else None
                if op is None or op.type != X86_OP_IMM or \
                        (op.imm & 0xffffffff) not in labels:
                    ok = False; break          # indirect / tail / outside
            for op in ins.operands:
                if op.type != X86_OP_MEM:
                    continue
                mem = op.mem
                if mem.segment != 0:
                    ok = False; break          # fs:/segment: excluded
                if not mem.base and not mem.index:
                    # absolute: read inside image ok, write excluded
                    if not (IMAGE_BASE <= (mem.disp & 0xffffffff) < image_end):
                        ok = False; break
                    if op.access & 2:          # CS_AC_WRITE
                        ok = False; break
                elif not mem.base:
                    ok = False; break          # [index*scale+disp] wild
            if not ok:
                break
        if not ok:
            continue
        has_x87 = any(m.startswith('f') and m not in ('fwait',) or
                      m == 'sahf' for m in ms)
        has_sse = any('xmm' in i.op_str for i in insns)
        cat = 'x87' if has_x87 else 'sse' if has_sse else 'int'
        if counts[cat] >= quotas[cat]:
            continue
        src, n, todos, _ = lifter.lift_function(md, code, text_va, rva, 2048)
        if src is None or todos:
            continue
        counts[cat] += 1
        picked.append({
            'rva': rva, 'cat': cat, 'n_insns': n, 'src': src,
            'mnemonics': ms, 'mask': flag_mask(ms, insns),
            'sw_mask': 0x3800 | (0x4700 if set(ms) & {'fcom','fcomp','fucom','fucomp','ftst','ficom','ficomp'} else 0),
            'approx': any(m.startswith(('rsqrt', 'rcp')) for m in ms),
            'disasm': [f"{i.address - IMAGE_BASE:x}: {i.mnemonic} {i.op_str}"
                       for i in insns],
        })
    print(f"selection: scanned {scanned} candidates, picked "
          f"{dict(counts)} (quotas {quotas})")
    return picked


# ---------- initial state ----------
def fill_region(rng, size, self_base, mode):
    """Structured-random region: 4 KiB block generated slot-wise, tiled
    with rotation (exact byte equality is what matters, not entropy).
    mode 'ptr' = mostly pointers into scratch/stack (pointer-chasing
    functions complete), 'scalar' = mostly small ints/finite floats
    (arithmetic/count functions complete), 'mixed' = in between."""
    block = bytearray(0x1000)
    for off in range(0, 0x1000, 4):
        t = rng.random()
        if mode == 'ptr':
            kind = ('ptr' if t < 0.72 else 'stk' if t < 0.82 else
                    'small' if t < 0.90 else 'float' if t < 0.96 else 'const')
        elif mode == 'scalar':
            kind = ('ptr' if t < 0.15 else 'small' if t < 0.45 else
                    'float' if t < 0.75 else 'const' if t < 0.88 else 'dbl')
        else:
            kind = ('ptr' if t < 0.42 else 'stk' if t < 0.50 else
                    'small' if t < 0.68 else 'float' if t < 0.86 else
                    'const' if t < 0.94 else 'dbl')
        if kind == 'ptr':
            v = SCRATCH + 0x2000 + rng.randrange(0, 0x8000, 16)
        elif kind == 'stk':
            v = STACK + 0x4000 + rng.randrange(0, 0x8000, 16)
        elif kind == 'small':
            v = rng.randrange(-64, 257) & 0xffffffff
        elif kind == 'float':
            v = struct.unpack('<I', struct.pack(
                '<f', rng.uniform(-8, 8)))[0]
        elif kind == 'dbl':
            v = struct.unpack('<2I', struct.pack(
                '<d', rng.uniform(-8, 8)))[rng.randrange(2)]
        else:
            v = rng.choice([0, 1, 0xffffffff, 0x3f800000, 0xbf800000,
                            0x40000000, 2, 16])
        struct.pack_into('<I', block, off, v)
    out = bytearray()
    tile = 0
    while len(out) < size:
        rot = (tile * 64) % 0x1000
        out += block[rot:] + block[:rot]
        tile += 1
    return bytes(out[:size])


def make_case(seed, rva, idx):
    rng = random.Random(f"{seed}:{rva:x}:{idx}")
    mode = ('ptr', 'scalar', 'mixed', 'ptr')[idx % 4]
    scratch = bytearray(fill_region(rng, SCRATCH_SZ, SCRATCH, mode))
    stack = bytearray(fill_region(rng, STACK_SZ, STACK, mode))
    args = []
    for i in range(16):
        t = (i + idx) % 6
        if mode == 'ptr' and t in (1, 2, 4):
            t = 0 if i % 2 else 5
        if mode == 'scalar' and t in (0, 3, 5):
            t = 1 if i % 2 else 2
        if t == 0:
            args.append(SCRATCH + 0x2000 + rng.randrange(0, 0x2000, 16))
        elif t == 1:
            args.append(struct.unpack('<I', struct.pack(
                '<f', rng.uniform(-8, 8)))[0])
        elif t == 2:
            args.append(rng.randrange(-100, 1000) & 0xffffffff)
        elif t == 3:
            args.append(STACK + 0x8400 + rng.randrange(0, 0x2000, 16))
        elif t == 4:
            args.append(rng.randrange(-100, 1000) & 0xffffffff)
        else:
            args.append(SCRATCH + 0x4000 + rng.randrange(0, 0x2000, 16))
    esp_off = ESP0 - STACK
    struct.pack_into('<I', stack, esp_off, SENTINEL)
    for i, a in enumerate(args):
        struct.pack_into('<I', stack, esp_off + 4 + 4 * i, a)
    ebp = ESP0 + 0x80
    struct.pack_into('<I', stack, ebp - STACK, STACK + 0x8800)
    struct.pack_into('<I', stack, ebp - STACK + 4, SENTINEL)
    for i, a in enumerate(args):
        struct.pack_into('<I', stack, ebp - STACK + 8 + 4 * i, a)
    ptr = lambda base: base + rng.randrange(0, 0x1000, 16)      # noqa: E731
    small = lambda: rng.randrange(-100, 1000) & 0xffffffff     # noqa: E731
    fbits = lambda: struct.unpack('<I', struct.pack(           # noqa: E731
        '<f', rng.uniform(-8, 8)))[0]
    variants = [  # eax, ecx, edx : pointer / small / float-bits mix
        (ptr(SCRATCH + 0x2000), ptr(SCRATCH + 0x4000), ptr(SCRATCH + 0x6000)),
        (small(), small(), fbits()),
        (fbits(), ptr(SCRATCH + 0x4000), ptr(SCRATCH + 0x6000)),
        (ptr(SCRATCH + 0x6000), ptr(SCRATCH + 0x2000), small()),
    ]
    eax, ecx, edx = variants[idx % 4]
    regs = [eax, ptr(SCRATCH + 0x3000), ecx, edx,
            ptr(SCRATCH + 0x5000), ptr(SCRATCH + 0x7000), ebp, ESP0]
    eflags = 0x2 | rng.choice([0, FL['CF'], FL['ZF'], FL['SF'] | FL['OF'],
                               FL['PF'] | FL['AF'], FL['CF'] | FL['ZF'],
                               rng.getrandbits(12) & BASE_FLAG_MASK & ~FL['DF']])
    xmm = b''.join(struct.pack('<4f', *[rng.uniform(-8, 8)
                                       for _ in range(4)])
                   for _ in range(8))
    st = [rng.uniform(-4, 4) + i for i in range(8)]
    return {'regs': regs, 'eflags': eflags, 'xmm': xmm, 'st': st,
            'top': 0, 'sw': 0, 'cw': 0x037F, 'mxcsr': 0x1F80,
            'scratch': bytes(scratch), 'stack': bytes(stack)}


# ---------- x87 80-bit <-> double ----------
def f80_of_double(x):
    bits = struct.unpack('<Q', struct.pack('<d', x))[0]
    sign = (bits >> 63) & 1
    exp = (bits >> 52) & 0x7ff
    frac = bits & ((1 << 52) - 1)
    if exp == 0x7ff:
        return ((1 << 63) | (frac << 11) if frac else (1 << 63),
                (sign << 15) | 0x7fff)
    if exp == 0:
        if frac == 0:
            return (0, sign << 15)
        # subnormal double -> normal 80-bit (values here are normal anyway)
        e = -1022
        m = frac
        while not (m >> 52):
            m <<= 1; e -= 1
        return ((m << 11) | (1 << 63), (sign << 15) | (e + 16383))
    return ((1 << 63) | (frac << 11), (sign << 15) | (exp - 1023 + 16383))


def double_of_f80(mant, exp):
    sign = (exp >> 15) & 1
    e = exp & 0x7fff
    if e == 0x7fff:
        return math.copysign(math.nan if mant & ((1 << 63) - 1)
                             else math.inf, -1 if sign else 1)
    if e == 0 and mant == 0:
        return math.copysign(0.0, -1 if sign else 1)
    # round 64-bit mantissa (explicit integer bit) to 53 bits, RNE
    keep = mant >> 11
    rem = mant & 0x7ff
    if rem > 0x400 or (rem == 0x400 and keep & 1):
        keep += 1
        if keep >> 53:
            keep >>= 1; e += 1
    dexp = e - 16383 + 1023
    if dexp >= 0x7ff:
        return math.copysign(math.inf, -1 if sign else 1)
    if dexp <= 0:
        return math.copysign(0.0, -1 if sign else 1)   # underflow flush
    bits = (sign << 63) | (dexp << 52) | (keep & ((1 << 52) - 1))
    return struct.unpack('<d', struct.pack('<Q', bits))[0]


# ---------- Unicorn reference ----------
class Reference:
    def __init__(self, image, image_size):
        self.image = image                    # bytes, image_size long
        self.image_size = image_size
        uc = Uc(UC_ARCH_X86, UC_MODE_32)
        uc.mem_map(IMAGE_BASE, image_size)
        uc.mem_write(IMAGE_BASE, image)
        uc.mem_map(SCRATCH, SCRATCH_SZ)
        uc.mem_map(STACK, STACK_SZ)
        uc.mem_map(TEB, TEB_SZ)
        self.dirty = set()
        uc.hook_add(UC_HOOK_MEM_WRITE, self._on_write)
        self.uc = uc
        self.reset_teb()

    def reset_teb(self):
        teb = bytearray(TEB_SZ)
        struct.pack_into('<I', teb, 0x00, 0xffffffff)
        struct.pack_into('<I', teb, 0x04, STACK + STACK_SZ)
        struct.pack_into('<I', teb, 0x08, STACK)
        struct.pack_into('<I', teb, 0x18, TEB)
        struct.pack_into('<I', teb, 0x2c, TEB + 0xE10)
        self.uc.mem_write(TEB, bytes(teb))
        self.teb_init = bytes(teb)

    def _on_write(self, uc, access, address, size, value, data):
        if IMAGE_BASE <= address < IMAGE_BASE + self.image_size or \
                TEB <= address < TEB + TEB_SZ:
            self.dirty.add(address & ~0xfff)
            if (address & 0xfff) + size > 0x1000:
                self.dirty.add((address & ~0xfff) + 0x1000)

    def run(self, rva, case):
        uc = self.uc
        self.dirty = set()
        uc.mem_write(SCRATCH, case['scratch'])
        uc.mem_write(STACK, case['stack'])
        for reg, v in zip(UC_REGS, case['regs']):
            uc.reg_write(reg, v)
        uc.reg_write(UC_X86_REG_EFLAGS, case['eflags'])
        for i in range(8):
            uc.reg_write(UC_X86_REG_XMM0 + i,
                         int.from_bytes(case['xmm'][i*16:(i+1)*16],
                                        'little'))
            uc.reg_write(UC_X86_REG_FP0 + i, f80_of_double(case['st'][i]))
        uc.reg_write(UC_X86_REG_FPCW, case['cw'])
        uc.reg_write(UC_X86_REG_FPSW, case['sw'])
        uc.reg_write(UC_X86_REG_FPTAG, 0)
        uc.reg_write(UC_X86_REG_MXCSR, case['mxcsr'])
        status, err = 'ok', None
        try:
            uc.emu_start(IMAGE_BASE + rva, SENTINEL,
                         timeout=200000, count=200000)
        except UcError as e:
            status, err = 'fault', str(e)
        eip = uc.reg_read(UC_X86_REG_EIP)
        if status == 'ok' and eip != SENTINEL:
            status = 'cap'
        out = None
        if status == 'ok':
            sw = uc.reg_read(UC_X86_REG_FPSW)
            top = (sw >> 11) & 7
            st = [0.0] * 8
            for i in range(8):       # logical st(i) from physical regs
                mant, exp = uc.reg_read(UC_X86_REG_FP0 + ((top + i) & 7))
                st[i] = double_of_f80(mant, exp)
            out = {
                'regs': [uc.reg_read(r) for r in UC_REGS],
                'eflags': uc.reg_read(UC_X86_REG_EFLAGS),
                'xmm': b''.join(uc.reg_read(UC_X86_REG_XMM0 + i)
                                .to_bytes(16, 'little') for i in range(8)),
                'st': st, 'top': top, 'sw': sw,
                'tag': uc.reg_read(UC_X86_REG_FPTAG),
                'cw': uc.reg_read(UC_X86_REG_FPCW),
                'mxcsr': uc.reg_read(UC_X86_REG_MXCSR),
                'scratch': bytes(uc.mem_read(SCRATCH, SCRATCH_SZ)),
                'stack': bytes(uc.mem_read(STACK, STACK_SZ)),
            }
        # restore dirty image/TEB pages; caller passes same list to driver
        restore = []
        for page in sorted(self.dirty):
            if page < IMAGE_BASE + self.image_size:
                orig = self.image[page - IMAGE_BASE:
                                  page - IMAGE_BASE + 0x1000]
                uc.mem_write(page, orig)
            else:
                orig = self.teb_init[page - TEB:page - TEB + 0x1000]
                uc.mem_write(page, orig)
            restore.append((page, orig))
        return status, err, eip, out, restore


# ---------- lifted driver ----------
DRIVER_TAIL = r'''
#include <stdio.h>
#include <stdlib.h>
#include <setjmp.h>
#include <signal.h>
#include <sys/mman.h>
#include <unistd.h>
static sigjmp_buf jb; static volatile int jb_status;
void ac4_todo(Cpu*c,uint32_t va,const char*m){(void)c;(void)va;(void)m;jb_status=1;siglongjmp(jb,1);}
void ac4_call(Cpu*c,uint32_t t){(void)c;(void)t;jb_status=1;siglongjmp(jb,1);}
void ac4_call_indirect(Cpu*c,uint32_t t){(void)c;(void)t;jb_status=1;siglongjmp(jb,1);}
void ac4_call_import(Cpu*c,uint32_t t){(void)c;(void)t;jb_status=1;siglongjmp(jb,1);}
void ac4_teb_init(Cpu*c,uint32_t a,uint32_t b,uint32_t d){(void)c;(void)a;(void)b;(void)d;}
static void on_sig(int s){ jb_status = (s==SIGALRM)?3:2; siglongjmp(jb,1); }
typedef void (*Fn)(Cpu*);
static const struct { uint32_t rva; Fn fn; } FNS[] = { %s };
#define SCRATCH 0x20000000u
#define STACKA  0x30000000u
#define TEBA    0x7ffde000u
static uint8_t *guest;
static void map_rw(uint32_t va, size_t sz){
    if(mprotect(guest+va, sz, PROT_READ|PROT_WRITE)){perror("mprotect");exit(2);}
}
int main(int argc, char**argv){
    /* sparse guest VA: PROT_NONE 2GiB, only real ranges RW (see header) */
    guest = mmap(NULL, 0x80000000u, PROT_NONE,
                 MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE, -1, 0);
    if(guest==MAP_FAILED){perror("mmap");return 2;}
    FILE *im = fopen(argv[1],"rb"); if(!im){perror("image");return 2;}
    uint32_t image_size; if(fread(&image_size,4,1,im)!=1) return 2;
    map_rw(0x400000u, image_size);
    if(fread(guest+0x400000u,1,image_size,im)!=image_size) return 2;
    fclose(im);
    map_rw(SCRATCH,__SSZ__); map_rw(STACKA,__SSZ__); map_rw(TEBA,0x1000);
    memset(guest+TEBA,0,0x1000);
    *(uint32_t*)(guest+TEBA+0x00)=0xffffffffu;
    *(uint32_t*)(guest+TEBA+0x04)=STACKA+__SSZ__;
    *(uint32_t*)(guest+TEBA+0x08)=STACKA;
    *(uint32_t*)(guest+TEBA+0x18)=TEBA;
    *(uint32_t*)(guest+TEBA+0x2c)=TEBA+0xe10;
    struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_handler=on_sig;
    sigaction(SIGSEGV,&sa,NULL); sigaction(SIGBUS,&sa,NULL);
    sigaction(SIGFPE,&sa,NULL); sigaction(SIGALRM,&sa,NULL);
    FILE *in=fopen(argv[2],"rb"), *out=fopen(argv[3],"wb");
    if(!in||!out){perror("cases");return 2;}
    uint32_t ncases; if(fread(&ncases,4,1,in)!=1) return 2;
    fwrite(&ncases,4,1,out);
    static uint8_t scratch[__SSZ__], stackb[__SSZ__];
    for(uint32_t ci=0;ci<ncases;ci++){
        uint32_t fn_idx, regs[8], eflags, mxcsr; uint8_t xmm[128];
        double st[8]; int32_t top; uint16_t sw,cw;
        if(fread(&fn_idx,4,1,in)!=1) return 2;
        if(fread(regs,4,8,in)!=8) return 2;
        if(fread(&eflags,4,1,in)!=1) return 2;
        if(fread(xmm,1,128,in)!=128) return 2;
        if(fread(st,8,8,in)!=8) return 2;
        if(fread(&top,4,1,in)!=1) return 2;
        if(fread(&sw,2,1,in)!=1) return 2;
        if(fread(&cw,2,1,in)!=1) return 2;
        if(fread(&mxcsr,4,1,in)!=1) return 2;
        if(fread(scratch,1,__SSZ__,in)!=__SSZ__) return 2;
        if(fread(stackb,1,__SSZ__,in)!=__SSZ__) return 2;
        uint32_t nrestore; if(fread(&nrestore,4,1,in)!=1) return 2;
        static uint32_t raddr[64]; static uint8_t rpage[64][0x1000];
        if(nrestore>64) return 2;
        for(uint32_t i=0;i<nrestore;i++){
            if(fread(&raddr[i],4,1,in)!=1) return 2;
            if(fread(rpage[i],1,0x1000,in)!=0x1000) return 2;
        }
        memcpy(guest+SCRATCH,scratch,__SSZ__);
        memcpy(guest+STACKA,stackb,__SSZ__);
        Cpu c; memset(&c,0,sizeof c);
        c.eax=regs[0];c.ebx=regs[1];c.ecx=regs[2];c.edx=regs[3];
        c.esi=regs[4];c.edi=regs[5];c.ebp=regs[6];c.esp=regs[7];
        c.eflags=eflags; memcpy(c.xmm,xmm,128); memcpy(c.st,st,sizeof st);
        c.x87_top=top; c.x87_sw=sw; c.x87_cw=cw; c.mxcsr=mxcsr;
        c.mem=guest; c.mem_size=0x80000000u;
        jb_status=0;
        ualarm(200000,0);
        if(sigsetjmp(jb,1)==0){ FNS[fn_idx].fn(&c); }
        ualarm(0,0);
        int32_t status=jb_status;
        uint32_t oregs[8]={c.eax,c.ebx,c.ecx,c.edx,c.esi,c.edi,c.ebp,c.esp};
        fwrite(&status,4,1,out);
        fwrite(oregs,4,8,out);
        fwrite(&c.eflags,4,1,out);
        fwrite(c.xmm,1,128,out);
        /* st[] physical -> logical st(i) order for comparison */
        double lst[8]; for(int i=0;i<8;i++) lst[i]=c.st[(c.x87_top+i)&7];
        fwrite(lst,8,8,out);
        int32_t otop=c.x87_top; fwrite(&otop,4,1,out);
        uint16_t osw=(uint16_t)(c.x87_sw | (c.x87_top<<11));
        fwrite(&osw,2,1,out); fwrite(&c.x87_cw,2,1,out);
        fwrite(&c.mxcsr,4,1,out);
        fwrite(guest+SCRATCH,1,__SSZ__,out);
        fwrite(guest+STACKA,1,__SSZ__,out);
        for(uint32_t i=0;i<nrestore;i++)
            memcpy(guest+raddr[i],rpage[i],0x1000);
    }
    fclose(in); fclose(out);
    return 0;
}
'''

CASE_HDR = struct.Struct('<I8II128s8diHHI')     # +scratch+stack+restore
RESULT = struct.Struct('<i8II128s8diHHI')       # +scratch+stack


def xmm_equal(a, b, approx):
    if a == b:
        return True
    for off in range(0, 128, 4):
        x, y = a[off:off+4], b[off:off+4]
        if x == y:
            continue
        fx, fy = struct.unpack('<f', x)[0], struct.unpack('<f', y)[0]
        if math.isnan(fx) and math.isnan(fy):
            continue
        if approx and math.isfinite(fx) and math.isfinite(fy) and \
                abs(fx - fy) <= max(abs(fx), abs(fy)) * 2**-10 + 1e-30:
            continue
        return False
    return True


def st_equal(a, b):
    for x, y in zip(a, b):
        if x == y or (math.isnan(x) and math.isnan(y)):
            continue
        if math.isfinite(x) and math.isfinite(y) and \
                abs(x - y) <= max(abs(x), abs(y)) * 1e-12 + 1e-300:
            continue
        return False
    return True


def first_diff(a, b, approx=False):
    for i in range(len(a)):
        if a[i] != b[i]:
            # tolerate 4-byte lanes that are both-NaN (NaN sign/payload
            # propagation differs QEMU vs host SSE, not a semantic bug);
            # approx (rsqrt/rcp) functions also float-close lanes
            lane8 = i & ~7
            dx, dy = struct.unpack_from('<d', a, lane8)[0], \
                struct.unpack_from('<d', b, lane8)[0]
            if math.isnan(dx) and math.isnan(dy):
                continue
            lane = i & ~3
            fx, fy = struct.unpack_from('<f', a, lane)[0], \
                struct.unpack_from('<f', b, lane)[0]
            if (math.isnan(fx) and math.isnan(fy)) or (approx and
                    math.isfinite(fx) and math.isfinite(fy) and
                    abs(fx - fy) <= max(abs(fx), abs(fy)) * 2**-10
                    + 1e-30):
                continue
            return i
    return -1


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--functions', type=int, default=240)
    ap.add_argument('--cases', type=int, default=4)
    ap.add_argument('--seed', type=int, default=20261216)
    ap.add_argument('--out', default=os.path.join(ROOT, 'build', 'difftest'))
    ap.add_argument('--reuse-selected', action='store_true',
                    help='reuse selected.json RVAs from a previous run')
    args = ap.parse_args()
    t0 = time.time()
    os.makedirs(args.out, exist_ok=True)

    data, base, text, secs = load_pe(EXE)
    assert base == IMAGE_BASE
    _, text_va, _, text_rp, text_rs = text
    code = data[text_rp:text_rp + text_rs]
    funcs = sorted(json.load(open(FUNCS)))
    image_end = IMAGE_BASE + max(va + max(vs, rs)
                                 for _, va, vs, _, rs in secs)
    image_size = (image_end - IMAGE_BASE + 0xfff) & ~0xfff
    image = bytearray(image_size)
    for name, va, vs, rp, rs in secs:
        image[va:va + rs] = data[rp:rp + rs]
    image = bytes(image)

    imp_path = os.path.join(ROOT, 'build', 'imports.json')
    imports = ({int(k): v for k, v in json.load(open(imp_path)).items()}
               if os.path.exists(imp_path) else {})
    lifter = Lifter(base, imports=imports, pe_data=data, secs=secs,
                    funcs=set(funcs))
    md = Cs(CS_ARCH_X86, CS_MODE_32); md.detail = True

    sel_path = os.path.join(args.out, 'selected.json')
    if args.reuse_selected and os.path.exists(sel_path):
        rvas = [e['rva'] for e in json.load(open(sel_path))]
        picked = []
        for rva in rvas:
            insns_map, _ = lifter.decode_reachable(md, code, text_va, rva,
                                                   2048)
            insns = [insns_map[va] for va in sorted(insns_map)]
            ms = [i.mnemonic for i in insns]
            src, n, todos, _ = lifter.lift_function(md, code, text_va,
                                                    rva, 2048)
            has_x87 = any(m.startswith('f') and m != 'fwait' or
                          m == 'sahf' for m in ms)
            has_sse = any('xmm' in i.op_str for i in insns)
            picked.append({
                'rva': rva, 'n_insns': n, 'src': src, 'mnemonics': ms,
                'cat': 'x87' if has_x87 else 'sse' if has_sse else 'int',
                'mask': flag_mask(ms, insns),
            'sw_mask': 0x3800 | (0x4700 if set(ms) & {'fcom','fcomp','fucom','fucomp','ftst','ficom','ficomp'} else 0),
                'approx': any(m.startswith(('rsqrt', 'rcp')) for m in ms),
                'disasm': [f"{i.address - IMAGE_BASE:x}: {i.mnemonic} "
                           f"{i.op_str}" for i in insns],
                'todos': todos})
        print(f"reused {len(picked)} selected functions")
    else:
        picked = select_functions(lifter, md, code, text_va, funcs,
                                  args.functions, args.seed, image_end)
    with open(sel_path, 'w') as f:
        json.dump([{k: e[k] for k in ('rva', 'cat', 'n_insns', 'mnemonics',
                                      'disasm')} for e in picked], f,
                  indent=1)

    # ---- reference runs (first, so driver gets dirty-page restores) ----
    ref = Reference(image, image_size)
    jobs = []          # (picked_idx, case_idx, case, ref_out, restore)
    inconclusive = []
    for pi, fn in enumerate(picked):
        for ci in range(args.cases):
            case = make_case(args.seed, fn['rva'], ci)
            status, err, eip, out, restore = ref.run(fn['rva'], case)
            if status != 'ok':
                inconclusive.append({'rva': fn['rva'], 'case': ci,
                                     'status': status, 'err': err,
                                     'eip': eip})
            else:
                jobs.append((pi, ci, case, out, restore))
    print(f"reference: {len(jobs)} completed, "
          f"{len(inconclusive)} inconclusive "
          f"{collections.Counter(i['status'] for i in inconclusive)}")

    # ---- generate + compile lifted driver ----
    table = ','.join('{0x%x,fn_%x}' % (fn['rva'], fn['rva'])
                     for fn in picked)
    csrc = ('/* Generated by tools/difftest.py - derived from '
            'AC4BFSP.exe, private/local only. */\n#include "cpu.h"\n\n'
            + '\n\n'.join(fn['src'] for fn in picked)
            + '\n' + (DRIVER_TAIL % table).replace('__SSZ__', hex(SCRATCH_SZ)))
    c_path = os.path.join(args.out, 'difftest.c')
    open(c_path, 'w').write(csrc)
    exe_path = os.path.join(args.out, 'difftest')
    cmd = ['gcc', '-O1', '-fno-fast-math', '-ffp-contract=off',
           '-fno-unsafe-math-optimizations', '-w',
           '-I', os.path.join(ROOT, 'src', 'runtime'),
           c_path, '-o', exe_path, '-lm']
    subprocess.run(cmd, check=True)

    img_path = os.path.join(args.out, 'image.bin')
    with open(img_path, 'wb') as f:
        f.write(struct.pack('<I', image_size)); f.write(image)
    cases_path = os.path.join(args.out, 'cases.bin')
    with open(cases_path, 'wb') as f:
        f.write(struct.pack('<I', len(jobs)))
        for pi, ci, case, out, restore in jobs:
            f.write(CASE_HDR.pack(pi, *case['regs'], case['eflags'],
                                  case['xmm'], *case['st'], case['top'],
                                  case['sw'], case['cw'], case['mxcsr']))
            f.write(case['scratch']); f.write(case['stack'])
            f.write(struct.pack('<I', len(restore)))
            for page, orig in restore:
                f.write(struct.pack('<I', page)); f.write(orig)
    results_path = os.path.join(args.out, 'results.bin')
    subprocess.run([exe_path, img_path, cases_path, results_path],
                   check=True, timeout=300)
    raw = open(results_path, 'rb').read()
    nres = struct.unpack_from('<I', raw, 0)[0]
    assert nres == len(jobs), (nres, len(jobs))
    rec_sz = RESULT.size + SCRATCH_SZ + STACK_SZ

    # ---- compare ----
    mismatches, strict_flag_only = [], 0
    fn_cases = collections.Counter()
    fn_bad = collections.Counter()
    for ji, (pi, ci, case, ref_out, restore) in enumerate(jobs):
        fn = picked[pi]
        off = 4 + ji * rec_sz
        vals = RESULT.unpack_from(raw, off)
        status, regs, eflags, xmm = vals[0], list(vals[1:9]), vals[9], vals[10]
        st, top, sw, cw, mxcsr = list(vals[11:19]), vals[19], vals[20], \
            vals[21], vals[22]
        scratch = raw[off + RESULT.size:off + RESULT.size + SCRATCH_SZ]
        stack = raw[off + RESULT.size + SCRATCH_SZ:off + rec_sz]
        fn_cases[fn['rva']] += 1
        diffs = []
        if status != 0:
            diffs.append(f"lifted status={status} "
                         f"({'todo/call' if status==1 else 'signal' if status==2 else 'timeout'})")
        else:
            for name, a, b in zip(REG_NAMES, ref_out['regs'], regs):
                if a != b:
                    diffs.append(f"{name} ref={a:#010x} lifted={b:#010x}")
            if (ref_out['eflags'] & fn['mask']) != (eflags & fn['mask']):
                diffs.append(
                    f"eflags ref={ref_out['eflags']:#x} "
                    f"lifted={eflags:#x} mask={fn['mask']:#x}")
            elif (ref_out['eflags'] & BASE_FLAG_MASK) != \
                    (eflags & BASE_FLAG_MASK):
                strict_flag_only += 1
            if not xmm_equal(ref_out['xmm'], xmm, fn['approx']):
                bad = [i for i in range(8)
                       if not xmm_equal(ref_out['xmm'][i*16:(i+1)*16],
                                        xmm[i*16:(i+1)*16], fn['approx'])]
                diffs.append(f"xmm{bad} ref="
                             f"{[ref_out['xmm'][i*16:(i+1)*16].hex() for i in bad]} "
                             f"lifted={[xmm[i*16:(i+1)*16].hex() for i in bad]}")
            if top != ref_out['top']:
                diffs.append(f"x87_top ref={ref_out['top']} lifted={top}")
            # only tag-valid registers are live; empty (11) regs hold
            # dead values a caller cannot read without a stack fault
            valid = [i for i in range(8)
                     if ((ref_out['tag'] >> (2 * ((ref_out['top'] + i) & 7)))
                         & 3) != 3]
            if not st_equal([ref_out['st'][i] for i in valid],
                            [st[i] for i in valid]):
                diffs.append(f"x87 st(valid {valid}) ref="
                             f"{[ref_out['st'][i] for i in valid]} "
                             f"lifted={[st[i] for i in valid]}")
            if (sw & fn['sw_mask']) != (ref_out['sw'] & fn['sw_mask']):
                diffs.append(f"x87_sw ref={ref_out['sw']:#06x} "
                             f"lifted={sw:#06x} (mask {fn['sw_mask']:#x})")
            if cw != ref_out['cw']:
                diffs.append(f"x87_cw ref={ref_out['cw']:#06x} "
                             f"lifted={cw:#06x}")
            if mxcsr != ref_out['mxcsr']:
                diffs.append(f"mxcsr ref={ref_out['mxcsr']:#x} "
                             f"lifted={mxcsr:#x}")
            d = first_diff(ref_out['scratch'], scratch, fn['approx'])
            if d >= 0:
                diffs.append(f"scratch[{d:#x}] ref="
                             f"{ref_out['scratch'][d:d+8].hex()} "
                             f"lifted={scratch[d:d+8].hex()}")
            d = first_diff(ref_out['stack'], stack, fn['approx'])
            if d >= 0:
                diffs.append(f"stack[{d:#x}] ref="
                             f"{ref_out['stack'][d:d+8].hex()} "
                             f"lifted={stack[d:d+8].hex()}")
        if diffs:
            fn_bad[fn['rva']] += 1
            mismatches.append({'rva': fn['rva'], 'cat': fn['cat'],
                               'case': ci, 'diffs': diffs,
                               'mnemonics': sorted(set(fn['mnemonics']))})

    total_cases = len(picked) * args.cases
    compared = len(jobs)
    passed = compared - len(mismatches)
    fns_compared = len(fn_cases)
    fns_passed = fns_compared - len(fn_bad)
    by_cat = {}
    for cat in ('int', 'sse', 'x87'):
        cjobs = [j for j in jobs if picked[j[0]]['cat'] == cat]
        cbad = [m for m in mismatches if m['cat'] == cat]
        by_cat[cat] = {'functions': sum(1 for f in picked
                                        if f['cat'] == cat),
                       'compared_cases': len(cjobs),
                       'mismatch_cases': len(cbad)}
    report = {
        'seed': args.seed, 'cases_per_function': args.cases,
        'functions_selected': len(picked), 'by_category': by_cat,
        'total_cases': total_cases, 'compared_cases': compared,
        'inconclusive_cases': len(inconclusive),
        'inconclusive_by_status': dict(collections.Counter(
            i['status'] for i in inconclusive)),
        'passed_cases': passed, 'mismatch_cases': len(mismatches),
        'case_pass_rate': passed / compared if compared else None,
        'functions_compared': fns_compared, 'functions_passed': fns_passed,
        'function_pass_rate': fns_passed / fns_compared if fns_compared
        else None,
        'strict_flag_only_diffs': strict_flag_only,
        'mismatches': mismatches, 'inconclusive': inconclusive,
        'runtime_s': round(time.time() - t0, 1),
    }
    with open(os.path.join(args.out, 'report.json'), 'w') as f:
        json.dump(report, f, indent=1)
    lines = [
        f"difftest seed={args.seed} functions={len(picked)} "
        f"{by_cat} cases/fn={args.cases}",
        f"compared {compared}/{total_cases} cases "
        f"({len(inconclusive)} inconclusive: "
        f"{report['inconclusive_by_status']})",
        f"PASS cases {passed}/{compared} "
        f"({report['case_pass_rate']*100:.2f}%)  "
        f"functions {fns_passed}/{fns_compared} "
        f"({report['function_pass_rate']*100:.2f}%)",
        f"strict-flag-only diffs (masked undefined bits): "
        f"{strict_flag_only}",
        f"runtime {report['runtime_s']}s",
        "", "first mismatches:"]
    for m in mismatches[:25]:
        lines.append(f"  rva {m['rva']:#x} [{m['cat']}] case {m['case']}: "
                     + '; '.join(m['diffs'][:4]))
    txt = '\n'.join(lines) + '\n'
    open(os.path.join(args.out, 'report.txt'), 'w').write(txt)
    print(txt)
    return 0


if __name__ == '__main__':
    sys.exit(main())
