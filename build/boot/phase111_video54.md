# phase111 1.10/110 - Video_54 + 1.09 logs
Frames first (video 217s + audio 232s): building done
~35s, disclaimer normal ~50s, Animus login 90s
(fps30.5 ram602), magenta marks 110s (fps25.5 ram725),
black saving 130s (fps12.5 ram987), glyph wall over
scene 148-156s (fps2.5-3 ram1202-1219), UBISOFT
Presents clean 165s, grey staircase over ship scene
175-186s (fps1.5 ram1349 presents2826), Cape
Bonavista June 1715 frozen frame 187s-end (presents
2920 ram1337, noisy block top-right). No menu cards:
autostart worked, reached cutscene scene. Audio
present (mean -26.9dB max -3.9dB), sound OK.
Logs: presents3098 (guest kept running past frozen
video frame), err4 disc309 tout180, scene fps1.5-4
p95~423-491 ram_max1384, sound/control OK, swap
1152x648, bake 1036/1038, pipes335. Slow CBs 3-8.8s
GPU (110 passes/850 draws/3.1M idx/259MB attach).
Ring 96MB INEFFECTIVE, undone exactly to 48MB:
ring_full463516 vs 1.08 132007, ring_back335807,
ring_ovf122808, ram1384 vs 1205, disc309 vs 97.
Skip-hold entered only ~11x (hold97 rel11) vs
disc309: tiny 2-pass CBs gpu316-689ms overwrote
gpu_ms_last, defeating >500 gate. Fix: gate hold
entry on last big-frame CB (passes>=16, scene
97-127, menu ~12) gpu_ms_frame_last; v110 counters
holdin/framegpu/tinycb in session+census. Guard
sound/menu/control/disclaimer/all-14194/OOB/IB
cache/census/pad trim/skip-hold/autostart. Host
metal_backend_test PASS, package dry-run PASS
(14194 msl, 14204 entries, game0). Private test only.
