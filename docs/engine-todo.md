# What's left to finish the engine

_2026-12-29. From the [Rubble & Rule engine audit](rubble-and-rule-engine-audit.md),
which has the evidence, measurements and reasoning behind each item._

This is **engine work only**: things the engine should provide so a game can use them.
Game rules (territories, turns, economy, AI, the map generator) are not listed here.
Sizes: **S** is up to a few days, **M** one to three weeks.

Nothing here blocks Phase 0 (camera, picking and click-to-explode on a 256 map). That
can start today on what the engine already has.

**Decided 2026-12-29: the shooter is dropped.** Cubit is now the engine for Rubble &
Rule only. Shooter code is removed rather than kept beside the new game (section 0).

**Decided 2026-12-31: Rubble & Rule gets its own repository, which links Cubit.** This
repository is the engine, its tests and one app, the `Sandbox`, for trying engine code. No
game code goes here. The `game/` folder (`GameApp`, `GameTests`, `MapGen`, `GameSettings`,
`SoundSynth`, the font) was removed; the new repository can take any of it from commit
`899d73e`. Still to decide: how the new repository links Cubit.

## 0. Retire the shooter

Git history keeps everything, so nothing removed here is lost.

**Remove: engine**
- [x] **Done 2026-12-29.** The real-time netcode: `MatchServer`, `MatchClient`,
  `MatchState`, and all of `Protocol`, including the `EditApplied` encoding. The turn
  protocol starts fresh.
- [x] **Done 2026-12-29.** The shooter's game hook: `GameMode`, `MatchRules`, `EditRules`
  (reach and overlap).
- [x] **Done 2026-12-29.** Shooting: `ResolveShot`, `HitboxHistory`.
- [x] **Done 2026-12-29.** The first-person player: `CharacterController`, `Heading`.
  `CursorCapture` stays in the engine: it is small and tested, the Sandbox uses it, and a
  strategy camera may want it for drag-to-rotate.
- [x] **Done 2026-12-29.** Their tests. The engine suite went from 671 to 419 cases and
  the game suite from 87 to 20 (the shooter sound cues went too), all passing in Debug and Release.

**Remove: game**
- [x] **Done 2026-12-29.** Capture the intel: `CtfMode`, `CtfState`, `CtfRules`, `MatchHud`, `GameHudLayer`,
  `DeathAnnouncer`, `NewEvents`, `MatchModels`, `SoundCues`, `GameApp.cpp`, the `Server`
  project, `player.vox`, the battlefield maps, and their game tests.

**Keep**
- `Transport`, `EnetTransport`, `LoopbackTransport`, `SimulatedTransport`, `ByteWriter`
  and `ByteReader`, `MapHash`. The turn server in section 4 is built on these.
- The whole voxel core: `World`, meshing, light, `BlockEdit`, `Support`, `VoxelRaycast`,
  `.vox` load and save, `ModelMesher`, `Mesh`, `WorldScene`.
- `VoxelCollision` and `FindSpawn` for now (useful for putting things on the ground).
  Delete them later if nothing uses them.
- `TerrainGen` until the game's own generator replaces them.
- The Sandbox, with its free camera, as the engine harness.
- Fonts, settings files, audio and the rest of the platform layer.

**Afterwards**
- [x] **Done 2026-12-29.** `game/` holds an empty Rubble & Rule app that opens a window on a generated
  256 map. (Removed 2026-12-31: the game starts in its own repository.)
- [x] ~~Bump the protocol version.~~ Not needed: the whole shooter protocol is gone, and
  the turn protocol will carry its own version from its first message.

## 1. Destruction (do first)

- [ ] **A collapse rule the game can tune (M).** Today a block counts as held up if it
  connects down to the bottom of the map. Past 4,096 blocks, a piece is assumed held up.
  So a bridge cut in the middle hangs in the air, and a big castle keep cut at its base
  never falls (both measured). Needed: a span/overhang limit, a size policy that lets big
  pieces fall, and settings the game supplies. Must stay deterministic.
- [ ] **Stamping `.vox` prefabs into the world (M).** One call that places a model at a
  position and rotation as one undoable edit batch. Also a shared game palette, or colour
  remapping, because each `.vox` file brings its own palette and a world has only one.

## 2. Drawing the board

- [ ] **Strategy camera (S).** An orbit controller: focus point, distance, yaw, pitch that
  follows zoom, pan, and Q/E rotate. The existing cameras are first-person and 2D.
- [ ] **Mouse picking (S).** Screen point to world ray, feeding `VoxelRaycast`, with
  window-to-framebuffer scaling for high-DPI screens.
- [ ] **A hook into the world shader (M).** An overlay texture per column (territory
  colour and borders), a fog-of-war channel and a cut height. The shader is the engine's
  own, so a game cannot add these today. Includes `Texture2D::SetData`, so the overlay
  can change without recreating the texture.
- [ ] **Cutaway with capped tops (M, optional).** The quick version (hide everything
  above a height) comes with the shader hook, but it shows the hollow inside of the
  terrain.
- [ ] **Particles and falling debris (M).** Instanced cubes for explosions and for
  blocks that come loose, which simply vanish today. Visual only, kept out of the
  simulation.

## 3. UI and input

- [ ] **Dear ImGui inside the engine (S-M).** A prototyping UI. It must be hosted in
  `Cubit.dll`, because the windowing library is linked inside the DLL and the game
  executable can't reach it.
- [ ] **Real widgets (M, later).** Buttons, panels, lists, tooltips and modal screens,
  with hit-testing and focus, built on `ScreenOverlay` for the shipped look (roadmap
  B4a).

## 4. Turns, saves and determinism

- [ ] **Deterministic helpers (S).** Integer or fixed-point noise and math for map
  generation and shell arcs, plus a hash over a whole `World` (today only map files are
  hashed). Then the same seed gives the same world on every machine and compiler.
- [ ] **World snapshot and diff format (S-M).** Save the cells that differ from the
  generated map, with a hash. The building block for saves, replays and joining a game
  in progress.
- [ ] **A turn-based server and client (M).** They replace the shooter's real-time
  netcode, which section 0 removes. Build them on `Transport`. They need:
  - commands from players;
  - edit batches computed and broadcast by the authority;
  - a turn log;
  - a **separate state view per player**, for hidden information.

  Build on `Transport` and its test doubles and on the byte codecs. Bring back two ideas
  from the old protocol (`Cubit/src/Net/Protocol.cpp`, in git history before `8448563`): a protocol
  version plus map-hash check at the handshake, and splitting a large edit batch across
  messages.

## 5. Online and platform (later)

- [ ] **Linux headless server (M).** Split a core library (voxels, net, logging) out of
  the Windows DLL, which carries OpenGL, GLFW and audio. Also a POSIX executable path
  and Linux build settings.
- [ ] **WebSocket transport (M).** Includes TLS for `wss://`. No library for either is
  vendored yet.
- [ ] **Steamworks (M).** Steam Networking Sockets as another transport, plus
  achievements and the overlay.
- [ ] **Audio files and music (S).** Load and stream sound files, with separate
  effects, UI and music volumes (roadmap B7a).

## Closed by dropping the shooter

All of these were shooter items, now closed:
- From the roadmap: B3b (held tool), B3d (player model footprint), B7a's swimming
  footsteps, D1a (CTF follow-ups and the hand-played match), D2 (tool slots), D3 (ammo),
  D4 (forts that scale).
- A5's chunked join.
- The predicted-edit rollback risk.
- The C4275 housekeeping item, which goes away when the `Transport` subclasses are
  reworked.

Threaded meshing, batched draws and LOD stay dropped: the whole 320 map draws in under
3 ms.
