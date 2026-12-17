#!/usr/bin/env python3
"""Seed function starts referenced only as immediate operands in .text.

Discovery seeded pointer targets in .rdata/.data plus 55 8B EC prologues.
Phase 12 boot kept hitting unknown indirect VAs (e.g. 0x46ff80, 0x84a780,
0x1712240) that are real small functions whose address appears in the file
only as an immediate in registration code (mov [obj], offset fn), never in
a vtable, and without a standard prologue. Heuristic for a candidate:
  - dword value inside .text VA range, found at any offset in .text raw
  - target 16-byte aligned (all observed missed functions are)
  - byte before target is int3/nop/ret padding (function boundary), OR
    target starts with a plausible prologue (push ebp/ebx/esi/edi,
    sub esp, mov eax,[ecx], mov esi,ecx, mov eax,ecx) — phase 12 found
    0x151f2c0 (55 8B EC) preceded by a data table, not padding
  - not already in functions.json or extra_seeds.txt
False positives are harmless: an uncalled registry entry, or an empty
extent the lifter skips. Appends to build/boot/extra_seeds.txt.
"""
import json, os, struct, sys
ROOT = os.path.join(os.path.dirname(__file__), '..')
sys.path.insert(0, os.path.join(ROOT, 'src', 'lifter'))
import lift as L

d, base, text, secs = L.load_pe(L.EXE)
_, tva, tvs, trp, trs = text
lo, hi = base + tva, base + tva + trs
known = {base + r for r in json.load(open(L.FUNCS))}
seed_path = os.path.join(ROOT, 'build', 'boot', 'extra_seeds.txt')
if os.path.exists(seed_path):
    for line in open(seed_path):
        line = line.strip()
        if line and not line.startswith('#'):
            known.add(int(line, 16))
raw = d[trp:trp + trs]
cand = set()
for off in range(len(raw) - 4):
    v = struct.unpack_from('<I', raw, off)[0]
    if lo <= v < hi and v % 16 == 0 and v not in known:
        toff = v - lo
        prologue = raw[toff] in (0x55, 0x53, 0x56, 0x57) or \
            raw[toff:toff + 2] in (b'\x83\xec', b'\x81\xec', b'\x8b\x01',
                                    b'\x8b\xf1', b'\x8b\xc1')
        if toff == 0 or raw[toff - 1] in (0xcc, 0x90, 0xc3) or prologue:
            cand.add(v)
with open(seed_path, 'a') as f:
    f.write('# immediate-referenced function starts (seed_immediates.py)\n')
    for v in sorted(cand):
        f.write(f'0x{v:08x}\n')
print(f'immediate-referenced candidates added: {len(cand)}')
