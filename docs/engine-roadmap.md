# Cubit Engine Roadmap

_Last updated: 2026-10-14_

A living view of what the Cubit engine has, what it still needs before the game, and
the order we intend to finish it in. The punch list directly below is the current plan;
"What Cubit is today" summarises the engine as it stands; everything after that is the
history of the voxel-engine arc, the multiplayer systems found after it ("Beyond the
voxel engine"), and the networking stages, kept because the reasons in them still apply.

**2026-12-29: the shooter is dropped.** Cubit is now the engine for Rubble & Rule, a
turn-based strategy game. The current plan is [engine-todo.md](engine-todo.md), and the
audit behind it is [rubble-and-rule-engine-audit.md](rubble-and-rule-engine-audit.md).
The rest of this page is the history of the shooter-era engine, and its reasons still
apply.

## Before the game — engine punch list (2026-09-14)

An audit on 2026-09-14 checked the engine against `Documentation/Cubit.pdf` and against
this page, once the networking arc had nothing left open. **Everything here is to be done
before the match-rules arc starts.** Tick items as they land and say how; do not delete
them. Every item was checked in the code unless it says otherwise. References are as of
`91a08e6`.

**Status 2026-09-27: the engine side of this list is finished.** Section A is done. Section
C is done: C1 and C5 fixed, and C2, C3, C4 and C6 dropped on purpose with the reason
recorded. Section B is done except five items, none of which is engine work that can go
first:
- B3a (team colours), B3b (held tool) and B4a (widgets) need D1's teams, D2's tool slots
  and the first real screen, and are meant to be designed with them.
- B3d is content: re-author `player.vox`.
- B7a records what audio left alone.

What comes next is section D, the match-rules arc.

**Status 2026-10-14: the match-rules arc is done.** D1 (capture the intel) and D5
(team-aware spawning) are ticked, and B3a (team colours) went in with them. What the arc
left open is D1a; the user still owes a match played by hand.

### A. Wrong today — bugs and robustness

- [x] **A1. A server stall may add input delay for the rest of the session.** **Confirmed
  and fixed 2026-09-14.** A test measuring what other players see — ticks from the client
  starting to walk until the server's copy of the player moves — read 4 before a 500 ms
  stall and 9 five seconds after it. `FrameClock::DiscardedTicks` now reports the whole
  ticks a frame dropped, `Server.exe` passes them to `MatchServer::SkipTicks`, and that
  skips as many of each client's oldest queued inputs; the test reads 4 and 4. Two more
  changes turned out to be needed: an overflowing queue now drops its oldest inputs rather
  than refusing the newest (keeping the oldest left a gap the next bundle refilled with two
  stale ticks, a measured lasting 2-tick remainder), and any edit on a thrown-away input is
  refused (see A7). **Tried first and rejected:** trimming whenever the queue stayed deep
  for a window. A jittery link normally holds two queued inputs, and cutting that buffer
  broke three passing tests — the lag-compensation precision oracle, the pillar gate and
  the 5% loss correction count — so the skip fires only when the server actually lost
  time, and clock drift is left to A8. Jitter alone was measured not to build a backlog:
  6 ticks at the start of 2,000 ticks at 5% loss and 1-tick jitter, 7 at the end.
  The original entry follows. `FrameClock` discards any surplus past
  `MaxTicksPerFrame = 5` (`FrameClock.h:18`), so a server hitch longer than 83 ms loses
  ticks. The client's tick free-runs from the welcome (`MatchClient.cpp:242`) and is never
  resynchronised. The server applies one queued input per tick, holding at most
  `MaxQueuedInputs = 8` (`MatchServer.cpp:21`). So inputs sent during a server stall pile
  up, and afterwards one arrives for every one applied: the queue would stay deep and every
  input up to 8 ticks (133 ms) late. A client-side stall is harmless — a 204 ms Alt+Tab was
  measured at zero corrections in Stage 4. **Done when:** a `SimulatedTransport` test with
  the server skipping steps shows what the queue does after a stall, and, if it stays deep,
  a fix returns it to its pre-stall depth, pinned by that test failing without the fix.
- [x] **A2. A crash leaves no record.** **Fixed 2026-09-16.** `CrashHandler::Install`, called
  at the top of `main` in Sandbox, Server and MapGen, installs a terminate handler and an
  unhandled-exception filter. An exception nobody catches is logged as
  `Terminating: uncaught exception <type>: <message>`; a native fault as `Crashed: <what>
  at <module>+<offset>`, with an access violation's address and whether it read or wrote.
  Both are followed by a symbolised stack, and both write a minidump (about 100 KB) to
  `crashes/<program>-<date>-<time>-<pid>.dmp`. The filter hands C++ exceptions back to the
  runtime's own filter, which is what calls `std::terminate` with the exception still
  current, so the terminate handler can name it and the stack still shows the throw.
  It ends the process with `TerminateProcess`, not `std::abort`, because Debug `abort`
  raises a modal dialog that would hang an unattended server. **Tests:** crashes cannot be
  tested in-process, so `Tests.exe --crash-probe=<kind>` installs the handler and crashes
  on purpose, and three tests run it as a child process and read its log and dump
  directory: a `std::runtime_error`, a thrown `int`, and a write through null. They pass in
  Debug and Release, and went red with the two headline log lines removed. **Limits:** a
  stack overflow is not reliably recorded (the handler has no stack to run on); the
  terminate handler covers only the thread that called `Install`, because MSVC keeps it per
  thread (every thread the engine has today); `Server.exe` still catches `std::exception`
  in `main` for a clean exit, so a startup failure such as a missing map is logged there
  without a dump. The original entry follows. `Application::Run` (`Application.cpp:76`) has no
  try/catch, and nothing installs a terminate handler, an unhandled-exception filter or a
  minidump writer. An exception thrown from any layer ends the process after whatever it
  last logged. Scope doc TOL-05. **Done when:** an exception out of a layer is logged with
  its message before the process exits, and a native crash leaves a dump or stack trace.
- [x] **A3. The cursor can never be released.** **Fixed 2026-09-16, checked by hand
  2026-09-17.** Escape, clicking back in and Alt+Tab all behaved as written. **The hand
  check found a freeze, fixed the same day.** After Alt+Tabbing, the game sometimes could
  not be clicked back into. That was not the cursor. A click in the Sandbox's console
  window, which Windows opens with QuickEdit on, starts a text selection, and Windows
  holds every write to the console until the selection ends. Every log line goes to the
  console, so the game stopped on its next line and its window stopped responding.
  Reproduced by script: after one click in the console, its title read "Select", no more
  log lines appeared, and `IsHungAppWindow` reported the game hung. Temporary logging of
  the game's, GLFW's and Windows' cursor state at every focus change and click showed
  the three always agreed. `LogSink` now turns QuickEdit off on the attached console
  before its first line, and puts the console's mode back at normal exit, because the
  console may be a terminal the program was started from. So the Server gets the fix
  too. A crash exits through `TerminateProcess` and skips the restore. **Test:** a child
  `Tests.exe` in a hidden console of its own, with QuickEdit on, starts a grandchild
  that logs one line. The grandchild finds QuickEdit off; once it exits, the console has
  QuickEdit back. The test went red without the fix and red without the restore. The
  same scripted clicks against the fixed build: no selection, logging carried on, the
  window never hung, and the first click back took the cursor without acting. **If
  Alt+Tab alone, with no click in the console, ever reproduces the freeze, reopen
  this.** The 2026-09-16 entry follows. `CursorCapture` (`Sandbox/src/CursorCapture.h`, header-only
  and window-free) holds the rules. Escape and losing focus release the cursor. A click
  while released takes it back, and that click is swallowed, so it neither edits nor
  fires. Coming back from Alt+Tab needs a click too, since focus returning is not the
  player asking for the game. The Sandbox applies it with `Input::SetCursorCaptured`,
  forwards mouse-look only while captured, and calls the new
  `PerspectiveCameraController::ResetMouseTracking` on recapture, so the view does not
  jump by however far the free cursor wandered. **Tests:** the capture rules and the
  tracking reset, each red under a mutation. **Not verified:** the wiring in the running
  Sandbox. Escape cannot be scripted into the window, so the check is by hand: press
  Escape, the cursor appears and moving it does not turn the view; click, it is captured
  again with no block broken; Alt+Tab away and back, the cursor is free until a click.
  Tick this when that passes. The original entry follows. The Sandbox captures it once
  (`Sandbox.cpp:132`) and nothing gives it back: no Escape binding, and the window's focus
  events (`WindowsWindow.cpp:128`) are not used. Its visible cost: clicks meant for another
  window land in the game as edits. **Done when:** Escape releases the cursor, a click
  recaptures it, losing focus releases it, and a click that recaptures does not also edit
  or fire.
- [x] **A4. Log lines have no timestamps and never reach a file.** **Fixed 2026-09-16.**
  `Logger` and `CoreLogger` now write through one internal `LogSink`, so both channels share
  a clock, a lock and a file, and interleave in the order things happened. Every line
  reads `HH:MM:SS.mmm [CHANNEL] [Level] message`. The time is wall-clock local time, not
  time since start, because lining a client's log up against the server's is what it is
  for, and two processes share only the wall clock. `Logger::OpenFile(program)` copies
  every later line to `logs/<program>-<yyyymmdd-hhmmss>-<pid>.log`, flushed per line;
  Sandbox and Server call it at the top of `main`, and MapGen, an offline tool that prints
  with `std::cout`, does not. A file that cannot be created is a console warning, not a
  failure. The crash handler's lines reach the file too, which the crash-probe tests check.
  **Tests:** the timestamp is checked against the clock (within 2 s), not just for its
  shape; a file gets lines written while open and none before or after; an uncreatable
  file leaves the console working. Each went red under a mutation (no timestamp, no file
  write, no directory creation). **Not done:** server lines still say `[CLIENT]`, because
  `CB_INFO` is the client channel (recorded in the Stage 2 ledger); log files are never
  deleted. The original entry follows. `Logger.cpp:17–40`
  writes channel, level and message to `std::cout` only. The 2026-09-14 loss investigation
  had to timestamp lines from the outside. **Done when:** every line carries a time, and a
  file sink exists.
- [x] **A5. A refused send is dropped without a word, and a join has a size ceiling.**
  **Fixed 2026-09-16, the ceiling kept as an accepted limit.** `EnetTransport::Send` now
  names each refusal before ENet makes it silently. Oversize logs an error every time,
  with the size and ENet's limit. A peer not yet (or no longer) connected logs a warning
  once per peer, because a caller sending every tick would otherwise log sixty lines a
  second. A failed allocation and any other `enet_peer_send` refusal are logged too.
  `Transport` gained `MaxMessageBytes()`: no limit by default, ENet's 32 MB for
  `EnetTransport`, forwarded by `SimulatedTransport`. **The ceiling is not lifted.** A
  welcome over the transport's limit (about 2.4 million changed cells) makes `MatchServer`
  log an error and disconnect the joiner, the way a wrong protocol version does, so the
  joiner sees a refusal instead of waiting forever. Lifting it means a chunked join (a
  protocol change) for a case where sending the welcome is already impractical: 32 MB
  takes minutes at ordinary upload speeds. Chunked join stays the recorded answer if a
  match ever needs it. **Tests:** the server refuses a welcome one cell over a capped
  transport's limit (logged, no welcome, joiner dropped) and still sends one exactly at
  it; over real ENet, an oversize send logs its size and the limit, and two sends before
  the handshake log one warning. Each went red under a mutation. The original entry
  follows.
  `EnetTransport::Send` destroys a packet ENet refuses (`EnetTransport.cpp:153`) and logs
  nothing. The case that matters: a welcome carries 14 bytes per changed cell
  (`Protocol.cpp:34`) against ENet's 32 MB packet limit (`enet.h:217`), so once about 2.4
  million cells — roughly 14% of a 512x64x512 map — differ from the map, a joiner silently
  never gets a welcome. **Done when:** a refused send is logged, and the ceiling is either
  lifted (chunk-based join is the recorded answer) or written down as an accepted limit.
- [x] **A6. The docs describe an older engine.** **Fixed 2026-09-16.** The README now
  covers the Server and networking, shooting, the fixed step, crash handler and log files,
  both GL versions, 524 tests, the 1.42 s load, how to run a match, and a "What's next"
  that points at this punch list. This page's header and "What Cubit is today" were
  rewritten the same way. Every new claim was checked against the code or a committed
  measurement, not carried over from earlier write-ups. The original entry follows.
  `README.md` says the suite has 270 cases
  (it has 495), says the window is OpenGL 3.3 (Debug builds request 4.3), and its "What's
  next" lists shipped work (multi-model stitching) and puts networking in the future. This
  page's "What Cubit is today" below still says "single-player" and "two-thirds of the way".
  **Done when:** both describe the engine as it is.
- [x] **A7. An input dropped for a full queue never answers its edit.** **Confirmed and
  fixed 2026-09-16.** Every way the server discards an input now refuses the edit on it,
  and two client-level tests show the client ends with the server's block: one overflows
  the queue, the other holds back all three bundles carrying the edit's tick until the
  server has moved past it. The second was run before the fix and showed the desync the
  entry below predicted: the server kept the block, the client showed air, and the
  prediction never resolved. The server now keeps `Client::SeenInputs`, a 64-bit mask of
  which ticks at or below `LastInputTick` it has had. `PassInput` moves `LastInputTick`
  for all three paths (taken, skipped, dropped), shifting in zeros for the ticks it jumps
  over. The queue is sorted, so any jumped-over tick really was never received. A late
  input on a clear bit has its edit refused and the bit set, so its two repeat bundles stay
  silent. Past the 64-tick window (over a second) the server cannot tell, and refuses
  anyway: a refusal carries the server's current block, which is true whether or not the
  edit was answered before, and nothing on the client reads `Accepted`. Two guard tests,
  one for an applied input and one for a skipped input repeated by a later bundle, pin that
  a repeat is not answered twice. Each went red under a mutation of the design it guards.
  The original entry follows. _Found by reading
  while working on A1, 2026-09-14 — not yet run._ When a client's queue is full,
  `MatchServer` discards the incoming input (`MatchServer.cpp:235–246`) and sends nothing
  about any edit it carried. The client keeps a predicted edit until that edit's
  `EditResult` arrives (Stage 5 spec, "Replay"), and its bookkeeping bound forgets the
  record but not the block (`MatchClient.cpp:137–140`). So a dropped input more than one
  bundle old leaves a block on that client the server never placed — a desync, not a
  correction. **Done when:** a test sends an edit on an input that overflows the queue and
  shows the client ends with the server's block, and every input the server discards, for
  any reason, has its edit refused rather than ignored.
  **Partly done 2026-09-14, with A1.** Both paths A1 touched now refuse the edit on an input
  they throw away: `SkipTicks` after a stall, and the queue overflow, which now drops its
  oldest inputs. Each has a test that went red without the refusal ("An edit on an input
  skipped after a stall is refused, not ignored" and "... dropped from a full queue ...").
  **Still open:** an input whose tick is at or below the last one applied is ignored as a
  repeat (`HandleMessage`, `tick <= client->LastInputTick`). Normally it is one, and its edit
  was answered the first time. But if reordering and loss hold back every bundle carrying a
  tick until a newer tick has been taken, that input was never seen, and its edit is dropped
  unanswered. Older than today's change and rare — each tick rides in three bundles — and
  telling a never-seen input from a repeat needs the server to remember which ticks it has
  had.
- [x] **A8. A client whose clock runs fast fills its queue over a long match.** **Confirmed,
  found to be wider than written, and fixed 2026-09-16.** Measured first, at 3-tick latency:
  a client clock 0.2% fast took input delay from 4 ticks to 6, 8, 10 and then 11, where the
  queue cap started dropping inputs (4 corrections). A slow clock was harmless. The wider
  problem is that clock drift is only one way to bunch inputs. Holding the client's upload
  for 5 ticks (83 ms) took delay from 4 to 8, and for 30 ticks to 11, and both were unchanged
  3,000 ticks later. So one Wi-Fi hiccup cost a player up to 117 ms of delay, as others see
  them, for the rest of the match.
  **The fix is the client catching up, chosen by the user over the server trimming.** Each
  snapshot entry carries `SpareInputs` (protocol v5, 1 byte): the server samples each
  client's queue depth before every take over a 600-tick window and reports the thinnest
  depth, less 1 if the depth held steady all window, less 2 if it moved. The client then
  skips making that many inputs, `CatchUpSkipSpacingTicks` (10) apart. A skipped step holds
  the player still (previous position set to current, so nothing is interpolated twice)
  and advances the remote-render clock. It acts on a new report only once the server has
  acknowledged a whole window past its last skip, so one spare input is never skipped twice.
  No input is ever thrown away, so catching up costs no correction and refuses no edit.
  **Two numbers were set by measurement, not reasoning.** The first version used a 120-tick
  window with no reserve, and it broke the 5%-loss pillar gate (1 correction). A per-tick
  depth dump showed why: on lossy links the queue sits at 3–4 and runs down only when
  several bundles in a row are lost, which is often further apart than two seconds. Across
  every test link (about 50,000 ticks), the tested rules would have reported spare inputs
  this often: 120 ticks with no reserve, 204 times in the 35,000-tick hit-rate run; 600
  ticks with no reserve, 24 times; 600 ticks plus the reserve on a moving queue, 0 times
  anywhere. The cost is recovery time: a backlog drains starting a window (10 s) after it
  forms. **Tests:** the 30-tick upload spike now reads 4 before and 4 after; a 0.05%-fast
  clock over 20,000 ticks reads 4 at every sample with 0 corrections; server tests pin the
  window, the thinnest-not-latest rule and the reserve; client tests pin the count, the
  spacing, the hold and the stale-report rule. Each went red under a mutation of what it
  guards. Every existing gate reads as before: pillar and dig 0 corrections, clean link 0,
  lag-compensation precision unchanged. The 0.05% rate is used rather than 0.2% because an
  extra input every 500 ticks never leaves a steady 600-tick window, which no real clock
  does either. **Still true:** a jitter peak rarer than the window can be trimmed and cost
  one starved tick when it recurs; none of the suite's links showed one.
  The original entry follows. _Reasoned
  2026-09-14, not measured on real machines._ Each end counts ticks on its own wall clock
  through `FrameClock`, and nothing synchronises the two. A client clock just 0.01% faster
  than the server's sends one extra input about every 10,000 ticks — under three minutes.
  The server takes one input per tick, so each extra input stays queued as a tick of
  delay until the queue cap (8) starts dropping inputs, which costs corrections and, until
  A7 is done, can orphan an edit. A1's fix deliberately does not cover this: it skips
  inputs only when the server itself loses time, because trimming by watching queue depth
  was built first and cut the ordinary jitter buffer, breaking three passing tests. The
  answer the Stage 3 spec already names is approach C, an adaptive clock offset.
  **Done when:** a test with the client stepping slightly faster than the server measures
  what input delay does over a long run, and either shows it stays bounded or a fix keeps
  it bounded without cutting a healthy jitter buffer.

### B. Missing — systems the game will need

- [x] **B1. Multi-block edits.** **Done 2026-09-17, scoped by the user to changes the
  server makes.** An explosion or falling terrain changes many blocks at once, and only
  the server does that. A player's own tools stay one edit per tick, which is all the
  scope doc asks for (PLY-04 and PLY-05 are single-block tools; NET-04 recommends batching
  edits on the wire). If a tool ever needs to change several blocks at once, say a 3-high
  dig, that is new work: prediction, legality and refusals would all have to handle
  batches. **What exists:**
  - `ApplyBlockEdits(World&, span)` applies a batch in order and returns the batch that
    undoes it.
  - `MatchServer::ApplyEdits(span)` applies a batch now. It runs no reach or overlap check,
    because a rule answers for where it puts blocks. Every change goes into the edit log,
    and the changes go out reliably in `EditApplied` messages.
  - Protocol v6: `EditApplied` carries a u32 count and a list, split at
    `MaxEditsPerMessage` (4,096 edits, about 57 KB), so no batch can reach the transport's
    limit. A player's edit is a list of one. The decoder guards the count the same way the
    welcome's does.
  - The client applies each cell the way it applies a single edit from the server. So a
    batch that lands on a cell with a pending prediction becomes the confirmed block under
    it.
  - A Sandbox debug key, `B` (single-player only), clears a radius-3 ball where you aim.
    `U` undoes the whole ball.

  **Relighting stays one cell at a time, by measurement.** On the shipped map, a radius-3
  ball (122 cells changed) takes 0.11 ms to break and 0.26 ms to undo in Release (2.1 ms in
  Debug). A radius-10 ball (2,880 cells changed) takes 2.1 ms and 3.3 ms in Release (45 ms
  and 68 ms in Debug). The test "What relighting a batch costs on the shipped map, measured"
  prints these. A single relight for the whole batch is only worth doing if a real rule
  makes batches far bigger.

  **Tests:** a batch leaves blocks and light exactly as the same edits applied one at a
  time; applying the undo batch restores both; only real changes get undo entries. The
  protocol round-trips a batch in order, and refuses a batch declaring a huge count. On the
  server, a batch reaches two clients in order and enters the log, a later joiner is
  welcomed with it, and 4,106 edits split into 4,096 + 10. Over a 166.7 ms link, a batch
  that lands on a cell with a pending prediction leaves the client matching the server.
  Three deliberate faults were each caught by their test: no logging, no splitting, and a
  client that applies only the first edit in a message. In the running Sandbox, a blast
  made a crater the player fell into ("Blasted 49 blocks ... in 1.16 ms", Debug), and an
  undo filled it back in. As with single-block undo, filling it back buries a player
  standing in the hole. The original entry follows. `BlockEdit` is one block
  (`BlockEdit.h:17`) and the protocol carries at most one edit per input, 60 a second
  (`Protocol.h:99`). Explosions, grenades and digging more than one block at a time all
  need more.
- [x] **B2. Terrain collapse** — blocks left with no support fall. **In scope by the user's
  decision, and done 2026-09-17.** Blocks that come loose disappear, the user's choice over
  moving them down to rest or animating a fall (which would need B3 first).
  **The rule, in `Cubit/Voxel/Support.h`:** a solid cell is held up when touching solid
  cells lead down to `y = 0`. Terrain is filled from y = 0 up (`TerrainGen.cpp`, `FillColumn`),
  so hills are anchored through the ground and **a dig cannot bring the world down** - the
  question the user asked first. `FindUnsupported(world, emptied)` answers for the up-to-six
  solid neighbours of each emptied cell, and nothing else: emptying a cell cannot unsettle
  what it was not touching, and filling one cannot unsettle anything.
  **No chain reactions, and not by a rule:** a search walks a whole connected piece, so
  anything resting on a piece that comes loose is part of that piece. A test pins it -
  asking again about the cells that just fell returns nothing.
  **The one case the rule cannot answer cheaply** is something enormous and genuinely
  unanchored, such as a platform built out over nothing: proving it unanchored means walking
  all of it. `MaxSupportSearch` (4,096 cells) is the cap, and past it the piece stays.
  **Two cost mistakes, both measured rather than reasoned** (one dig into the shipped map,
  Debug): a search that spread out evenly cost 2.4 ms because it walked everything within
  reach of the dig before finding the floor; ordering the neighbours so the search *climbed*
  cost 17 ms. Diving - taking the cell below first - costs 0.35 ms. Release: 0.07 ms for a
  dig, 0.12 ms for a radius-3 crater's 123 emptied cells, and 0.80 ms for the worst case, a
  3,600-cell slab walked to the cap. Well inside a 16.7 ms tick, which is why the cap can be
  as large as it is. The test "What the support search costs, measured" prints all three.
  **Server-authoritative, and never predicted.** `MatchServer` clears what a dig or a rule's
  batch leaves hanging in the same step, through `ApplyEdits`, so it enters the edit log and
  reaches every client and every later joiner. A client predicts its own dig but not the
  collapse: its world holds edits the server has not ruled on, so working it out locally
  could reach a different answer and desync. So a wall stands for about half a round trip
  after its last support goes. A collapse is not a correction - a test checks the correction
  count does not move.
  **Single-player** runs the same engine call after a dig or a `B` blast, and what fell joins
  the same undo entry, so one `U` puts back the hole and the collapse together.
  **Tests:** a pillar cut at its base comes down whole; digging into ten solid layers, and
  tunnelling through them cell by cell, brings nothing down; an arch that loses one leg
  stands on the other and comes down with the second; a piece past the cap stays and the
  same piece under it falls; water neither holds blocks up nor falls; a cell on the bottom
  layer is its own anchor. On the server, a player's dig sends the dig and then the collapse,
  logs five cells for a joiner, and tells the editor what came loose but not its own dig; a
  rule's batch carries both in one message; digging the floor brings nothing down. Over a
  166.7 ms link, a client digging a pillar's base ends up matching the server with no
  corrections. Four deliberate faults were each caught: no anchor (which also broke the
  existing dig-straight-down gate), no cap, and each of the server's two collapse hooks. In
  the running Sandbox, a five-block tower stood and then vanished when its base went, with
  "4 blocks came loose and fell" logged.
  **Left out on purpose:** falling blocks doing damage (a game rule, D-level) and any visible
  falling motion (needs B3). A placement is never checked for support, so a player can still
  build out into the air; making that illegal is a gameplay rule, and it would have to live
  in `IsEditLegal` so the client predicts it the same way. The original entry follows.
  Nothing exists. It is what makes a game Ace of Spades-like, but it is **not in the scope
  doc**, so the first step is deciding whether it is in scope. If it is: it must be
  server-authoritative, and it meets both predicted edits (Stage 5's confirmed layer) and
  relight cost.
- [x] **B3. A way to draw anything that is not a chunk.** **Done 2026-09-21**, in six
  tasks recorded in `docs/superpowers/plans/2026-09-18-non-chunk-geometry.md`.
  - `VoxelFaces::All[6]` is now the one definition of a block face — normal, corners
    and shading — that `ChunkMesher` used to own alone, plus a shared
    `ShadeVertex(color, faceShade, ao, light)`. Both meshers read one definition of a
    face rather than each keeping a copy.
  - `ModelMesher::Build(const VoxModel&) -> MeshGeometry` meshes a standalone `.vox`
    model against that same table, the same ambient occlusion and the same
    diagonal-split rule — a sibling of `ChunkMesher`, not a caller of it.
  - `Mesh` wraps live GL buffers for one upload, and `WorldScene::DrawMesh(mesh,
    transform, brightness)` draws it through the same shader as a chunk, with
    `brightness` multiplying in before the fog mix. It is only valid inside or after a
    `Render` in the same frame, because it reuses that frame's view-projection; a debug
    assert enforces this.
  - `game/assets/models/player.vox` is a placeholder, generated by a committed script
    and copied next to the exe by premake. `DrawRemotePlayers`
    (`game/GameApp/src/GameApp.cpp`) loads and meshes it once at layer construction,
    throwing if it is missing, then scales it from its own height to whatever the
    simulation says a player's height is, stands it feet-down and centred on the
    collision box, turns it by `-pose.Yaw`, and lights it with one sample of the
    world's sky light where it stands, floored at `ChunkMesher::LightFloor`.

  Team colours and a first-person held tool, the other two things this item named, are
  not part of it. See B3a and B3b.

  **Tests:** `ModelMesher` has five engine tests, and the placeholder asset has one
  game test checking it parses to the generator's exact dimensions, not a loose
  sanity range. The drawing path itself —
  `Mesh`, `DrawMesh`, and `DrawRemotePlayers` — has no automated coverage, by the same
  precedent the rest of the renderer follows: GPU output is verified by running the
  app and looking at a frame. The original entry follows. There is no `Mesh` type and
  no model loading; remote players are `DebugDraw` wireframe boxes (`DrawRemotePlayers`,
  `Sandbox.cpp:570`). Player models, a held tool and team colours all need it.
- [x] **B3a. Team colours.** **Done 2026-10-14, with D1.** Not the tint the spec was first
  designed around (a tint uniform plus a palette mask, which would have been a shader
  change): the player model is **meshed twice at load, once per team, with palette entry 2
  (the torso) swapped for the team colour** (`CubitGame::TeamModel`, in
  `game/Game/src/MatchModels.h`). `ModelMesher` already bakes palette colours, so this
  needed no engine or shader change and costs nothing per draw. `DrawRemotePlayers` picks
  the mesh from the player's team in the match state, falls back to the plain model when
  there is no state or no team, and draws nobody who is dead. A game test checks the swap
  changes entry 2 and nothing else. Checked by running: from either client, a Blue player
  wears a blue shirt and a Green player a green one, with skin, face and legs unchanged
  (screenshots from the D1 run, below). The original entry follows. B3 named this and did
  not deliver it. `ModelMesher` bakes each model's own palette colours into its vertices;
  there is no way to tint or swap a palette per team, and nothing chooses one.
- [ ] **B3b. A first-person held tool.** B3 named this and did not deliver it. Nothing
  draws anything in the local player's own view beyond the crosshair outline; a held
  tool needs its own model and its own placement in view space, not world space.
- [x] **B3c. One floor on model lighting, not two.** **Done 2026-09-27.** `ModelMesher`
  now bakes the palette colour into rgb and the raw face shade times AO into alpha, with
  no floor; models are opaque, so alpha was free. `WorldScene`'s shader takes a
  `u_ModelLighting` switch that `DrawMesh` turns on (and back off) and a `u_LightFloor`
  fed from `ChunkMesher::LightFloor`, so the number lives in one place. It floors the
  product of the baked shading and the per-draw light once, as a chunk vertex is floored.
  `BrightnessAt` returns raw sky light. Two engine cases pin the bake (rgb is the palette,
  alpha is raw: a lone voxel's bottom reads 0.60, not the floored 0.66) and the contract
  (at zero light every model face comes out at exactly 0.15; in full light nothing
  changes from before). Checked by running, with a temporary probe drawing the player
  model at light 1 and 0 side by side: the lit model is unchanged, and the dark one is
  flat at the floor and opaque. The original entry follows. B3 left model shading floored on
  the wrong term. A chunk vertex is floored once, on the finished product of face shade,
  AO and light, which is what `ChunkMesher.h:69-73` documents. A model is floored twice
  on two terms that are then multiplied: `ModelMesher` bakes
  `LightFloor + 0.85 * (shade * AO)` at mesh time, and `BrightnessAt`
  (`game/GameApp/src/GameApp.cpp`) floors the sky sample separately. In a sealed tunnel
  the product is `0.881 * 0.15 = 0.132` on an open front face and `0.4305 * 0.15 = 0.065`
  on a fully occluded bottom one, against the `0.15` a chunk face beside it is
  guaranteed. At full sky light the two paths agree exactly, so it shows only in the
  dark. No per-draw multiplier can fix it, because the baked half varies per vertex: the
  model has to bake raw `shade * AO` and the shader has to apply the floor after
  multiplying by `u_Brightness`, which means a uniform telling a model vertex from a
  chunk one. A shader change, which is why B3 did not make it.
- [ ] **B3d. A model whose footprint matches the box it is shot at.** The placeholder is
  scaled by height alone — `scale = (HalfExtents.y * 2) / model.Size.y` — so its other
  two axes land wherever the authoring happens to put them. `player.vox` is 4 deep,
  18 tall and 6 wide, and `CharacterConfig::HalfExtents` is `{0.3, 0.9, 0.3}`: at
  `1.8 / 18 = 0.1` per voxel the model comes out 0.4 deep against the box's 0.6, a third
  narrower front-to-back than what players actually shoot at, while the width happens to
  land on `6 * 0.1 = 0.6` exactly. Whoever authors the real model should author it 6
  deep and 6 wide so both axes match. Content, not code — scaling the axes
  independently would stretch the figure instead.
- [x] **B4. Text beyond the debug font.** **Done 2026-09-24**, from
  [the spec](superpowers/specs/2026-09-24-text-rendering-design.md). The UI half is now
  B4a; this is the text half.
  - `FontAtlas` bakes a `.ttf` with `stb_truetype` into one 512x512 coverage bitmap plus
    per-glyph metrics, and holds no GL object, so the suite tests it without a window -
    the `MeshGeometry`/`Mesh` split, for the same reason. `Font` is that atlas uploaded
    as a texture.
  - Two conventions are converted once, at bake time, so no caller has to know them: the
    overlay's y axis points up while stb's points down, and the engine's textures start
    at the bottom row while stb's bitmap starts at the top.
  - **A character outside printable ASCII draws a question mark.** The debug font drew a
    blank, which is how a readout could silently lose the value it existed to show. The
    fallback is the `Font` overload of `ScreenOverlay::DrawText`; the debug-font overload
    is unchanged and still blanks what it cannot draw.
  - The engine renders and the game supplies the font: `game/assets/fonts/CascadiaMono.ttf`,
    SIL Open Font License 1.1, with `OFL.txt` beside it because the license only permits
    bundling while it travels with the font. The harness keeps the code-defined debug
    font, so the engine still ships no assets.
  - **Tests:** 11 engine cases on the bake - every printable character advances the pen,
    an uncovered character falls back to `?`, measuring adds up the advances, the bitmap
    is the size it claims, something was actually drawn into it, a line is taller than
    its glyphs, the coverage expands into RGBA with the coverage as alpha, two bakes
    agree, and non-font bytes, a missing file, and a bake too large for the atlas each
    throw. 2 game cases: the shipped font bakes and covers printable ASCII, and its
    license ships with it. `Font` itself has no unit test - it needs a GL context, like
    `Mesh`.
  - `GameHudTests`' debug-font label check is retired, and with it
    `GameHudLayer::Labels` — a hand-maintained duplicate of the words the readout draws,
    which existed only for that test and could drift from the real labels. The harness's
    equivalent in `DebugFontTests` stays, because the harness still draws in the debug
    font.

  The original entry follows. `DebugFont` is a 5x7 bitmap with no
  lowercase and no J, Q, X or Z (`DebugFont.h:24`). A scoreboard and menus need more.
  Scope doc ENG-07, POL-03.
- [ ] **B4a. Widgets: panels, buttons and a screen to put them on.** Split out of B4 on
  2026-09-24. Text, measurement and quads are enough to lay out a scoreboard, so the
  missing piece is interaction: hit-testing a click against a rectangle, hover, and
  which screen has focus. Deliberately not designed in advance of the first screen that
  needs it - a pause menu and a scoreboard are D-section work, and widgets invented
  without one tend to fit neither. Scope doc ENG-07, POL-03.
- [x] **B5. Lifetimes for subscriptions and layers.** **Done 2026-09-17.** One item because
  the two halves are one bug: a layer's callback captures `this`, so a layer that could be
  removed while its subscription lived on would have the next publish call into freed
  memory. Nothing popped layers yet, so it was latent.
  - `Subscribe` now returns a `Subscription`, move-only, which unsubscribes when destroyed.
    Held as a member it ends exactly when its owner does, with nothing to remember to call.
    Marked `[[nodiscard]]`, because dropping it on the floor unsubscribes at once.
  - Publishing has two rules, since callbacks change the list they are in: one unsubscribed
    during a publish does not run in that publish, and one subscribed during a publish first
    runs in the next. Entries are marked dead and swept when the last publish finishes
    (counted, because a callback may publish), so nothing is destroyed while it is on the
    stack. `Publish` no longer copies the callback vector per call.
  - `LayerStack::Remove(Layer*)` detaches and destroys a layer; `PushLayer` and
    `PushOverlay` return the pointer to pass it. Removal and pushing are both deferred
    while a pass over the layers is running: a layer may remove itself from inside its own
    handler, stops receiving anything immediately, and is destroyed when the pass ends. A
    layer pushed during a pass joins at the end of it, and its `OnAttach` runs then, so a
    menu opened from a click first updates next frame. `Application` gained `RemoveLayer`.
  - The Sandbox's `PlayerDiedEvent` subscription is now a member, which is the one real
    caller proving the shape.

  **Tests (571 cases):** a callback stops when its subscription is destroyed while others
  carry on; a moved-from subscription ends nothing; a callback that unsubscribes another, or
  itself, and one that subscribes mid-publish; a nested publish, where the sweep waits for
  the outer one. For layers: removal detaches once and stops all four calls; self-removal
  during an event and during a fixed update; a layer removed before a pass reaches it hears
  nothing; a push during a pass joins after it, and a push removed before the pass ends
  never attaches; overlays keep their order across a removal; the destructor still detaches.
  The one that ties the halves together removes a layer that is subscribed, then publishes,
  which was the use-after-free. **Faults caught:** a bus that never marks a subscription
  dead (seven tests, and the run crashed partway - the use-after-free itself), and a stack
  that keeps calling a layer it has removed.
  **A test-writing trap worth knowing:** three of these tests failed first time because they
  read counters held inside the removed layer, which is freed by then. The counters live
  outside the layer now. The original entry follows. `EventBus::Subscribe`
  (`EventBus.h:14`) stores `this`-capturing callbacks with no way to remove them, and
  `Publish` copies the callback vector on every call. `LayerStack` can push
  (`LayerStack.h:26–29`) but never pop. Menus, map rotation and leaving a match all remove
  things.
- [x] **B6. Configuration and settings.** **Done 2026-09-21**, from
  [the spec](superpowers/specs/2026-09-21-settings-design.md). The five constants were
  not one kind of thing, and each got the fix its kind needed:
  - **Player settings** — sensitivity, field of view, window size — are read from
    `settings.cfg` beside `GameApp`, written with the defaults on first run, with
    `--sensitivity`, `--fov`, `--width` and `--height` on top. The engine parses the file
    (`SettingsFile`) and the game owns the keys, defaults and ranges (`GameSettings`). A
    bad value warns and keeps its default, an out-of-range one is clamped, and neither
    stops the game.
  - **The map** is `--map` for single-player and the harness; the server already took a
    path.
  - **The spawn hint and the default map path** each had a second copy on the server. Both
    now live once, in `game/Game/src/Maps.h`. `SpawnHintFor` falls back to the map's
    centre on a map the hint is off the edge of: the server has always accepted any map
    path, so a player could be dropped in above a column outside the world and fall
    forever.
  - **Found on the way:** `GameApp` built its camera for 16:9 regardless of the window.
    Nothing sends a resize at startup, so any other shape started stretched. It now
    uses the window's real aspect.

  **Tests:** 12 engine cases for the parser, 2 for the camera's new setters, 9 game
  cases for the policy — including that the default file reads back as exactly the
  defaults — and 4 for the maps. Verified by running: a first run writes the file; an
  edited file changes the field of view and window; a flag wins and is clamped; a bad
  line is skipped; and `--map` loads the 256 map and spawns at its centre.

  The original entry follows. Mouse sensitivity
  (`PerspectiveCameraController.h:57`), field of view (`:49`), the map path
  (`Sandbox.cpp:110`), the spawn hint (`Sandbox.cpp:87`, with a second copy in
  `Server.cpp`) and the resolution are all compile-time constants. Scope doc ENG-06,
  PLY-02, POL-04.
- [x] **B7. Audio.** **Done 2026-09-27**, from
  [the spec](superpowers/specs/2026-09-27-audio-design.md). Built and run; **how it
  sounds is still to be checked by ear**, which no script can do.
  - `AudioEngine` (`Cubit/Audio/`) is a facade over miniaudio 0.11.25. It takes mono
    `SoundClip`s, plays them positioned in the world or centred for UI, and runs a
    32-voice pool that steals the oldest. It falls back to silence when there is no
    device. Only `AudioEngine.cpp` includes miniaudio, and only the engine project has
    its include path, so a test file including every audio header is the check that
    the facade holds. Both sides include `vendor/miniaudio/miniaudio_config.h`, because
    the `MA_NO_*` options change struct layouts.
  - `AudioEngine::Offline` renders the mix into a buffer. It is how 14 engine cases test
    panning both ways, distance, 2D centring, master volume, voice stealing, voice
    lifetime, sample-rate conversion and moves on real output.
  - `MatchClient` now numbers every shot ruling and every edit it shows (`RecentShots`,
    `RecentEdits`, 32 each, 5 cases). `LastShot` alone lost the second of two rulings
    drained in one step. `DeathAnnouncer` had the same flaw, keyed on arrival tick, and
    now reads by serial.
  - The game synthesises every sound from a seed (`SoundSynth`), and decides what to
    play in `SoundCues`, which is pure logic. Other players' footsteps are inferred from
    a level pose, because snapshots carry no grounded bit. `master_volume` and
    `--volume` go through the settings path. There are 14 new game cases.
  - Scripted run: single-player and a server with two clients both opened the device
    at 48 kHz and exited cleanly, with 0 corrections over 1,092 snapshots.

  The original entry follows. No audio library in `vendor/` and no audio code. Scope doc
  POL-01, which the doc puts in the prototype band.
- [ ] **B7a. What B7 recorded rather than did.** A remote player swimming at a steady
  depth makes footsteps; the fix is a movement-state bit in the snapshot, which is a
  protocol bump. The local gunshot plays when the ruling arrives, one round trip after
  the click, matching the rule that a shot shows nothing until ruled; playing it on the
  click is a feel change for play-testing to ask for. There is no file loading until a
  real sound exists, and there is one volume, with no separate effects and UI volumes.
- [x] **B8. A separate game target.** Done 2026-09-18, in seven tasks recorded in
  `docs/superpowers/plans/2026-09-17-b8-engine-game-split.md`. The engine holds no game
  numbers: health, damage, shot range, fire rate and dig reach became a `MatchRules` value
  the game supplies. The Sandbox became an engine-only harness, and the game — the player,
  tools, shooting, the HUD, the client wiring, the server, the map generator and its own
  suite — moved under `game/`, so a repository split is a directory move. Each project now
  describes itself in a `premake5.lua` beside its own sources.
  `TerrainGen` stays in the engine even though the battlefield it draws is the game's
  content, because `SpawnFinderTests`, `MapHashTests` and `VoxWriterTests` all build their
  worlds with it. Moving it game-side is its own item, worth doing only if the engine is
  ever shipped without the game's terrain — the tests would need a world builder of their
  own first.
- [x] **B8a. The maps are on the wrong side of the split.** **Done 2026-09-21.** The
  decision below turned out not to be one: generating the map is *cheaper* than reading
  it (about 0.3 s against 0.9 s in Debug), and only one test ever needed a real file for
  its own sake, so the engine got both — generated worlds where a test just needs a big
  one, and small committed fixtures where the file format is the point. Nothing on the
  engine's side reads `game/` now.
  - **Three tests** (the relight and support-search costs, and the 512 spawn) build their
    world with `ShippedBattlefield()` in `Tests/src/TestMaps.h` instead of loading it.
  - **The stitching test** read the 512 battlefield and compared 16.7M cells against the
    generator. It now reads `Tests/fixtures/stitched.vox`: 1.7 KB, four models, a dozen
    voxels each with its own index, placed on both sides of both seams. Its generator is a
    skipped case beside it. Mutated twice — tiles swapped between axes, and every
    non-origin tile placed a block out — and it failed both times.
  - **`starter.vox`** moved to `Tests/fixtures` with its script; nothing in the game used it.
  - **The game's suite** gained the two checks only the game can make: its 256 map's size,
    and that its `battlefield512.vox` is exactly `TerrainGen`'s 512 output. That second
    check is what makes generating the map on the engine side honest.
  - **The harness** writes its own map on first run with `TerrainGen` and `VoxWriter`, and
    the asset copy is gone from `Sandbox/premake5.lua`. It still *loads* the file rather
    than generating straight into a `World`, because its load session is how
    [performance.md](performance.md) is reproduced, and those are figures for reading a
    real `.vox`. Generation happens before the session opens. Verified by running with the
    borrowed assets moved away: the map it wrote is byte-identical to the game's (`cmp`),
    and `profile-load.json` still holds `LoadFile`, `Parse` and `BuildWorld` with no
    generation in it.

  **Found on the way, and fixed with it:** two engine cases — the starter map, and the
  committed 256 battlefield's size — tried only the repo-root path and `return`ed when
  it was missing. The build runs the suite from `Tests/`, so both ran **zero assertions
  in every build** and reported green. Measured, not inferred: 0 assertions from `Tests/`,
  3 from the root. Paths are now absolute, baked in by premake (`CB_TEST_FIXTURES`,
  `CB_GAME_ASSETS`), and every file-reading case `REQUIRE`s its file instead of skipping.

  The original entry follows. `Sandbox/premake5.lua` copies
  `../game/assets` next to the harness, and six engine test files open
  `game/assets/maps/*.vox`. The code splits cleanly; the content does not, so
  `git subtree split -P game` would take the harness's and the suite's maps with it. Either
  give the engine side its own fixture maps, or have the harness and those tests build
  their worlds with `TerrainGen` instead of loading a file — which would cost `.vox`
  loading its real-file coverage, so it is a decision, not a chore.
- [x] **B8b. A player dies before the game starts.** **Done 2026-09-21.** Nothing was
  reaching the bus by accident: `GameApplication`'s constructor published a literal
  `PlayerDiedEvent{ 1, 2 }`, which is exactly the "Player 1 was defeated by player 2" in
  the log. It was added by `77b71c3` to demonstrate the new event bus and carried into the
  game by the split, and it was the only `Publish` call anywhere in `game/` or `Sandbox/` —
  so the bus's one demonstration was a fake one.
  - Deleting it alone would have left `PlayerDiedEvent`, the subscription and `OnPlayerDied`
    as dead code, so the real signal was wired up instead: the server already rules on
    deaths, and `MatchClient::ShotReport` already carries `Killed` and `Victim`.
  - `CubitGame::DeathAnnouncer` (`game/Game/src/DeathAnnouncer.h`) turns those rulings into
    at most one announcement each. It exists because `LastShot` deliberately HOLDS the most
    recent ruling so its impact marker can be drawn for many frames — so a caller that
    published whenever it saw a kill would announce the same death every frame of that
    window. It lives in `Game/` rather than `GameApp/` because `GameTests` compiles
    `Game/src` and not `GameApp/src`: logic left in the executable cannot be tested.
  - Published from `OnFrameUpdate`, not from `DrawShots` which reads the same ruling:
    `DrawShots` gives up early once the marker's window has passed, so a frame lost to a
    stall would drop the announcement with it. A marker may be missed; a death may not.

  **Tests (5 cases, game suite):** a shot that killed nobody announces nothing; a killing
  shot names the victim and the killer the right way round; the same ruling held across
  frames announces once; a later death still announces; and a death on tick zero announces
  — that last one pins the sentinel, since an announcer remembering "none yet" as zero
  would swallow the first kill of a match.

  **Verified by running:** the pre-fix log
  (`Game-20260921-083901`) has the death line one second after "Application created"; the
  post-fix run goes straight from "Application created" to "Engine running".
- [x] **B9. Step-up.** **Done 2026-09-24.** Split from crouch, which is now B9a: step-up
  needed no input, no wire change and no hitbox change, where crouch needs all three.
  - `CharacterConfig::StepHeight` (1 block; zero switches it off) and, in `Step`, a walk
    that was blocked horizontally is retried from where it began as three collision-
    resolved legs — up by the step height, across by the same horizontal motion, down
    again — and taken only if it ends grounded and gained more ground than the blocked
    walk did. Headroom needs no check of its own: with a ceiling in the way the rise is
    stopped short and the walk across is blocked exactly as it already was.
  - Only from standing and only on land. A character pressed against a ledge while
    falling would otherwise ride up it, and a swimmer already moves freely.
  - **Tests (5 engine cases):** climbs one block; does not climb two; does not climb into
    a gap it would not fit in, and is never left inside a block; a zero step height walks
    into the ledge as before; and a falling character does not climb the ledge it is
    pressed against. The prediction and lag-compensation suites replay movement through
    this same code, so their staying green is the check that client and server agree.
  - **Mutation-tested**, and it found a vacuous test: the airborne case originally started
    far enough back that the character never reached the ledge, so removing the grounded
    guard broke nothing. Started flush against the face it now kills that mutation. Two
    further mutations (doubling the rise, and stepping across without collision) kill the
    two-block and headroom cases.
  - The banks of the river are one block, so swimming now gets you out of the water. That
    is the feature working, but it does change how the map plays.
- [x] **B9a. Crouch.** **Done 2026-09-27.** Hold Left Ctrl. `CharacterInput::Crouch` asks
  for it, and the controller shrinks the box from 1.8 to 1.2, from the top so the feet stay
  put. It walks at 2.5 instead of 5 and puts the eye 0.2 below the top of the box. It stands
  back up only when the taller box fits, which in practice only refuses mid-air: floors and
  ceilings are whole blocks, so any gap that fits 1.2 fits 1.8, and crouch is a smaller
  target, not a way under anything. `InterpolatedEye` mixes each end's own eye height, so
  the view moves down smoothly.
  - **The rewind judges the box the target had then.** `HitboxHistory` stores each tick's
    box, not just its position, and `BoxAt` lerps the corners, so across a crouch the feet
    stay put and only the top moves. Before, every rewound box was rebuilt from the
    target's current size.
  - Protocol 7. The input's Jump byte and the snapshot's Grounded byte became flag bytes,
    each with a crouch bit, so no packet grew (a snapshot entry is still 37 bytes). The
    client reconciles crouch with the rest of its state, and `PoseOf` lerps a 0..1 `Crouch`.
  - A crouched remote player is the standing model squashed to 1.2. A real crouching pose
    is content, alongside B3d.
  - **Tests:** 9 new engine cases. 5 on the controller: crouch lowers head and eye with
    the feet fixed, crouch speed, standing back up, staying crouched without headroom,
    and `SetState` restoring it. 1 on the history, that the box has the size it had then.
    2 on the wire, every flag combination in each byte. 1 end to end: two clients and a
    server, where the server steps the crouched box, rewinds the earlier tick at 1.8 and
    now at 1.2, the crouching client makes no correction, and the other client's pose
    reads crouched and then standing again. Mutation-checked: dropping the headroom test,
    recording the standing box, and not sending the bit each turn a test red.
  - Checked by running, with a temporary probe that forced crouch: POS dropped 26.9 to
    26.6 with the player still grounded, the view lowered, and a standing and a squashed
    model stood side by side on the same ground.

  The original entry follows. Split out of B9 on 2026-09-24 because it is a different size of
  job. It needs a bit in `CharacterInput`, which crosses the wire verbatim, so a protocol
  bump; stand-up-blocked handling; and — the part that is easy to miss — a box height per
  sample in `HitboxHistory`. The server rewinds a player's position for lag compensation
  and reconstructs the box with the character's *current* half extents
  (`MatchServer.cpp:648`), so a crouch that shrinks the box would rewind the wrong shape:
  a player who crouched after being shot at would be judged at standing height.
  Scope doc PLY-01.

### C. Known and parked — do each, or drop it on purpose

- [x] **C1. GPU buffers reallocated on every remesh** — **Done 2026-09-27, as a different fix.** Release load
  meshing went from 6.4-8.0 s to about 0.9 s: `WorldRenderer::Update` now meshes within its
  4 ms budget and uploads afterwards, so the driver sync that the first GL name call of a
  frame waits on is no longer charged to meshing. Verified by three timed Release loads,
  one Debug load (unchanged, meshing-bound) and a screenshot with the same face and chunk
  counts as before. No unit test: `WorldRenderer` needs a GL context. Full numbers and
  the spike that found it are in [performance.md](performance.md) under P4. **Rescoped 2026-09-27.** Measured
  first: reuse is worth about 0.03 ms a chunk, so buffer reuse is dropped on purpose. What
  the measurement found instead, a chunk's FIRST upload costing 1-2 ms in Release (2.8-5.5
  s of pop-in at load), becomes a spike: find why, and try cheap fixes. Numbers in
  [performance.md](performance.md) under P4. P4 in
  [performance.md](performance.md), low priority, open.
- [x] ~~**C2. One draw call per chunk**~~ — **Dropped 2026-09-27, on purpose.** About 930
  draws a frame at 140+ fps on fixed-size maps, with no measured cost. Batching would
  also fight the per-chunk frustum cull that decides what is drawn. Reopen it with a
  profile that shows draw submission mattering. P5, low priority.
- [x] ~~**C3. Threaded meshing**~~ — **Dropped 2026-09-27, on purpose.** Measured: meshing
  the whole map is about 5 s in Debug but 0.4 s in Release, so only Debug iteration would
  gain, and threading World reads against edits was the riskiest change left. Reopen it
  if a bigger map makes Release meshing matter. About 5 s of debug meshing spread across frames; the last
  performance item with real leverage.
- [x] ~~**C4. Render targets.**~~ **Dropped 2026-09-27, on purpose:** nothing in the scope
  doc's prototype band needs them, and flat colour is the look. Reopen it for the first
  effect that needs one. No framebuffer objects anywhere, so no post-processing or
  shadows; underwater fog tints geometry but not the sky.
- [x] **C5. An asset layer.** **Paths done 2026-09-27; the rest dropped on purpose.** `Paths.h`
  gives `ExecutableDirectory`, `EnterExecutableDirectory` and `FromLaunchDirectory`. Sandbox,
  GameApp and Server call `EnterExecutableDirectory` first in `main`, before the crash
  handler and logger, so assets, settings, logs, dumps and profiles are all beside the
  executable. A `--map` path is taken from the launch directory when the file exists there,
  and otherwise falls through to the executable's, so old scripts still work. MapGen is left
  alone, because the file it writes should follow the shell. GameApp now logs the
  absolute path of the map it loaded, as the harness already did. Tests: 3 engine cases
  (the directory holds `Tests.exe`; entering it reports where it came from; `--map`
  resolution both ways and for an absolute path). Checked by running: all three apps
  started from a scratch directory exited 0 with their logs beside the executable and
  nothing written to the launch directory, and `--map mine.vox` loaded the launch
  directory's copy while `--map assets/maps/starter.vox` loaded the shipped one.
  Original split note: **Split 2026-09-27.** To do: resolve assets and settings
  against the executable rather than the working directory, because launching from
  anywhere else aborts in a way that looks like a render bug. Dropped on purpose: shaders
  in files and image decoding, until something needs them. Shaders are string literals in Sandbox sources
  (`Sandbox.cpp:189`), nothing decodes an image file, and paths are working-directory
  relative.
- [x] ~~**C6. Debug draw's two left-outs**~~ **Dropped 2026-09-27, on purpose:** GL core has
  no wide lines, so thick lines would mean drawing quads, and nobody has needed either
  since August. From 2026-08-22: a `Frustum` helper and thick
  lines.

### D. Game-layer items raised in the same audit

Not engine work, recorded here so they are not lost. They belong to the match-rules arc
or just after it.

- [x] **D1. Match rules:** **Done 2026-10-14: capture the intel**, in fourteen tasks
  recorded in `docs/superpowers/plans/2026-09-27-match-rules-ctf.md`, against the spec
  `docs/superpowers/specs/2026-09-27-match-rules-ctf-design.md`. `Server.exe` plays it.
  - **The engine gained a hook and knows nothing of what it means.** `GameMode` and
    `GameModeHost` (`Cubit/include/Cubit/Net/GameMode.h`): `MatchServer` takes an optional
    game-supplied mode and calls it at join, leave, damage, kill, command and every tick.
    **A null mode keeps the old behaviour exactly** — a joiner appears at the constructor's
    spawn and a kill respawns on the same tick — so every existing construction site and
    test is unchanged. The engine names no team, intel or phase.
  - **Dead is a state.** `MatchState` holds who is alive. A dead player is not stepped,
    cannot be shot, is out of the rewind history and has edits and shots refused, but their
    inputs are still acknowledged. The snapshot's flag byte carries an alive bit (the entry
    stays 37 bytes); `MatchClient` mirrors it for every player, the local one included, and
    reads the local player's previous alive state first, so the first snapshot alive again
    is taken as a respawn teleport rather than a correction.
  - **Protocol 8.** `GameState` (10) carries the mode's bytes to everyone when the mode says
    they changed; `GameCommand` (11) carries a client's bytes to the mode; `Welcome` carries
    the current state, so a late joiner starts from the match as it stands (NET-07). Both
    state paths are capped at 4096 bytes. `MatchServer::ResetWorld` puts every edited cell
    back as one batch.
  - **The rules are the game's:** `CtfRules`, `CtfState` (with its own versioned encoding)
    and `CtfMode` in `game/Game/src`. Joiners balance onto the smaller team and F2 asks to
    switch; warmup until both teams have a player, a 10 s countdown, first to 3 captures or
    the most after 20 minutes, a 15 s result, then the same map resets. The intel is picked
    up by an enemy, carried, dropped where its carrier dies, returned by an owner's touch or
    after 30 s, and captured at the carrier's own home spot. Respawns wait 5 s, with 2 s of
    spawn protection and no friendly fire.
  - **The client shows it:** team colours (B3a), the two intels as 0.6 m cubes, a score
    line and phase line at the top, a centre line (`YOU HAVE THE INTEL - RETURN TO BASE`,
    `RESPAWN IN n`), the team under the debug readout, an event feed top right, a Tab
    scoreboard, and six synthesised cues. While dead, input stops and the camera stays
    where you fell.
  - **Decided during execution:**
    - The server does not resend the match state every tick an intel is carried. It
      broadcasts on pickup, capture, drop and return only. A client draws a carried intel
      from its carrier — `PoseOf` for a remote carrier, and not at all for the local one,
      who knows they have it — never from the state's stored position, which goes stale.
      It sits on top of the carrier's head, not on their back as the spec said.
    - `MatchClient::ServerTick()` already existed and was kept. It trails the server by
      about one tick, and the HUD's countdowns read it as it is.
    - The dropped-intel timeout test uses its own 100-tick return time: the plan's version
      ran 1799 ticks inside a 1000-tick test match, which had ended and reset first.
    - Team colours are a palette-swapped mesh per team, not the tint first designed; see B3a.
  - **Tests:** the engine suite went from 649 to 669 cases and the game suite from 44 to 80,
    all passing. The engine covers the mode calls, dead players, the alive bit, commands,
    state reaching every client and a late joiner, `ResetWorld`, and no correction at a
    respawn; the game covers balancing, switching, spawning, every phase, every intel
    rule, the state's encoding, the HUD's text and the scoreboard's rows.
  - **Checked by running, 2026-10-14:** a server and two clients, with temporary triggers
    (removed before the commit) that shortened the match to 60 s, forced a pickup at tick
    600, moved the players into each other's view, and killed the carrier at tick 1200.
    All three processes exited 0 in each of the three runs. What the screenshots showed:
    the score line `BLUE 0 - 0 GREEN` centred at the top with `STARTS IN 1`, the clock,
    then `DRAW` under it; the team line under the debug readout and the feed top right,
    none of them overlapping; a Blue carrier with the green intel on top of its head, seen
    from the Green client, while the carrier's own screen showed `YOU HAVE THE INTEL -
    RETURN TO BASE` and no intel; the dropped intel on the floor where the carrier died,
    with the dead client's camera held there under `RESPAWN IN 4` and its body not drawn
    on the other client; the intel back at home, sitting on the fort floor; the
    scoreboard panel with both columns in team colours and the local row in yellow; and
    after the reset both players back at their bases counting down again. The only
    corrections logged were at the triggers' own mid-life teleports and at the match
    reset (see D1a). F2, Tab and the sounds cannot be driven by a script, so those wait
    for a hand-played match.
- [ ] **D2. Tool slots.** Dig, place and fire are three mouse buttons; the scope doc wants a
  shovel, a build tool and a weapon that switch cleanly. PLY-04, PLY-05, PLY-07.
- [ ] **D3. Ammo, reload and spread** for the hitscan weapon. PLY-03.
- [ ] **D4. Forts that scale with the map.** `FortEdgeOffset = 8` is absolute
  (`TerrainGen.cpp:15`): on the 512-wide map the forts are 10-block specks at the edges.
- [x] **D5. Team-aware spawning.** **Done 2026-10-14, with D1.** `TerrainGen::FortCentres`
  exposes the two fort centres the generator already computed, so the game places bases
  where the forts are rather than on a second copy of the arithmetic. Blue owns the low-x
  fort and Green the high-x one. Every spawn runs `FindSpawn` near the team's fort centre
  against the current world, so a dug-out base still spawns (GAM-02); if nothing is found
  the search widens to the map centre and logs, and a player is never left unspawned.
  Game tests cover the spawn landing at your own base after the delay and the search
  still working once the base is dug out. In the run, Blue spawned at 8.5, 15.9, 256.5 and
  Green at 503.5, 15.9, 256.5, with no spawn warning in the server log. The original entry
  follows. One authored spawn column for everybody.
- [ ] **D1a. What D1 recorded rather than did.**
  - _Fixed 2026-10-14, in the final review's fix pass:_ the match reset's correction (the
    reset and now the match start hold everyone dead for `CtfRules::ResetHoldTicks`, a
    second, before the respawn at base. A single tick dead, which this entry used to
    suggest, would not have fixed it: inputs a client sent before it saw itself dead
    reach the server after the respawn, and the one dead snapshot can be lost on the
    unreliable channel), a respawn not replaying unacknowledged inputs, a remote drawn at
    their body for 100 ms after respawning, an emptied server keeping its match, an
    intel left hanging in mid-air, one left carried through the end screen, and C4275 on
    `MatchServer`. A game test now plays a whole match over the loopback and checks that
    neither client counts a correction.
  - **Warmup edits carry into the match.** The world is reset at the end of a match, not
    at its start, so whatever was dug or built in warmup is there when it goes active.
  - **Team switching has no cooldown.** A player on the larger side can switch back and
    forth.
  - **`GameApp.cpp` is about 1576 lines.** Its match presentation (`PublishMatch`, the
    match members, `DrawIntels`) is the obvious thing to extract.
  - **C4275 on the `Transport` subclasses** (`EnetTransport`, `LoopbackTransport`,
    `SimulatedTransport`), which derive from the unexported `Transport`. Silence it beside
    C4251 as `MatchServer.h` now does.
  - **The forts' colours fight the teams'.** The map's low-x fort, Blue's, is red, and the
    high-x one, Green's, is blue, so a Green player stands in a blue fort. `TerrainGen`
    content, which D4 will touch anyway.
  - **A team spawns on its own intel.** The spawn and the intel's home are both the fort's
    centre column, so a defender respawns standing on the intel, and the attacker who
    reaches it does so in the middle of the enemy's spawn. A design question for the first
    real matches.
  - **Still owed: a real match played by hand.** F2, Tab and the six sounds have never been
    used by a person.

## What Cubit is today

_Rewritten 2026-09-16 (A6); the sections after this one are the history of how it got
here._

A voxel engine with networked multiplayer. You load a map, walk, swim and jump under
gravity with collision, place and break blocks, and shoot — alone, or in a match against
a headless authoritative server, with your own movement and edits predicted and shots
lag-compensated. What exists:

- **Platform / core loop:** `Application`, `Layer`/`LayerStack`, `Window`, `Input`,
  `EventBus`, a fixed 60 Hz step (`FrameClock`) with interpolated rendering, timestamped
  logging to console and file, a crash handler (stack + minidump), a profiler, asserts.
- **Rendering:** OpenGL context (3.3 Release, 4.3 Debug), vertex/index buffers,
  `VertexArray`, `Shader`, `Texture2D`, ortho + perspective cameras, `Renderer`,
  `WorldRenderer` (per-chunk meshes, budgeted remeshing, frustum culling, transparent
  pass), `DebugDraw`, HUD text (`DebugFont`, `HudLayer`).
- **Voxel systems:** `Chunk`/`World` (fixed chunk grid, palette-indexed blocks, sky
  light), `ChunkMesher` (neighbour-aware, face-culled, per-vertex AO), `SkyLight`,
  `VoxelRaycast`, `VoxelCollision`, `BlockEdit` (edits as values with inverses),
  `CharacterController`, `FindSpawn`.
- **Networking:** `MatchState`, `Transport` (ENet, loopback, simulated bad network),
  `MatchServer`, `MatchClient` (prediction, reconciliation, interpolation, predicted
  edits, lag-compensated hitscan), `Server.exe`, `Sandbox --connect`.
- **Content pipeline:** `VoxLoader` (load `.vox`, multi-model stitching), `VoxWriter`
  (save `.vox`), `TerrainGen` + `MapGen` (procedural map generation). See
  `docs/superpowers/specs/2026-07-25-battlefield-map-design.md`.
- **Tests:** 524-case doctest suite (`Tests/`) run as a build step, netcode included.

The voxel engine and the netcode are both built. What stands between this and the game
is the punch list at the top of this page: the remaining robustness items, then the
systems a game needs that a sandbox never asked for — multi-block edits, drawing things
that are not chunks, text and UI, configuration, audio and a separate game target.

## Remaining engine systems

Ranked by leverage. Performance items are detailed in
[performance.md](performance.md).

### Performance / scale
1. ~~**Threaded / amortized meshing**~~ **DONE 2026-07-25** — `WorldRenderer::Update`
   meshes at most a per-frame budget of chunks instead of the whole world at load.
   True threading remains deferred.
2. ~~**Frustum culling**~~ **DONE 2026-07-25** — `WorldRenderer::Render` tests each
   chunk's world-space AABB against the camera frustum before submitting.
3. ~~**Greedy meshing**~~ **TRIED AND REJECTED 2026-08-06** — built, measured, and
   reverted. It cut geometry 20.7% but doubled meshing time in both Debug and
   Release, and draw calls are one per chunk either way, so the geometry saved
   never reached the frame time that would have to pay for it. Full numbers and
   reasoning in [performance.md](performance.md) P3.

### Visual quality
4. ~~**Lighting / ambient occlusion**~~ **DONE 2026-07-26** — per-vertex corner AO
   plus sky light propagated through the world (`SkyLight::PropagateAll`/
   `Repropagate`) replace the old fixed per-face shading constants.
5. ~~**Transparency / alpha blending**~~ **DONE 2026-08-08** — palette alpha marks
   a block non-opaque *and* non-solid. The mesher splits chunk geometry and the
   renderer draws the transparent set back to front; collision passes through
   water while the editing raycast still stops at it, so the river is something
   you wade into and can still dig out.
   Solidity is derived from alpha, so a block that is see-through is also
   walk-through. Glass — non-opaque but solid — is deliberately not expressible;
   adding it means giving solidity its own table and source, which changes how
   the table is filled and no call site.

### Format / smaller gaps
6. ~~**Multi-model stitching**~~ **DONE 2026-08-11** — `VoxLoader::Parse` collects
   every `SIZE`/`XYZI` pair, resolves each model's origin by walking the
   `nTRN`/`nGRP`/`nSHP` scene graph, and flattens the union into one dense
   `VoxModel`; `VoxWriter::Write` does the inverse, cutting a model larger than
   256 into a uniform 256 grid of tiles placed by a generated graph. A model that
   still fits in one `.vox` takes the old path and produces byte-identical
   output. `MaxDimension = 256` now bounds a single model, never the world.
   `Sandbox/assets/maps/battlefield512.vox` is 512×64×512 across four models and
   is what the Sandbox loads.
7. ~~**World persistence**~~ **DONE 2026-07-31** — `ToVoxModel` plus
   `VoxWriter::WriteFile` write an edited world back to `.vox`; the Sandbox binds
   it to `F5`.
8. ~~**Camera aim API**~~ **DONE 2026-08-16** — `PerspectiveCameraController::SetRotation`
   aims the camera through the controller that owns yaw and pitch (setting the camera
   directly works only until the next mouse move recomputes from the controller's
   stale copy), and `PerspectiveCamera::YawPitchToward` derives that pair from a point
   to look at, inverting the convention that makes `-90°` mean `-z`. Alongside them,
   `FindSpawn` (`Cubit/Voxel/SpawnFinder.h`) resolves an `x,z` hint into a standable
   position: it takes the first solid block from the top of a column, stands the box
   on it, rejects a surface under water, and spirals outward through rings of
   increasing Chebyshev distance when a column will not do. The Sandbox composes the
   three — resolve the ground, face the map centre level with the eye.

### Likely non-goals (given the flat-colour, fixed-map aesthetic)
- Per-block **textures** (blocks are palette colours by design).
- **LOD / streaming** (maps are a fixed known size — this is why `World` is a fixed
  grid).
- ~~**Audio** (belongs with gameplay, not the core engine).~~ Reversed by B7: the engine
  plays sound and the game decides what to play, the same split as text.

## The "finish the engine" arc

A bounded sequence — genuinely finishable, not endless:

1. ~~**Amortized meshing + frustum culling**~~ **DONE 2026-07-25** — the map now
   ships at 256×64×256 and loads without a stall. Threading still deferred.
2. ~~**Ambient-occlusion lighting**~~ **DONE 2026-07-26** (the visual leap).
3. ~~**Transparency**~~ **DONE 2026-08-08** (opacity 2026-08-06, solidity 2026-08-08).
4. ~~**Greedy meshing**~~ **TRIED AND REJECTED 2026-08-06** — see P3.
5. ~~**Multi-model stitching**~~ **DONE 2026-08-11** (full AoS-scale maps).

**The arc is complete, and so is the engine gap list.** Item 8, the camera aim API,
closed on 2026-08-16 — the last thing on this document that was still open. Picking a
spawn used to mean searching for a spot whose view along the camera's fixed `-z`
facing happened to be worth looking at, and getting it wrong rendered a black screen
that read as a rendering bug. A spawn now finds its own ground and its own facing.

What is left is **P8 — load cost**, and then gameplay. P8 was measured on 2026-08-16
and turned out not to be the problem it was written up as: the documented fix was
threading the mesher, but meshing was only 15% of load while `SkyLight::PropagateAll`
was 57%. Rewriting the flood as a downward column scan took it from **19.6 s to 3.7 s**
in a debug build and **halved total load** (33.1 s → 17.2 s), with the resulting light
proved identical cell for cell against a reference implementation.

The largest remaining piece is now **`parse` + `BuildWorld` at 49% of debug load**,
which has never been optimised. See [performance.md](performance.md) P8 and the
[load-cost breakdown](superpowers/investigations/2026-08-16-load-cost-breakdown.md).

**Load is finished, 2026-08-27.** Four fixes in one day took debug load from 33.1 s
to **1.42 s**, a 96% cut: P9 read the map file in one call instead of a byte at a
time, P10 stopped `BuildWorld` marking six million chunks dirty redundantly, and P11
moved sky light off `World`'s divide-and-modulo addressing onto a flat padded array.
What makes this the end of the arc rather than another inversion is that **no phase
dominates any more** — the file read, `BuildWorld` and `PropagateAll` are within
1.3x of each other and none is doing anything obviously wasteful. Every previous
round was found by one phase being three to twenty times the others.

Each of those three rounds also began by correcting a written prediction on this
page or `performance.md`, which is the durable lesson: P8 predicted threading the
mesher and the cost was the flood; P10 predicted ~130 ms and got 427; P11's own
entry predicted the scan dominated and it was the flood, at 51%. Every one of those
was inferred from a timer wrapped around too much at once. **Measure the phase you
are about to change, not the function containing it** — the profiler exists now, so
this costs one build and one run.

The largest single cost in getting a map on screen is now **meshing**, ~5 s in a
debug build, which is larger than the whole of load. It does not stall — the 4 ms
budget slice spreads it over frames — but it is the half-minute of the world
visibly building itself around you. That is P1's remaining half, and threading it
is the only performance item left with real leverage.

**What the greedy-meshing attempt taught us.** The ordering note above said AO
should land before greedy meshing, so the merge criterion could be written
AO-aware from the start. That was right as far as it went, but it understated the
consequence: requiring matching AO *and* light does not merely complicate the
merge criterion, it removes most of the opportunity. Per-vertex shading and greedy
meshing are close to mutually exclusive on lit outdoor terrain — the faces worth
merging are the ones a shading gradient disqualifies.

Worth remembering before adopting another technique whose headline figure comes
from engines with flat-shaded faces.

## Beyond the voxel engine — gaps found 2026-08-20

Everything above is about voxels: meshing, lighting, load time, map format. That
list is genuinely nearly closed. What follows is the other axis — the systems a
multiplayer FPS needs from an engine that a single-player voxel sandbox never
asked for. None of it is on the arc above, because the arc was scoped to voxels.

**These are candidates, not a plan.** Recorded so they are not rediscovered, and
deliberately split by whether they get more expensive to delay.

### Worth doing before gameplay

Only three, and each for a specific reason rather than general tidiness.

1. ~~**Fixed timestep, and a delta-time clamp.**~~ **DONE 2026-08-22** — a new
   `FrameClock` turns the variable wall-clock frame delta into a whole number of
   fixed 1/60s steps plus an interpolation alpha, capping surplus at 5 ticks per
   frame; a stall past that cap is discarded rather than repaid, so a long hitch
   skips wall-clock time instead of draining in slow motion — the clamp problem
   named above is handled by construction rather than by a separate check.
   `Layer::OnUpdate` was removed outright rather than redefined, split into
   `OnFixedUpdate(Timestep)` for simulation and `OnFrameUpdate(Timestep)` for
   per-frame work, with `OnRender` gaining an `alpha`; removal was deliberate —
   redefining in place would have left every existing override silently running
   on the wrong clock, where removal forced each call site to say which one it
   wanted. `Application::Run` fans out the tick loop outer and the layers inner,
   so every layer takes one step before any layer takes the next. The Sandbox
   camera now interpolates between the previous and current fixed-step player
   position by `alpha`, with every discontinuous move (spawn, F9 reload, and
   the like) routed through a `TeleportPlayer` helper that snaps both positions
   so they are never interpolated through. There are three call sites — the
   constructor, the fall reset, and `LiftPlayerClearOfTerrain` — the last of
   which used to produce two separate outcomes (the lift result and the
   solid-column fallback) before this rewrite collapsed them into one
   teleport; that rewrite is also what closed the last gap, because the old
   version mutated `m_PlayerPosition` in a loop and would have left the
   previous position stale after an F9 reload. On screen at 144 fps against
   the 60 Hz tick, frames outrun steps by roughly 2.4x, so most frames run
   zero ticks and `STEPS` is seen alternating between 0 and 1 — roughly 0, 0,
   1 repeating — rather than sitting at a steady 1.
   Two checks remain unverified rather than passed, because keyboard input
   cannot be delivered to the window from a script: jumping and dragging the
   window while airborne (confirming no snap to the ground on release), and the
   F9 reload path (confirming the player stays put with no camera smear). Both
   are left for the user to check by hand.

   What this item does not do is bind input to the numbered ticks a client
   predicting its own movement would replay — the fixed step is the
   precondition for that, not the prediction itself, and that binding belongs
   with the `BlockEdit` value type below (item 3), once an edit is a piece of
   data rather than a direct call.

2. ~~**Debug line and box rendering, plus a `KHR_debug` callback.**~~ **DONE
   2026-08-22** — a `DebugLineBatch` accumulates line and wireframe-box
   geometry on the CPU with no GL headers in sight, so it is unit tested
   rather than eyeballed; the test that actually matters checks that each of
   a box's 8 corners has edge-degree exactly 3, because a wrong edge table
   still produces 24 vertices all sitting on real corners, so neither a count
   nor an on-a-corner check would have caught it (mutation-tested by breaking
   an edge and watching degrees come back 4,4,2,2). `DebugDraw` wraps one
   batch plus lazily created GPU resources behind static calls, so
   `SpawnFinder` and `VoxelCollision` can draw without a renderer reference
   and `Cubit/src/Voxel/` stays GL-free; the flush is explicit and takes a
   camera rather than running automatically at end-of-frame, because
   `HudLayer` leaves an orthographic matrix current when it renders last, and
   an implicit flush would have drawn world-space lines in HUD screen space.
   The Sandbox now outlines the voxel the edit ray is aimed at, using the same
   ray the editing path uses — confirmed on screen as a wireframe box
   correctly occluded against neighbouring blocks, with no z-fighting.

   The design had argued for keeping the 3.3 context and probing
   `glDebugMessageCallback` for null, reasoning that most drivers expose
   `GL_KHR_debug` even on 3.3. That was wrong, and not for a driver reason:
   GLAD had been generated without the `GL_KHR_debug` extension, so
   `glad_glDebugMessageCallback` is only ever assigned inside
   `load_GL_VERSION_4_3`, which returns early below a 4.3 context. On a 3.3
   context the pointer is null on every driver regardless of what the driver
   actually supports — there was no probe that could have succeeded. Debug
   builds now request a 4.3 core context while Release keeps 3.3, shaders
   stay `#version 330`, and the log confirms `OpenGL debug output enabled`
   with zero driver messages since.

   Left out: a `Frustum` debug helper, because Cubit's `Frustum` stores six
   planes rather than eight corners and recovering corners means intersecting
   plane triples; and thick lines, which need quad expansion since
   `glLineWidth` above 1.0 isn't supported in core profile.

3. ~~**A `BlockEdit` value type.**~~ **DONE 2026-08-22** — `BlockEdit` is one
   block and one position, applied through `ApplyBlockEdit(World&, const
   BlockEdit&)`, which returns `std::optional<BlockEdit>` — the inverse —
   rather than the design carrying a `Previous` field: a client sending an
   edit cannot honestly report the previous block, it only believes it knows,
   so the previous value comes back from applying instead. Applying also
   relights, calling `SkyLight::Repropagate` before returning, so an edit is
   one operation rather than a ritual whose second half every caller has to
   remember — a caller that forgot would produce wrong light that reads as a
   lighting bug, not a missing call. An out-of-range position returns
   `nullopt` rather than throwing the way `World::SetBlock` does, because once
   an edit is data that can arrive from a file or a socket, a bad coordinate
   is malformed input rather than a caller bug; and a no-op — setting a block
   to what it already is — is rejected the same way, which is what keeps undo
   meaningful: an inverse that does nothing when popped would make the player
   press `U` twice for one change.

   The Sandbox proves the seam rather than just compiling against it:
   `SandboxLayer` now routes its edit through `ApplyBlockEdit` instead of
   calling `World::SetBlock` directly, and keeps the returned inverses on a
   256-deep undo stack popped by `U`, cleared on reload because those
   inverses describe a world that no longer exists. Ten unit tests back
   it, and the one that actually carries the design builds a sealed air
   chamber under an intact roof, breaks the roof to flood it with light,
   applies the inverse, and checks the chamber is dark again cell by cell.
   Review found that assertion was initially unfalsifiable — a comparator
   stubbed to always report "no difference" passed the whole suite — so a
   further test now proves the comparator itself can fail before trusting it
   to prove anything else.

   Left out: redo, edit recording for demo playback, publishing edits on the
   `EventBus`, and tick numbering — `FrameClock` counts steps per frame, not
   total ticks, so a tick field would have nothing honest to fill it. With
   this item done, all three "worth doing before gameplay" entries are
   closed. What remains on that list is the "let the game pull these" set,
   which deliberately waits for a game to ask for it.

### Let the game pull these

Real gaps, but building them now means designing against a guess. Each becomes
obvious, and better shaped, the moment something concretely needs it.

- **An entity or actor concept.** ~~The player is three fields on
  `SandboxLayer`~~ **Half done 2026-08-27.** The extraction this bullet called
  for has happened: `CharacterController` (`Cubit/include/Cubit/Voxel/`) owns the
  position, velocity, grounded and in-fluid state, with gravity, jumping,
  swimming and collision behind `Step`. `SandboxLayer` reads the keyboard,
  resolves the camera, and hands over a `CharacterInput` — so `Step` is a
  function of state, input and world, and sixteen tests exercise rules that
  previously could not be reached at all. It lives with the rest of the GL-free
  simulation core, so it already runs headless.

  **A general entity system is still not done, and still should not be.** There
  is exactly one character today, and an abstraction over one instance is a
  guess. What the extraction bought is that the guess is no longer forced: when
  a second actor appears, the thing to generalise is a type that exists rather
  than forty lines inlined in a layer.

  The input-as-a-value seam is the part that matters beyond tidiness. A
  character whose movement is a pure step over an explicit input is what
  prediction, replay and an authoritative server all need, and it was free to
  build that way now. See "Networking is not an eighth bullet" below.

  **Stage 1 of the networking arc shipped 2026-08-30**, adding `MatchState` above
  the controller: it owns the world, the roster and the tick, and both a server
  and a client will step it. Still not an entity system, and still deliberately
  so — one kind of actor.

  **Stage 2 shipped 2026-09-03.** The wire is real: a headless `Server.exe`, an
  ENet transport, six wire messages over a hand-rolled little-endian codec, and
  `Sandbox --connect`. Two clients share a world, see each other as wireframe
  boxes, and edit terrain everyone sees. There is deliberately **no prediction** —
  pressing W does not move the view until the server says so, which is the point:
  it proves the wire honestly before Stage 3 hides the latency, so any
  rubber-banding seen then is new rather than inherited. Measured cost is 3.9 KB/s
  down per client at 60 Hz snapshots. Suite 315 → 386. With no arguments the
  Sandbox is byte-for-byte the single-player app it was before, verified against
  the same `POS`/`FACES` values.

  **Stage 3 shipped 2026-09-05** (`d24c941..fa4599c`, suite 386 → 415). The client
  now predicts its own movement locally and is corrected against the server without
  the correction being visible — pressing `W` moves the view on the same frame even
  at 150 ms latency, measured at 10 ms from keydown to motion in a real three-process
  run. Remote players are never predicted or extrapolated; they are drawn from a ring
  of snapshot samples interpolated 100 ms behind the server's clock, holding the
  newest sample rather than guessing forward. Reconciliation converges by keeping the
  server's per-tick stepping uniform and bundling each client's last three inputs
  against loss, rather than by giving the server a variable step count per player.
  The in-process `SimulatedTransport` gate test, with no loss and no jitter, reconciled
  1,113 snapshots for zero corrections; a separate three-process localhost run
  (`Server.exe` plus two `Sandbox.exe --connect --latency 150` clients, real sockets, no
  induced loss) reconciled 3,851 and 3,625 snapshots on its two clients for zero
  corrections apiece. Under 20% packet loss injected in the gate test — well past this
  design's target — 3 corrections per 1,000 ticks, comfortably under half a block.

  **Stage 4 shipped 2026-09-12** (`0a6121c` onward, suite 416 → 458). Players can shoot
  each other: middle mouse fires a hitscan shot, three hits kill, and death respawns
  instantly. The server resolves each shot against where the target was on the
  shooter's own screen — the client declares the fractional instant it was drawing,
  and the server rewinds a per-player hitbox history to it, capped at 250 ms. At
  100 ms RTT with 5% loss, 60 of 60 shots aimed at a strafing target hit, against 5 with
  the rewind off; every shot whose rewind fits the window is resolved within a
  millionth of a block of the pose the shooter drew. At 166.7 ms, 189 of 200 hit: the
  misses are all lost-and-resent shots that fall outside the cap. Played by hand
  across three processes at 150 ms, tracers are immediate and hit markers arrive a
  round trip later. The measurement that mattered most was a failure of measurement:
  the hit-rate gate passed while every rewind was a tick short, because hits cannot
  see an error smaller than the target, so the gate now checks position as well.

  **Stage 5 shipped 2026-09-13** (`63c7966` onward, suite 461 → 487). A player's own terrain
  edits are predicted: a placed block appears the moment it is clicked, and the edit rides
  inside that tick's input so the server applies it on exactly the step the client did.
  Both ends run the same reach and overlap rules, so an illegal click does nothing rather
  than being shown and taken back, and the client keeps the server's confirmed blocks
  beneath its pending predictions so conflicting edits converge without flicker. Replay
  undoes and redoes pending edits tick by tick as plain block writes, so it never remeshes.
  At 166.7 ms, pillar-jumping 30 blocks went from 21 corrections to 0 and digging 10 levels
  from 21 to 0, still 0 at 5% loss; played by hand at 150 ms, the only corrections were two
  respawns. Other players' edits still arrive a round trip late. The edit log a joiner
  receives, which grew with every edit, became a diff from the map on 2026-09-14: one entry
  per cell that differs from the map, so a hole dug and filled again costs nothing and the
  log's size follows how much of the map has changed, not how long the match has run.
  The same day the server learned to stop: Ctrl+C, closing its console, or `--duration`
  ends the loop, logs what the match did, and disconnects every client, which shows
  `DISCONNECTED` rather than a world that silently stopped moving.
  **Predicted terrain edits and their rollback problem are still the
  arc's open risk**: rolling back a rejected edit can invalidate predicted movement,
  because the world the character collided against changed underneath it, and that
  is deferred rather than solved.
- **A way to draw geometry that is not a chunk.** `Renderer::Submit` is generic,
  but it is the only seam — every caller hand-builds its own `VertexArray`
  (`WorldRenderer`, `HudLayer`). There is no `Mesh` type, no model loading, no
  transform hierarchy, so a player model or a held weapon has nowhere to come
  from.
- **A render-target abstraction.** No FBO anywhere. Blocks post-processing,
  shadow maps, and screen effects. Visible symptom today: underwater fog is
  per-vertex in the world shader, so it fogs geometry but not the clear colour —
  the sky stays dry-looking from under the river.
- **An asset layer.** All four shaders are raw string literals in Sandbox
  sources. `Texture2D` takes pixels only; nothing loads an image file and there
  is no image decoder in `vendor/`. Paths are working-directory-relative
  constants.
- **Configuration.** Resolution, field of view, mouse sensitivity, `SpawnHintXZ`
  and the map path are compile-time constants. Changing sensitivity is a rebuild.
- **Lifetime handles on `EventBus` and `LayerStack`.** `Subscribe` stores
  `this`-capturing lambdas with no way to remove them, and there is no
  `PopLayer`/`PopOverlay` at all. Safe today only because nothing is ever
  removed; a menu, a map transition, or a disconnect makes it a dangling call.
  (`Publish` also copies the whole callback vector on every publish.)
- **Threading.** No `<thread>`, `<mutex>` or `<atomic>` outside `Profiler.cpp`,
  which has them only for its own per-thread buffers — no engine work is
  threaded. **Meshing is now the one that matters**, at ~5 s of debug work
  spread across frames, larger than the whole of load. `parse` + `BuildWorld`
  was named here as the largest load cost; it is not any more (P9/P10/P11 took
  load to 1.42 s), and threading it would now be chasing a third of a second.

**Profiling instrumentation shipped early, 2026-08-27.** This list used to carry a
bullet for it, predicting that the ad hoc timing rig behind every figure in
`performance.md` — written by hand and deleted three times over — was "about to
be written a fourth time" now that `parse` + `BuildWorld` was the documented next
target. It was not. `CB_PROFILE_SCOPE` times named scopes into a Chrome trace,
compiled into Debug and Release and out of `CB_DIST`, and its first run split
`parse` into the file read and the actual parsing — a distinction each of the
three previous hand-rolled investigations had folded into one number. See
[performance.md](performance.md) and
[superpowers/specs/2026-08-25-profiler-design.md](superpowers/specs/2026-08-25-profiler-design.md).

### Two things this list should not be read as saying

**Networking is not an eighth bullet.** It is a second project of roughly the
size of everything built so far: prediction, reconciliation, lag compensation for
hitscan, delta-encoded terrain edits, a headless authoritative server, snapshot
interpolation. The fixed timestep above is a *precondition* for it, not a down
payment on it. The one piece of good news is that `Cubit/src/Voxel/` includes no
GL headers at all — the simulation core already runs without a context, which is
the hardest part of a headless server to retrofit and is done. What stands in the
way is `Application` hard-creating a window and calling `Renderer::Init`.

**And this list does not terminate on its own.** The arc above declared the
engine gap list empty on 2026-08-16, and this section immediately added ten more
items; a further pass would add ten after that. Engine work is unbounded by
nature. The only thing that closes it is a game saying what it actually needs,
which is why all but three of these deliberately wait.

## Follow-ups the engine work deliberately left alone

**The forts do not scale with the map.** `TerrainGen` places them at
`FortEdgeOffset = 8` from the x edges with `FortRadius = 5`, in absolute blocks.
On a 512-wide map that is two 10-block specks 496 apart, tucked into opposite
edges — the same footprint that read as a battlefield at 256 reads as nothing at
all at 512. Stitching deliberately did not touch it: how big a fort should be,
and how far apart, is a question about how the game plays, not about how a map is
stored. The same goes for the rest of `TerrainGen`'s absolute-sized features.

**Spawning is map-aware, but the hint is still authored.** As of 2026-08-16
`Sandbox.cpp` holds `SpawnHintXZ`, a column rather than a point: the height and
whether that column is usable at all are resolved against the loaded map, so a hint
over a hill or the river moves to the nearest spot that can hold the player instead
of burying the camera. What is still by hand is *which column to suggest* — nothing
proposes an interesting starting view on its own, and nothing knows which side of the
map a player belongs on. That last part is a team question, so it waits for gameplay.

Two behaviours of `FindSpawn` are deliberate rather than unfinished: a tree canopy is
a valid spawn (the engine has no notion of "leaves", and the topmost surface is always
standable — the same property that makes a solid-overlap check unnecessary), and caves
are never spawned into, for free, because the scan finds a cave's roof first.
