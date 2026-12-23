# phase106 1.05/105 — Video_50 (293s) + 1.04 logs

Frames first: 0:05 Animus particles fps19.5; 0:30-1:00
cancel dialog normal; 1:30-2:00 black saving; 2:30
UBISOFT Presents fps2.5; 3:00 cutscene characters normal,
blown-white background; 3:30 ship deck, striped grey wedge
top-right returns; 4:00 huge white staircase blocks cover
most of screen fps2. Menu/dialog normal, scene blocks back
in the longer session.

Logs 1.04: IB cache worked and stays (ibhit306533
ibsaved1,204,797,108 ibscan only 38.1M vs 303.7M in 1.03);
skiptrig210 skipmap640523 fired. But scene fps1.5-3.5
frame_p50 450ms ram1977/2048 disc382 tout319 skip_pipe218
passes_pf85 attach223MB/pf maps_pf4373 ring_full501584,
sound/control OK census ALL_THERE 14194 swap1152x648.
Page faults returned err15 (16th in stderr tail) after
presents~4600; every faulting CB top op key same
028ab900/24cb6659 repeated ~111-133 of 1024 ops,
qkeys0 qskip0: quarantine only fired when ALL ops shared
one key, impossible whole-frame.

Fix 1.05: fault top-key quarantine — candidate when
same-key (old, threshold2) or top key repeats >=32 in a
faulting CB (threshold 3 faulting CBs), then existing
quarantine skips that VS/PS draw class; v105 qtop/qadd
counters + qkeys/qskip prove it. Circular op ring replaces
1023-entry memmove on every op once full (~1000 draws/
frame CPU); opwrap counter. Sound/menu/control/disclaimer/
all-14194 building/OOB guard/IB cache/census guarded.
Private test only, device FPS unproven until Hamza test.
