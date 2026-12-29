# Phase 662 local - HARDER vertex-buffer words bulk insert, NO IPA

- set_vertex_buffers push_back-looped strides then offsets (or zeros) one word at a time into cmd.words -> range insert / fill insert per array, identical words/order/count recorded.
- Counter vbwordsbulkhotnc census part2j 92->94, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-661 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl 3 new asserts. Storage ~93.83GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge vbwordsbulkhotnc nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
