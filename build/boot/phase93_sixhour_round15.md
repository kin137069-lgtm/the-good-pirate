# Phase93 — six-hour fix round 15 (audio/Wwise/Bink/save/Uplay/DLC, NO IPA)
Started 2026-12-22 ~00:08 UTC. No IPA before 03:25 UTC Dec 22;
no Drive/artifact download, device unproven. Storage
98.15GB/100GB. Base round14b 889f6f3. Guarded paths untouched:
sound submit/callback pacing, menu, control, all-shader build,
census base expected/missing logic. Derived data never public.

## Proven defects fixed
1. XAudio2 voice getters lied: GetVolume/GetFrequencyRatio
   hard-coded 1.0, GetChannelVolumes/GetOutputMatrix/
   GetVoiceDetails/GetFilterParameters zeroed (channel vols 0,
   matrix all-zero). Guest voice-info table (source/submix/
   mastering, gate-independent) now answers truthfully with
   XAudio2 defaults when unknown. SetChannelVolumes/
   SetOutputMatrix/SetFilterParameters/SetFrequencyRatio were
   never forwarded to the backend; now forwarded + counted.
2. Backend channel_volumes/matrix memset 0 (silence defaults);
   now 1/identity, applied in render mix (defaults = proven
   Wwise mix bit-identical, census x0). Unknown-voice
   SetVolume silently re-volumed the master mix; now only a
   known mastering voice does. Destroyed voice slots were
   never reusable (8 create/destroy cycles exhausted table);
   now reused with ring kept. CreateSubmixVoice nargs 6->7
   (real XAudio2.7 signature; stack corrupt if ever called).
3. FindFirstFile listing was not merged: root listed game
   only (save files invisible), save subdir shadowed whole
   game subdir. Now merged save+game snapshot, save-first
   case-insensitive dedup (resolve_read precedence), sizes/
   attrs from the entry's own directory. Wildcard directory
   component (dlc_*\*.forge) stays PATH_NOT_FOUND -- that is
   Win32 semantics too; counted (find_wild_dir_rejected) so a
   guest attempt is verdict-visible instead of silent.
4. DLC census hid dlc_* entirely (pkg=base_no_dlc even with
   dlc_1..10 installed). Census now reports pkg=base+dlc/
   base_no_dlc, dlc_dirs, dlc_forge, dlc_pck; base missing
   logic unchanged.
5. Bink audio was uncounted in verdict: header audio-track
   count (KB2 +40, proven) summed, SetVolume (c/32768,
   proven 0x8000 full) stored per movie + forwarded to backend
   movie volume, SetSoundTrack/SetSoundSystem/OpenXAudio2/
   SetSpeakerVolumes counted. iOS binkvid logs the bundled
   mp4 audio tracks (rate/channels or NO_AUDIO_TRACK) at open
   = decode proof. No movie PCM mixed yet (honest: counters
   prove guest wiring, not audible output).
6. Uplay achievements/save metadata persisted nothing.
   EarnAchievement/SAVE_Write/SetName/Remove append fsynced
   metadata lines to save_root/uplay_offline.txt (kernel32
   save helper, traversal rejected, bundle untouched), read
   back at Startup (uplay_loaded = cross-launch proof).
   Guest-visible GetAchievements/GetSavegames stay empty-list:
   SAVE_Write buffer/achievement struct formats still
   unobserved (phase41/47, Write never called in traces) --
   first real Write now captures arg dwords to name its own
   layout. All Uplay save/ach/IsOwned calls counted.

## Counters (verdict audio15=, 42 fields, cumulative)
pck opens/fails/readMB, bnk opens/readMB (banks live inside
.pck; loose .bnk = 0 expected), dlc opens/fails/readMB,
sound opens/fails, find calls/save/game entries/wildrej/
dedup, bink audio tracks/setvol/soundtrack/soundsystem/
openxaudio2/speaker/volmilli, uplay save open/close/read/
write/setname/remove/getsavegames, ach get/earn, isowned,
persisted/loaded, au voices created/destroyed/reused,
channelvol/matrix/stored-not-applied, live src/mastering.

## Host tests
audio_backend_test PASS (round15: defaults, channel-vol +
matrix swap applied, getters, mastering-only master volume,
destroyed-slot reuse); kernel32_test 673/0 (AC4_INI_PERSIST=1),
583/0 (=0) incl merged find/dedup shadow, dlc_* dir,
dlc_1\*.forge, wildcard-dir rejection, pck/dlc census,
save append/read/traversal; metal_backend_test PASS;
input_state_test PASS; astc_sidecar_test PASS;
dxbc2msl_test.py PASS; pix45_raster --self-test PASS.
bootshims/kernel32/audio_backend -Wall -Wextra: only
pre-existing bootshims logical-op warning. iOS files
(AC4Perf/AC4Game/ac4_bink_video) hand-checked, audio15
format/args hand-counted 42/42; real SDK = CI proof.

## CI / commit
Round15 commit pushed; CI run checked once (batched, no
artifact download). Results reported to parent.

## Open list (numbered)
1. CI result round15 (compile proof, esp. iOS ObjC).
2. Device judges audio15: pck/bnk/dlc opens vs fails,
   find wildrej (guest DLC enumeration shape), binkau_trk +
   binkvid audio track lines (movie soundtrack present?),
   uplay persist/loaded across relaunch, au_voice reuse.
3. Final after 03:25 UTC only: version bump, phase93
   packaging from final CI objects, IPA, verify, Drive
   replace same file, numbered test matrix.
4. Still open unproven: Bink movie PCM mixing (needs track
   proof first), UPLAY_SAVE_Write buffer persistence (needs
   first observed Write), achievement guest struct, shadow-PS
   skip, DontCare semantics, sample_c_lz LOD, MipLODBias,
   ftoi saturation, GS/HS/DS, sample-mask application.
