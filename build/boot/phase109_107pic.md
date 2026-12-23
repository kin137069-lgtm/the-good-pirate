# phase109 1.08/108 - 1.07 pic + logs, why not past cutscene
Pic first: grey staircase over UBISOFT Presents ram1371
fps3 presents2150. Pad trim worked (ram2059->1371,
padsaved483MB) kept, not undone. Logs: sound/control OK,
all 14194 built, census ALL_THERE, swap1152x648, menu
fps14-29 gpu_ms_max34. Scene collapse presents~2035:
fps1.5-3.5 p95 474ms ram1319-1371 err5 disc588 tout102
skip_pipe55, slow CB 110-128 passes 660-853 draws
2.9M indices attach260-342MB binds11k gpu2-5s, even
2-pass/0-draw CB gpu2-9s (queue behind fault recovery).
disc_new24/10s vs ~25 presents/10s: almost every encoded
scene frame discarded at 200ms commit bound; one skip per
discard (1.04) cannot drain a 3s GPU, present blit shows
torn/stale swapchain = grey staircase, cutscene crawls.
Fix: discard evidence + gpu>500 enters skip-hold until a
CB slot frees (inflight<2), cap90 presents, guest logic/
sound/control advance, present blits last completed frame;
200-500ms keeps 1.04 shape, menu never triggers.
v108=hold/rel counters prove it. Guard sound/menu/control/
disclaimer/all-14194/OOB/IB cache/census/pad trim.
Private test only, device unproven until Hamza test.
Test-fast autostart (Hamza): confirm pulse (A+Space+Return,
proven title/menu/start route) every 4s from guest+6s, max
14/62s, direct to game cutscene scene not video; any manual
input cancels, normal menu fallback exact prior.
