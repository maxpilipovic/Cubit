# Rubble & Rule — engine readiness audit

_2026-12-29, against `114bdb6`. An audit only: no engine or game code was changed._

**Read this first: the design doc was not there.** `docs/rubble-and-rule-design.md` does
not exist in the repository, in git history (`git log --all -- '*rubble*'` is empty), or
under Documents, Downloads, Desktop or `C:\dev`. This audit uses the "Key game facts" in
the task brief as the spec. Every verdict below holds against those facts. Anything that
depends on detail only the design doc would hold is marked **(design doc)** and listed in
section 8. The phase names in section 7 are this audit's own, apart from Phase 0, which
the brief defines.

**Update, same day: a game summary arrived** and is folded in below. What it added:
- 2-4 human or AI players, **60-90 minute matches**, hot-seat and vs-AI first.
- **Elimination:** a player is out when their castle is captured or they have no troops.
  The last player standing wins.
- **"Players build an economy out of blocks, trade across roads and bridges, and blow
  up the blocks that hold their enemies together."** Tagline: "In Risk you fight over the
  map. In Rubble & Rule, you fight with it."

What it changed:
- Saves move from Phase 4 into Phase 3, because a 90-minute hot-seat match has to survive
  closing the game.
- The material table becomes a core system, not a detail of damage states.
- Castle capture needs a defined test.
- The support rule's priority is confirmed. Destruction is the game's hook, so blocker 1
  is the right first job.

---

## 1. Summary

Cubit is a **strong base for the world and a weak base for the game around it.** The
voxel core is fast enough on all three map sizes, with room to spare. Measured in Release
on a Ryzen 5 5600X and an RTX 3060 Ti, the whole 320x64x320 map draws in under 3 ms, and
a radius-3 blast, with its support check, relight and remesh, shows up on screen within
one frame (about 4-5 ms). Every requirement that sits on top of the world is missing:
the strategy camera, picking, overlays, UI, territories, turns and saves. Most of that
is ordinary game-side work, not engine surgery.

**The three biggest blockers:**
1. **The support rule does not fit this game.** It anchors only at `y = 0`. A bridge cut
   mid-span leaves both halves hanging, and a severed piece bigger than 4,096 cells (a
   solid 18x18x30 keep measured 9,072) never falls. Bridges, breaches and collapsing
   castles all depend on this rule (§3, Destruction).
2. **There is no UI toolkit and no way to change how the world is drawn.** `ScreenOverlay`
   draws text and rectangles but has no hit-testing, and the world shader belongs to the
   engine with no hook for a territory tint, fog of war or cutaway (§3, UI and Rendering).
3. **The netcode answers the wrong question.** `MatchServer`/`MatchClient` are a 60 Hz FPS
   stack: prediction, snapshots and lag compensation. A turn-based game needs a turn log,
   per-player hidden state and saves, and none of those exist. The `GameMode` hook also
   cannot apply edits and broadcasts one state to everybody (§5).

**Can Phase 0 (camera + picking + click-to-explode on a 256 map) start now? Yes.** It
needs no engine change. The 256 map generates in 40 ms, blasting is
`ApplyBlockEdits` + `FindUnsupported` (the Sandbox's `B` key already does this), and the
camera and unprojection are about a day's game-side code on public engine APIs.

---

## 2. Baseline

Built with Visual Studio 18 (2026) Community MSBuild as a full `Rebuild` of `Cubit.slnx`,
x64. Both suites run as post-build steps.

| Config | Build | Engine `Tests` | `GameTests` |
|---|---|---|---|
| Debug | exit 0 | **671 passed**, 0 failed, 1 skipped (2,057,439 assertions) | **87 passed**, 0 failed (182,626 assertions) |
| Release | exit 0 | **671 passed**, 0 failed, 1 skipped | **87 passed**, 0 failed |

**Warnings (Debug and Release alike). None of them matters for this game:**
- C4275 ×32: `EnetTransport`, `LoopbackTransport` and `SimulatedTransport` derive from the
  unexported `Transport` (`Cubit/include/Cubit/Net/EnetTransport.h:32`, `LoopbackTransport.h:18`,
  `SimulatedTransport.h:46`). Already recorded under D1a in `engine-roadmap.md`.
- C4305 ×13: double-to-float literals in the netcode tests (`Tests/src/PredictionTests.cpp:93`
  and others).
- C5287 ×9 and C4005 ×8: in vendored ENet. C5285 ×65: in vendored doctest.

**Small documentation drift:** the README says the suites have 669 and 80 cases
(`README.md`, "Tests"); they have 671 and 87.

---

## 3. Requirements table

Verdicts: **EXISTS** means usable as it is, **PARTIAL** means it exists but needs changes,
**MISSING** means it is not there. Sizes for a solo part-time developer: **S** is up to a few
days, **M** one to three weeks, **L** more than that.

### Rendering and camera

| Requirement | Verdict | Evidence (file:line) | Work needed | Size | Risk |
|---|---|---|---|---|---|
| Strategy camera (focus point, distance, yaw, pitch tied to zoom) | MISSING | `PerspectiveCameraController` is a fly camera with mouse-look (`Cubit/include/Cubit/Renderer/PerspectiveCameraController.h:13-20`). `OrthographicCameraController` is 2D (`OrthographicCameraController.h:14-27`). `PerspectiveCamera` already takes any position and yaw/pitch (`PerspectiveCamera.h:20-23`) | An orbit controller: focus, distance, yaw, pitch = f(zoom), pan, Q/E rotate, clamped to the map. It can live game-side and drive `PerspectiveCamera` directly. Use a near clip of about 1.0 rather than the controller's 0.1 (`PerspectiveCameraController.h:65`), because depth precision at a 400-600 block top-down distance with near 0.1 is coarse (estimated, not seen) | S | low |
| Screen point → world ray → `VoxelRaycast` | PARTIAL | Raycast exists (`Voxel/VoxelRaycast.h:41-46`). The camera exposes only the combined view-projection matrix (`PerspectiveCamera.h:37`). Mouse position is in logical window coordinates (`Input.h:98-105`), while the viewport is in framebuffer pixels (`ScreenOverlay.h:40-42`) | `inverse(VP)` × NDC → ray. Scale mouse coordinates by framebuffer/window size for HiDPI. Raise `maxDistance` to roughly the map diagonal | S | low |
| Whole map in one view: frame time, draw calls, memory; does "no LOD" hold? | EXISTS | Per-chunk meshes, frustum cull, a 4 ms mesh budget (`Renderer/WorldRenderer.h:99-103`, `WorldRenderer.cpp:125-133`). LOD is a recorded non-goal (`engine-roadmap.md`, "Likely non-goals") | None for Phase 0. **Measured, §4:** at most 2.96 ms a frame top-down on the 320 map, 986 draws, 97 MiB of mesh data. **No LOD holds** at these sizes | — | low |
| Territory overlay (tint and borders) | MISSING | The world shader is a string literal owned by `WorldScene`, with no game uniforms or textures (`Renderer/WorldScene.cpp:15-67`). It already carries `v_WorldPos` per fragment (`:22,35`) | An engine extension point: an optional per-column overlay texture (region id or colour by x,z), sampled in the fragment shader by `v_WorldPos.xz`, plus border detection between texels. `Texture2D` has no update call (`Texture2D.h:10-27`), so add `SetData` or recreate it on change | M | med |
| Fog of war | MISSING | Same shader, no hook | The same mechanism as the overlay: a per-column visibility channel that darkens or desaturates. Hiding enemy units is game logic | S (after overlay) | low |
| Cutaway (hide blocks above a height) | MISSING | Same shader. The mesher culls faces between solid blocks (`Voxel/ChunkMesher.h:38-42`), so a cut shows hollow interiors | Quick version: `discard` above `u_CutY` (S), which shows the inside of the terrain with no caps. Proper version: cap faces at the cut plane, through remeshing with a cut height or a separate cap pass (M) | S→M | med |
| Minimap | MISSING | No render targets: C4 was dropped (`engine-roadmap.md` C4). `ScreenOverlay::DrawQuad` draws any texture (`ScreenOverlay.h:81-84`) | Build a CPU image of the top-block colour and territory per column, upload it as a `Texture2D`, and draw it with `DrawQuad`. No framebuffer object needed. Click-to-pan is UI work | S | low |
| Particles and falling-debris visuals | MISSING | Unsupported blocks are deleted (`Voxel/Support.h:24-37`, roadmap B2 "Blocks that come loose disappear"). `DebugDraw` draws lines only (`Renderer/DebugDraw.h`). No instancing anywhere (`WorldScene.cpp:104-125`, one `Submit` per mesh) | An instanced cube/quad particle renderer (needs a new shader and an instance buffer), plus "debris bodies" that take the removed cells' colours and fall for a second, visual only. Keep it out of the simulation | M | med |
| Drawing many `.vox` models (troops, buildings) | PARTIAL | `ModelMesher::Build` (`Voxel/ModelMesher.h:31`), `Mesh` (`Renderer/Mesh.h:22-50`), `WorldScene::DrawMesh` with one transform and brightness per draw (`WorldScene.h:69`, `.cpp:104-125`). The game already palette-swaps per team by meshing twice (`game/Game/src/MatchModels.h`) | Fine for hundreds of draws (estimated from roughly 1,000 chunk draws in under 3 ms). Instancing only if troop counts reach thousands. Buildings stamped *into the world* are chunk geometry and cost nothing extra | S | low |

### Destruction and world

| Requirement | Verdict | Evidence (file:line) | Work needed | Size | Risk |
|---|---|---|---|---|---|
| Ballistic projectiles: deterministic arc, impact, blast as one batch | PARTIAL | The batch exists: `ApplyBlockEdits` (`Voxel/BlockEdit.h:45`), `MatchServer::ApplyEdits` with collapse in the same message (`Net/MatchServer.cpp:548-560`), and the Sandbox's blast (`Sandbox/src/Sandbox.cpp:386-431`). Shots are hitscan (`Voxel/ResolveShot.h`). No arc code | An arc integrator stepped at fixed ticks in fixed-point or integer math (see §5), with each step a short `VoxelRaycast` segment. The blast shape is the Sandbox's sphere filtered by material | M | med |
| Per-material hit points; "damaged but not gone" | PARTIAL | One `BlockId` byte per cell and nothing else (`Voxel/Block.h:9`, `Chunk.h:66-67`). The palette has 256 entries (`Block.h:14`); the generator uses 13 (`TerrainGen.h:25-40`) | **No storage change needed:** make "damaged" a palette state. Stone → cracked stone (its own palette index, darker) → air. A game-side material table maps index → {material, hp step, next index}. A hit is then an ordinary `BlockEdit`, so it is undoable, networked and saved for free. Cost: palette entries are shared with prefab colours (see prefab stamping) | S | low |
| Support: bridges anchored by banks, castle walls and towers collapsing, `MaxSupportSearch` | PARTIAL | Anchor only at `y == 0` (`Voxel/Support.cpp:84,107`). Past 4,096 cells a piece is *treated as anchored* (`Support.cpp:90-94`, `Support.h:22`). **Measured (§4):** bridge cut mid-span: 0 cells fell (both halves cantilever); remaining half cut at its bank: 9 fell. Hollow 9x9x30 tower severed: 896 of 896 fell. Solid 18x18x30 keep severed: 0 of 9,072 fell | A structural rule the game controls: (a) an overhang/span limit, so cells more than N horizontal steps from a vertical support fall, which breaks cut bridges; (b) a cap sized for castles, or a "too big, so fall" policy instead of "too big, so stay"; (c) optionally an anchor predicate supplied by the game. It must stay server-authoritative and deterministic (it already is) | M | **high** |
| Remesh and relight cost of a large explosion on 256 | EXISTS | Per-cell relight (`BlockEdit.cpp:36-43`), budgeted remesh (`WorldRenderer.h:99`) | **Measured, §4:** radius 10 (about 2,600 cells) costs 3.4 ms total on 256 in Release, CPU only. Nothing to do | — | low |
| Stamping `.vox` prefabs and tracking which blocks belong to which building | MISSING | `VoxLoader::LoadFile` gives a `VoxModel` with **its own palette** (`Voxel/VoxLoader.h:15-29`). `World` has one palette (`World.h:83,191`). No stamp function, no per-block metadata (`Chunk.h:66-67`) | (1) `Stamp(world, model, origin, rotation)` building a `BlockEdit` batch. (2) Palette merging: one shared, curated palette for the whole game, with prefabs authored against it (recommended), or remapping on load. (3) A game-side building record: id, footprint cell list, original count. "Producing below 50%" means counting the record's cells that are still present, which is cheap | M | med |
| World snapshots and clone cost (AI what-if, save/load) | EXISTS | `World` is implicitly copyable (`World.h:34-193`, no deleted copy). `ApplyBlockEdits` returns its undo batch (`BlockEdit.h:37-45`). `ToVoxModel` + `VoxWriter::Write` (`Voxel/VoxWriter.h:16,36`) | **Measured, §4:** a clone takes 0.7 / 1.3 / 2.1 ms; a `.vox` snapshot 15 / 31 / 59 ms and 3.1 / 5.5 / 8.7 MiB. AI tests shots on a **clone**: undoing on the rendered world marks chunks dirty and causes remesh churn | — | low |

### Map generation

| Requirement | Verdict | Evidence (file:line) | Work needed | Size | Risk |
|---|---|---|---|---|---|
| Generator for 2-4 castle sites, territories split along rivers and ridges, resource sites, guaranteed crossings, fairness, three sizes | PARTIAL (sizes only) | Any size works (`TerrainGen.h:13-22`, `MapGen.cpp:19-43`); 192/256/320 are whole chunks. Everything else is two-player: mirror symmetry by `Fold` (`TerrainGen.cpp:41`), one river on the mirror plane (`:126-160`), two forts at a fixed 8-block offset (`:15-16, 225-258, 299-303`; roadmap D4). Integer hash RNG (`:43-52`), float noise (`:54-80`) | A **new generator in `game/`**, reusing the noise and hash ideas. Do not edit `TerrainGen`: the game suite pins `battlefield512.vox` to its exact output (`game/GameTests/src/MapTests.cpp:36-48`). It needs rotational symmetry or a fairness metric for 3-4 players, a river and ridge network, a region partition (see Territory), a castle-site picker, crossings (bridge prefabs), resource placement and a fairness check (area, resources and frontier length per player) | L | **high** |

### Game systems

| Requirement | Verdict | Evidence (file:line) | Work needed | Size | Risk |
|---|---|---|---|---|---|
| Territory system: region per column, neighbour graph from walkable ground and bridges, rebuild cost | MISSING | Nothing exists. `World` queries are enough to build it (`World.h:41,110-121`) | Region map (x,z → territory id) made at generation. After each attack, rebuild adjacency from a walkable-surface flood. **Estimated by prototype (§4):** a full column-surface flood takes 3.9 / 11.3 / 18.9 ms in Release, so rebuild everything after every attack with no incremental cleverness. Caveat: a column model is 2.5D, so sapper tunnels and paths under bridges need a cell-level walk or a separate tunnel rule **(design doc)** | M | med |
| Turn rules on the `GameMode` hook: phases, order, commands, elimination; `MaxGameCommandBytes`, opaque state | PARTIAL | Hook exists (`Net/GameMode.h:40-69`). Command cap is 64 B (`Net/Protocol.h:287`, enforced at `MatchClient.cpp:299` and `Protocol.cpp:501`). State cap is 4,096 B (`Protocol.h:286`; `MatchServer.cpp:165`). **The host cannot apply edits:** `GameModeHost` has `Respawn`, `Kill` and `ResetWorld` only (`GameMode.h:14-35`), though `MatchServer::ApplyEdits` is public (`MatchServer.h:89`). **One state goes to everybody** (`GameMode.h:65-68`), so hidden information leaks. The hook assumes FPS characters: `OnJoin` "decides when and where they appear" (`:45`) | 64 B is plenty for one action (place, attack with angle and power, move N troops), so send a turn as several commands. 4 KB is enough for about 32 territories plus a few hundred buildings (estimated). Needed: `ApplyEdits` on the host, per-player state, and a turn model that needs no characters. **Better:** a small turn server of its own on `Transport` (§5), keeping `GameMode` for the FPS game | M | med |
| Elimination: castle captured or no troops | MISSING | Nothing exists; CTF's win check is the only precedent (`game/Game/src/CtfMode.h:37`) | Game logic, but "captured" needs a definition: troops occupying the castle's territory, or a keep block or room reached through a breach. Either way it sits on the castle's building record (prefab stamping, above) and the territory graph | S | low |
| Economy, building rules, trade-route path search along road and bridge blocks | MISSING | No pathfinding anywhere. Roads are not a concept; blocks are colours (`Block.h:7-9`) | **"An economy out of blocks" makes a material table central:** palette index → {material, hit points, damaged state, resource value, road/bridge flag}. If resources are counted or harvested from blocks, counting materials per territory is a column scan, as cheap as the flood estimate in §4. The table also marks road and bridge palette indices. A* over the column grid, or over a graph of road cells, re-run after attacks; cheap at these sizes (estimated, from the flood timing). Economy rules are game logic | M | low |
| Dice and randomness: where RNG lives, can the server own it | PARTIAL | The game owns one: xorshift in `CtfMode` (`game/Game/src/CtfMode.cpp:29,41-44`), seeded by the server from `steady_clock` (`game/Server/src/Server.cpp:198`). Engine sim code has no RNG (`SimulatedTransport`'s is test-only) | A game-side RNG with its state in the save, advanced only by the authority, with every roll written to the turn log. The pattern exists; make it explicit | S | low |

### Determinism, networking and saves

| Requirement | Verdict | Evidence (file:line) | Work needed | Size | Risk |
|---|---|---|---|---|---|
| Deterministic simulation across machines and builds | PARTIAL | Edit, collapse and relight are integer and ordered (§5). Terrain generation uses float noise and `std::pow` (`TerrainGen.cpp:89-95`). No `/fp` flag is set in any premake file (MSVC default `/fp:precise`) | See §5. Low risk on one MSVC build; real risk across compilers (a Linux server) | M | med |
| Turn log + periodic snapshot, save/load, replay | PARTIAL | Pieces: joiner cell diff (`Net/MatchServer.h:319-328`, about 14 B per changed cell per roadmap A5), `MapHash` over **files only** (`Net/MapHash.h:11-19`), `HashBytes` over any bytes (`:11`), `VoxWriter` (`VoxWriter.h:16`), `ByteWriter`/`ByteReader` codecs (`Net/ByteWriter.h`, `ByteReader.h`), a versioned state encoding pattern (`game/Game/src/CtfState.h:79-82`) | A save format: {version, generator version, seed, size, player setup, RNG state, turn log of commands *and their resulting edit batches*, periodic diff-from-generated snapshot + world hash}. Replay by applying logged edit batches; don't re-simulate (§5) | M | med |
| Transport: WebSocket difficulty; ENet/UDP assumptions outside the transport | PARTIAL | Packet interface with two channels (`Net/Transport.h:91-95, 121-151`). ENet is constructed only at `game/GameApp/src/GameApp.cpp:745` and `game/Server/src/Server.cpp:169`; its header forward-declares ENet (`EnetTransport.h:28-32`). `MatchServer` sends 60 Hz snapshots unreliably (`MatchServer.cpp:831`), which assumes datagrams | A `WebSocketTransport`: unreliable maps to reliable (TCP), and nothing a turn game sends needs to be unreliable. Needs a client library plus TLS for `wss://`; none in `vendor/`. A turn server does not care about the snapshot cadence | M | low |
| Headless Server on Linux | MISSING | Windows-only: `Paths.cpp:5-7,19` (unguarded `<Windows.h>`, `GetModuleFileNameW`); `Window.cpp:6-9` (always `WindowsWindow`); `CrashHandler.cpp:12-243` (Win32 + dbghelp, guarded with a stub); `LogSink.cpp:11-83` and `Logger.cpp:12-41` (guarded); `Server.cpp:31-37,55-85,130-135` (guarded); `Core.h` (`CB_API` is dllimport/dllexport only under `CB_PLATFORM_WINDOWS`, which every premake project defines unconditionally: `Cubit/premake5.lua` defines, `game/premake5.lua:32-35,142-145`). The engine links `opengl32`, `ws2_32`, `winmm` and `dbghelp` unconditionally (`Cubit/premake5.lua` links). The vendored GLFW build lists only `win32_*.c` (`vendor/premake5.lua:68-74`) and ENet only `win32.c` (`:123`). Post-build copies sit under `filter "system:windows"` (`game/premake5.lua:147-158`). **The Server links the whole engine DLL, GL, GLFW and miniaudio included** (`game/premake5.lua:136-140`) | (1) Split a headless core library (Voxel + Net + Logger, no GL/GLFW/audio) out of the DLL, or add Linux stubs. (2) A POSIX `ExecutableDirectory` (`/proc/self/exe`). (3) Premake `filter "system:linux"` with `unix.c` for ENet and no GLFW in the server. (4) Build with GCC/Clang in CI, which also exercises §5's cross-compiler risk | M | med |
| Steamworks (networking sockets, achievements, overlay) | MISSING | Nothing in `vendor/`; no platform-services abstraction | Steam Networking Sockets as another `Transport` (M). Achievements and rich presence behind a small game-side service interface (S). The overlay hooks the GL swap and should work with GLFW/OpenGL (not verified) | M | med |

### UI and input

| Requirement | Verdict | Evidence (file:line) | Work needed | Size | Risk |
|---|---|---|---|---|---|
| UI toolkit: buttons, panels, tooltips, lists, modals | PARTIAL (drawing only) | `ScreenOverlay`: text, measure, quads, `FillRect` (`Renderer/ScreenOverlay.h:63-94`). No hit-testing, focus or layout. Roadmap B4a is open and deliberately unbuilt (`engine-roadmap.md` B4a) | **Recommend Dear ImGui as the prototyping stop-gap,** then a custom UI for the shipped look. Catch: GLFW and GLAD are linked *inside* `Cubit.dll` and only `void* GetNativeWindow()` is exposed (`Window.h:57`), so ImGui's GLFW backend cannot run from the game exe. Put an `ImGuiLayer` in the engine (backend compiled into the DLL, events fed from `WindowsWindow`), or write a small backend on Cubit's events plus an OpenGL3 renderer. Custom UI later: hit-test, hover, focus, nine-slice panels and a layout pass on top of `ScreenOverlay` | M (ImGui S-M) | med |
| Mouse-driven input: click, drag, hover, scroll | PARTIAL | Events exist: mouse moved with x,y; scrolled; button pressed/released; key typed (`Events/MouseEvent.h:6-135`, `Events/Event.h:10-22`; GLFW callbacks `WindowsWindow.cpp:184-217`). **Button events carry no position** (`MouseEvent.h:76-80`), so read `Input::GetMousePosition()` (`Input.h:99`). Cursor capture is the app's choice, not the engine's: `CursorCapture` defaults to captured (`CursorCapture.h`), and the game calls `Input::SetCursorCaptured` (`GameApp.cpp:210`; `WindowsInput.cpp:63-75`) | Never capture the cursor. A small game-side gesture layer (click vs drag threshold, edge-pan, double-click). Coordinate conversion window → framebuffer, y-flip for the y-up overlay | S | low |

### Audio and content

| Requirement | Verdict | Evidence (file:line) | Work needed | Size | Risk |
|---|---|---|---|---|---|
| Explosions, collapses, building sounds | PARTIAL | `AudioEngine`: positioned and 2D, 32 voices (`Audio/AudioEngine.h`). Code-made cues include `Impact`, `Dig`, `Place` and `Crumble` (`game/Game/src/SoundSynth.h:15-31`). No explosion, launch or whistle, construction, UI or music. No file loading (roadmap B7a) | New synth cues (boom, cannon, whistle, build, UI click). A listener placed at the strategy camera's focus, not its eye. Music needs file streaming (miniaudio can; the facade does not expose it) | S | low |

---

## 4. Measurements

**Setup.** Release (`/O2`, `/fp:precise` default), the repo's own `Cubit.dll` from this
audit's Release build. AMD Ryzen 5 5600X, 32 GB, NVIDIA RTX 3060 Ti (driver
32.0.16.2101), Windows 11, 1280x720 window, **vsync off**. Taken with a throwaway harness
built in the session's scratch directory against the public engine API: it generates
each map with `TerrainGen` defaults (seed 1337) at the given size, then times engine
calls. It is not in the repository. Blasts sit on the surface at five land columns per
size, mean reported. Radii 3, 6 and 10 ran in sequence on one clone, so the larger
craters partly overlap the smaller ones.

### Measured

| Measure | 192x48x192 | 256x64x256 | 320x64x320 |
|---|---|---|---|
| Chunks (non-empty) | 432 (336) | 1,024 (602) | 1,600 (946) |
| Load: generate + `BuildWorld` + `PropagateAll` | 8.6 + 5.4 + 6.3 = **20 ms** | 16.6 + 12.0 + 11.7 = **40 ms** | 25.5 + 15.6 + 20.1 = **61 ms** |
| First frame → fully meshed and uploaded (budgeted) | 138 ms / 16 frames | 247 ms / 27 frames | 449 ms / 43 frames |
| Full-map CPU remesh (all chunks, one call each) | 72 ms | 78 ms | 127 ms |
| Faces | 276,048 | 480,262 | 750,450 |
| Mesh data, CPU-side (≈ GPU buffers; 28 B a vertex + 4 B an index) | 35.8 MiB | 62.3 MiB | 97.3 MiB |
| World voxel storage (chunks × 8 KiB) | 3.4 MiB | 8.0 MiB | 12.5 MiB |
| Process working set once meshed (includes GL driver) | 182 MiB | 160 MiB | 208 MiB |
| Frame, top-down whole board: mean / p95 (draws) | 1.41 / 2.69 ms (360) | 2.60 / 3.96 ms (634) | 2.96 / 3.70 ms (986) |
| Frame, 30° tilt, whole board: mean / p95 | 1.24 / 1.65 ms | 2.20 / 3.59 ms | 3.07 / 4.08 ms |
| Frame, 30° tilt, 60 blocks away: mean / p95 (draws) | 0.88 / 1.28 ms (226) | 1.29 / 1.91 ms (342) | 1.71 / 2.41 ms (488) |
| Radius-3 blast (mean ~61-64 cells): apply+relight / support / collapse / CPU remesh / **total** | 0.12 / 0.13 / 0.00 / 1.10 / **1.35 ms** | 0.06 / 0.13 / 0.00 / 0.32 / **0.51 ms** | 0.07 / 0.12 / 0.00 / 0.51 / **0.70 ms** |
| Radius-3 blast on the live renderer: sim, then on screen | 0.32 ms; **visible next frame, 2.4 ms** | 0.21 ms; **next frame, 4.9 ms** | 0.19 ms; **next frame, 4.0 ms** |
| Radius-6 blast (448-597 cells) total | 2.3 ms | 1.8 ms | 1.8 ms |
| Radius-10 blast (2,600-3,300 cells) total | 4.7 ms | 3.4 ms | 3.7 ms |
| World clone (`World` copy) | 0.67 ms | 1.28 ms | 2.08 ms |
| Full snapshot, `ToVoxModel` + `VoxWriter::Write` | 15 ms, 3.1 MiB | 31 ms, 5.5 MiB | 59 ms, 8.7 MiB |
| Support semantics (synthetic) | Bridge cut mid-span: **0 fell**. Half-bridge cut at its bank: 9 fell. Hollow 9x9x30 tower severed: 896/896 fell. **Solid 18x18x30 keep severed: 0/9,072 fell** (over `MaxSupportSearch`) | | |

"Draws" is `WorldRenderer::DrawnChunkCount`, which counts opaque and transparent
submissions separately (`WorldRenderer.cpp:133,166`). It is the draw-call count.

### Estimated, not measured as the real feature

| Measure | 192 | 256 | 320 | Basis |
|---|---|---|---|---|
| Territory adjacency rebuild | 3.9 ms | 11.3 ms | 18.9 ms | Prototype column-surface flood (4-neighbour, step ≤ 1, water blocks) in the harness, not a real territory system |
| Memory for one match world | ≈ 50 MiB | ≈ 75 MiB | ≈ 115 MiB | Voxels + mesh data above; ignores game state and driver overhead |
| AI what-if, per tested shot | ≈ 1-2 ms | ≈ 2 ms | ≈ 3 ms | Clone + radius-3 sim (no remesh). 100 candidate shots ≈ 0.2-0.3 s per AI turn |

---

## 5. Determinism and online readiness

**What is already deterministic (by reading, and by the engine suite's own replay tests):**
- **Edits and collapse.** `ApplyBlockEdit(s)` is integer, applied in order (`BlockEdit.cpp:10-48`).
  `FindUnsupported` uses `unordered_set` only for membership; its output order comes from a
  depth-first walk in input order (`Support.cpp:54-130`). Same input, same cells, same order.
- **Sky light** is integer and visual only: nothing in the simulation reads it.
- **Containers.** `MatchState` uses `std::map` on purpose (`MatchState.h:143-146`). The
  `unordered_map`s are in `EventBus`, `SettingsFile` and `SimulatedTransport`, none on a sim path.
- **No wall-clock logic** in Voxel code. The clocks are in `Application::Run`, the mesh
  budget and the Server's seed (`Server.cpp:198`).

**Risks, most serious first:**
1. **Terrain generation uses floats and libm.** `Fbm`/`SmoothNoise` in `float`, `std::pow`,
   `std::floor` and `std::lround` (`TerrainGen.cpp:54-95,133`). Same MSVC build, same answer.
   An MSVC client against a GCC/Clang Linux server, or a future `/fp:fast` or compiler
   upgrade, can move a `lround` across .5 and change a column height. The result is not a
   crash but a silent desync. **Mitigation:** integer or fixed-point noise in the new game
   generator (it is all lattice values and lerps), replace `pow(x, 2)` with `x*x`, and send
   a hash of the *generated world* at join and load (`HashBytes` exists, `MapHash.h:11`).
2. **Ballistics will be new float code.** Make the arc fixed-point, or have the authority
   alone compute impacts and send the resulting edit batch.
3. **The architecture choice matters more than bit-exactness.** If the turn log records
   each command **and the edit batch it produced**, replay and late join only *apply*
   batches. Then only map generation needs cross-machine determinism, and the world hash
   checks even that. Lockstep re-simulation of every shot on every client would need
   everything deterministic, which is harder to keep true. **Recommend authority computes
   and logs results.**
4. **Hidden information.** `GameMode::EncodeState` is one blob sent to every client
   (`GameMode.h:65-68`; `MatchServer.cpp:165`). The Deal phase, fog of war and AI intent
   need per-player views.
5. **The netcode stack is FPS-shaped.** `MatchServer` steps characters at 60 Hz, queues
   inputs, rewinds hitboxes and sends snapshots (`MatchServer.h:132-221`, `MatchServer.cpp:831`).
   None of that serves turns. Reusable as is: `Transport` and its test doubles
   (`LoopbackTransport`, `SimulatedTransport`), the byte codecs, the `EditApplied` list
   encoding with its 4,096-edit split (`Protocol.h:71`), the edit-log-as-diff idea, and the
   protocol-version and map-hash handshake.
6. **Async online** (play a turn, close the game) needs a persistent store and HTTPS. There
   is no HTTP client, no JSON and no TLS in `vendor/`.

---

## 6. Conflicts with existing engine decisions

| Decision | Where | For Rubble & Rule | Blocker? |
|---|---|---|---|
| Support anchors at `y = 0` only; past 4,096 cells a piece stays | `Support.h:22-44`, `Support.cpp:84-94` | Cut bridges hang as cantilevers; big severed keeps float (measured) | **Yes.** Needs a game-tunable structural rule |
| Loose blocks vanish (B2: no falling motion) | roadmap B2; `Support.h` | The design wants debris and falling visuals | No for the rules (keep the sim instant); yes for feel. Add visual-only debris |
| World shader is engine-owned with no extension point | `WorldScene.cpp:15-67` | Overlay, fog of war and cutaway all live there | **Yes**, for overlay and fog. Small engine change |
| FPS camera and cursor capture | `PerspectiveCameraController.h`, `CursorCapture.h` | Wrong camera, wrong cursor mode | No. App-level; write a new controller and don't capture |
| Realtime 60 Hz `MatchServer` / `GameMode` with characters | `GameMode.h:14-69`, `MatchState.h:45-152` | Turns, hidden state, saves don't fit | No, but **don't build turns on it**. Write a turn server on `Transport` |
| `GameModeHost` cannot apply edits | `GameMode.h:14-35` | A mode cannot blast | Only if you stay on `GameMode` |
| Fixed-size `World`, LOD/streaming as non-goals | `World.h:31-38`; roadmap non-goals | Per-match generated fixed maps; frame times measured fine | No. Keep both |
| C3 threaded meshing dropped | roadmap C3 | Full remesh 78-127 ms Release, budgeted over ~0.25-0.45 s | No |
| C2 one draw per chunk | roadmap C2 | 986 draws at under 3 ms on 320 | No |
| C4 render targets dropped | roadmap C4 | A minimap can use a CPU texture; nothing else here needs FBOs yet | No, unless you want a rendered minimap or post effects |
| One palette per world, 256 entries, solidity = opacity from alpha | `Block.h:14`, `World.h:98-106` | Prefabs need a shared palette; damage states use palette slots | No. Curate one game palette |
| `TerrainGen` lives in the engine, pinned by the game's tests | roadmap B8; `MapTests.cpp:36-48` | Its two-player mirror can't do 2-4 players | No. **Write a new generator in `game/`**; leave `TerrainGen` alone |
| Engine is one Windows DLL with GL/GLFW/audio | `Cubit/premake5.lua`, `Window.cpp:6-9`, `Paths.cpp:5-7` | A Linux headless server needs a split | Only for online play |
| Single-block predicted player edits (B1 scope) | roadmap B1 | A turn game needs no prediction | No |

### Roadmap items, re-ranked for Rubble & Rule

- **More urgent:** **B4a widgets** (the game is mouse and UI driven from day one: ImGui
  first, then custom). **The structural part of B2** (the support rule, above). **C4**,
  only if fog or minimap want it; probably not.
- **Unchanged:** **B7a** (file loading becomes useful for music). D1a's C4275 tidy-up
  (cosmetic).
- **No longer needed for this game:** **B3b** held tool, **B3d** player model footprint,
  **B9/B9a**-style character work, **D2** tool slots, **D3** ammo/spread, **D4** forts that
  scale (replaced by the new generator), the rest of **D1a** (CTF play-test), **A5** chunked
  join (a 256 map is 4.2 M cells; 2.4 M changed cells is not a realistic turn game),
  "predicted-edit rollback" (the Stage 5 open risk).
- **Pulled by this game, per "let the game pull these":** an entity-ish record for
  buildings, troop stacks and territories. Keep it game-side and plain, as the roadmap
  advises.

---

## 7. Recommended order of work

Dependency-ordered. Phase 0 is the brief's; the later phase names are this audit's own
**(design doc)**. Each phase lists the engine work it needs before it starts.

**Phase 0: camera, picking, click-to-explode on a 256 map. Can start today.**
- Engine work first: **none.**
- Game-side: an orbit strategy camera (S); unproject → `VoxelRaycast` with HiDPI scaling
  (S); generate 256 with `TerrainGen` or `MapGen`'s default; on click, a sphere batch →
  `ApplyBlockEdits` → `FindUnsupported` → apply (copy `Sandbox.cpp:386-431`); never capture
  the cursor.

**Phase 1: destruction that matters (single-player sandbox).**
- Engine work first: **the structural support rule** (span/overhang limit, castle-size
  policy) (M, high risk; do it first, because the rest of the design leans on it);
  **`Stamp` + a shared palette** for prefabs (M).
- Game-side: material table and damage states as palette indices (S); fixed-point
  ballistic arc (M); building records with the 50% rule (S); visual-only debris and
  particles (M, can trail).

**Phase 2: board readability.**
- Engine work first: **a world-shader extension point** for an overlay texture, fog and cut
  height (M); `Texture2D::SetData` (S).
- Game-side: territory tint and borders, minimap as a CPU texture (S), cutaway (S
  quick / M capped), troop and building models via `DrawMesh` (S).

**Phase 3: rules, hot-seat and AI.**
- Engine work first: **a UI layer**. Dear ImGui hosted in the engine DLL (S-M), because the
  game exe cannot reach GLFW.
- Game-side: the new map generator (2-4 castles, regions, rivers and ridges, crossings,
  resources, fairness) (L: the biggest single item; start a spike during Phase 1);
  territory graph rebuilt after every attack (M); phases, turn order, elimination (M);
  economy and trade-route A* (M); dice RNG owned by the game (S); AI on the territory
  graph, testing shots on a world clone (M-L); elimination (S). **Save and resume** (M):
  at 60-90 minutes a hot-seat match must survive closing the game, so the save format
  from Phase 4 is needed here. Design it as a turn log from the start, so replay and online
  reuse it. No networking needed.

**Phase 4: replay and hardening.**
- Engine work first: none required. Optional: a world hash helper over a `World`, not only
  files.
- Game-side: replay from the save's turn log of commands **plus edit batches**, with
  periodic diff snapshot + hash (M); integer or fixed-point noise in the generator so a
  seed means one world everywhere (S-M).

**Phase 5: online.**
- Engine work first: **Linux headless build** (core library split, POSIX paths, premake
  filters) (M); **a `WebSocketTransport` or Steam Networking Sockets transport** (M); a
  cross-compiler determinism check of the generator in CI (S).
- Game-side: a turn server on `Transport` with per-player state views (M); async-online
  backend (HTTPS + storage) (L, and mostly not engine work).

---

## 8. Open questions for Max

1. **Where is `docs/rubble-and-rule-design.md`?** This audit ran without it. Section 3
   should be re-checked against it, especially phases, tunnels, troop counts and the Deal
   phase.
2. **What should a cut bridge do?** Fall entirely once its span is broken, fall only past N
   blocks of overhang, or stay as cantilevers (today's behaviour)? The same question
   decides how castle breaches look.
3. **Debris: visual only, or does falling rubble do something** (block paths, crush troops,
   damage blocks below)? Visual only keeps the simulation instant and deterministic.
4. **Authority model for online:** host/server computes each shot and logs the edit batch
   (recommended), or full lockstep where every client re-simulates? This sets how much of
   the code must be bit-deterministic.
5. **Async first or live first** for online? Async needs a web backend (HTTPS, storage,
   accounts); live can reuse `Transport` and a small turn server. Steam-only or
   cross-store?
6. **Is a Linux server in scope,** or would a Windows host (or Steam P2P with a host
   player) do? This decides whether the engine DLL split happens at all.
7. **UI direction:** happy to prototype on Dear ImGui (hosted inside `Cubit.dll`) and
   replace it later, or build the custom widget layer (B4a) from the start?
8. **Hidden information:** what is secret between players (dealt cards, fog of war, troop
   counts)? It decides whether per-player state views are needed before online.
9. **Sapper tunnels:** do troops walk through tunnels, or is a tunnel just an attack that
   undermines? A walkable underground makes the territory graph 3D rather than a column
   grid.
10. **What does "an economy out of blocks" mean mechanically?** Income from blocks a
    territory holds (counted), from blocks mined out (removed), or blocks spent to build?
    Mining changes the terrain every turn and feeds the same edit, support and territory
    paths as attacks.
11. **What counts as capturing a castle?** Owning its territory, or reaching a specific
    block or room inside it through a breach?
12. ~~**Does the shooter stay as a second game on Cubit?**~~ **Answered 2026-12-29: no,
    the shooter is dropped.** Cubit focuses on Rubble & Rule. The removal list is section
    0 of [engine-todo.md](engine-todo.md). The "keep `MatchServer`/`TerrainGen` and build
    beside them" advice in §6 and §7 is withdrawn: `TerrainGen` stays only until the new
    generator replaces it. If yes, keep `MatchServer`,
    `GameMode`, `TerrainGen` and the CTF tests untouched and build Rubble & Rule beside
    them. If no, a lot of FPS code can be retired.
