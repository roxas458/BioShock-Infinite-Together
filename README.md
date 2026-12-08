# BioShock Infinite Together

**0.9.1 — Native Runtime Validation (evidence collection)**

An open-source research project aiming to enable cooperative campaign gameplay in BioShock Infinite.

## Current implementation

A standalone C++20 TCP session prototype with bounded versioned frames, private LAN opt-in, session-local participant IDs, heartbeats, and explicit disconnect. It now exchanges synthetic player coordinates, view and body angles, abstract appearance IDs and animation state in both directions. The player track provides interpolation and crossfade descriptors, not actual animation playback. It does not yet load into the game, synchronize real players, or provide playable cooperative gameplay. See [player synchronization](docs/PLAYER_SYNC.md).

The new Python 3 runtime probe inspects an installed executable without running or modifying it. It reports PE format, architecture, SHA-256 and Windows version metadata when available. A report is an unverified candidate, not a supported build. See [runtime diagnostics](docs/RUNTIME.md).

The C++ engine model now provides an abstract snapshot source, validated object registry and deterministic added/removed/changed IDs. The included provider is synthetic only; live mode reports unavailable. See [engine model](docs/ENGINE.md).

The host now sends full synthetic NPC snapshots alongside player state. The guest registry validates identity generations, tracks spawn/despawn and interpolates transforms and animation samples. See [NPC synchronization](docs/NPC_SYNC.md).

The host now processes synthetic interaction requests, shared switch changes and contested item collection, then sends a validated gameplay snapshot with both participants' counters. See [gameplay synchronization](docs/GAMEPLAY_SYNC.md).

The host now sends full world snapshots derived from its gameplay state. The guest checks consistency, object identities and generation-aware spawn/despawn/update transitions. Doors, containers, switches, items and environment flags are placeholders. See [world synchronization](docs/WORLD_SYNC.md).

## Build and validate (Windows, Visual Studio 2022)

```powershell
cmake -S . -B build -A Win32
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Manual loopback test: run `build\Release\bit_session.exe host 27500` and then `build\Release\bit_session.exe join 27500` in another terminal. Both processes exit after ten synthetic player-state exchanges and a graceful disconnect. See [network architecture](docs/NETWORK.md) for private LAN options. No game installation is needed for this test.

## Native Runtime Validation

Run this while a legitimate local game installation is running:

```powershell
py -3 tools/native_validate.py "C:\Games\BioShock Infinite" --running --out BIT-runtime.json
```

The report is path-redacted and contains executable identity and optional running-image observations. It does not validate engine version, live objects or a native adapter. See [native validation](docs/NATIVE_VALIDATION.md).

## Runtime diagnostics

```powershell
py -3 tools/runtime_probe.py "C:\Games\BioShock Infinite"
py -3 -m unittest discover -s tests -v
```

## Engine model demo

```powershell
build\Release\bit_engine_probe.exe synthetic
build\Release\bit_engine_probe.exe live
```

Live mode intentionally exits with code 3. No real engine objects are discovered yet.

## Next milestone

0.9.1 Native Runtime Validation: evidence collection is implemented; real installation report and verified engine interface are still required. The next planned feature milestone is 0.10.0 Elizabeth Synchronization, but actual native integration remains blocked.

See [roadmap](docs/ROADMAP.md). No proprietary game code, binaries or assets are included.
