# Performance notes (Old 3DS)

A running log of what was measured, tried, kept and dropped while getting
the port to 30 fps on an Old 3DS. Newest sessions at the bottom of each
section. Hardware tests are numbered hw1, hw2, ... (the log pulled over
ftpd after each play).

## How to measure

- Device log: `curl -s ftp://$(cat tools/.ftp)/3ds/koopas_revenge_2_3ds/log.txt`
  - `avg of 150 frames`: phases per frame: pre, scripts, wait (GPU/refresh),
    top (top screen; "walk alone" = the clip walk with nothing drawn),
    bottom, end, audio.
  - `slow frame N`: any frame over 50 ms, with texture uploads.
  - `scripts by time` (every 300 frames, sampled on 1 frame in 8): the top
    10 scripts in ms a frame and runs a frame. `fn` = queued handlers.
- Host: `make -C host -s`, then `build/host/koopa --romfs romfs ...`
  (`--keys`, `--click`, `--goto F:LABEL[,..]`, `--load-state F:NAME` with
  `KOOPA_ANYSTATE=1`). `KOOPA_TEXSTAT=1` prints "ticks avg".
  `KOOPA_SCRIPTPROF=1` times every script.
- Host profile: run 200000 frames, `sample PID 6 -file samp.txt`, then
  `python3 tools/perf/tree.py samp.txt FUNC` (self time under FUNC), or
  `tools/perf/incl.py` (time of each direct child of FUNC).
- A/B check after any runtime change: `tools/perf/ab.sh OLDBIN OLDROMFS OUT` (OUT absolute; the
  host states it loads are in `tools/perf/states/`)
  (19 scenarios incl. airship, 1-1 from a state, save/reload, 15 levels by
  goto); every scenario must say `same`.
- The Old 3DS costs ~18x the host's cycles per VM op: the 16 KB L1
  I-cache and no L2 make code size matter more than op count.

## Budget

30 fps = 33.3 ms a frame for everything (scripts + top + bottom). The
movie itself runs at 30 fps (the first game was 20).

## What worked (kept)

| Change | Where | Effect |
|---|---|---|
| Texture cache / upload fixes, page-turn fixes | gpu.c | intro and tutorial 30 fps (hw2) |
| Execution-list cache: merge newly inserted clips instead of rebuilding the whole list each pass | player.c `exec_refresh`, `player_note_insert` | host 1-1 ticks 78 -> 63 us |
| Peephole fusions in the generator (getvar+getmem, getmem+getmem, push_num+compare(+if), and/or with PushDuplicate, push_num+callmethod/callfunc) | tools/gen.py `peephole3`, vm.c `vm_*_ss/_n/_b/_nb` | hot scripts ~22% smaller; host 1-1 63 -> 59 us, airship 93 -> 71 us |
| One movie tick per frame (no catch-up) | main.c | removed the 66 ms double-tick frames in 1-1 (hw6 -> hw7) |
| Skip the bottom screen when nothing on it changed | bottom.c `level_sig` | ~1.8 ms saved most frames |
| Math.abs etc. called directly when Math is the untouched builtin; script functions don't clear 16 argument slots | vm.c `vm_callmethod_ngs`, `call_function` | host 1-1 61 -> 59 us; A/B all same. Targets s208 (enemy()), called 16x per block |
| No `C3D_FRAME_SYNCDRAW` at frame begin (main loop paces on the refresh already) | gpu.c `gpu_begin_frame` | hw8: to measure. hw7 showed 8-16 ms of `wait` after the scripts on every slow frame: citro3d's FrameSync always waits for the next refresh, so 24 ms scripts + 9 ms draw became 50 ms (20 fps) |

## What didn't work (dropped)

- Inlining VM ops into the generated scripts: ~20% slower on the 3DS
  (more code, I-cache misses), though faster on the host.
- `-Os` for the generated scripts: only 5-7% smaller, not worth it.
- Exec-list rebuild on every insert/remove: sprite ch 65 is re-inserted
  into ch 66 every frame, so it rebuilt nearly every frame. Replaced with
  the pending-insert merge.
- Caching hitTest bounds: left alone, could change results.

## Scripts analyzed

- **s209**: block enterFrame (sprite 22). Per block on screen: culls by
  `|_parent._parent.xcam - _parent._x| - xsize < 640` (and y < 490), then
  hitTest against koopa.hit, rush, mushroom, thunder1/2, and calls
  `enemy(_root.level.enemyN)` (s208) for N = 1..15 plus `tossed`.
  hw7: 7-9 ms a frame at 50-53 runs in 1-1 (~170 us a block), 4-7 ms in
  1-2. Host profile: ~42% of its time is name lookup (get_variable,
  clip_get_member, member_get, props_get, clip_child_by_name).
- **s208**: `function enemy(e)`: `|e._x - _x| < xsize+60 && |e._y - _y| <
  ysize+60` then foot/hit tests. Usually fails the first test.
- **s219**: block cull/hit enterFrame (ch 21): 1-6.5 ms, 17-40 runs.
  Biggest in 1-2.
- **s1361**: the player, ~1 ms. **s413**, **s1405**, **s1611**, **s1581**:
  0.3-1.4 ms each.

## Hardware results

| Test | Build change | Result |
|---|---|---|
| hw5 | exec cache + fusions | airship 20, 1-1 20-30, map 30 |
| hw6 | (same) | 1-1 26-28, sprinting dips to 20 |
| hw8 | no SYNCDRAW, Math/call shortcuts, savestate buffer fix | 1-1, 1-2, tutorial ~30 (rarely < 28); wait 0 in play; slow frames only on area loads (texture uploads) and rare 60-100 ms script frames. Heap free in levels ~10.4 MB + ~1 MB: confirms the 16 MB load buffer could never be had. Savestate save+load in 1-2 worked |
| hw9 | room-edge bars | 1-1, 1-2 (both exits), airship: 30 fps almost throughout (a few 300-frame windows at 26-28, one area load window at 13-18). Edge bars right. Long pauses fine (pause frames 6-7 ms). Two savestates saved and loaded. The ~20 fps at a level's start is texture streaming: frames 216-228 each upload 512 KB (30 ms of top). No crash, heap steady at ~11.1 MB + 0.2-1.5 MB |
| hw7 | one tick per frame, bottom skip, levelplace fix | 1-1 mostly 28-30; 1-2 ~20-24; airship 20 when sprinting. Scripts 1-1 ~23 ms, top 9; 1-2 scripts 24, top 5. wait 8-16 ms on slow frames (see SYNCDRAW) |

## Bugs found along the way

- Duplicate clip at a timeline depth: a stale detached `levelplace` was
  left beside a new one (create_from_op did not replace a swapDepths'd
  clip). Caused the level-select soft-lock. Fixed in clip.c.
- Level select from inside a level: now goes level -> map -> level with
  the game's own wipe (port.c `port_goto_label`, `port_frame`).
- Savestates are refused across builds by design (build signature).
- Savestate load failed in big levels even on the same build (hw7: saved in
  1-2 with 1410-2170 clips, load said "older version?"). state_load asked
  malloc for a fixed 16 MB buffer, which an Old 3DS couldn't give mid-level;
  it failed silently and the toast guessed. Now the buffer is the file's
  size (`plat_save_size`), every failure is logged, and the toast says the
  real reason (`g_state_error`). The periodic log line now shows heap free.
- The 1.0.0 `.cia` crashed at launch from the HOME Menu (the `.3dsx` was
  fine: the Homebrew Launcher brings its own exheader). Two gaps in
  `meta/cia.rsf`, found from Luma crash dumps:
  1. No `MemoryType`: the kernel-flags descriptor was `ff000001` (region 0)
     and Luma's loader (`LoadProcessImpl`) refuses a region of 0. Exception
     in `loader`, PC = its panic stub, R0 = 0x1FE (the descriptor prefix it
     scans for), R2 = 0 (no region). Fix: `MemoryType: Application`.
  2. The DSP memory was mapped read-only (`0x1FF00000-0x1FF7FFFF:r`):
     `ndspInit` writes to it and took a permission data abort in our own
     process. Fix: map it read-write.
  3. (1.0.1) That read-write mapping sat under `MemoryMapping`, which the
     kernel maps cached. ndsp polls the DSP's state in that memory, so it
     saw music buffers finish late and in bursts: the music stuttered from
     the title screen, stopped for good after sleep, and the quit froze in
     `ndspExit`. Found in the first game (AKR1 1.1.4) by logging each
     buffer's time from queued to done: one every 371 ms from the Homebrew
     Launcher, two or three at once from the HOME Menu. Fix: list it under
     `IORegisterMapping` (uncached), as ftpd's `.cia` does. In the built
     exheader, its end descriptor reads `ff81ff80` (the static, cached
     mapping read `ff91ff80`).
  A first guess (the 8 MB code failing to decompress) was wrong: the panic
  stub sits after the decompressor but is shared by every check. To read a
  loader dump: pull `boot.firm`, extract and BLZ-decompress the loader's
  `.code`, disassemble at 0x14000000 and find the caller from LR.
  Check a built `.cia`'s exheader kernel descriptors before shipping.

## Widescreen room edges

The game clamps its camera so the stage's edge meets `level.left - 5` /
`level.right + 5`. The wider 3DS view (about 58 stage px a side) showed past
those walls: wall art, the next room, the music room's box 76. Now
`port_room_edges` covers the margin past them with the pillarbox colour
(never the stage itself; not on the world map). Drawing only, no game change.

## The wipe in widescreen

The game's wipe (`_root.wipes`, the triangles between the map and a level)
covers its 550 px stage, so in widescreen the margins showed the map or the
level during it (hw9). `port_set_top_filter` now gives that one clip an extra
sideways stretch (`render_set_stretch`, in its usual place among the clips) to
the width of the top screen, as the wipe covers the whole window in Flash.
Drawing only: in the A/B only the draw hashes of the 33 wipe frames differ.

## 1-5 in the rain (1.0.3)

1-5's rainy part ran at 22-25 fps in 1.0.2: up to 78 platforms (s2338
smiling, s3414 falling) each run every frame on or off screen, plus the
block scripts and 120 raindrops. What brought it to 28-30 (average 28.2
over a full run on an Old 3DS; the 78-platform stretch 26-28; elsewhere 30):

| Change | Where | Effect |
|---|---|---|
| Native stand-ins for s2338 and s3414, registered only if the scripts and placements match (`fast_scripts_init` checks string indices, function 211's shape, `placed_with`) | game/fast_scripts.c, vm.c `vm_set_native` | the two biggest scripts in 1-5 |
| enemy() done in place inside s2338 (the platform's world box cached until anything moves or game code runs) | `enemy_body`, `hit_self`, `SelfBox` | most of s2338's cost |
| Generated copies of the block scripts s209/s219 with read reuse until an effect, and enemy() calls skipped when they provably do nothing | tools/fastgen.py -> gen/fast_gen.c, `fg_enemy` | s209/s219 ~half |
| Rain at 75% of the drops (by clip index; a skipped drop is hidden and does nothing) | `n7091` | approved: not visibly thinner |
| s3414's own variables kept between its reads; gotoAndStop to the frame already shown done as a plain stop | `Own`, `goto_same` | s3414 -18% host |
| `init_keys()` inline on every lookup | vm.c | -6% host overall |

**Testing method** (a first version broke the game: enemies fell through
the platforms, because the enemies were never awake in the test runs):
compare per-frame draw hashes (`KOOPA_DRAWCOUNT` needs `KOOPA_TEXSTAT` set
too) between the build and `KOOPA_NONATIVE=1`, over 320 random input
sequences in 1-5 (`KOOPA_RAINALL=1` to show every drop), 248 runs over
all levels, runs with the koopa pinned next to enemies, and runs with
every falling platform forced to fall; plus `tools/perf/ab.sh`.
`KOOPA_FGCHECK=1` makes every skipped enemy() call anyway and counts any
that did something (0 in ~1.4M). The broken build is caught in 40 of the
320 runs.

1-5 rains only at night (`!_root.day`); the boss approach sets day, so test
the rain after the special level's ghost area, or with a test build that
drops the `day` check from s86.

Not done: s2338's enemy loop could skip platforms no enemy can reach, as
the block scripts do (the 78-platform stretch, 3.6-5.2 ms).

## Mirrored sprites and _xscale/_yscale (1.0.4)

The runtime kept one rotation per clip and stored a mirror as a negative
yscale. The 1-6 boss (the purple can, sprite 2557) places mirrored parts
(a = -1, d = 1) and sets their `_xscale` and `_yscale` to 100 every frame:
that made a 180-degree turn, so the can was drawn upside down and half in
the floor while its hitbox was right. Flash keeps each axis's own angle
(`Clip.skew`, the y axis's, as Ruffle does): both scales are positive,
rotation = atan2(b, a), skew = atan2(-c, d); setting `_rotation` turns both.
Save states keep their format: the skew follows from the saved matrix.
A/B scenes same; in 248 level runs, one frame at a level's start differs in
19 (rounding, and the koopa's turn pose in 3-4 now matching the next frame).

## 3-1's bubbles (1.0.5)

3-1 (Razor Reef) ran at 25-27 fps in its second half on an Old 3DS: 35-40
ms a frame against the 33 ms budget. Two scripts led: s7096, the bubble
(sprite 7592), 55 of them, 5.2 ms; and the 45 blocks' s209, 5-7 ms.
`n7096` does the bubble's reads, writes and calls in the script's order,
reading `_root.level` once (again after `newflake`) and working out
`Math.exp(scale/100)` once when Math.exp is the builtin (again after
`newflake`, which picks a new scale): 5.2 -> 3.0 ms. Then one bubble in four
is kept hidden and still, as the rain (`drop_skipped`, approved after a
play test): 2.0 ms. The stretch now runs at 28-30 (the frame 33-35 ms:
scripts ~16 ms, the level's update ~7 ms, the top screen ~10.5 ms).

Testing: per-frame draw hashes against `KOOPA_NONATIVE=1` from a device
save state in the second half (6 input sequences, `KOOPA_RAINALL=1` to
keep every bubble) and from the level's start: all the same.

Not done: s209's 15 enemy checks a block (675 a frame here), and the
update of the level's ~2,200 clips.

## 4-3's snow and ice blocks (1.0.6)

4-3 (Snow Day) ran at 25-27 fps in places: 35-39 ms a frame. The snow,
s7108 (sprite 7600, 55 flakes: its own _xscale swings between 90 and -90,
it spins, falls and follows the level), took 4.2-4.9 ms; the ice blocks,
s3333 (sprite 4387, 33 of them), 3-7.6 ms. `n7108` is the flake as `n7096`
is the bubble, with one flake in four hidden and still: 2.0-2.3 ms. s3333
is s209's shape and its enemy(), s3332, is s208 without its last step (the
`ismini` wall), the same first test; so fastgen.py now also makes s3332 and
s3333, and `fg_enemy` skips s3332's calls as s208's (registered only if
sprite 4387 and function `enemy` are where expected): 2.4-3.9 ms. 4-3 now
runs at 29.3-30.5 throughout on an Old 3DS.

The game has three weather effects, all native now: rain (sprite 7587,
1-5), bubbles (7592, 3-1) and snow (7600, the snow levels); `newflake` is
their shared function name.

Testing: draw hashes against `KOOPA_NONATIVE=1` (`KOOPA_RAINALL=1`) from the
level's start and a device save state: all the same; `KOOPA_FGCHECK=1`: 0 of
53,117 skipped enemy() calls did anything.

## Open items

- Single frames with 65-106 ms of scripts every ~20 s in levels (hw7
  frames 1102, 2446, 2716, 2955, 3133): not yet identified (an enemy
  spawn? a room's attachMovie burst?).
- Room-entry hitches: texture uploads of 1-3.7 MB (100-360 ms). Could
  pre-upload a level's textures behind the wipe.
- `call to undefined function behead` (clip ch 21, the airship/hub, root
  frame 3): logged 40x then silenced. Check whether the original has it
  too (likely a function defined on a frame never reached).
- hitTest recomputes the bounds of `this` for each of ~5 tests per
  block per frame; a cache would need exact invalidation.
- s219 (1-2's block type) has the same shape as s209: cull, hitTests,
  enemy() calls.

## All-levels sweep (host, 2026-12-26)

From hw.state, `--goto 300:LABEL`, hold right from 350; per-frame script
time (`KOOPA_TICKS=1`), median over frames 360-650 while still in the level
(the start area only). All 32 levels load and draw. 1-1's start (95 us)
runs ~30 fps on the Old 3DS; starts heavier than that, to check on hardware:
w3sp Red Switch Palace 158 us, w3l3 Confining Currents 115, w4l3 Snow Day
115, w4sp Blue Switch Palace 111, w5l3 Castle Mario 104. Scripts only (no
drawing); a mid-level area can be heavier than its start (1-2 is 42 us at
the start, its busiest part was the heavy one on hardware).

The music room (airship door under the note sign, `--keys
"220:right,300:left,318:none,328:up,348:none,420:right+ka"` from hw.state)
ends at box 75; box 76 is past the wall, now covered.

`call to undefined function showdigits` / `behead`: the game calls them from
a load handler before the enterFrame handler that defines them has run.
Flash ignores such calls too: same behaviour, log noise only.

`call to undefined function enemy (in clip ch 21, ...)` (hw9, 1-1, 15 at a
time): a block (s219) calls `hit.bump(0)`, the bump breaks the block and its
inner clip is removed in the middle of its own enterFrame; lookups on a dead
clip find nothing (vm.c `get_variable` checks `alive`), so its enemy() calls
for the rest of that frame are skipped. The block is gone: no game effect.
