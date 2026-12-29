# phase465 - HARDER buffer/1D/3D create locals
Hamza harder/full; 1.22/122 sent, NO IPA here.
No pass removed/merged/skipped. Storage ~93.80GB
/100GB, nothing deleted, dirty build_fast +
untracked untouched, derived local, no push.
Evidence: buffer create r->buf.contents 2x,
d->byte_width 3x, bind_flags 2x; tex1d td.width/
textureType/mipmap/arrayLength readbacks for
maxmips/array/chain bytes; tex3d td.width/height/
depth 2x each + mipmap readback; count_tex_
format18 d->format 3x per texture create.
Fix: locals computed first, descriptor assigned
from them, contents read only on a writing
branch; identical descriptor/bytes/resident.
Counter createrestnc census part2e 50->52.
Phase229/368-464 guarded, zero undos stay undone.
Host PASS incl 3 asserts; census 2e52 fmt/args
52/52 exact; shim zero new vs local baseline.
Phone unproven; judge createrestnc nocopy>0
err/disc same-or-better on later Hamza-asked test
else undo 465 exactly. No IPA built/sent, no push.
