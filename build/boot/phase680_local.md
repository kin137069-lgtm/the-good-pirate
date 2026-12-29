# Phase 680 local - HARDER vertex-descriptor cache move-key insert, NO IPA

- Both vd cache inserts copied the long vd_key via operator[] although the key is dead after -> insert_or_assign(std::move(vd_key), vd), same 8192 guard.
- Counter vdkeymovehotnc census part2j 128->130, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-679 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 4 new asserts. Storage ~93.94GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge vdkeymovehotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
