# Phase 717 local - HARDER shader slot-vector clear empty-skip, NO IPA

- shader load cleared all 6 class slot vectors per shader even when a vector was already empty (empty clear exactly no-op, slot refill unchanged) -> empty check first via header verdict at all 6 clears, identical slot/class/placeholder verdicts.
- Counter slotclearhot census part2k, fmt/args exact.
- No render pass removed/merged/skipped; phase229/368-716 guarded; phase391 zero-counter undos stay undone; menu/sound/control/all14194/wholegame/save/640x360 guarded.
- Host metal_backend_test PASS incl new asserts. Storage ~93.93GB/100GB. No IPA built/packaged/uploaded/sent, nothing pushed, phone working not claimed.
- Judge slotclearhot nocopy>0 with err/disc/tornskip same-or-better vs 1.21 on a later test Hamza explicitly asks for, otherwise undo this phase exactly.
