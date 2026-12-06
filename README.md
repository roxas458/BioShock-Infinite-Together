# BioShock Infinite Together

**0.1.0 — Project Foundation**

An open-source research project aiming to enable cooperative campaign gameplay in BioShock Infinite.

## Current implementation

A standalone C++20 TCP handshake prototype with versioned fixed-size messages, loopback-only hosting, exact-length I/O and malformed handshake rejection. It does not yet load into the game, synchronize players, or provide playable cooperative gameplay.

## Build and validate (Windows, Visual Studio 2022)

```powershell
cmake -S . -B build -A Win32
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Manual loopback test: run `build\Release\bit_session.exe host 27500` and then `build\Release\bit_session.exe join 27500` in another terminal. Both processes exit after the handshake. No game installation is needed for this test.

## Next milestone

0.2.0 Game Runtime Integration: identify compatible versions and verify legitimate game files without modifying them.

See [roadmap](docs/ROADMAP.md). No proprietary game code, binaries or assets are included.
