# phase107 1.06/106 — 1.05 logs only, no new video
Logs: sound/control OK, swap1152x648, census/recipes
1319, scene fps1.5-5 p50~350-432ms ram1770-2003/2048
disc806 tout372 err74. Top-key quarantine qkeys8
qskip114628, err_new only reached 0 after err74 (1.04
err15): did not fix FPS, UNDONE exactly (same-key old
rule only, circular op ring kept). disc_new~19/10s of
~25 presents: one skip frame per discard left most
encoded frames discarded. Fix: skip budget proportional
to gpu_ms_last (2..20 frames) after discard evidence,
v106 skipbud/skipset counters. Menu never triggers
(no discard, gpu low). Guard sound/menu/control/
disclaimer/all-14194/OOB/IB cache/census. Private test.
