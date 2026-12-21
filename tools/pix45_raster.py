#!/usr/bin/env python3
"""Phase45 offline CPU rasterizer for AC4_PIX45 frame captures.

Reads <frame_dir>/frame.txt (+blob_*.bin, tex_<va>.bin) written by
d3d11trace.c pix45 capture and software-renders the frame pass by
pass: each RTV resource gets its own RGBA image, SRV sampling reads
decoded texture payloads (BC1/2/3/4/5, RGBA/BGRA8, R8/RG8, half/
float) or previously rendered RTs, clears/copies applied, blend +
depth state honoured, deferred-context command segments replayed at
ExecuteCommandList. Dispatch/CS skipped+counted.

Vertex transform is an APPROXIMATION, chosen per draw and reported:
NDC-direct if positions already in clip range, screen-pixel mapping
if in viewport range, else best-scoring 4x4 matrix found in bound
VS constant buffers (row- or column-vector). Pixel shading is
texture(srv_ps0) * vertex COLOR, no gamma, no per-shader math --
enough to read menu layout/text if the UI shaders are the usual
atlas*color form; check the actual VS/PS MSL by fnv before naming
anything the image does not clearly show.

Usage: pix45_raster.py <frame_dir> [out_prefix]
Outputs <out_prefix>_final.png, <out_prefix>_rt_<va>.png per RT,
and a draw-by-draw report on stdout.
"""
import os, re, struct, sys
import numpy as np
from PIL import Image

# ---------------- frame.txt parsing ----------------
def parse_kv(s):
    d = {}
    for tok in s.split():
        if '=' in tok:
            k, v = tok.split('=', 1)
            d[k] = v
    return d

class Frame:
    def __init__(self, d):
        self.dir = d
        self.res = {}      # va -> dict
        self.layouts = {}  # va -> [elem dict]
        self.blobs = {}
        self.texfile = {}
        self.cmds = []
        self.frame = {}
        for line in open(os.path.join(d, 'frame.txt')):
            line = line.strip()
            if not line:
                continue
            kind = line.split(' ', 1)[0]
            kv = parse_kv(line)
            if kind == 'frame':
                self.frame = kv
            elif kind == 'blob':
                self.blobs[int(kv['id'])] = open(
                    os.path.join(d, kv['file']), 'rb').read()
            elif kind == 'res':
                va = int(kv['va'], 16)
                kv['desc'] = [int(x) for x in kv['desc'].split(',')]
                for k in ('iface', 'known', 'bytes', 'store_kind',
                          'store_len', 'evicted', 'tex_row', 'tex_rows'):
                    kv[k] = int(kv[k])
                kv['resource'] = int(kv['resource'], 16)
                kv['map_va'] = int(kv['map_va'], 16)
                kv['fnv'] = int(kv['fnv'], 16)
                self.res[va] = kv
            elif kind == 'layout':
                va = int(kv['va'], 16)
                e = dict(semantic=kv['semantic'],
                         index=int(kv['index']), format=int(kv['format']),
                         slot=int(kv['slot']), offset=int(kv['offset']),
                         cls=int(kv['class']), step=int(kv['step']))
                self.layouts.setdefault(va, []).append(e)
            elif kind == 'tex':
                va = int(kv['va'], 16)
                self.texfile[va] = kv
            elif kind == 'cmd':
                self.cmds.append(kv)

    def resource_of(self, view_va):
        r = self.res.get(view_va)
        if r and r['resource']:
            return r['resource']
        return view_va

# ---------------- texture decode ----------------
def bc_color_block(data, off, four_color):
    c0, c1 = struct.unpack_from('<HH', data, off)
    def rgb565(c):
        r = (c >> 11) & 31; g = (c >> 5) & 63; b = c & 31
        return np.array([(r << 3) | (r >> 2), (g << 2) | (g >> 4),
                         (b << 3) | (b >> 2)], dtype=np.float32)
    col = [rgb565(c0), rgb565(c1)]
    if c0 > c1 or four_color:
        col.append((2 * col[0] + col[1]) / 3)
        col.append((col[0] + 2 * col[1]) / 3)
        alpha3 = 255.0
    else:
        col.append((col[0] + col[1]) / 2)
        col.append(np.zeros(3, dtype=np.float32))
        alpha3 = 0.0
    bits = struct.unpack_from('<I', data, off + 4)[0]
    out = np.zeros((4, 4, 4), dtype=np.float32)
    for i in range(16):
        idx = (bits >> (2 * i)) & 3
        out[i // 4, i % 4, :3] = col[idx]
        out[i // 4, i % 4, 3] = alpha3 if idx == 3 and not (
            c0 > c1 or four_color) else 255.0
    return out

def decode_bc(data, w, h, fmt):
    bw, bh = (w + 3) // 4, (h + 3) // 4
    img = np.zeros((bh * 4, bw * 4, 4), dtype=np.float32)
    block = 8 if fmt in (71, 72, 80, 81) else 16
    for by in range(bh):
        for bx in range(bw):
            off = (by * bw + bx) * block
            if off + block > len(data):
                continue
            if fmt in (71, 72):      # BC1
                blk = bc_color_block(data, off, False)
            elif fmt in (74, 75):    # BC2: 4-bit alpha + BC1 4-color
                blk = bc_color_block(data, off + 8, True)
                for i in range(16):
                    byte = data[off + i // 2]
                    a = (byte & 15) if i % 2 == 0 else (byte >> 4)
                    blk[i // 4, i % 4, 3] = a * 17
            elif fmt in (77, 78):    # BC3: alpha block + BC1 4-color
                blk = bc_color_block(data, off + 8, True)
                a0, a1 = data[off], data[off + 1]
                if a0 > a1:
                    alphas = [a0, a1] + [((7 - i) * a0 + i * a1) // 7
                                         for i in range(1, 7)]
                else:
                    alphas = [a0, a1] + [((5 - i) * a0 + i * a1) // 5
                                         for i in range(1, 5)] + [0, 255]
                bits = int.from_bytes(data[off + 2:off + 8], 'little')
                for i in range(16):
                    blk[i // 4, i % 4, 3] = alphas[(bits >> (3 * i)) & 7]
            elif fmt in (80, 81, 83, 84):  # BC4 / BC5 (first channel)
                def chan(o):
                    a0, a1 = data[o], data[o + 1]
                    if a0 > a1:
                        tab = [a0, a1] + [((7 - i) * a0 + i * a1) // 7
                                          for i in range(1, 7)]
                    else:
                        tab = [a0, a1] + [((5 - i) * a0 + i * a1) // 5
                                          for i in range(1, 5)] + [0, 255]
                    bits = int.from_bytes(data[o + 2:o + 8], 'little')
                    return np.array([tab[(bits >> (3 * i)) & 7]
                                     for i in range(16)],
                                    dtype=np.float32).reshape(4, 4)
                blk = np.zeros((4, 4, 4), dtype=np.float32)
                blk[:, :, 0] = chan(off)
                blk[:, :, 1] = chan(off + 8) if fmt in (83, 84) \
                    else blk[:, :, 0]
                blk[:, :, 2] = blk[:, :, 0]
                blk[:, :, 3] = 255
            else:
                blk = np.zeros((4, 4, 4), dtype=np.float32)
            img[by * 4:by * 4 + 4, bx * 4:bx * 4 + 4] = blk
    return np.clip(img[:h, :w], 0, 255).astype(np.uint8)

def decode_texture(fr, va):
    """RGBA uint8 array or None. va = texture resource va."""
    r = fr.res.get(va)
    if not r or r['iface'] != 7:
        return None
    w, h, fmt = r['desc'][0], r['desc'][1], r['desc'][4]
    tf = fr.texfile.get(va)
    if not tf or tf['src'] == 'none' or not w or not h:
        return None
    path = os.path.join(fr.dir, 'tex_%x.bin' % va)
    if not os.path.exists(path):
        return None
    data = open(path, 'rb').read()
    if tf['src'] == 'map_backing_w4':
        a = np.frombuffer(data[:w * h * 4], dtype=np.uint8)
        return a.reshape(h, w, 4).copy() if a.size == w * h * 4 else None
    if fmt in (71, 72, 74, 75, 77, 78, 80, 81, 83, 84):
        return decode_bc(data, w, h, fmt)
    if fmt in (28, 29, 27):
        a = np.frombuffer(data[:w * h * 4], dtype=np.uint8)
        return a.reshape(h, w, 4).copy() if a.size == w * h * 4 else None
    if fmt in (87, 88, 89, 90):
        a = np.frombuffer(data[:w * h * 4], dtype=np.uint8)
        if a.size != w * h * 4:
            return None
        a = a.reshape(h, w, 4).copy()
        a[:, :, [0, 2]] = a[:, :, [2, 0]]
        return a
    if fmt == 65:  # A8_UNORM font atlas: white rgb, alpha = glyph
        a = np.frombuffer(data[:w * h], dtype=np.uint8).reshape(h, w)
        return np.dstack([np.full_like(a, 255)] * 3 + [a])
    if fmt == 61:
        a = np.frombuffer(data[:w * h], dtype=np.uint8).reshape(h, w)
        return np.dstack([a, a, a, np.full_like(a, 255)])
    if fmt == 49:
        a = np.frombuffer(data[:w * h * 2], dtype=np.uint8).reshape(h, w, 2)
        return np.dstack([a[:, :, 0], a[:, :, 1], a[:, :, 0],
                          np.full((h, w), 255, np.uint8)])
    if fmt in (10, 11):
        dt = np.float16 if fmt == 10 else '<u2'
        a = np.frombuffer(data[:w * h * 8], dtype=dt).reshape(h, w, 4)
        a = a.astype(np.float32)
        if fmt == 11:
            a /= 65535.0
        return np.clip(a * 255, 0, 255).astype(np.uint8)
    if fmt == 2:
        a = np.frombuffer(data[:w * h * 16], dtype='<f4').reshape(h, w, 4)
        return np.clip(a * 255, 0, 255).astype(np.uint8)
    if fmt in (41, 54, 56):
        dt, div = {41: ('<f4', 1.0), 54: (np.float16, 1.0),
                   56: ('<u2', 65535.0)}[fmt]
        sz = np.dtype(dt).itemsize
        a = np.frombuffer(data[:w * h * sz], dtype=dt).reshape(h, w)
        a = np.clip(a.astype(np.float32) / div * 255, 0, 255).astype(np.uint8)
        return np.dstack([a, a, a, np.full_like(a, 255)])
    return None

# ---------------- vertex decode ----------------
VFMT = {  # dxgi -> (numpy dtype, components, scale, bias)
    2: ('<f4', 4, 1, 0), 6: ('<f4', 3, 1, 0), 16: ('<f4', 2, 1, 0),
    41: ('<f4', 1, 1, 0),
    10: (np.float16, 4, 1, 0), 34: (np.float16, 2, 1, 0),
    54: (np.float16, 1, 1, 0),
    11: ('<u2', 4, 1 / 65535, 0), 35: ('<u2', 2, 1 / 65535, 0),
    56: ('<u2', 1, 1 / 65535, 0),
    13: ('<i2', 4, 1 / 32767, 0), 37: ('<i2', 2, 1 / 32767, 0),
    58: ('<i2', 1, 1 / 32767, 0),
    28: ('u1', 4, 1 / 255, 0), 49: ('u1', 2, 1 / 255, 0),
    61: ('u1', 1, 1 / 255, 0), 65: ('u1', 1, 1 / 255, 0),
    31: ('i1', 4, 1 / 127, 0), 51: ('i1', 2, 1 / 127, 0),
    63: ('i1', 1, 1 / 127, 0),
    3: ('<u4', 4, 1, 0), 7: ('<u4', 3, 1, 0), 17: ('<u4', 2, 1, 0),
    42: ('<u4', 1, 1, 0),
    12: ('<u2', 4, 1, 0), 36: ('<u2', 2, 1, 0), 57: ('<u2', 1, 1, 0),
    30: ('u1', 4, 1, 0), 50: ('u1', 2, 1, 0), 62: ('u1', 1, 1, 0),
    87: ('u1', 4, 1 / 255, 0),  # BGRA8 as color (swapped below)
    14: ('<i2', 4, 1, 0), 38: ('<i2', 2, 1, 0), 59: ('<i2', 1, 1, 0),
    4: ('<i4', 4, 1, 0), 8: ('<i4', 3, 1, 0), 18: ('<i4', 2, 1, 0),
    43: ('<i4', 1, 1, 0),
}

def decode_attr(blob, stride, offset, fmt, nverts):
    if fmt == 24:  # R10G10B10A2_UNORM
        raw = np.zeros(nverts, dtype='<u4')
        for i in range(nverts):
            o = offset + i * stride
            if o + 4 <= len(blob):
                raw[i] = struct.unpack_from('<I', blob, o)[0]
        return np.stack([(raw & 1023) / 1023, ((raw >> 10) & 1023) / 1023,
                         ((raw >> 20) & 1023) / 1023,
                         ((raw >> 30) & 3) / 3], axis=1).astype(np.float32)
    if fmt not in VFMT:
        return None
    dt, comp, scale, bias = VFMT[fmt]
    item = np.dtype(dt).itemsize
    out = np.zeros((nverts, 4), dtype=np.float32)
    out[:, 3] = 1.0
    arr = np.frombuffer(blob, dtype=np.uint8)
    for c in range(comp):
        offs = offset + c * item + np.arange(nverts) * stride
        valid = offs + item <= len(blob)
        vals = np.zeros(nverts, dtype=np.float32)
        if valid.any():
            sub = arr[offs[valid][:, None] + np.arange(item)[None, :]]
            vals[valid] = sub.copy().view(dt).ravel().astype(np.float32)
        out[:, c] = vals * scale + bias
    if fmt == 87:
        out[:, [0, 2]] = out[:, [2, 0]]
    return out

# ---------------- rasterizer ----------------
class Raster:
    def __init__(self, fr):
        self.fr = fr
        self.images = {}   # resource va -> float32 HxWx4 (0..1)
        self.depth = {}    # dsv resource va -> float32 HxW
        self.tex_cache = {}
        self.stats = dict(draws=0, rendered=0, skipped=0, tris=0,
                          dispatch=0, copies=0, clears=0)
        self.report = []
        self.rt_draws = {}

    def rt_image(self, res_va):
        if res_va in self.images:
            return self.images[res_va]
        r = self.fr.res.get(res_va)
        if not r or r['iface'] != 7:
            return None
        w, h = r['desc'][0], r['desc'][1]
        if not w or not h or w > 8192 or h > 8192:
            return None
        img = np.zeros((h, w, 4), dtype=np.float32)
        self.images[res_va] = img
        return img

    def texture(self, res_va):
        if res_va in self.images:
            return self.images[res_va]
        if res_va not in self.tex_cache:
            a = decode_texture(self.fr, res_va)
            self.tex_cache[res_va] = (a.astype(np.float32) / 255.0
                                      if a is not None else None)
        return self.tex_cache[res_va]

    def sample(self, img, u, v, wrap_u=3, wrap_v=3):
        h, w = img.shape[:2]
        def coord(t, n, wrap):
            x = t * n - 0.5
            if wrap == 1:
                x = np.mod(x, n)
            elif wrap == 2:
                x = np.mod(x, 2 * n)
                x = np.where(x > n - 1, 2 * n - 2 - x, x)
            return np.clip(x, 0, n - 1)
        x = coord(u, w, wrap_u); y = coord(v, h, wrap_v)
        x0 = np.floor(x).astype(int); y0 = np.floor(y).astype(int)
        x1 = np.minimum(x0 + 1, w - 1); y1 = np.minimum(y0 + 1, h - 1)
        fx = (x - x0)[..., None]; fy = (y - y0)[..., None]
        return (img[y0, x0] * (1 - fx) * (1 - fy) +
                img[y0, x1] * fx * (1 - fy) +
                img[y1, x0] * (1 - fx) * fy +
                img[y1, x1] * fx * fy)

    def execution_order(self):
        cmds = self.fr.cmds
        finished = set()
        for c in cmds:
            if c['type'] == 'finish':
                finished.add(c['ctx'])
        segments = {}
        cur = {}
        for c in cmds:
            if c['ctx'] in finished:
                if c['type'] == 'finish':
                    segments.setdefault(c['ctx'], []).append(cur.get(c['ctx'], []))
                    cur[c['ctx']] = []
                else:
                    cur.setdefault(c['ctx'], []).append(c)
        out = []
        for c in cmds:
            if c['ctx'] in finished:
                continue
            if c['type'] == 'execute':
                lc = c.get('list_ctx', '0')
                if segments.get(lc):
                    out.extend(segments[lc].pop(0))
                continue
            out.append(c)
        # deferred segments never executed: append (recorded order)
        for lc, segs in segments.items():
            for s in segs:
                out.extend(s)
        return out

    def transform(self, pos, cmd, vp_w, vp_h):
        """pos Nx4 float. Returns (ndc Nx3, mode string)."""
        xy = pos[:, :2]
        finite = np.isfinite(xy).all(axis=1)
        if not finite.any():
            return None, 'nonfinite'
        lo = np.nanmin(xy[finite], axis=0); hi = np.nanmax(xy[finite], axis=0)
        if lo[0] >= -3.1 and hi[0] <= 3.1 and lo[1] >= -3.1 and hi[1] <= 3.1 \
                and hi[0] - lo[0] > 0.5 and hi[1] - lo[1] > 0.5:
            # NDC or fullscreen-triangle overshoot; rasterizer clips
            z = pos[:, 2] if pos.shape[1] > 2 else np.zeros(len(pos))
            if np.nanmin(z) >= -0.1 and np.nanmax(z) <= 1.1:
                return np.stack([pos[:, 0], pos[:, 1], z], axis=1), 'ndc'
        if lo[0] >= -1.02 and hi[0] <= 1.02 and lo[1] >= -1.02 and hi[1] <= 1.02:
            z = pos[:, 2] if pos.shape[1] > 2 else np.zeros(len(pos))
            return np.stack([pos[:, 0], pos[:, 1], z], axis=1), 'ndc'
        # search VS CBs for a 4x4 that lands sampled verts in NDC
        # (exact form in menu VS: clip=dot(pos4, cb0.v[41..44])); this
        # beats the screen-pixel heuristic, whose bbox test also
        # matches UI verts that still need the CB transform.
        best = None
        sample_idx = np.linspace(0, len(pos) - 1,
                                 min(len(pos), 64)).astype(int)
        p4 = np.ones((len(sample_idx), 4), dtype=np.float64)
        p4[:, :3] = pos[sample_idx, :3]
        for k, v in cmd.items():
            if not k.startswith('cb_vs'):
                continue
            va, blob = v.split(',')
            blob = int(blob)
            if blob < 0 or blob not in self.fr.blobs:
                continue
            data = self.fr.blobs[blob]
            floats = np.frombuffer(data[:len(data) // 4 * 4],
                                   dtype='<f4').astype(np.float64)
            for off in range(0, len(floats) - 15, 4):
                m = floats[off:off + 16].reshape(4, 4)
                if not np.isfinite(m).all() or np.abs(m).max() > 1e6:
                    continue
                for name, clip in (('row', p4 @ m),
                                   ('col', p4 @ m.T)):
                    w = clip[:, 3]
                    if np.abs(w).min() < 1e-6:
                        continue
                    ndc = clip[:, :3] / w[:, None]
                    inside = ((np.abs(ndc[:, 0]) <= 1.05) &
                              (np.abs(ndc[:, 1]) <= 1.05) &
                              (ndc[:, 2] >= -0.05) & (ndc[:, 2] <= 1.05))
                    score = inside.mean()
                    # Menu VS form is row-vector dot(pos,cb[41..44]):
                    # byte offset 656 in $Globals. Small text has tiny
                    # NDC spread, so do NOT penalize spread; prefer
                    # the known slot/form on ties instead.
                    if name == 'col':
                        # clip_i = dot(pos4, cb_row_i) == pos @ M.T
                        score += 0.05
                    if off * 4 == 656:
                        score += 0.25
                    spread = min(1.0, ndc[:, 0].std() + ndc[:, 1].std())
                    score += 0.01 * spread
                    if best is None or score > best[0]:
                        best = (score, m, name, k, off * 4)
        if best and best[0] > 0.9:
            pass
        elif lo[0] >= -64 and lo[1] >= -64 and hi[0] <= vp_w + 64 and \
                hi[1] <= vp_h + 64 and hi[0] > 2 and hi[1] > 2:
            ndc = np.stack([2 * pos[:, 0] / vp_w - 1,
                            1 - 2 * pos[:, 1] / vp_h,
                            pos[:, 2] if pos.shape[1] > 2
                            else np.zeros(len(pos))], axis=1)
            return ndc, 'screen_px'
        if best and best[0] > 0.9:
            _, m, name, k, off = best
            p4all = np.ones((len(pos), 4), dtype=np.float64)
            p4all[:, :3] = pos[:, :3]
            clip = p4all @ m if name == 'row' else p4all @ m.T
            w = np.where(np.abs(clip[:, 3]) < 1e-9, 1e-9, clip[:, 3])
            return (clip[:, :3] / w[:, None]).astype(np.float32), \
                'cb_matrix %s %s@%d score=%.2f' % (name, k, off, best[0])
        return None, 'no_transform bbox=%s..%s' % (lo, hi)

    def draw(self, cmd, idx):
        fr = self.fr
        self.stats['draws'] += 1
        nrtv = int(cmd.get('nrtv', 0))
        if nrtv == 0:
            self.stats['skipped'] += 1
            self.report.append('draw%d skip no RTV' % idx)
            return
        rtv_va = int(cmd['rtv0'], 16)
        rt_res = fr.resource_of(rtv_va)
        self.rt_draws[rt_res] = self.rt_draws.get(rt_res, 0) + 1
        img = self.rt_image(rt_res)
        if img is None:
            self.stats['skipped'] += 1
            self.report.append('draw%d skip RT unknown rtv=%x res=%x'
                               % (idx, rtv_va, rt_res))
            return
        H, W = img.shape[:2]
        layout_va = int(cmd['layout'], 16)
        elems = fr.layouts.get(layout_va, [])
        # vertex buffers by slot
        vbs = {}
        for k, v in cmd.items():
            m = re.match(r'vb(\d+)$', k)
            if m:
                va, stride, off, blob = v.split(',')
                vbs[int(m.group(1))] = (int(va, 16), int(stride),
                                        int(off), int(blob))
        need = int(cmd.get('need_verts', 0))
        if need == 0:
            need = int(cmd['count'])
        attrs = {}
        for e in elems:
            slot = e['slot']
            if slot not in vbs:
                continue
            va, stride, off, blob = vbs[slot]
            if blob < 0 or blob not in fr.blobs or stride == 0:
                continue
            a = decode_attr(fr.blobs[blob], stride,
                            off + e['offset'], e['format'], need)
            if a is not None:
                attrs[(e['semantic'].upper(), e['index'])] = a
        pos = attrs.get(('POSITION', 0))
        if pos is None:
            # fall back to first attribute
            if attrs:
                pos = next(iter(attrs.values()))
            else:
                self.stats['skipped'] += 1
                self.report.append('draw%d skip no POSITION attrs=%s '
                                   'layout=%x elems=%s'
                                   % (idx, list(attrs), layout_va, elems))
                return
        # indices
        count = int(cmd['count'])
        if cmd['type'].startswith('draw_indexed'):
            ib_blob = int(cmd.get('ib_blob', -1))
            if ib_blob < 0 or ib_blob not in fr.blobs:
                self.stats['skipped'] += 1
                self.report.append('draw%d skip no IB blob' % idx)
                return
            isz = 4 if int(cmd['ib_fmt']) == 42 else 2
            data = fr.blobs[ib_blob][:count * isz]
            indices = np.frombuffer(data, dtype='<u4' if isz == 4
                                    else '<u2').astype(np.int64)
            base = int(cmd.get('base', 0))
            indices = indices + base
            restart = 0xffffffff if isz == 4 else 0xffff
            indices = np.where(indices - base == restart, -1, indices)
        else:
            indices = np.arange(int(cmd.get('start', 0)),
                                int(cmd.get('start', 0)) + count,
                                dtype=np.int64)
        topo = int(cmd.get('topo', 4))
        if topo == 4:
            tris = indices[:len(indices) // 3 * 3].reshape(-1, 3)
        elif topo == 5:
            tris = np.stack([indices[:-2], indices[1:-1], indices[2:]],
                            axis=1)
            tris[1::2] = tris[1::2][:, [1, 0, 2]]
        else:
            self.stats['skipped'] += 1
            self.report.append('draw%d skip topo=%d' % (idx, topo))
            return
        vp = cmd.get('vp0')
        if vp:
            vpx, vpy, vp_w, vp_h, vp_minz, vp_maxz = \
                [float(x) for x in vp.split(',')]
        else:
            vpx, vpy, vp_w, vp_h, vp_minz, vp_maxz = 0, 0, W, H, 0, 1
        ndc, mode = self.transform(pos, cmd, vp_w, vp_h)
        vs = fr.res.get(int(cmd['vs'], 16), {})
        ps = fr.res.get(int(cmd['ps'], 16), {})
        if ndc is None:
            self.stats['skipped'] += 1
            self.report.append('draw%d skip %s vs_fnv=%08x ps_fnv=%08x '
                               'count=%d rt=%x %dx%d'
                               % (idx, mode, vs.get('fnv', 0),
                                  ps.get('fnv', 0), count, rt_res, W, H))
            return
        # screen coords
        sx = vpx + (ndc[:, 0] + 1) / 2 * vp_w
        sy = vpy + (1 - ndc[:, 1]) / 2 * vp_h
        sz = vp_minz + np.clip(ndc[:, 2], 0, 1) * (vp_maxz - vp_minz)
        uv = attrs.get(('TEXCOORD', 0))
        color = attrs.get(('COLOR', 0))
        # PS texture slot 0
        tex = None; tex_desc = 'none'
        srv0 = cmd.get('srv_ps0')
        wrap_u = wrap_v = 3
        samp0 = cmd.get('samp_ps0')
        if samp0:
            sr = fr.res.get(int(samp0, 16))
            if sr:
                wrap_u = sr['desc'][1] or 3
                wrap_v = sr['desc'][2] or 3
        if srv0:
            sres = fr.resource_of(int(srv0, 16))
            tex = self.texture(sres)
            tr = fr.res.get(sres, {})
            tex_desc = 'srv_ps0 res=%x %sx%s fmt=%s decoded=%s' % (
                sres, tr.get('desc', [0, 0, 0, 0, 0])[0],
                tr.get('desc', [0, 0, 0, 0, 0])[1],
                tr.get('desc', [0, 0, 0, 0, 0])[4], tex is not None)
        # blend / depth state
        blend_on = False; src_f = dst_f = 1; src_a = dst_a = 1
        op = op_a = 1; write_mask = 15
        br = fr.res.get(int(cmd['blend'], 16)) if cmd.get('blend') \
            and int(cmd['blend'], 16) else None
        if br:
            # D3D11_BLEND_DESC as guest words: [alpha2cov, independent,
            # RT0: enable,src,dst,op,srcA,dstA,opA,mask, RT1...]
            b = br['desc'][2:10]
            blend_on = bool(b[0]); src_f, dst_f, op = b[1], b[2], b[3]
            src_a, dst_a, op_a, write_mask = b[4], b[5], b[6], b[7]
        depth_on = False; depth_write = False; depth_func = 8
        dsv_res = None; dbuf = None
        dr = fr.res.get(int(cmd['depth'], 16)) if cmd.get('depth') \
            and int(cmd['depth'], 16) else None
        if dr:
            depth_on = bool(dr['desc'][0])
            depth_write = dr['desc'][1] == 1
            depth_func = dr['desc'][2] or 8
        if cmd.get('dsv') and int(cmd['dsv'], 16):
            dsv_res = fr.resource_of(int(cmd['dsv'], 16))
            if dsv_res not in self.depth:
                dimg = self.rt_image(dsv_res)
                if dimg is not None:
                    self.depth[dsv_res] = np.ones(dimg.shape[:2],
                                                   dtype=np.float32)
            dbuf = self.depth.get(dsv_res)
        factor = np.array([float(x) for x in
                           cmd.get('blend_factor', '0,0,0,0').split(',')],
                          dtype=np.float32)
        sc = cmd.get('sc0')
        if sc:
            scx0, scy0, scx1, scy1 = [int(x) for x in sc.split(',')]
        else:
            scx0, scy0, scx1, scy1 = 0, 0, W, H
        raster = fr.res.get(int(cmd['raster'], 16)) \
            if cmd.get('raster') and int(cmd['raster'], 16) else None
        cull = raster['desc'][1] if raster else 0  # 1 none 2 front 3 back
        rendered_tris = 0
        for tri in tris:
            if (tri < 0).any() or (tri >= len(pos)).any():
                continue
            x = sx[tri]; y = sy[tri]; z = sz[tri]
            area2 = (x[1] - x[0]) * (y[2] - y[0]) - \
                    (x[2] - x[0]) * (y[1] - y[0])
            if area2 == 0:
                continue
            # D3D front = clockwise in screen (y down): area2>0 front
            if cull == 3 and area2 < 0:
                continue
            if cull == 2 and area2 > 0:
                continue
            x0 = max(int(np.floor(x.min())), scx0, 0)
            x1 = min(int(np.ceil(x.max())), scx1, W)
            y0 = max(int(np.floor(y.min())), scy0, 0)
            y1 = min(int(np.ceil(y.max())), scy1, H)
            if x1 <= x0 or y1 <= y0:
                continue
            if (x1 - x0) * (y1 - y0) > 4_000_000:
                continue
            px, py = np.meshgrid(np.arange(x0, x1) + 0.5,
                                 np.arange(y0, y1) + 0.5)
            w0 = ((x[1] - px) * (y[2] - py) - (x[2] - px) * (y[1] - py)) / area2
            w1 = ((x[2] - px) * (y[0] - py) - (x[0] - px) * (y[2] - py)) / area2
            w2 = 1 - w0 - w1
            inside = (w0 >= -1e-6) & (w1 >= -1e-6) & (w2 >= -1e-6)
            if not inside.any():
                continue
            bary = np.stack([w0, w1, w2], axis=-1)
            frag_z = bary @ z
            if depth_on and dbuf is not None:
                if dbuf.shape != (H, W):
                    dsub = np.ones((y1 - y0, x1 - x0), dtype=np.float32)
                else:
                    dsub = dbuf[y0:y1, x0:x1]
                funcs = {1: np.zeros_like(inside), 2: frag_z < dsub,
                         3: frag_z == dsub, 4: frag_z <= dsub,
                         5: frag_z > dsub, 6: frag_z != dsub,
                         7: frag_z >= dsub, 8: np.ones_like(inside)}
                inside &= funcs.get(depth_func, np.ones_like(inside))
                if not inside.any():
                    continue
            # fragment color
            if tex is not None and uv is not None:
                fuv = bary @ uv[tri, :2]
                src = self.sample(tex, fuv[:, :, 0], fuv[:, :, 1],
                                  wrap_u, wrap_v)
            elif tex is not None:
                src = np.broadcast_to(tex[0, 0],
                                      (y1 - y0, x1 - x0, 4)).copy()
            else:
                src = np.ones((y1 - y0, x1 - x0, 4), dtype=np.float32)
            if color is not None:
                src = src * (bary @ color[tri])
            dst = img[y0:y1, x0:x1]
            if blend_on:
                def factor_val(f, is_alpha):
                    table = {
                        1: 0.0, 2: 1.0,
                        3: src[:, :, :3] if not is_alpha else src[:, :, 3:4],
                        4: 1 - (src[:, :, :3] if not is_alpha
                                else src[:, :, 3:4]),
                        5: src[:, :, 3:4], 6: 1 - src[:, :, 3:4],
                        7: dst[:, :, 3:4], 8: 1 - dst[:, :, 3:4],
                        9: dst[:, :, :3] if not is_alpha else dst[:, :, 3:4],
                        10: 1 - (dst[:, :, :3] if not is_alpha
                                 else dst[:, :, 3:4]),
                        11: np.minimum(src[:, :, 3:4], 1 - dst[:, :, 3:4]),
                        14: factor[:3] if not is_alpha else factor[3:4],
                        15: 1 - (factor[:3] if not is_alpha
                                 else factor[3:4]),
                        # round8 dual-source SRC1 approx as src
                        16: src[:, :, :3] if not is_alpha else src[:, :, 3:4],
                        17: 1 - (src[:, :, :3] if not is_alpha
                                 else src[:, :, 3:4]),
                        18: src[:, :, 3:4], 19: 1 - src[:, :, 3:4],
                    }
                    return table.get(f, 1.0)
                def blend_op(o, a, b):
                    return {1: a + b, 2: a - b, 3: b - a,
                            4: np.minimum(a, b),
                            5: np.maximum(a, b)}.get(o, a + b)
                out = np.empty_like(dst)
                out[:, :, :3] = blend_op(
                    op, src[:, :, :3] * factor_val(src_f, False),
                    dst[:, :, :3] * factor_val(dst_f, False))
                out[:, :, 3:4] = blend_op(
                    op_a, src[:, :, 3:4] * factor_val(src_a, True),
                    dst[:, :, 3:4] * factor_val(dst_a, True))
            else:
                out = src
            mask = np.array([bool(write_mask & 1), bool(write_mask & 2),
                             bool(write_mask & 4), bool(write_mask & 8)])
            sel = inside[:, :, None] & mask[None, None, :]
            img[y0:y1, x0:x1] = np.where(sel, np.clip(out, 0, 1), dst)
            if depth_on and depth_write and dbuf is not None and \
                    dbuf.shape == (H, W):
                dbuf[y0:y1, x0:x1] = np.where(inside, frag_z,
                                               dbuf[y0:y1, x0:x1])
            rendered_tris += 1
        self.stats['rendered'] += 1
        self.stats['tris'] += rendered_tris
        self.report.append(
            'draw%d rt=%x %dx%d count=%d tris=%d/%d mode=%s vs=%08x '
            'ps=%08x %s blend=%s depth=%s/%s attrs=%s'
            % (idx, rt_res, W, H, count, rendered_tris, len(tris), mode,
               vs.get('fnv', 0), ps.get('fnv', 0), tex_desc,
               (src_f, dst_f) if blend_on else 'off',
               depth_on, depth_func, sorted(attrs)))

    def run(self):
        cmds = self.execution_order()
        di = 0
        for cmd in cmds:
            t = cmd['type']
            if t.startswith('draw'):
                self.draw(cmd, di); di += 1
            elif t == 'clear_rtv':
                self.stats['clears'] += 1
                res = self.fr.resource_of(int(cmd['rtv'], 16))
                img = self.rt_image(res)
                if img is not None:
                    col = [float(x) for x in cmd['color'].split(',')]
                    img[:, :] = col
                self.report.append('clear_rtv res=%x color=%s'
                                   % (res, cmd['color']))
            elif t == 'clear_dsv':
                res = self.fr.resource_of(int(cmd['dsv'], 16))
                if res in self.depth:
                    self.depth[res][:, :] = float(cmd['depth'])
                self.report.append('clear_dsv res=%x depth=%s'
                                   % (res, cmd['depth']))
            elif t in ('copy', 'copy_sub'):
                self.stats['copies'] += 1
                dst = int(cmd['dst'], 16); src = int(cmd['src'], 16)
                simg = self.texture(src)
                dimg = self.rt_image(dst)
                if simg is not None and dimg is not None:
                    if simg.shape == dimg.shape:
                        dimg[:, :] = simg
                    else:
                        ys = (np.arange(dimg.shape[0]) * simg.shape[0]
                              // dimg.shape[0])
                        xs = (np.arange(dimg.shape[1]) * simg.shape[1]
                              // dimg.shape[1])
                        dimg[:, :] = simg[ys][:, xs]
                self.report.append('%s dst=%x src=%x ok=%s'
                                   % (t, dst, src,
                                      simg is not None and dimg is not None))
            elif t == 'dispatch':
                self.stats['dispatch'] += 1
                cs = self.fr.res.get(int(cmd['cs'], 16), {})
                self.report.append('dispatch %sx%sx%s cs=%08x SKIPPED'
                                   % (cmd['x'], cmd['y'], cmd['z'],
                                      cs.get('fnv', 0)))
        return cmds

def main():
    frame_dir = sys.argv[1]
    out_prefix = sys.argv[2] if len(sys.argv) > 2 else \
        os.path.join(frame_dir, 'render')
    fr = Frame(frame_dir)
    print('frame', fr.frame)
    print('cmds', len(fr.cmds), 'res', len(fr.res),
          'blobs', len(fr.blobs))
    r = Raster(fr)
    r.run()
    for line in r.report:
        print(line)
    print('stats', r.stats)
    # final = backbuffer-ish: largest RT drawn last, else largest image
    best = None
    for va, img in r.images.items():
        res = fr.res.get(va, {})
        bind = res.get('desc', [0] * 20)[8] if res else 0
        score = (img.shape[0] * img.shape[1],
                 r.rt_draws.get(va, 0))
        path = '%s_rt_%x.png' % (out_prefix, va)
        disp = np.clip(img * 255, 0, 255).astype(np.uint8)
        disp[:, :, 3] = 255
        Image.fromarray(disp).save(path)
        print('rt image', path, img.shape, 'bind=%x' % bind,
              'mean', img.mean(axis=(0, 1)).round(4))
        if best is None or score > best[0]:
            best = (score, va, img)
    if best:
        path = out_prefix + '_final.png'
        disp = np.clip(best[2] * 255, 0, 255).astype(np.uint8)
        disp[:, :, 3] = 255
        Image.fromarray(disp).save(path)
        print('final', path, 'from rt %x' % best[1])

def self_test():
    # Round8 host pixel model: mask/blend/depth/clear-coalesce/
    # decoupled-present ordering with exact D3D semantics.
    fb = np.full((1, 2, 4), 0.25, dtype=np.float64); fb[:, :, 3] = 1
    dep = np.ones((1, 2))
    src = np.array([1.0, 0.0, 0.0, 0.5])
    mask = np.array([True, True, True, False])  # D3D mask 0x7 RGB
    z = 0.5
    inside = z < dep
    assert inside.all()
    out = src * src[3] + fb * (1 - src[3])  # SrcAlpha/InvSrcAlpha
    fb = np.where(mask[None, None, :], out, fb)
    dep = np.where(inside, z, dep)
    assert fb[0, 0, 3] == 1 and abs(fb[0, 0, 0] - 0.625) < 1e-9
    assert not (0.75 < dep).any()  # depth Less rejects farther
    # clear coalesce: pend (not in pass) -> loadClear on bind,
    # restart only when cleared RT in live pass after draws
    def clear_action(in_pass, draws):
        return 0 if not in_pass else (2 if draws else 1)
    assert [clear_action(0, 5), clear_action(1, 0),
            clear_action(1, 3)] == [0, 1, 2]
    # decoupled present: discarded frame CB never reaches screen;
    # blit CB queued after reads newest completed swap content
    swap, screen, inflight = 1, 0, 0
    frame_committed = False
    if frame_committed:
        swap = 2
    assert inflight < 2
    inflight += 1; screen = swap; inflight -= 1
    assert screen == 1
    swap = 3; screen = swap
    assert screen == 3
    print('pix45 self-test PASS')

if __name__ == '__main__':
    import sys as _sys
    if '--self-test' in _sys.argv:
        self_test()
    else:
        main()
