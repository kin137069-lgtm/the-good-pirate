# phase116 1.15/115 - REAL whole-game build + save crash fix
Hamza 2026-12-26: "That is not the whole game" (1.14 building
finished/crashed ~17s ram57MB). Video frames: Building
pipelines 12% stuck 0-9s ram54MB, 22/36/73/85%, Building
whole game 61/72/88/90% ram57MB pipelines350, exit home
~17s before menu.
Logs exact: wholegame115 done textures=10279 build_ms=4339
(validation paging only, fake-fast), census ALL_THERE,
guest-entry, stderr last UPLAY_SAVE_GetSavegames115 count=2.
Crash proven from translated guest code: phase115
save_zero_overlapped zeroed 0x1c bytes; GetSavegames caller
fn0x525cf0 allocates <=16B overlapped at ebp-48, zeroing
destroyed `this` at ebp-24; guest deref this+56 = addr56
SIGBUS signal10. Same bug latent Remove/Write/Read sites.
Fix: save_zero_overlapped no-op exactly (guest never reads
overlapped; Has/GetResult ignore it; 1.13 stub never touched
it). Save API/list/name/Open/Read otherwise untouched.
Whole-game REAL (phase116): every 10279 ASTC texture really
built first launch before guest: MTLTexture created, every
mip/slice replaceRegion-uploaded from sidecar blob, full-byte
checksum, index line (fnv/dims/fmt/bytes/checksum) written,
kept in resident LRU cache (texture-budget cap) and adopted
by guest creates via sidecar fnv (desc astc_fnv appended);
evicted entries still really created+uploaded. Mip-drop
mirrors runtime Low so adopted geometry matches. Progress
honest per-item, resumable v116 progress+index, marker v116
only bad=0/all built. Shaders 14194 + pipelines recipes
built by prior stages, state grid after. Pressure clears
cache whole. Session v116=wgcache/wgmb/wgadopt/wgevict.
640x360/save/glitch guards/AC4LOG113/torn-blit/skip-hold/
hazard ring/OOB/IB cache/pad trim/autostart guarded.
Host: metal_backend_test PASS; sidecar entry API vs real
sidecar entries=10279 bytes=3008477872 bad=0; syntax OK.
Workspace 90.0GB/100GB. Private test only, not proven.
CI 51937209818 success head e244ad3. Link: one libc++
ostream<<ushort symbol real in CI imports added to local
tbd stub only. IPA 110527800 entries14206 msl14194 save2
game0 plist1.15/115 expanded signature14028/14028
increased-memory md5 c9185d94a64875451d310eb881a3e786.
Drive private replaced shared=false MD5 verified equal.
