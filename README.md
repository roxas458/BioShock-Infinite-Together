# BioShock Infinite Together

**0.3.0 — Engine Object Discovery (model)**

An open-source research project aiming to enable cooperative campaign gameplay in BioShock Infinite.

## Current implementation

A standalone C++20 TCP handshake prototype with versioned fixed-size messages, loopback-only hosting, exact-length I/O and malformed handshake rejection. It does not yet load into the game, synchronize players, or provide playable cooperative gameplay.

The new Python 3 runtime probe inspects an installed executable without running or modifying it. It reports PE format, architecture, SHA-256 and Windows version metadata when available. A report is an unverified candidate, not a supported build. See [runtime diagnostics](docs/RUNTIME.md).

The C++ engine model now provides an abstract snapshot source, validated object registry and deterministic added/removed/changed IDs. The included provider is synthetic only; live mode reports unavailable. See [engine model](docs/ENGINE.md).

## Build and validate (Windows, Visual Studio 2022)

```powershell
cmake -S . -B build -A Win32
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Manual loopback test: run `build\Release\bit_session.exe host 27500` and then `build\Release\bit_session.exe join 27500` in another terminal. Both processes exit after the handshake. No game installation is needed for this test.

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

0.4.0 Network Architecture: framed messages, persistent sessions and optional LAN transport. Real game integration still requires a verified build and interface.

See [roadmap](docs/ROADMAP.md). No proprietary game code, binaries or assets are included.
