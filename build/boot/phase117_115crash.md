# phase117 1.16/116 - sidecar init + display-mode guard
Hamza 2026-12-26: 1.15 "Crashed", logs only, then "Yes"
go ahead run git/gh/build/package ac4-ios 1.16.
Logs exact: whole-game build did not run,
`wholegame116 textures UNAVAILABLE (no sidecar manifest)`
entries=0 because stats read before sidecar init; proven
host 0 -> 10279 after init. Save fix worked count=2,
backbuffer 640x360, then SIGBUS signal10 presents=0
ram154MB avail2193MB in guest display-mode table fn
0x9467a0 reading table+index*28 no bounds check.
Fixes (local, not redone): sidecar init before whole-game
build so real 10279 textures build; display-mode guard
mode117 valid chain untouched exact prior, invalid writes
640x360/60Hz and logs which piece bad; crash log fault
address+code; version 1.16/116.
Whole-game real build/640x360/story save/glitch guards/
AC4LOG113/torn-blit/skip-hold/hazard ring/OOB guard/IB
cache/pad trim/autostart/sound/menu/control/disclaimer/
all-14194 building guarded unchanged. No dead route revived.
Host: metal_backend_test PASS; package dry-run PASS
msl14194 entries14206 game0; self-test PASS.
Workspace 90.1GB/100GB. Private test only, not proven.
CI 51942415122 success head d922848. IPA 110529625 entries14206 msl14194 save2 game0 plist1.16/116 expanded signature14028/14028 increased-memory md5 fa7fe312fb870756cdcf38494ffcb71d. Drive private replaced shared=false MD5 verified equal.
