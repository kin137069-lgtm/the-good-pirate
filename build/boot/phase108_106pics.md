# phase108 1.07/107 - 1.06 pics + logs
Pics first: grey staircase blocks scene ram2004 fps3;
menu magenta marks ram769 fps26.5; menu striped right
ram672 fps17.5. Logs: sound/control OK, all 14194
built, census ALL_THERE, swap1152x648, menu fps17-29,
scene fps1.5-5 p50 290ms ram2059 OVER cap err12
disc516 tout145 skip_pipe120. Phase107 proportional
skip budget did not fix FPS/blocks/RAM: UNDONE exactly
to 1.04 one skip per discard. Proven RAM sink: census
pad475MB = 7608 live buffers x 64KB phase81 pad,
memset-touched resident, destroys=0. Fix: pad 64KB->4KB
(OOB guard phase103 skips far fetch; pad covers small
overfetch only), v107 padbuf/padsavedkb + census pad
must fall ~475->~30MB, ram under cap. Guard sound/
menu/control/disclaimer/all-14194/OOB/IB cache/census.
Private test only, device unproven until Hamza test.
