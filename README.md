<p align="center">
  <img src="images/CubitLogo.png" alt="Cubit logo" width="360">
</p>

# Cubit

A C++20 voxel engine with destructible terrain and networked multiplayer, built with
OpenGL on Windows. It is the engine for **Rubble & Rule**, a turn-based conquest strategy
game on a random, fully destructible voxel world: "In Risk you fight over the map. In
Rubble & Rule, you fight with it."

Cubit started as the engine for an Ace of Spades style shooter. That game was dropped on
2026-12-29. Its capture-the-intel match is still under `game/` until it is removed (see
[docs/engine-todo.md](docs/engine-todo.md), section 0). The accomplishments below
include work done for it.

## Technical accomplishments

**Voxel world**
- Chunked world (16³ chunks, one palette byte and one light byte per block) with
  neighbour-aware meshing, per-vertex ambient occlusion and smooth sky lighting
- Edits relight only what they disturb. A radius-3 explosion, its collapse check,
  relight and remesh reach the screen in the next frame
- Unsupported blocks collapse, found by a support search that dives to the ground
  first (0.35 ms instead of 17 ms)
- Transparent water, drawn back to front in a second pass
- MagicaVoxel `.vox` loading and saving, including maps larger than one model
  (stitched from several), plus a procedural terrain generator

**Performance, measured rather than guessed**
- Debug map load cut from **33.1 s to 1.42 s**. Release loads in about a second
- Sky light rewritten as a column scan: 19.6 s → 3.7 s, proven identical cell for cell
- A whole 320x64x320 map draws in **under 3 ms** (986 draw calls, RTX 3060 Ti)
- Greedy meshing was built, measured and **rejected**: it doubled meshing time for a 21%
  geometry saving. The numbers are in [docs/performance.md](docs/performance.md)
- Built-in profiler writing Chrome traces

**Networking**
- Authoritative headless server with client-side prediction and reconciliation
- Predicted terrain edits: pillar-jumping and digging at 166.7 ms latency went from 21
  corrections to **0**
- Lag-compensated hitscan: **60 of 60** shots hit a strafing target at 100 ms latency and
  5% packet loss
- A simulated network (latency, jitter, loss) that is deterministic, so netcode is
  tested in-process with identical results every run
- A game-mode hook: the engine carries a game's rules and state without knowing what
  they mean

**Engine foundations**
- Fixed 60 Hz simulation with interpolated rendering
- Layer stack and event bus with safe lifetimes
- Crash handler with symbolised stacks and minidumps; timestamped log files
- TrueType text, positional audio (miniaudio), settings files
- **758 automated tests** (671 engine, 87 game) that run on every build, netcode
  included; a failing test fails the build

## What's next

The engine work still needed for Rubble & Rule is in
[docs/engine-todo.md](docs/engine-todo.md). The full audit behind it is
[docs/rubble-and-rule-engine-audit.md](docs/rubble-and-rule-engine-audit.md), and the
history of everything built so far is [docs/engine-roadmap.md](docs/engine-roadmap.md).

## Building

Windows, Visual Studio 2026 or compatible, Premake 5 on `PATH`.

```bat
git submodule update --init --recursive
GenerateProjects.bat
```

Open `Cubit.slnx`, pick `Debug` or `Release` and `x64`, and build. Both test suites run
after the build. A new source file needs the projects regenerated (`premake5 vs2026`).

## Running

- **`Sandbox`** is the engine harness: a free camera over a generated map, with editing
  and timing readouts
- **`GameApp`** and **`Server`** are the old shooter (single-player, or a match over the
  network), until they are removed
- **`MapGen`** writes map files

Playing a match on one machine:

```bat
Server.exe
GameApp.exe --connect 127.0.0.1
```

Add `--latency <ms>` and `--loss <percent>` to simulate a bad network, and `--map <path>`
to load another map. `GameApp` reads `settings.cfg` beside the executable (sensitivity,
field of view, window size, volume).

**Controls:** `WASD` move, `Space` jump, `Left Ctrl` crouch, mouse to look. Left click
digs, right click places, `1`–`8` pick a colour, middle click fires. In the Sandbox, `B`
blows a crater, `U` undoes, and `F5`/`F9` save and restore the world. In a match, `F2`
switches team and `Tab` shows the scoreboard.

## Layout

```text
Cubit/      The engine, built as a DLL (public headers in Cubit/include)
Sandbox/    The engine's test harness
Tests/      The engine's test suite
game/       The game: rules, app, server, map generator and its own tests
docs/       Roadmap, performance notes, audits and plans
vendor/     GLFW, GLAD, GLM, ENet, miniaudio, doctest, stb
```

The engine knows nothing about the game, so `game/` can become its own repository with
`git subtree split -P game`.
