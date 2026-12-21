#!/usr/bin/env python3
"""Phase88: build pipeline_recipes_seed.bin bundled in the IPA.

Records are PipeRecipe v2 (1000 bytes, see metal_backend_apple.mm):
magic,version,key(56B),sample_count,mode,elem_count,has_blend,
elems[31]x20B,strides[16],blend_words[59]. Seeded entries are
archive-warmed only (generic descriptor), never live-cached.

Sources (recorded keys only, no invented pipelines):
  1. pipeline_keys.bin  - host-trace Ac4PipelineKey array (108)
  2. ac4-bake.log files - device recorded-bake lines
     "bake pipeline i/674 vs=.. ps=.. cs=.. state=.. rt=a,b,c,d ds=.."
     reconstructing the 674 device-recorded keys (layout_fnv and
     rt[4..7] are not in the log and stay 0; generic warm does not
     use layout, and rt[4..7]=0 matches the common recorded shape).

Usage: make_recipe_seed.py OUT pipeline_keys.bin [bake.log ...]
Output is derived data: keep in build/data (gitignored), bundle in
the private IPA only, never push.
"""
import re
import struct
import sys

KEY = struct.Struct("<14I")          # Ac4PipelineKey, 56 bytes
RECIPE = struct.Struct("<2I14I4I31x20x")  # placeholder, built below
MAGIC = 0xAC4E8601


def recipe(key_words):
    head = struct.pack("<2I", MAGIC, 2) + KEY.pack(*key_words)
    head += struct.pack("<4I", 1, 1, 0, 0)  # sample, mode=generic, elems, blend
    body = bytes(31 * 20 + 16 * 4 + 59 * 4)
    rec = head + body
    assert len(rec) == 1000, len(rec)
    return rec


def main():
    out, keys_path, logs = sys.argv[1], sys.argv[2], sys.argv[3:]
    seen, order = set(), []

    def add(words):
        if not words[0] and not words[2]:
            return
        sig = tuple(words)
        if sig in seen:
            return
        seen.add(sig)
        order.append(words)

    data = open(keys_path, "rb").read()
    for off in range(0, len(data) - 55, 56):
        add(list(KEY.unpack_from(data, off)))
    host_n = len(order)

    pat = re.compile(
        r"bake pipeline (\d+)/(\d+) vs=([0-9a-f]+) ps=([0-9a-f]+) "
        r"cs=([0-9a-f]+) state=([0-9a-f]+) rt=([\d,]+) ds=(\d+)")
    device = {}
    for path in logs:
        for line in open(path, errors="ignore"):
            m = pat.search(line)
            if not m:
                continue
            idx, total = int(m.group(1)), int(m.group(2))
            vs, ps, cs, state = (int(m.group(i), 16) for i in range(3, 7))
            rt = [int(x) for x in m.group(7).split(",")]
            rt += [0] * (8 - len(rt))
            ds = int(m.group(8))
            # vs,ps,cs,layout=0,rt[8],ds,state
            device[(total, idx)] = [vs, ps, cs, 0] + rt[:8] + [ds, state]
    for k in sorted(device):
        add(device[k])

    with open(out, "wb") as f:
        for words in order:
            f.write(recipe(words))
    print(f"seed {out}: {len(order)} recipes "
          f"(host {host_n}, device-log keys {len(device)}, "
          f"{len(order) * 1000} bytes)")


if __name__ == "__main__":
    main()
