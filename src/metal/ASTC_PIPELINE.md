# TGP ASTC conversion pipeline — design + census (phase 28)

Status: design only. Nothing converted, no game data modified.
Tool: `tools/forge_texture_census.py` (read-only; `--no-heads` ~0.5 s,
full head classification ~100 s of random reads).
Spec constraints (Hamza, PLAN.md): full-resolution ASTC in the files,
no baked downscaling; texture quality/resolution are in-game settings
(mip bias, render scale) with per-device presets, default fitting the
2 GB RAM cap on iPhone 11 Pro (A13: ASTC yes, BC no).

## 1. Census — exact numbers (2026-12-17 run)

### Forge container (all 38 forges parsed, 88,431/88,431 entries)

Format evidence is in the tool docstring; summary: identical 1050-byte
prefix (`scimitar` magic), entry count at 1050, index blocks of
≤5000 entries, 20-byte entries `{u64 offset, u64 id, u32 size}`,
1,940,001 reserved bytes per block (index table + GlobalMetaFile /
_Lost&Found slots) before each block's data. Later blocks sit after a
blob of the previous block and chain by a next-offset field
(CaribbeanSea block2 at 771,817,401 points to block3 at 1,419,215,426).
No overlaps, no out-of-bounds entries, no duplicate ids within a forge.

| measure | bytes / count |
|---|---|
| forge files | 38 |
| forge total | 15,362,883,584 (15.363 GB) |
| entries (packages) | 88,431 (73,347 distinct ids; 3,648 ids in >1 forge) |
| entry (package) bytes | 15,182,276,684 |
| reserved header/index/meta slots | 87,343,777 (45 blocks) |
| dead/unaccounted (update gaps + tail pad) | 93,263,123 |
| zero-size placeholder entries | 13 |
| non-forge game bytes | 3,178,242,993 (.pck 2,363,819,295; .bk2/.bik 625,956,280; rest exe/dll/backup/jpg) |

Largest forges: CaribbeanSea 1,678,934,016 (12,268 entries),
extra_chr 1,529,413,632 (3,855), DLC_CN_CaribbeanSea 1,257,406,464
(3,776; largest single package 394,571,923 bytes), PortAuPrince
1,103,233,024 (8,022), Kingston 986,578,944 (4,304).

Package heads: 85,878/88,431 match the dependency-list head
(`u32 = 4+11*k`, `k` = u16 at +6; 74,844 with k=0 and the recurring
GUID `33aafb5799fa0410` right after the list), 38 are the id-16 head-1
package (one per forge), 13 empty, 2,502 other heads (top: 61×454,
67×405 — unclassified, possibly raw/other file types).
**Entries are serialized packages, not textures.** Texture objects,
meshes, etc. live inside the package object graph.

### Texture creates (trace27_metal_cap6000.log, exact for those descs)

419 CreateTexture2D, of which 263 BC (= `astc_ph263` in phase 27):

| DXGI fmt | n | mips=1 | BC bytes | ASTC 6x6 | ASTC 4x4 | ASTC 8x8 |
|---|---|---|---|---|---|---|
| BC1_UNORM (71) | 152 | 21 | 57,146,552 | 51,294,624 | 114,293,104 | 28,580,032 |
| BC2_UNORM (74) | 5 | 4 | 362,352 | 164,528 | 362,352 | 90,624 |
| BC3_UNORM (77) | 106 | 85 | 12,149,200 | 5,490,064 | 12,149,200 | 3,038,112 |
| **BC total** | **263** | 110 | **69,658,104** | **56,949,216** | **126,804,656** | — |

No BC4/BC5/BC6H/BC7 and no sRGB BC variants in this scene; that does
not prove absence in world data (normals are expected BC5 there).
BC dims top: 256x256×35, 512x512×34, 128x128×28, 1024x1024×18,
64x64×17, 1024x256×11, 1024x512×11. BC1 mostly full mip chains
(131/152 mips>1); BC3 mostly mips=1 (85/106 — UI/font-atlas-like).
Non-BC creates are dominated by render targets (RGBA8 61 creates,
160,365,380 bytes at 1920x1080 etc.) — render scale, not ASTC block
size, is the big RAM lever; these are not converted.

ASTC scenarios on the trace BC set (exact arithmetic on the descs):

| scenario | bytes | vs BC |
|---|---|---|
| all BC → ASTC 6x6 (= current `metal_format.c` rule, no BC7 seen) | 56,949,216 | 0.8176 |
| BC1 → 6x6, BC2/BC3 → 4x4 (UI/normal proxy) | 63,806,176 | 0.9160 |
| BC1 → 8x8, BC2/BC3 → 4x4 | 41,091,584 | 0.5899 |
| all BC → ASTC 4x4 | 126,804,656 | 1.8204 |

BC2/BC3/BC5/BC7 → ASTC 4x4 is byte-neutral (16 B per 4x4 both ways,
mip tails included); the all-4x4 blow-up is BC1 (8 B/4x4) doubling.
BC1 → 6x6 saves only ~10% on BC1 bytes; BC1 → 8x8 halves them.
Block-size choice is therefore mostly a BC1 quality/size decision.

### Forge-scale size — ESTIMATE, not measured

Texture share of the 15.182 GB package bytes is **not provable yet**
(blocker below). Applying the trace ASTC/BC ratio to an assumed
texture share S of entry bytes, dead/reserved space reclaimed by
repacking (180.6 MB provable reclaim):

| scenario | S=30% | S=50% | S=70% |
|---|---|---|---|
| all 6x6 / current rule | 14.35 GB | 13.80 GB | 13.24 GB |
| BC1 6x6 + BC2/3 4x4 | 14.80 GB | 14.54 GB | 14.29 GB |
| BC1 8x8 + BC2/3 4x4 | 13.31 GB | 12.07 GB | 10.82 GB |

Plus shipped non-forge ~3.0 GB (audio .pck + video, before any
recompression; exe/dll/backup not shipped): **estimated installed
16.2–17.8 GB** for the 6x6/proxy scenarios — consistent with the
PLAN.md 16–18 GB estimate. Do not quote tighter until S is measured.

## 2. Blocker: textures inside packages

A true per-texture forge census (count, dims, format, mip layout,
texture byte share S) requires parsing the Scimitar serialized object
graph inside each package: which class is the texture class, where its
width/height/format/mip-count fields and BC payload sit, and whether
payloads are stored raw or compressed. None of that is established in
this repo, and guessing offsets would violate the never-guess rule.

Next reverse step (in order, each provable from logs):
1. Correlate in the harness: log forge reads (file, offset, size —
   kernel32 read census exists) against CreateTexture2D descs +
   initial-data pointer/hash (d3d11trace). Packages streamed just
   before a BC create, whose size fits the BC payload + header, are
   texture-package candidates with known dims/format/mips.
2. In those candidate packages, locate the known values (w, h, fmt
   enum, mip count, payload size) and the payload itself (hash the
   initial data, search the package bytes for it / its first block).
   That pins the texture object layout without guessing.
3. Validate the layout across ≥3 forges and every BC format seen,
   then extend the census tool to walk packages and report exact
   texture count/format/size and S. Only then convert.

## 3. Pipeline design

### Staging (works before the blocker falls)
- **Stage A — capture:** harness run logs every BC texture create
  (desc + initial BC bytes hash + bytes dumped to a capture dir).
  Transcode captured textures, build a hash-keyed sidecar. On device,
  the shim hashes BC initial data at create/update, substitutes the
  ASTC blob on hit, placeholder + log on miss (never upload BC to
  A13). Proves encoder quality, block-size choice and RAM on device
  with the scene set; forges stay byte-identical.
- **Stage B — extract:** once §2 layout is proven, offline extractor
  walks all 38 forges, emits a manifest per texture:
  `{forge, entry_id, object_index, w, h, mips, array, dxgi_fmt,
  class (color/normal/UI/HDR), bc_sha256, astc_format, astc_offset,
  astc_size}` and the ASTC sidecar archive.
- **Stage C — ship:** repack forges with BC payloads stripped/stubbed
  (reclaiming dead+reserved space too) + sidecar, **or** rewrite
  packages in place with ASTC payloads if the guest deserializer can
  be shimmed at the texture-object level. Sidecar+strip is preferred:
  guest package parsing is untouched, only the D3D11 shim substitutes
  data, and a manifest miss is loud, not corrupt. Keeping full forges
  **and** a sidecar is not shippable (duplicates texture bytes).

### Block-size policy (per texture class, from manifest, not DXGI fmt alone)
DXGI fmt cannot distinguish BC3-UI from BC3-color, so the final ASTC
format must come from the manifest; `ac4_metal_format_map` stays the
placeholder fallback (BC→6x6, BC7→4x4) for misses.
- Color diffuse (BC1, BC3-color): **ASTC 6x6** default. 8x8 is the
  size lever if install size must drop — decide from device
  screenshot A/B, not from numbers alone.
- Normals (BC5, expected in world), UI/font (BC3 mips=1), BC2, BC7:
  **ASTC 4x4** (byte-neutral vs source, best quality).
- BC4 (single channel): ASTC 6x6 with R-weighted encoding, or R8 if
  the shader only reads .r — decide per use found in census.
- BC6H (HDR, unseen so far): ASTC HDR profile format; verify A13 /
  Metal support on device before relying on it.
- sRGB: trace shows UNORM BC only; encode LDR linear, keep the Metal
  format UNORM to match guest sampling. If sRGB BC appears in world
  census, use ASTC sRGB formats for those.
- Alpha: BC1 punch-through and BC2/BC3 alpha must survive encoding
  (astcenc `-a` / alpha-weighted); normals: store XY in RG, B=0,
  A=255, weight RG only, shader reconstructs Z as with BC5.
- Mips: convert every mip level at full resolution (settings do mip
  bias / base-level skip at runtime via texture views). ASTC tail
  rounding is already in the scenario bytes above.

### Encoder
ARM `astcenc` offline (not installed on this host; PIL 10.2.0 is).
Pin encoder version + quality preset in the manifest for
reproducibility; decode BC → RGBA8 (BC6H → half float) → astcenc.
Per-class presets: color `-cl` thorough, normals/UI `-cl` exhaustive
for 4x4 (byte-neutral, spend time not bytes). Validate per class with
PSNR/SSIM vs BC-decoded source and device screenshots; a preset that
fails validation is reverted, not stacked on.

### Runtime integration points
- `metal_backend_apple.mm` currently creates ASTC-placeholder
  textures and does not upload BC bytes (APPLE_BUILD.md). Needs:
  manifest/sidecar lookup keyed by BC-data hash (Stage A) then by
  manifest id (Stage C), ASTC format override in create-texture ABI,
  `replaceRegion` upload with `bytesPerRow = ceil(w/bw)*16` per mip.
- Texture budget stays advisory until mip-bias settings land;
  resident estimate from trace creates: BC set 69.7 MB → ASTC
  56.9 MB (6x6) / 63.8 MB (proxy). Creates ≠ simultaneously resident.
- Conversion runs forge-by-forge with checkpoint manifest; check
  `~/workspace/storage-guard.sh` first (66.1 GB / 100 GB at design
  time; source 15.4 GB + output ~14 GB fits, do not keep two full
  converted copies).

## 4. What is NOT claimed
- No texture count/format/share for the full game (only the trace
  scene). No BC5/BC7/BC6H absence claim. No quality claim for 6x6 vs
  8x8. Installed size is an estimate range until S is measured.

## Phase 29 correlation run (2026-12-17) — logging landed, layout NOT proven

- `AC4_TRACE_TEXCORR=1` (off default): kernel32 logs every `.forge`
  ReadFile/ReadFileEx (seq/tid/file/off/req/bytes/buf/FNV-1a-64/head),
  d3d11trace logs every init-bearing CreateTexture2D (desc, sub0
  sysmem/pitch/slice, tight BC payload bytes+FNV+head) and any
  UpdateSubresource. Tools: `tools/texture_correlate.py` (candidate
  entries per BC create), `tools/texture_payload_search.py` (content
  search of payload head/FNV inside forge entries).
- Census facts: all 263 BC creates are usage=IMMUTABLE with initial
  data, pitch == tight row bytes, zero UpdateSubresource — initial
  data is the sole BC upload path. Reads are fixed streaming chunks
  (256 KiB/32 KiB), not package reads; exact buf containment
  sub0_sysmem in read buffer = 0/263 (deserialize copies).
- Content search: 98/263 BC heads are trivial defaults (generated);
  of 165 non-trivial, 105 head hits inside forge entries across
  5 forges (DataPC 95, extra_chr 71, patch 9, extra 9, WhiteRoom 6;
  39 multi-hit), at unaligned offsets inside large entries. Full
  tight-payload FNV at head offset does NOT match (mip-split or
  interleaved storage), so payload layout/fields are NOT proven and
  no ASTC sidecar stage A was built on a guess.
- Next reverse step: log per-subresource FNV (mip0 slice separately)
  and re-search; a mip0-exact hit pins mip layout, then locate
  w/h/fmt/mips fields before the payload across >=3 forges/formats.
  Also open: metal_forward_create drops texture initial data
  (NULL init) — needs mip-chain-capable ABI before real upload.

- Phase 30 update: per-subresource texcorr landed; mip0/mip1 exact-FNV
  search pins layout for multi-mip BC1 subset (extra_chr 128x128 mips8:
  mip1 == mip0+8192, entry ~11.2 KB, payload offset ~265-298 B) =
  header + contiguous descending mip chain. 8/123 mip0, 18/126 mip1
  confirmed; remainder unmatched (transform/compression or candidate
  overflow) — header fields still to reverse before sidecar stage A.
  Texture-init ABI now mip-chain capable (subs forwarded + uploaded
  per mip/slice; BC placeholders counted/skipped).

## Phase 31 track A (2026-12-17) — header fields proven (BC1), codec not decoded, no sidecar

Detail: `build/boot/phase31_texture/REPORT.md` (+ tools/results there).
Header after texture name (59 clean entries, 4 forges, all BC1):
byte 1, object id u64, u32s [0xa2b7e917, w, h, 1, 2, 1, 0/1, mips,
0,0,0, 3|1 x3, 0/1/2/10, 0/1/2/4, byte<<24, 0,0,0, 0x13137fe9,
1, 7, w, h, 1, mips, 2, 1, field6, 0,0,0, field11 x3], byte 0/1,
u32 tight chain bytes, then mip0. The chain-u32+head pattern pins
130/263 BC creates across 5 forges (BC1 100/152, BC3 28/106,
BC2 2/5); BC3/BC2 header fields remain unvalidated.
Payload: mips contiguous descending, mips <32 KiB byte-exact;
standalone stored size = header + chain + 4*sum(mip//32768)
(26 exact cases). Guest mip0 proven (7x 256², exact FNV) to be
stored bytes with 4 bytes deleted at a variable offset — a
chunked/compressed stream expanding 4 B per 32 KiB incompressible
chunk; 24 chain hits are truncated (real compression, ratio
0.25–0.998; zlib/deflate/bz2/lzma/brotli/lz4 whole-region all
fail, literal-first LZ-style, codec unidentified). 133/263 creates
have no chain-pattern hit (mostly BC3 mips=1; transformed heads
also absent in all 60 nontrivial head-absent cases).
**Stage A sidecar NOT built**: exact payload extraction is proven
for only 7/263 chains; building now would guess the codec.
Next: identify chunk codec from deletion-proven samples / guest
decompressor, then re-validate across formats and >=3 forges.

## Phase 34 update — stage B census measured, normals are BC1

Stage B enumeration (all 38 forges, `tools/astc_enumerate.py`,
report `build/boot/phase34_sidecar.md`) replaces the §1 forge-scale
estimate with measured numbers: 18,415 unique texture chains /
3,772,012,073 B, of which unique BC (enum2/3/4/5) 10,279 /
3,278,144,192 B (21.6% of forge entry bytes; location chain bytes
11,756,209,851 = 50.1% of decoded bytes, ~2.84x duplication).
ASTC proxy policy (BC1-class -> 6x6, BC2/BC3 -> 4x4) unique total
3,008,477,872 B. Trace BC creates now matched 263/263 by sub-FNV.
**Block-policy correction:** normals are BC1 (1,113 unique /
796,516,240 B), not BC5 — no BC5 exists in the enumeration — so
"normals -> 4x4" above would double normal bytes
(1,593,416,896 vs 6x6 713,644,768 B). Decided phase34: BC1 normals
-> ASTC 6x6, 5x5 fallback (+312,025,024 B) if device A/B fails.
Enum0/7/8/9 raw textures (8,136 unique / 493,867,881 B) still need
their own policy; stage C strip/repack decision unchanged.

## Phase 35 update — encoder blocker, enum3 alpha, raw policy

`astcenc` and every alternative encoder remain absent (checked
phase35; no apt package on host) — transcode/PSNR blocked on
installing ARM astc-encoder (small, needs go-ahead). Enum3 proven
BC1-with-1-bit-alpha (28.25% transparent px sampled) vs enum2
opaque (0/10.1M blocks): encode enum3 alpha-preserving. Raw
enum0/7/8/9 decided keep-raw (493,867,881 B unique; data
textures). Sidecar lookup + format-override ABI implemented
env-gated default-off, host-tested, not yet linked/hooked.
Detail: `build/boot/phase35_astc.md`.
