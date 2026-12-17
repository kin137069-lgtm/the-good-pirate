# TGP audio census + native replacement design (phase 31 track C)

**Update (phase 34): sections 1-7 are the phase-31 census record; the
zero-submit cause was proven in phase 32 (callback never delivered),
callback delivery landed env-gated in phase 33
(`AC4_AUDIO_CALLBACK=1`, default OFF; cap-6000 submit=14068 x 8192 B,
peak 0.2124, wall-clock underrun), and section 8 below is the
implemented device-clock sink that replaces that pacing on Apple.
Where section 8 and sections 1-7 disagree, section 8 wins.**

Local only. Nothing published/pushed/uploaded/deleted. PLAN.md/README.md
untouched. Storage guard checked before work: workspace 62 GB / 100 GB.

Evidence base: `build/boot/trace30_inject2.log` (Present cap 9000,
phase-30 injection run), cross-checked against
`trace30_traced_cap6000.log` / `trace30_metal_texcorr_cap6000.log`
(identical audio lines) and every `build/boot/*.log` for the
all-time method universe; direct AKPK/BKHD/HIRC parsing of the
shipped `.pck` files; BIKi/KB2 header parsing of every shipped
video; `src/runtime/bootshims.c` audio/Bink shims, `imports.c`.
No new harness run: a parallel track rebuilt
`build/boot-fast20/boot_harness_fast` at 07:16 during this census,
and the existing traces already answer everything except the
source-voice WAVEFORMATEX contents, which the phase-31 census
decode (below) prints on the next guard run. No guessing: every
number below is from a log line or a parsed header, and unknowns
are labelled unproven.

## 1. What reaches the shim today (the whole census)

Audio COM (`[audio]` lines), identical in all three phase-30 runs,
18 lines total through Present 9000:

| call | count | notes |
|---|---|---|
| IMMDeviceEnumerator AddRef / RegisterEndpointNotificationCallback / Release | 1 each | callback object 0x315e0c90 stored nowhere; never fired |
| IXAudio2 created | 2 | 0x100077c0 (Wwise), 0x100085b0 (mastering-only) |
| IXAudio2::Initialize(0, -1) | 2 | |
| IXAudio2::CreateMasteringVoice | 2 | #1 channels=0 rate=48000; #2 channels=0 rate=0 |
| IXAudio2::GetDeviceDetails(0, …) | 2 | shim fills stereo 48 kHz, mask FL\|FR |
| IXAudio2::CreateSourceVoice | 1 | fmt ptr 0x60fffaf4 (stack), flags=0, maxFreqRatio=1.0; **format contents not logged until phase 31** |
| IXAudio2SourceVoice::SetVolume(1.0) / Start(0,0) | 1 each | |
| **SubmitSourceBuffer** | **0** | **in every log ever** (all-logs grep) |
| everything else (Stop/Flush/GetState/matrix/filter/effects/submix/…) | 0 | DestroyVoice/Release appear only in phase-10 teardown runs (10 logs) |

Boot order (trace30_inject2 line numbers): `Sound Wwise Window`
created (148), MMDeviceEnumerator (157-162), Wwise XAudio2 +
mastering + source voice + Start (163-181), second XAudio2 +
mastering (191-197), … `sounds_sfx.pck` opened (5896, during
disclaimer), `sounds_sfx_music.pck` opened (5910, during TWIMTBP).
`sounds_eng.pck` is **never opened** through Present 9000.
No `.bnk` file is ever opened by name — banks live inside the
`.pck` packages (below) and Wwise streams them through the
package handles. No audio file-open failures.

So: Wwise initialises, loads Init (phase 11 proven: no teardown,
all logos play), its render thread runs, one source voice is
started — and not one PCM buffer is ever submitted. The game is
silent not because a sink is missing but because nothing reaches
the sink yet. Why is **unproven**; candidates, in the order the
phase-31 census can kill them:

1. No sound event that produces output is posted before/at title
   (menu music may need a bank beyond Init that loads only on a
   later transition; only sfx+music packages are even opened).
2. Wwise's render loop is paced by `IXAudio2VoiceCallback::
   OnBufferEnd`, and if its first submission is gated on a
   callback/timer/event the shim never delivers, it parks forever.
   (CreateSourceVoice callback pointer was not logged; phase 31
   logs it.)
3. A Wwise-internal wait (streaming thread / bank-load completion)
   never completes for the music/sfx banks, so voices never start.

Do not build the sink until at least the callback pointer +
format are known and one of these is proven; a sink that consumes
nothing proves nothing.

## 2. Sound data inventory (parsed, exact)

`sounddata/PC_DX11/` (the only sounddata dir; guest path
`C:\TGP\sounddata\pc_dx11`):

| package | bytes | banks | streamed .wem | external .wem |
|---|---|---|---|---|
| sounds_sfx.pck | 1,324,394,297 | 721 | 13,660 (1,025.7 MB) | 15,276 (171.4 MB) |
| sounds_sfx_music.pck | 440,708,708 | 14 | 321 (439.5 MB) | 0 |
| sounds_eng.pck | 167,329,137 | 126 | 8,563 (124.9 MB) | 1,947 (24.6 MB) |
| main total | 1,932,432,142 | 861 | 22,544 | 17,223 |
| dlc_10/AC4_pc_dlc_cn_sfx.pck | 382,868,562 | 29 | 996 | 5,375 |
| dlc_10/AC4_pc_dlc_cn_eng.pck | 48,518,591 | 11 | 981 | 2,681 |

No loose `.bnk`/`.wem` anywhere in `game/`. AKPK v1 packages:
20-byte prefix + language/bank/streamed/external tables, entries
{id, block=2048, size, offset_blocks, lang_id} (external ids are
u64, 24-byte entries); section sizes sum exactly to the header
size in all 5 packages. Languages: `sfx` (id 0) everywhere,
`english(us)` (id 1) in the two `_eng` packages — English-only
cleanup already done, nothing to strip here.

Banks: BKHD version 88 in all 901 banks. HIRC object census
(exact-consumption validated, 0 bad banks), main packages:
sfx 85,275 objects (type4 event 33,632; type2 sound 26,089;
type3 action 10,897; type5 random/seq 5,246; type6 switch 837;
type7 actor-mixer 2,524; type8 bus 782; type14 attenuation
2,623; music types 10/11/12/13 = 98/98/14/12), music 5,019
(type11 music track 1,500; type10 segment 1,193; event 372;
bus 391), eng 52,348 (event 14,593; sound 17,909). DIDX embedded
media: sfx 8,254, eng 4,580, music 32. 198 sfx banks have no
HIRC (media-only), 316 no DIDX/DATA.
`Init.bnk`: id 0x50c63a23 = FNV-1("init"), 61,831 bytes, present
identically in sfx, music and dlc_cn_sfx packages; sections
BKHD/STMG(2306)/HIRC(59,349: 613 objects — bus 391, type18 101,
type20 95, state 19, type16 3, type19 4; **no events, no STID**)
/ENVS. Bank names: STID tables in other banks name 760 bank ids
union-wide (e.g. `BNK_SP_MU_Global_MUSIC_PCK_01`,
`BNK_MU_Tavern_Music`, `BNK_DLC_CN_SFX_M010_DLC_CN`); 522/721 sfx
banks named, Init itself unnamed. Event *names* are not in the
data (ids only) — another reason not to reimplement Wwise.

Media format: stride-200 sample per table, **every** sampled
streamed/external payload is RIFF/WAVE fmt tag `0xffff` =
Wwise Vorbis. Channels: sfx mostly mono (172/200) + stereo/4ch;
music stereo/4ch/6ch stems (66/84/1 of 200, 49 mono); eng all
mono. Rates 16–32 kHz (music mostly 32 kHz, eng 22.05/24 kHz,
external all 22.05 kHz mono). Wwise decodes all of this itself;
the sink only ever sees mixed PCM at the source-voice format.

## 3. Bink state

Imports: 17 `bink2w32.dll` functions wired (imports.c imp_81..97);
no other audio imports exist (WINMM = timeGetTime only; ole32
CoCreateInstance is the audio entry). Shim today: BIKi header
parsed for real dims/frames/fps, frame counter advances,
`BinkWait/BinkShouldSkip/BinkDoFrame` return 0, everything else
silent success — **no video decode, no audio decode, no pixels**.

Proven playback (cap 9000): warning_disclaimer 1f, TWIMTBP
175/175, abstergo 90/90, ac4bf 150/150, then attract2 opened
8 times, each closing at frame 1/1. `videos/ubi_logo.bik` probed
twice, absent, boot proceeds. The attract bug is proven:
`attract2.bk2` is KB2g (Bink 2), shim only accepts `BIK`, so it
gets 1-frame defaults and the title re-triggers attract every
~1,600 Presents. All 11 shipped `.bk2` share BIKi field offsets
(size-8, frames, largest, internal, w, h, fps_num, fps_den,
flags=16, audio_tracks): attract2 1280x720 2585f 24fps 11 tracks;
SQ02 Havana flyby 1920x1080 1069f 30fps 2 tracks; SQ13
1280x720 2570f 11 tracks; 8 secretfiles 1135–2770f, mostly
30000/1001 fps, 9 tracks (23_divine 1 track). `.bik` logos:
1–2 audio tracks, 48 kHz (track table at +44: max_size, rate
0xbb80, flags). 35 videos total (24 .bik incl. 20 regional
disclaimers — only `en` used — + 11 .bk2), 626 MB; English-only
set is far smaller.
Phase 31 logs the real KB2 header at open (census only) but
keeps 1-frame guest semantics: honouring 2585 frames changes
title timing and the cap-6000 guard census, so that fix needs
its own A/B. Likewise the Bink setup calls
(SetSoundSystem/OpenXAudio2/SetSoundTrack/SetVolume/
SetSpeakerVolumes/RegisterFrameBuffers/GetFrameBuffersInfo/
SetMemory/SetIO/Pause/Goto) were silent — no trace proves if/how
the game wires Bink audio or frame buffers; phase 31 counts
them and logs args on first 4 calls each. The second,
mastering-only XAudio2 engine is *presumed* Bink's (created
before any BinkOpen, no source voice because the real Bink code
that would create one is replaced by our shim) — unproven until
the OpenXAudio2 arg log lands.

## 4. Shim gaps (ranked)

1. **Zero submits, cause unproven** (section 1). Blocks everything.
2. Source-voice format + callback pointer unknown (phase-31 decode
   prints both next run).
3. No PCM sink, no buffer-end callbacks, GetState would lie
   (zeroed VOICE_STATE), volume/matrix/filter/effects are
   accept-and-forget, DestroyVoice frees nothing, endpoint
   notification callback dropped, `ac4_audio_init/submit` in
   runtime.c are dead stubs (-1/no-op).
4. Bink: no decode (video or audio), KB2 headers ignored,
   GetFrameBuffersInfo zeroes 64B (game may size buffers from
   it — unproven), frame pacing is Present-driven, not clock-
   driven (BinkWait always "ready").
5. `sounds_eng.pck` never opened yet — voice/dialogue path
   completely unexercised; DLC packages likewise.

## 5. Native replacement surface (design)

**Keep lifted Wwise; replace only the XAudio2 sink + Bink.**
Wwise already does events/banks/Vorbis/mixing/DSP/RTPC; the
census surface it needs from us is one source voice today and,
by vtable, at most the 28-method source voice + mastering +
engine. Reimplementing Wwise (861 banks, 48k+ events, hashed
names) is rejected.

Portable ABI: `src/runtime/audio_backend.h` (new, design only,
mirrors metal_backend.h: guest-VA handles, recording backend for
host harness, AVAudioEngine backend for Apple, env-gated
forwarding `AC4_AUDIO_BACKEND=1` so default guard census is
unchanged). Essentials:

- Per-source-voice SPSC ring; submit copies PCM out of guest
  memory (guest buffer lifetime ends at OnBufferEnd, and guest
  memory is not RT-safe to read).
- Render side: `AVAudioSourceNode` render block (Apple) / host
  clock thread (recording) pulls frames, applies volume +
  output matrix + biquad filter in the mix, posts buffer-end
  records. Never calls guest code, never blocks.
- Callback thread (non-RT, own Cpu/TEB) drains buffer-end queue
  and invokes guest `IXAudio2VoiceCallback` via the normal
  guest-call path (same pattern as EnumDevices callbacks).
  Callback timing derives from frames consumed — this is what
  paces Wwise's render loop, so a wall-timer fake would drift
  against real consumption and must not be used once real audio
  runs. (For the host recording backend, a virtual clock at the
  engine rate is the honest equivalent.)
- GetState from consumed-frame counters; SamplesPlayed is
  frames since Start. Flush/Stop/ExitLoop/Discontinuity and
  operation sets implemented as queue operations, counted.
- Mastering/engine: AVAudioSession category/playback, route
  changes + interruptions map to engine stop/start and (later)
  the stored IMMDevice notification callback; device details
  stay stereo 48 kHz until a real route proves otherwise
  (changing them changes Wwise's channel mask — A/B it).
- iOS shell: add AVFoundation/AudioToolbox to project.yml
  frameworks when the Apple backend lands (not done this phase;
  no build-file changes in a census track).

**Bink**: offline-transcode `.bik`/`.bk2` to HEVC+AAC in the
data-conversion step (PLAN already specifies iOS-native
audio/video; English-only set is 4 logos + attract + 2 SQ +
8 secretfiles, disclaimers collapse to `en`), play via
AVAssetReader/AVPlayerLayer, and drive the existing Bink shim
semantics (FrameNum/Wait/ShouldSkip/NextFrame/Goto/Pause) from
the player clock instead of Present count. Writing a Bink 1+2
video+audio decoder is rejected. The KB2 frame-count fix and
clock pacing land together with that, behind their own A/B,
because both change title/attract timing.

## 6. Phase-31 code changes (census only, non-breaking)

`src/runtime/bootshims.c` (+1 decl in `bootshims.h`):
per-method XAudio2/IMMDevice counters, per-function Bink
counters, `ac4_audio_census_dump()`; decoded stderr lines for
CreateMasteringVoice (channels/rate/flags/dev),
CreateSourceVoice (WAVEFORMATEX tag/ch/rate/bits/mask, flags,
maxFreqRatio, callback/sends/fx pointers), SubmitSourceBuffer
(XAUDIO2_BUFFER fields + running byte total), SetVolume (float);
Submit/GetState log-throttling (first 8 + powers of two) so a
future working render thread cannot flood; Bink setup-call
first-4 arg logging; KB2 real-header census line at BinkOpen
(guest values unchanged). Same returns, same stack cleanup,
same out-params everywhere. New `audio_backend.h` (interface,
no implementation, included by nothing yet) and this doc.
Not wired: census dump call site (present-cap census in
d3d11trace is another track's file — parent to wire
`ac4_audio_census_dump()` beside the D3D census dump).

## 7. Next steps

1. Next guard run automatically prints source format + callback
   pointer + Bink setup args; read them before any sink code.
2. Prove the zero-submit cause (section 1 candidates): if a
   callback pointer exists, test-deliver OnBufferEnd/
   processing-pass callbacks on a clock in a discovery run; if
   no event is posted at title, injection past title (menu
   confirm) is the unblock, not audio work.
3. Recording backend (`audio_backend.c`) + env-gated forwarding,
   A/B cap-6000 census unchanged with backend off, submit/consume
   counters with it on.
4. Apple AVAudioEngine backend + AVAudioSession + project.yml
   frameworks; device test = logo/title audio audible, no drift.
5. KB2 frame-count + Bink clock pacing A/B; then offline
   transcode pipeline for the English video set.

## 8. Phase 34: device-clock sink (implemented; wired phase 35)

**Phase-35 update: bootshims.c forwarding landed behind both
env gates (default OFF). Host A/B: guard OFF cap-6000 clean
exit 42 tex419, audio lines identical to phase 33 except one
heap pointer; sink ON cap-3000 exit 42, submit=3425 all ringed,
consumed=3425 quanta, buffer_ends=3425, underrun 83 quanta,
overflow/dropped/rejected 0, peak 0.1495, sink/callback
SamplesPlayed identical. Apple device-clock path is wired in
code (tick waits on sink clock) but still not SDK/device
proven. Full record: build/boot/phase35_audio.md. The
"wiring, next track" and proof-level text below is the
phase-34 record.**

State this builds on (proven, phases 32-33): `AC4_AUDIO_CALLBACK=1`
is env-gated default OFF in `bootshims.c`; with it on, Wwise's
`OnVoiceProcessingPassStart` submits 1024-frame / 8192 B float32
stereo 48 kHz buffers (source fmt tag 0xfffe ch2 rate48000 bits32
mask0x3, mastering 48000 Hz), cap-6000 submit=14068, nonzero=9770,
peak=0.2124. The callback thread ticks on a host wall-clock
deadline, so consumption underruns against host speed (1737
quanta cap-6000, queued sagging to 1-2). That pacer is a discovery
tool: on a device the sink must drive the clock, or PassStart
delivery drifts against real consumption.

### Shape

- `src/runtime/audio_backend.c` (portable core + recording
  backend, no thread): per-voice lock-free SPSC ring of
  interleaved float32 stereo at the sink rate (default 16384
  frames = 341 ms, 128 KiB/voice; guest queues at most 4x1024
  frames ahead, so overflow means the device stopped while
  submits continued). Submit copies/converts PCM out of guest
  memory (float32/int32/int16, mono duplicated, rate must equal
  sink rate - mismatch rejected and counted, no resampler),
  expands finite loops, rings only the first pass of an infinite
  loop (`loop_unsupported` counter; guest loop census x0).
  Overflow drops the tail and counts it: never blocks the guest
  thread, never overwrites unread PCM. A 64-entry descriptor
  queue per voice tracks buffer boundaries sink-side
  (`buffer_ends`, `voice_state`); guest OnBufferEnd/BuffersQueued
  authority stays in `bootshims.c` until wiring switches the tick
  source, and the two accountings must then agree within one
  quantum - a cross-check, not a second authority.
- Render pull (`ac4_audio_sink_render_planar/interleaved`):
  mixes started voices (per-voice volume, master volume, final
  clamp counted), underrun = silence + per-voice counters, and
  advances `frames_rendered` - the sink clock - including
  silence. It does not advance while stopped, so an interrupted
  or failed device freezes guest pacing instead of drifting.
  RT-safe: atomics only, no lock/alloc/log/guest call. Flush is
  consumer-side discard on the next pull (SPSC-safe); submit,
  flush and destroy for one voice must be serialized by the
  caller (proven Wwise shape: submits on the one callback
  thread). Channel volumes/matrix/filter/frequency-ratio/
  discontinuity/exit-loop are stored and counted
  (`stored_not_applied_calls`), not applied - census x0 for all.
- `src/ios/ac4_audio_sink.m` (Apple-guarded): AVAudioEngine +
  AVAudioSourceNode at 48 kHz float32 stereo standard
  (non-interleaved) format -> mainMixerNode. The render block
  only calls the portable planar pull. AVAudioSession Playback
  category, preferred 48 kHz, preferred IO buffer 512 frames;
  actual rate/duration logged after activation. Interruption
  began pauses the engine (clock freezes), ended+ShouldResume
  restarts; route-change and engine-configuration-change restart
  only if the engine stopped. Master volume is applied in the
  portable mix, not the mixer node, so host and Apple gain match.
  A load-time constructor registers platform start/stop hooks
  only - no session/engine exists until the env-gated sink
  starts. If the route runs at another rate (e.g. 44.1 kHz
  Bluetooth) the main mixer is expected to convert; that is
  design intent, not device-proven.
- Env gates, both default OFF: `AC4_AUDIO_CALLBACK=1` (existing
  callback delivery) and `AC4_AUDIO_SINK=1` (this backend;
  `AC4_AUDIO_CFG_FORCE_ENABLE` is the programmatic opt-in).
  Disabled = init reports disabled, submit/render inert, platform
  hook never called, no allocation.

### How pacing replacement works (wiring, next track)

`bootshims.c` is another track's file this phase; the exact
proposed diff is in `build/boot/phase34_audio.md`. In short:
init+start the sink at CreateMasteringVoice/CreateSourceVoice
when both env gates are on, copy each SubmitSourceBuffer's PCM
into the ring (guest HRESULT stays success whatever the sink
returns), forward Start/Stop/Flush/SetVolume, and replace the
callback thread's wall-deadline sleep with waiting for
`ac4_audio_sink_clock_frames()` to cross the next 1024-frame
boundary (poll; the render block must never signal). Bootstrap:
the engine renders silence first, the clock crosses the first
boundary, PassStart submits the initial 4 buffers, and from then
consumption and PassStart derive from the same counter - no
drift term exists. On the host recording backend there is no
device pull, so host wiring must pull one quantum per tick
itself (virtual-clock consumption) or leave the sink off; host
sink-on with nobody pulling parks guest audio by design.

### Proof level (honest)

Portable core: host unit test PASS (push/pull/wrap/underrun/
overflow/volume/clamp/conversion/flush/loop/play-region/
descriptor accounting + 200k-frame concurrent SPSC sequence
check), Mach-O arm64 object clean. Apple sink: syntax-checked
only against hand-written shim declarations in
`build/boot/phase34_audio/shim/` - NOT compiled against the
Apple SDK, NOT run on a device, no audio heard. `bootshims.c`
does not forward to the backend yet, so guest behaviour is
unchanged by construction; no boot run was done this phase.
Remaining: bootshims wiring A/B (guard OFF census unchanged,
ON submit/clock/underrun census), project.yml AVFoundation +
test-exclude lines (exact lines in the phase-34 report), first
Mac/CI build, Hamza device test (audible logo/title, route and
interruption behaviour, actual session rate/IO buffer).
