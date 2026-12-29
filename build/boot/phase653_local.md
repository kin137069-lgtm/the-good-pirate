# Phase 653 local - HARDER census part2i split, NO IPA

- census part2i reached 146 format args approaching the 159 FORMAT-NIL that hit 1.21 -> split logging-only into part2i 72/72 and new part2j 76/76 including census2isplitnc, incremented in the stats snapshot under its owned lock before the copy, identical counters and order otherwise.
- No render pass removed/merged/skipped; phase229/368-652 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.82GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge census2isplitnc nocopy>0 with part2i and part2j both present (not FORMAT-NIL) and err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
