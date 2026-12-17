# TGP ASTC sidecar stage A — index prototype + chunk-table formula (phase33 track B)

Status: design + offline index only. Nothing transcoded (no `astcenc`
on this host, checked), no runtime wiring, no game data modified,
PLAN.md/README.md untouched. Tool: `tools/astc_sidecar.py`.
Index: `build/data/astc_sidecar_index.json` (139,815 B).
Background: `ASTC_PIPELINE.md` (census, block policy, stages A/B/C);
phase32 proved LZO1X+Adler chunks and 162/263 BC creates byte-exact.

## 1. Chunk-table offset formula — PROVEN

For a stored forge package entry (bytes as in the .forge file):

```
dep  = u32le(entry[0:4])                 # dependency-section byte length
PAT  = 33aafb5799fa0410 01000000 800080  # 15 bytes: GUID + 01 00 00 00 80 00 80
entry[dep+4 : dep+19] == PAT             # first PAT occurrence
c    = u16le(entry[dep+23 : dep+25])     # 3rd u16 after PAT: (1, b, c)
chunk_table_off = dep + 44 + c
```

Decomposition: `(dep+4)` PAT, +15 PAT, +6 three u16s, +(c+4)
object-table bytes, +15 second PAT ending exactly at the table.
Equivalently `chunk_table_off = (offset of 2nd/last PAT) + 15`; PAT
occurs exactly twice in every validated entry (whole stored entry
searched, compressed bytes included). The table then is
`u16 chunk_count, chunk_count*(u16 decompressed, u16 compressed)`,
then per chunk `u32 Adler32(init=0)` of the compressed bytes followed
by the bytes (raw if compressed==decompressed, else LZO1X) — phase32.

Validation (formula vs brute-force size-equation+Adler search in
`build/boot/phase32_codec/forge_lzo_decode.py`, unique solution):

| set | result |
|---|---|
| 162 proven creates = 188 locations, 88 unique entries, 6 forges (extra_chr 53, extra 14, patch 14, WhiteRoom 4, DataPC 2, dlc_cn_patch 1), BC1 62 / BC2 5 / BC3 95 creates | 88/88 entries exact |
| unseen sample, seed 33, ≤120 entries/forge, 500 B–3 MB, 10 forges (adds TitleScreen, Intro, Kingston, Havana) | 900/900 exact, 0 no-table |

Reproduce: `python3 tools/astc_sidecar.py --check-formula`.

Notes / limits, no guessing:
- In the 162 validated creates `dep` is 4, 15 or 26 (= 4+11k,
  k = u16le[6] dependency count). General packages have larger dep
  sections (e.g. dep=131, WhiteRoom) where `dep != 4+11k`; the
  formula above still holds — do not add the 4+11k check.
- Semantics of `b` and `c` are not proven; `c` is used only as the
  measured object-table length term above. `b >= c`, `b == c` in
  62/88 validated entries.
- Where the table sits: in the stored entry prefix, before the
  compressed chunk stream. Validated `chunk_table_off` range 64–864.
  It is a package-level offset, independent of texture format/dims:
  one entry can hold many textures (UI packages) or one standalone
  texture (table at 64). The texture header + mip chain live inside
  the *decoded* logical stream (`dec_mip0_off` in the index, chain
  size u32 at `dec_mip0_off-4`, header fields before that); there is
  no fixed arithmetic relation between `chunk_table_off` and
  `dec_mip0_off`, and none is claimed.

## 2. Sidecar index (stage A prototype)

`tools/astc_sidecar.py` rebuilds the index deterministically from
phase31 `chain_results.json`, phase32 `bc23_results.json` +
`forge_scan{,2}_results.json`, and the phase30 texcorr log. For every
proven location it re-decodes the entry (formula table offset
cross-checked against brute search, every chunk Adler32 verified,
LZO1X/raw), then verifies: chain-size u32, every subresource FNV
against the texcorr log, header w/h/mips fields, and chain bytes
identical across duplicate forge copies. Any mismatch aborts.

Key: FNV-1a-64 over the tight mip-chain bytes concatenated in D3D
subresource order (slice major, mip minor), hex16. **Basis is this
project's 1469598103934665603 (0x14650fb0739d0383), not the standard
FNV basis** — it is the constant in d3d11trace texcorr and all
phase29–32 tools, so runtime lookup must use exactly it. Prime
1099511628211. `chain_sha256` is stored as a collision check.

Value per key: `{seq, name, forge, entry_off, entry_size,
dec_mip0_off, chunk_table_off, also_in[], fmt_dxgi, fmt_name,
fmt_enum_header, w, h, mips, array, chain_bytes, mip_bytes[],
sub_fnv[], chain_sha256, astc_block, astc_bytes, astc_mip_bytes[]}`.
Primary location is deterministic (patch > extra_chr > extra >
DataPC > WhiteRoom > dlc_cn_patch, then entry_off); other proven
copies stay in `also_in` (25 extra locations; 188 locations total,
88 unique entries). Two creates share a chain with another create
(seq153=248, seq170=179), so 162 creates = **160 unique chains**
(`also_seq` records the merge; no FNV collision — sha256 equal).

Header format enum (`u32[4]==u32[27]`): BC1=2, BC2=4, BC3=5 in
187/188 locations; one exception, seq1348 (BC1, enum 3), recorded
as-is in `fmt_enum_header`, not explained.

### Coverage and sizes (exact arithmetic on the trace descs)

| set | creates | BC bytes | ASTC proxy* | ASTC all-6x6 |
|---|---|---|---|---|
| proven | 162/263 (61.6%) | 40,933,312/69,658,104 (58.8%) | 37,822,512 (0.9240×BC) | 31,906,192 |
| proven, unique chains | 160 | 40,669,120 | 37,558,320 | — |
| unlocated | 101 | 28,724,792 | — | — |
| all BC creates | 263 | 69,658,104 | 63,806,176 | 56,949,216 |

Proven by format: BC1 62/152 creates, 30,147,888 B; BC2 5/5,
362,352 B; BC3 95/106, 10,423,072 B. Two array=6 cubemaps included
(seq634, seq1372; chain = 6 slices × mip chain, validated as such).

\* Block policy is the provisional proxy from ASTC_PIPELINE.md, not a
proven per-texture class: **BC1 → ASTC 6x6, BC2/BC3 → ASTC 4x4**
(byte-neutral vs BC2/BC3). ASTC bytes are exact size math:
`sum over slices/mips ceil(mw/bw)*ceil(mh/bh)*16`, `mw=max(w>>m,1)`.
Open policy risk: 11 proven BC1 chains have "NormalMap" in the name
(6,204,288 BC bytes) and currently get 6x6; ASTC_PIPELINE.md wants
normals at 4x4. Name is evidence, not a proven class field — decide
before transcoding, do not silently reclassify. BC3-color vs BC3-UI
likewise unresolved; all-6x6 total above bounds the alternative.

### Sample proof (astcenc absent → size math + BC decode sanity)

`astcenc`/`astcenc-sse2`/`-sse4.1`/`-avx2`: not found on this host
(also no toktx/basisu/compressonatorcli; PIL 10.2.0 present). The
tool therefore decodes one proven mip0 per format (BC1/BC2/BC3
decoder in the tool) and checks exact ASTC size math:

| seq | format/dims | chain BC → ASTC | mip0 decode sanity |
|---|---|---|---|
| 1136 GFX_Blood_Generic_01_Tile | BC1 128×128 mips8 | 10,936 → 10,512 B (6x6); mip0 8,192 → 7,744 | 16,384 px, mean RGBA 197.0/0.0/20.9/255.0, alpha 255..255, 624 distinct RGB |
| 163 UI_HUD_DotedLine_Map | BC2 32×16 mips1 | 512 → 512 B (4x4) | 512 px, white, alpha 0..255, 488 transparent |
| 135 UI_MENU_Pause_GaugeProgress_Map | BC3 64×64 mips1 | 4,096 → 4,096 B (4x4) | 4,096 px, mean 225.2/234.9/239.0/34.9, alpha 0..255, 6 distinct RGB |

If an encoder appears, the tool's sample path encodes these mip0s
and asserts payload == `astc_mip_bytes[0]` (unexercised here).
No quality (PSNR/SSIM/screenshot) claim is made.

## 3. Runtime substitution point — design only, NOT wired

Substitution belongs in `metal_forward_create`
(`src/runtime/d3d11trace.c`, device method 5 = CreateTexture2D),
where phase30 already gathers validated `Ac4TexSubInit subs[]`
(tight bytes + guest pitches) before calling
`ac4_metal_create_texture2d_subs`. Design:

1. If desc format is BC and `nsubs == array*mips`: hash the tight
   chain bytes in subresource order with the project FNV above.
   Guest `row_pitch` may exceed tight row bytes — hash row by row,
   never the padded span. (Trace creates had pitch == tight, phase29;
   do not assume it.)
2. Look up the hash in the sidecar manifest; on hit, verify
   fmt/w/h/mips/array against the manifest entry (mismatch = miss +
   log, never substitute). Substitute the ASTC blob: per mip/slice
   `bytesPerRow = ceil(mw/bw)*16`, upload via the existing per-sub
   `replaceRegion` path in `metal_backend_apple.mm`.
3. ABI gap to close when wiring: `Ac4Tex2DDesc.format` is DXGI and
   `ac4_metal_format_map` maps all BC1/2/3 → ASTC 6x6 today, so 4x4
   entries need an explicit ASTC format/block override in the
   create-texture ABI (new field or sidecar-aware create call).
   Placeholder-on-miss behaviour already exists (counted, skipped,
   BC never uploaded to A13) and stays the miss path.
4. `UpdateSubresource`: zero in the phase29 trace, so initial data
   is the proven upload path; a future BC update must hash+lookup
   the same way or log a miss — not silently upload BC.
5. Hash cost per create (chains up to ~2.8 MB in this set) is
   unmeasured; measure on device before adding any pointer cache.

Sidecar archive (stage A→B): keep this JSON as the prototype
manifest; ship format should be a binary manifest (hash → desc,
block, blob offset/size) + concatenated ASTC mip blobs in
slice-major order, encoder version/preset pinned per
ASTC_PIPELINE.md, converted forge-by-forge with checkpointing.
Keeping full forges **and** a sidecar duplicates texture bytes and
is not shippable (stage C strip/repack decision unchanged).

## 4. Gaps — what is NOT proven / not done

- **101 unlocated creates** (28,724,792 BC bytes): BC1 90
  (26,998,664 B), BC3 11 (1,726,128 B), BC2 0. Of these, 59 have no
  chain-pattern occurrence in the searched forges and 42 have hits
  that did not validate; cause per create is not established here
  (unscanned forges vs layout variants). No sidecar entry is guessed
  for them; runtime miss = placeholder + log.
- Texture-object enumeration inside decoded packages (stage B
  extractor walking all 38 forges) is still not proven: located
  textures were found by create correlation, not by walking the
  object graph. Formula + decoder remove the container blocker, not
  the object-graph one.
- No BC4/BC5/BC6H/BC7 or sRGB BC in this trace; absence in world
  data is not claimed. Block policy per class (normals/UI/color)
  unresolved as above. No transcode, no quality claim, no runtime
  wiring, no installed-size claim beyond the trace-set arithmetic.

## 5. Stage B enumeration + NormalMap decision (phase34)

Full report: `build/boot/phase34_sidecar.md`. Tool
`tools/astc_enumerate.py` enumerates texture objects directly from
all 38 forges (no runtime creates): 88,380/88,431 entries decoded
(769,445 chunks Adler-verified; 38 id-16 head packages + 13 zero-size
excluded), 54,273 strict texture locations / 11,756,209,851 chain
bytes, **18,415 unique chains / 3,772,012,073 B** by sha256.
Unique BC (enum2 BC1 + enum3 bc8 + enum4 BC2 + enum5 BC3):
10,279 chains / 3,278,144,192 B; ASTC proxy policy (enum2/3 -> 6x6,
enum4/5 -> 4x4) = 3,008,477,872 B exact size math. Stage A overlap
160/160; trace creates matched by sub-FNV **263/263**, closing the
101-unlocated gap for the trace set. Near-misses: 6 unknown-enum
utility textures (182,400 B), listed in the report, not guessed.
New proven variants: two-section packages (34 mega entries, chunk
table after first PAT, stream ends at second PAT), mips=0 = 1 level,
u16 byte2=1 class; enum7/8 = raw 1 B/px, enum9 = raw 2 B/px,
enum0 = raw 4 B/px, enum3 creates BC1 (x2 in trace). No BC5 anywhere.
Index is v2 (stage A entries byte-identical to
`astc_sidecar_index_stageA_v1.json` backup; stage B records in
`build/data/astc_stageb_enumeration.json`).

**NormalMap decision (supersedes the §2 open risk):** normals are
BC1, not BC5 — 1,113 unique enum2 / 796,516,240 B of 1,129 unique
normal-named / 799,811,824 B. ASTC 4x4 would double them
(1,593,416,896 B) vs 6x6 713,644,768 B, delta 879,772,128 B;
angular-error proxy (16-texture stratified sample, no astcenc)
6x6 ~1.92 deg mean vs 4x4 ~0.12 deg by construction, 5x5 ~1.74 deg
for +312,025,024 B. **Decided: BC1 normals -> ASTC 6x6**, BC2/BC3
normals (6 unique) -> 4x4 byte-neutral, raw normals stay raw;
5x5 is the fallback if device A/B shows artifacting. Data + proxy
limits: phase34 report §2, `tools/astc_normalmap.py`.

## 6. Phase35 — enum3 alpha proven, raw keep-raw, lookup implemented

Detail: `build/boot/phase35_astc.md`, tool `tools/astc_phase35.py`,
data `build/data/astc_phase35.json`. Encoder still absent (astcenc/
compressonator/toktx/basisu all checked, no apt package; exact
install = ARM astc-encoder release/source, needs go-ahead) — no
transcode or quality claim. BC decoder validated on synthetic
blocks (5/5 exact); ASTC size math reproduces phase34 totals.

**Enum3 = BC1 with 1-bit alpha; enum2 = opaque.** Sampled mip0
block census: enum3 100 chains / 7,237,632 blocks, 28.25%
transparent pixels, 97/100 chains with transparency; enum2 control
120 chains / 10,137,600 blocks, exactly 0 transparent. Transcode
enum3 alpha-preserving, enum2 opaque.

**Raw policy decided: keep enum0/7/8/9 raw** (8,136 unique /
493,867,881 B; data textures — Irr probes, masks, lightmaps, wave,
fonts, height, WorldAO). Sidecar ship math: ASTC proxy
3,008,477,872 + raw 493,867,881 = 3,502,345,753 B unique. Enum0
ASTC 4x4 revisit only if install size forces it, after device A/B
and runtime DXGI tie-in.

**Wiring half implemented:** `astc_sidecar.{h,c}` env-gated
(`AC4_ASTC_SIDECAR`, default off) binary-manifest v1 lookup with
project-FNV hash over padded-pitch subs, dim verification, exact
blob-size validation; `Ac4Tex2DDesc.astc_mtl_format_override`
closes the §3 ABI gap in both backends (Apple block-row upload
validation fixed). Host tests pass (`astc_sidecar_test`,
`metal_backend_test`). Not yet linked into build scripts/
project.yml and the `metal_forward_create` hook is a precise diff
in the phase35 report; 5x5 MTL format id unverified (returns 0).

## 7. Phase37 — transcode sample measured, manifest prototype validated

Detail: `build/boot/phase37_astc.md`, tool `tools/astc_phase37.py`,
data `build/data/astc_phase37.json`, prototype
`build/data/astc_phase37_sample_sidecar.bin` (13,075,792 B, sample
only; full set NOT transcoded). Encoder astcenc 5.7.1 (phase36b),
`-cl`/`-dl` linear (UNORM/LDR; `-cs`/`-ds` subset within 0.02 dB).

22 stratified chains (core 14 at 4x4/5x5/6x6 thorough + policy
medium; extra large/small/cubemap strata at policy block; full mip
chains at policy block for the prototype). Core mip0 RGB PSNR vs
BC decode: enum2 56.20/37.11/**33.64** (4x4/5x5/6x6), enum3
58.35/37.96/**34.45** (alpha 56.45 dB at 6x6, zero alpha-class
flips — punch-through survives default options; `-a` variants were
PSNR-identical), enum4 **49.41**/42.30/39.83, enum5
**38.87**/31.91/29.39. BC1 4x4 near-lossless vs BC source is the
shared 4x4 grid at double bitrate, not a free lunch. Normal angular
mean: 4x4 0.082 deg, 5x5 1.259 deg, 6x6 1.658 deg (2.65% >5 deg).
Medium costs ~0.2 dB vs thorough at ~2.8x less CPU.

Size exact: every payload matched ASTC size math; proxy
3,008,477,872 B reproduced, sidecar file 3,008,806,832 B
(header/entries 328,960, alignment padding 0), ship total with
keep-raw 3,502,674,713 B. Normals 5x5 fallback +311,949,216 B
(MTL 5x5 id still unverified). Timing (child CPU time; VM load
invalidates wall rates): full BC set 5.871 Gpx, thorough ~8.5-8.7
core-h (core-only-rate upper bound ~12), medium ~2.8-3.1 core-h;
ideal 8-core wall ~1.1 h thorough / ~0.35 h medium. Spawn+PNG
overhead ~400 core-s and numpy BC decode ~3,326 core-s are the
pipeline items to fix (in-process encoder, faster decoder).

Prototype is byte-for-byte the v1 manifest format above (22
entries, sorted fnv, 16 B-aligned tight blobs slice-major);
provenance (name/enum/sha256/encoder settings/PSNR) is in the JSON
keyed by fnv. Validated by parse-back plus the real
`astc_sidecar.c` lookup: 22/22 hits, correct MTL formats,
dim-mismatch misses. Dry-run hook rule unchanged.
