# Checking the runtime against Ruffle

Both engines run the same instrumented bytecode, and the two traces are compared tick by tick.

1. `tools/py tools/instrument_swf.py orig/akoopasrevenge2v2p9p0p4.swf build/ref/koopa_trace.swf w1l1`.
   This places an invisible clip on those root frames. Every tick, its `enterFrame` does `_root.tk++` and traces `T<tk> y <player._y> j <jump._currentframe> lx <level._x>`.
2. **Ruffle:**
   - Serve the Ruffle self-hosted web build, `tools/ruffle_harness.html` and the instrumented SWF from one folder, for example with `python3 -m http.server`.
   - Open the page and fill `SCHED` with `{t, down: [keycodes], up: [...]}`. Each entry fires right after the trace for tick `t`, so it takes effect on tick `t+1`.
   - Click through the menus with real mouse clicks; synthetic pointer events don't reach Ruffle.
   - The traces collect in `TR`.
3. **Port:**
   - Run `tools/gen.py` on the instrumented SWF in a scratch copy of the repo, so the real `source/gen` is untouched.
   - Build the host and play the same inputs with `--keys`. The runtime logs `trace` lines through `plat_log`.
   - Key timing: if `T1` is logged with frame counter `c`, Ruffle's `t` corresponds to host `--keys` frame `c - 1 + t`.

Put the tracer on one label per run. If two labelled frames both place it at depth 2000, a goto that steps through both merges the placements. In Ruffle that keeps the first one's place in the execution order, so the tracer samples at a different point than in the port, and the traces disagree even when the game doesn't.

## Results

The runtime comes from the first game's port, where it was checked this way. The
sequel has not been traced against Ruffle yet. Since then the runtime has learned one
more ordering rule, from the sequel's file-select screen:

- **A frame's actions run where they sit among its tags.** In 1,461 of the sequel's
  2,178 scripted frames the DoAction tag comes before some of the frame's PlaceObject
  tags. Clips placed after it are made after the script is queued, so their load
  events run after it. The file-select screen depends on this: its frame script gives
  each file card the save's data, and each card's load event then shows the data or
  "EMPTY FILE". The same holds for a goto into such a frame.

### The first game (2026-12-24, Ruffle nightly 2026-12-24)

All values match on every tick: training level 170/170, Bowser's Castle 1 (W1L1) 133/133. W1L1 covers mid-air re-jumps off ledges and a toad stomp. What it took:

- **Execution order is creation order, newest first.**
  - Ordering by depth leaves jumps 32 px short.
  - Adding the clips of a sprite's first frame to the list only when that sprite first runs gets wall pushes wrong on 53 ticks.
- **A new sprite's load event is queued as it is made,** even in the middle of the action queue, before its first frame's scripts. Ruffle's `instantiate_child` runs the clip's first frame right away. Before this, the toads lost a step each time they turned around, because turning makes a new walker clip, so the port's koopa missed a stomp.
- **Mouse input is handled between frames.** Clips a click creates (a level, from the map) run and advance in the next frame, not one frame later.
