# Phase 985 local - swapchain handle once, NO IPA

- Attachment sink: swap identity re-read g561.swapchain_h per color slot/pass (~111 passes/worst CB); handle read once (swaph985) exact, identical swap415/swap910 counts and store eligibility, swap910/911 untouched, every pass kept. Counter swaph985 census part2p5 86/86. Judge nocopy>0, census present, err/disc same-or-better vs 1.24/1.25; zero/worse = undo exactly.
- No render pass removed/merged/skipped; phase229/368-984 guarded incl swap910/911; zero undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts; census audit exact every part, part2p5 86/86 (split before 91). Storage ~94.46GB/100GB. No IPA, nothing pushed, phone unproven. 1.25 test pending.
