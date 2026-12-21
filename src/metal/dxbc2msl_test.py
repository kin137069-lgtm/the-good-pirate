#!/usr/bin/env python3
"""Round10 host tests for dxbc2msl proven-bug fixes.

Real-DXBC checks run only when the local derived census is present
(build/shaders_all, never in the public repo); synthetic checks
always run. Exit 1 on any failure.
"""
import collections
import glob
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(
    os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "src", "metal"))
import dxbc2msl as D  # noqa: E402

fails = []


def check(name, cond):
    print(("PASS " if cond else "FAIL ") + name)
    if not cond:
        fails.append(name)


def translate(fnv_stage):
    hits = glob.glob(os.path.join(
        ROOT, "build", "shaders_all", fnv_stage + "_*.dxbc"))
    if not hits:
        return None
    return D.translate_file(hits[0])[2]


# Gather resource swizzle permutes texels (round10): the two census
# PS with t.yxzw gathers must emit .yxzw on the gather result.
for fnv in ("217ed043_ps", "831e697c_ps"):
    msl = translate(fnv)
    if msl is not None:
        check(fnv + " gather swizzle", ".gather(" in msl
              and ").yxzw" in msl)
# Structured/atomic CS: ulong bounds, no clamp-to-last atomic.
msl = translate("16d7116c_cs")
if msl is not None:
    check("rain ulong bounds", "ulong(uint(" in msl
          and "ac4_buf_lens" in msl)
    check("rain atomic OOB drop not clamp",
          "max(ac4_buf_lens" not in msl
          and "atomic_fetch_add_explicit" in msl)
# TGSM CS: declared-size bound present.
msl = translate("2cc567b3_cs")
if msl is not None:
    check("tgsm bound", "lu)" in msl or "TGSM" in msl)

# Synthetic: bound words for SRV/UAV/TGSM/unbounded slots.
tr = D.Translator.__new__(D.Translator)
tr.tgsm = {0: dict(kind="structured", stride=16, count=256,
                   bytes=4096)}


def op(type_, reg):
    o = D.Operand()
    o.type = type_
    o.indices = [(reg, None)]
    return o


check("srv bound", tr._bound_words(op(7, 0))
      == "ulong(ac4_buf_lens[16] / 4u)")
check("uav bound", tr._bound_words(op(30, 3))
      == "ulong(ac4_buf_lens[27] / 4u)")
check("srv slot15 unbounded", tr._bound_words(op(7, 15)) is None)
check("tgsm bound", tr._bound_words(op(31, 0)) == "1024lu")
load = tr._byte_load("t0_buf", op(7, 0),
                     "ulong(uint((r0).x)) * 4lu", 0x1)
check("byte load ulong guard", "/ 4lu" in load and "0.0f" in load)
store = tr._byte_store("g0", op(31, 0), "ulong(uint((r0).x))",
                       "r1", 0x1)
check("tgsm store guard", store.startswith("if (")
      and "1024lu" in store)

print("dxbc2msl_test:", "FAIL %d" % len(fails) if fails else "PASS")
sys.exit(1 if fails else 0)
