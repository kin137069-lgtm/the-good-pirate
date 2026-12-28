# phase378 - keep passes, speed them: per-PS census slot cache - NO IPA before 380
Hamza 2026-12-28: "Keep the pases and speed them up",
test IPA at phase380. No pass removed/merged/skipped;
378 of the road to 380. Storage checked first
92,071,519,534 B (~92.07GB/100GB), nothing deleted,
dirty tools untouched.
Note: tasked as phase377; parallel phase377 landed
first (bf794e5, overflow-chunk bind verdict cache)
and its commit also swept in this agent's in-flight
note_tex_read repeat cache (code+asserts+texread
census in HEAD, guarded as part of 377). This work
renumbered to 378 and swept none of 377's work.

Evidence (code + 1.19 worst CB 113 passes/1084 draws/
13018 binds gpu7761ms): note_scene_draw ran
G.ps_indices[psh->fnv] += idx (unordered_map hash
find) on every encoded draw, and G.ps_pixels[fnv]
on every quad draw, although the node for a fnv is
stable: unordered_map node pointers survive rehash,
fnv is set at create and never mutated (grep-proven
two assignment sites, both fresh-Res create), and
the only erase is the >8192 clear in these two spots.

Fix: node pointers cached in the shader Res
(ps_indices_slot/ps_pixels_slot + cached fnv), tagged
with a shared census gen bumped before either >8192
clear, so a gen match can never deref a cleared node;
hit also re-checks map size <=8192 so clear-then-add
order is exact prior. Miss is exact prior
operator[] + fill. Identical census values/top-PS
dump by construction. Counter pscensus hits/miss
census part2c next to texread (format/args +2/+2).
Phase229/356-377 + menu/sound/control/all14194/
wholegame/save/640x360 guarded.

Host metal_backend_test PASS incl 4 phase378 asserts;
apple.mm shim syntax errors 21 at HEAD -> 21, zero new
(documented APPLE_BUILD.md command). No IPA built/
packaged/uploaded/sent, nothing pushed, derived local
only, phone unproven; judge pscensus hits>>miss
err/disc same-or-better on phase380 test, else undo
exactly. Encode CPU only.
