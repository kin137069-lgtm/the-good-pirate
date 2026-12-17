# TGP Bink native replacement design (phase 36 track C)

Local only. Nothing published/pushed/uploaded/deleted. PLAN.md/README.md
untouched. Storage guard: workspace 68.87 GB / 100 GB at phase-36 start.
No transcoding of heavy files and no downloads were done for this doc;
the only media tool run was `ffprobe` header/stream metadata on two
files. Companion: `AUDIO_DESIGN.md` (Wwise/XAudio2 sink, phases 31-35),
`build/boot/phase36_bink.md` (KB2 header A/B proof).

Evidence base: direct header parse of every `.bk2`/`.bik` under
`game/` (this phase, script output reproduced in section 1);
`src/runtime/bootshims.c` Bink shims + `imports.c` imp_81..97;
boot logs through phase 35 (`trace35b_guard_cap6000.log`,
`trace35_run1_enterspace_cap20000.log`, all `trace3*.log` Bink lines);
host `ffmpeg/ffprobe 8.1.2` decoder census. Unknowns are labelled
unproven; nothing below is sized from a guessed call.

## 1. Video census (parsed, exact)

35 files, 625,956,240 B total, all under
`game/The Good Pirate/videos/` (no other `.bk2`/`.bik`
anywhere in `game/`). 11 `.bk2` (KB2g, Bink 2) = 594,907,148 B;
24 `.bik` (BIKi, Bink 1) = 31,049,092 B.

Header layout proven on all 35 (shared BIKi/KB2 offsets, u32 LE):
`+0 sig, +4 file_size-8 (exact match 35/35), +8 frames, +12 largest
frame bytes, +16 internal_frames (= frames 35/35), +20 width,
+24 height, +28 fps_num, +32 fps_den, +36 flags (16 for every KB2g,
0 for every BIKi), +40 audio_tracks`, then three parallel u32 arrays
of `audio_tracks` entries each: max audio packet bytes, then
`rate | track_flags<<16`, then track id; then the frame-offset table.
Every audio track in every file is 48,000 Hz. Track flags are only
`0x5000` (max packet 72,960 B) or `0x7000` (max packet 145,920 B,
exactly double); ffprobe on attract2 confirms `0x7000` = stereo and
`0x5000` = mono (`binkaudio_dct`, fltp), so the flag/max-size pairing
is channel count, proven on that file and consistent across all 35.

English set (what an English-only install ships): 16 files,
624,086,556 B — everything except 19 of the 20 regional
`warning_disclaimer.bik` copies (20 total, 1,969,760 B; only `en/`
is ever opened in logs). The non-English saving is therefore tiny
(~1.87 MB); the video budget is the 11 `.bk2` files.

| file | bytes | sig | dims | frames | fps | dur s | Mb/s | tracks (ids) |
|---|---|---|---|---|---|---|---|---|
| attract2.bk2 | 95,994,004 | KB2g | 1280x720 | 2585 | 24/1 | 107.71 | 7.13 | 11 (0,1,4,5,6,7,2,3,8,9,10) |
| SQ02_M000_FlyBy_Havana.bk2 | 75,924,164 | KB2g | 1920x1080 | 1069 | 30/1 | 35.63 | 17.05 | 2 (0,3) |
| SQ13_M010_SC020.bk2 | 78,962,116 | KB2g | 1280x720 | 2570 | 30/1 | 85.67 | 7.37 | 11 (10,9,8,7,6,5,2,1,0,4,3) |
| secretfiles/01_Caribbean_devils_revenge.bk2 | 31,923,612 | KB2g | 1280x720 | 1135 | 30000/1001 | 37.87 | 6.74 | 9 (0,1,4,5,6,7,8,9,10) |
| secretfiles/02_GoldenAge_of_Piracy_Primer.bk2 | 44,926,616 | KB2g | 1280x720 | 1746 | 30000/1001 | 58.26 | 6.17 | 9 (same) |
| secretfiles/03_Abstergo_17PostMortem.bk2 | 64,156,840 | KB2g | 1280x720 | 2770 | 30/1 | 92.33 | 5.56 | 9 (same) |
| secretfiles/05_Altair_Ibn_LaAhad.bk2 | 42,095,940 | KB2g | 1280x720 | 1799 | 30000/1001 | 60.03 | 5.61 | 9 (same) |
| secretfiles/06_EzioAuditore_daFirenze.bk2 | 43,425,276 | KB2g | 1280x720 | 1761 | 30000/1001 | 58.76 | 5.91 | 9 (same) |
| secretfiles/07_Aveline_deGranpre.bk2 | 44,094,568 | KB2g | 1280x720 | 1731 | 30000/1001 | 57.76 | 6.11 | 9 (same) |
| secretfiles/08_Connor_Kenway.bk2 | 39,446,452 | KB2g | 1280x720 | 1797 | 30000/1001 | 59.96 | 5.26 | 9 (same) |
| secretfiles/23_divine_science_video.bk2 | 33,957,560 | KB2g | 1280x720 | 1439 | 30/1 | 47.97 | 5.66 | 1 (0, mono) |
| TWIMTBP.bik | 9,694,404 | BIKi | 1280x720 | 175 | 25/1 | 7.00 | 11.08 | 1 (0, stereo) |
| abstergo_logo.bik | 4,071,260 | BIKi | 1280x720 | 90 | 30/1 | 3.00 | 10.86 | 2 (0,3 stereo) |
| ac4bf_logo.bik | 7,661,264 | BIKi | 1280x720 | 150 | 30/1 | 5.00 | 12.26 | 2 (0,3 stereo) |
| sp_loadexec.bik | 7,652,404 | BIKi | 1280x720 | 150 | 30/1 | 5.00 | 12.24 | 2 (0,3 stereo) |
| en/warning_disclaimer.bik (+19 regional) | 100,076 | BIKi | 1280x720 | 1 | 15/1 | 0.07 | — | 0 |

Track-shape reading (data, not semantics): the 9/11-track files carry
one stereo track (id 0; attract2/SQ13 also id 3 stereo) plus mono
tracks — the classic multi-language layout (one music/effects stereo
pair + per-language mono dialogue), but the guest's selection is proven to be ids 0,1,2,3 (section 2), but
which of those carries English dialogue vs music/effects is
**unproven** until a track is listened to or decoded and inspected. Do not strip tracks on the layout guess:
English-only cleanup of audio tracks waits for that proof, exactly
like the ASTC raw policy waited for its census. Total English-set
duration is ~11.5 min of video; at HEVC quality matching the source
bitrates the transcode is a size wash, so the win is decodeability on
iOS, not bytes. Any downscale (e.g. SQ02 1080p -> 720p) is a quality
decision for Hamza, not assumed here.

Decoder availability on this host (proven): `ffmpeg 8.1.2` decodes
Bink 1 video (`binkvideo`, yuv420p tv-range on TWIMTBP) and Bink
audio (`binkaudio_dct`/`binkaudio_rdft`), and encodes HEVC
(libx265), H.264 (libx264) and AAC. It does **not** decode Bink 2
video: ffprobe reports attract2's video stream as `codec_name=unknown,
codec_tag_string=KB2g` (dims/fps/duration still parsed). So the
`.bik` set (31 MB, logos/disclaimer) is transcodable today, the
`.bk2` set (595 MB, attract/SQ/secretfiles — i.e. almost all of it)
is blocked on a Bink 2 video decoder source. That is a decision, not
an engineering detail: RAD Bink tools/SDK (licence, Windows), another
decoder implementation, or shipping the frame-counter fallback
(section 6) for `.bk2` while `.bik` gets real pixels. Audio for
`.bk2` is not blocked: `binkaudio_dct` decodes, so an audio-only
transcode of attract/SQ/secretfiles is possible even before video.

## 2. Guest Bink API surface (imports + observed calls)

Imports: 17 `bink2w32.dll` functions wired, `imports.c` imp_81..97
(IAT 0x01e3a5b8..0x01e3a5f8, stdcall decorated). No other Bink entry
points exist in the import table; anything not listed is never
called by construction.

Observed through title/attract (guard cap-6000 + injection
cap-20000 logs; counts vary with run length, shapes do not):

| call | observed | args / notes |
|---|---|---|
| BinkSetMemory | x1, before first open | alloc=0x84f100 free=0x76d8d0 (guest fns; shim ignores) |
| BinkSetSoundSystem | x1 | fn=0x1e3a5bc = the BinkOpenXAudio2 import thunk itself, param=0x100085b0 = the second, mastering-only XAudio2 engine. The phase-31 presumption is now proven: that engine is Bink's |
| BinkSetSoundTrack | before every BinkOpen | a=4, b=guest ptr; array contents proven phase 36 (gate dump): `tracks[4]=0,1,2,3` before every open, including 0/1/2-track files. Guest always selects track ids 0-3; what each id carries (language/music/effects) is still unproven |
| BinkOpen | disclaimer, TWIMTBP, abstergo, ac4bf, then attract2 re-triggered | flags 0x300400 (disclaimer) / 0x304400 (all others); path `videos\...` relative. Return = 256 B guest struct, shim fills Width/Height/Frames/FrameNum=1/LastFrameNum=0/FrameRate/FrameRateDiv at +0..+24, rest zero |
| BinkGetFrameBuffersInfo | x1 per open, right after open | info=stack ptr; shim zeroes 64 B. Guest then registers the same ptr |
| BinkRegisterFrameBuffers | x1 per open | h, info (same ptr). What the guest allocated from the zeroed info is unproven; boot works today, so the zeroed shape is load-bearing until pixels land |
| BinkGoto | x1 per open | frame=1 flags=0 |
| BinkWait / BinkShouldSkip / BinkDoFrame | per presented frame, equal counts (e.g. x1616 cap-20000 injection) | shim returns 0/0/0 (frame ready, don't skip) |
| BinkNextFrame | per frame, ~7 fewer than Wait | shim advances FrameNum, past-end = Frames+1 is the guest's end test (proven phase 10: capping at Frames hung the disclaimer) |
| BinkSetVolume | 4 per frame (x6496 vs DoFrame x1616) | a=handle b=0,1,2,3 c=0x8000 in first-4 log. b is a 0..3 index even for the 0-track disclaimer, so it is not an audio-track index; speaker/channel index is the consistent reading, unproven |
| BinkPause | at close / transitions | pause=1 only, observed |
| BinkClose | x1 per open | frame counter at close logged: logos close at full frames (175/175, 90/90, 150/150), disclaimer 2/1, attract2 1/1 (the KB2 bug, section 3) |
| BinkOpenXAudio2 (direct) | x0 | only passed as fn ptr to SetSoundSystem |
| BinkSetSpeakerVolumes | x0 | imported, never called |
| BinkSetIO | x0 | imported, never called; file IO is the guest's own CreateFile path (attract2.bk2 open/close seen in file log, bytes_read=0 — the shim reads the header via bundle path, guest reads nothing) |

Not yet exercised (no log evidence, do not design from imagination):
SQ02/SQ13/secretfiles/sp_loadexec opens (in-game), pause=0 resume,
Goto to a non-1 frame, looping flags, skip-input during attract
(injection suppresses attract instead). The replacement must keep
the observed semantics and count/log the unobserved ones when they
first fire, same census pattern as audio phase 31.

## 3. The attract2 KB2 bug (fixed behind gate, phase 36)

Shim accepted only `BIK*` signatures; KB2g fell through to defaults
(1280x720, frames=1, fps 30/1), so attract2 closed at frame 1/1 on
its first NextFrame and the title re-triggered it every ~450
Presents (6 opens by cap 6000, first at Present 3493). Phase 31
proved the header and logged it census-only; phase 36 honours it
under `AC4_BINK_KB2=1` (default OFF = exact prior guest values and
log lines), with a sanity gate on every field. A/B proof:
`build/boot/phase36_bink.md`. The gate stays OFF by default until
the parent/Hamza decide the guard census may change; the native
player (section 4) needs the real frame count regardless, so the
fix is a prerequisite, not an alternative.

## 4. Native replacement design

**Pre-transcode offline, play natively, keep the shim semantics.**
Writing a Bink 1+2 decoder is rejected (same reasoning as Wwise in
AUDIO_DESIGN.md). The guest keeps calling the same 17 imports; the
shim becomes a thin state machine over a platform player.

### 4.1 Transcode pipeline (data-conversion step, not runtime)

- Input: the 16-file English set. Output per file: one `.mp4`
  (video + selected audio) beside the data, named by source stem,
  plus a manifest (source name, dims, frames, fps rational, duration,
  selected track ids, output bytes, sha) so runtime lookup is a table,
  not a probe. Runtime never parses Bink headers for playback (the
  header parse stays only as the fallback census, section 6).
- Video: HEVC Main, source dims/fps preserved exactly (24/1,
  30000/1001 and 25/1 rationals kept, no resample to 30), tv-range
  yuv420p as decoded, keyframe interval <= 2 s for Goto/seek,
  bitrate at or above source Mb/s (table above) — quality first,
  size is already spent. H.264 High is the fallback encode if a
  target device/CI proves HEVC decode unavailable; A13 (iPhone 11
  Pro) hardware-decodes both, so HEVC is the default and H.264 is
  only a contingency, decided by a device test, not assumed.
  The 1-frame disclaimer transcodes as a 1-frame video or a still;
  guest holds it on a timer (observed: FrameNum passes end long
  before close), so duration must not drive its dismissal.
- Audio: AAC-LC 48 kHz from the selected Bink tracks. Track
  selection is blocked on proof (section 1/2): ship all tracks as
  separate AAC streams in the mp4 only if selection stays unproven
  (size cost is small next to video), or the proven English mix
  once SetSoundTrack contents / listening identify it. Stereo id 0
  (+ id 3 where present) and mono dialogue must be mixed or mapped
  exactly as the guest's selection dictates — unproven today, so
  the manifest records per-track streams and the player selects.
- Blocker: `.bk2` video decode (section 1). `.bik` pipeline can be
  proven end-to-end first (disclaimer is the cheap sample: 1 frame,
  100 KB; then TWIMTBP). No heavy transcode runs without Hamza's
  go-ahead and a storage check (595 MB source, similar-size output).

### 4.2 Player interface (portable ABI, mirrors audio_backend.h)

New `src/runtime/bink_backend.h` (design only this phase; the dead
phase-5 stubs `ac4_bink_open/next_frame/close` in runtime.h/.c are
the placeholder this replaces — grep-proven zero callers, remove
when the backend lands, same as phase-35 audio stub removal):

- `open(path, flags) -> handle + {w,h,frames,fps_num,fps_den}` from
  the manifest; unknown path = loud log + fallback handle (section 6),
  never a guest-visible failure the original would not produce
  (`videos/ubi_logo.bik` is probed absent at boot and boot proceeds;
  BinkOpen failure handling for a missing file is observed-tolerant).
- `wait(handle) -> ready?`, `should_skip(handle)`, `do_frame`,
  `next_frame`, `goto_frame(n)`, `pause(bool)`, `close` — 1:1 with
  the shim calls so bootshims.c forwards and keeps counters.
- `set_volume(handle, index, value)`, `set_sound_track(ids[])`
  stored and applied to the player mix; `set_sound_system` /
  `open_xaudio2` become no-ops returning success (the second XAudio2
  engine then creates nothing; its census lines change and that
  change is A/B'd like every census change).
- Clock: the player clock is authoritative. `FrameNum` =
  1 + floor(player_time * fps) clamped to Frames+1 at end;
  `BinkWait` returns not-ready until the next frame's presentation
  time (today it always returns ready and pacing is Present-count;
  switching to clock pacing changes logo/attract timing and lands
  behind its own env gate + A/B, with the KB2 fix). `ShouldSkip`
  returns 1 only when the player is behind by more than one frame
  interval (decode stall), counted. Pause freezes the clock;
  Goto seeks (keyframe <= 2 s bounds the seek cost) and sets
  FrameNum from the seek target.
- Env gates, default OFF: `AC4_BINK_KB2=1` (header fix, landed
  phase 36), later `AC4_BINK_NATIVE=1` (player + clock pacing).
  Either off = exact prior behaviour, guard census unchanged.

### 4.3 iOS implementation (AVFoundation)

- `AVPlayer` + `AVPlayerItemVideoOutput` (CVPixelBuffer, BGRA or
  biplanar YUV) rather than `AVPlayerLayer`: the guest composites
  video inside its own D3D scene (frame-buffer registration proves
  it expects textures, not a system layer), so frames must land in
  a Metal texture the guest's draw can sample. `CVMetalTextureCache`
  wraps the pixel buffer zero-copy; the texture is handed to the
  Metal backend under a reserved guest-VA handle so the existing
  SRV/draw path binds it like any other texture. Which guest
  texture/SRV the movie draw samples is **unproven** (no pixels
  today): first pixel milestone is logging the draw that follows
  DoFrame during a logo and identifying its SRV, before wiring.
  Until then the player runs headless (clock + audio only) behind
  the gate — that alone fixes timing/audio honestly.
- Audio: player audio goes through the same AVAudioSession as the
  phase-34/35 sink (Playback category, 48 kHz); do not create a
  second session/engine. Bink volume index mapping (0..3, 0x8000)
  applied as player volume once semantics are proven; stored +
  counted until then.
- Lifecycle: open creates the item paused at frame 1 (guest Goto(1)
  is observed); first Wait/DoFrame starts playback; Close tears
  down item/output and releases the texture-cache entry; app
  background/interruption pauses the clock (FrameNum freezes, guest
  sees a long Wait, not a jump). One movie at a time is the observed
  shape; the backend still keys handles independently.
- project.yml: AVFoundation already linked phase 35; no new
  framework expected. Not SDK/device proven until a Mac/CI build.

### 4.4 Host stub (Linux harness)

Recording backend, same pattern as audio/metal: manifest lookup,
virtual clock advanced by Wait/NextFrame calls at the file's fps
(or wall clock when a test asks), frame counters, no pixels, no
audio samples. It proves guest flow/timing/counts in A/B runs
exactly like the phase-36 KB2 gate does, and it is the fallback
when no transcoded file exists.

## 5. Subtitles and audio sync

- No subtitle sidecar files exist in `game/` (no .srt/.sub/
  *subtitle* anywhere; checked this phase) and no Bink import
  carries text. If cutscene subtitles exist they are guest-rendered
  from game data timed against FrameNum — which is precisely why
  FrameNum must stay frame-accurate against the player clock
  (section 4.2) and why the 1-frame KB2 bug would desync them.
  Transcode must preserve frame count and fps rational exactly;
  a duration-preserving but frame-dropping encode is a defect.
- A/V sync: single mp4, audio and video from the same transcode
  with identical start offset; player clock derives from the audio
  clock when audio is present (48 kHz AAC, no resample), video
  frames presented by PTS. Bink audio start padding (ffprobe
  `initial_padding=0` on attract2) is recorded in the manifest per
  file during transcode proof; any nonzero padding is trimmed in
  the encode, not compensated at runtime by guessing.
- Disclaimer (no audio, 1 frame): clock is synthetic; guest timer
  dismisses it. Player reports end immediately (FrameNum 2/1
  observed) and waits for Close.

## 6. Fallback (must always exist)

Missing transcode, unknown path, insane header, player failure, or
gate OFF all degrade to today's frame-counter shim: real dims/
frames/fps from the header when parseable (KB2 gate), FrameNum
advances on NextFrame, Wait ready, no pixels, no Bink audio, loud
log line naming the reason, counters incremented. The game must
never block on video: every failure path returns the same success
shapes the guest already tolerates (absent ubi_logo.bik proves
tolerance). This fallback is also the permanent host-harness mode.

## 7. Next steps (ordered, each gated)

1. Parent/Hamza: decide guard-census change for `AC4_BINK_KB2`
   default (phase-36 A/B is the evidence); decide Bink 2 decoder
   source for `.bk2` transcode (section 1 blocker).
2. Identify what track ids 0-3 carry (selection proven phase 36:
   always 0,1,2,3); only then strip/mix audio tracks.
3. `.bik` transcode proof on en disclaimer + TWIMTBP (small),
   manifest format, ffprobe verification of frames/fps/duration.
4. `bink_backend.h` + host recording backend + env-gated forwarding
   in bootshims.c, A/B cap-6000 census unchanged with gate OFF.
5. Identify the guest movie-draw SRV (log-only), then AVFoundation
   player + CVMetalTextureCache upload behind `AC4_BINK_NATIVE`.
6. Clock pacing A/B (Wait not-ready semantics) with KB2 fix on;
   device test = logos/attract audible + visible, subtitles in sync.
