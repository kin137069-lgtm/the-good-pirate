#!/usr/bin/env python3
"""Phase 37: DXBC RDEF cbuffer census over build/shaders/*.dxbc.

Identifies the camera-bearing constant buffer semantically (name, slot,
size, variable offsets) so cam37 CB snapshots can be read as named
fields instead of guessed matrix windows. Read-only, offline.
"""
import collections
import glob
import struct
import sys


def chunks(b):
    if b[:4] != b"DXBC":
        return
    n = struct.unpack_from("<I", b, 28)[0]
    for i in range(n):
        off = struct.unpack_from("<I", b, 32 + 4 * i)[0]
        yield b[off:off + 4], b[off + 8:off + 8 +
                                struct.unpack_from("<I", b, off + 4)[0]]


def cstr(b, o):
    e = b.find(b"\0", o)
    return b[o:e].decode("ascii", "replace")


def main(pattern="build/shaders/*.dxbc"):
    names = collections.Counter()
    sizes = collections.Counter()
    binds = collections.Counter()
    gvars = collections.Counter()
    for p in glob.glob(pattern):
        stage = p.rsplit("_", 2)[-2]
        for tag, ch in chunks(open(p, "rb").read()) or []:
            if tag != b"RDEF":
                continue
            ncb, cboff, nbr, rboff = struct.unpack_from("<IIII", ch, 0)
            for i in range(nbr):  # resource binding, 32B entries
                o = rboff + i * 32
                nm = cstr(ch, struct.unpack_from("<I", ch, o)[0])
                typ, bp = struct.unpack_from("<I", ch, o + 4)[0], \
                    struct.unpack_from("<I", ch, o + 20)[0]
                if typ == 0:  # D3D_SIT_CBUFFER
                    binds[(stage, nm, bp)] += 1
            for i in range(ncb):  # cbuffer desc, 24B entries
                o = cboff + i * 24
                name_off, nv, var_off, size = \
                    struct.unpack_from("<IIII", ch, o)
                nm = cstr(ch, name_off)
                names[nm] += 1
                sizes[(nm, size)] += 1
                if nm == "$Globals" and stage == "vs":
                    for j in range(nv):  # var desc, 40B entries
                        vo = var_off + j * 40
                        vn = cstr(ch, struct.unpack_from("<I", ch, vo)[0])
                        vs, vsz = struct.unpack_from("<II", ch, vo + 4)
                        if vn.isprintable() and vs < 8192:
                            gvars[(vn, vs, vsz)] += 1
    print("cbuffer names:", names.most_common(12))
    print("bindings (stage,name,slot):", binds.most_common(10))
    print("$Globals sizes:", [s for s in sizes.most_common(30)
                              if s[0][0] == "$Globals"])
    print("$Globals VS vars (count>=50) by offset:")
    for (vn, vs, vsz), c in sorted(gvars.items(),
                                   key=lambda kv: (kv[0][1], -kv[1])):
        if c >= 50:
            print(f"  @{vs:5d} size={vsz:4d} x{c:4d} {vn}")


if __name__ == "__main__":
    main(*sys.argv[1:])
