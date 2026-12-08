# Roadmap

- 0.1.0 Project Foundation: standalone local TCP handshake and validation.
- 0.2.0 Game Runtime Integration: identify supported legitimate game builds and read-only compatibility checks.
- 0.3.0 Engine Object Discovery: abstract registry and synthetic snapshot harness implemented; live engine interface still pending.
- 0.4.0 Network Architecture: bounded frame codec, two-participant session lifecycle and private LAN opt-in implemented; validation pending.
- 0.5.0 Player Synchronization: synthetic bidirectional TCP state exchange and interpolation implemented; live engine integration and validation pending.
- 0.6.0 Player Appearance & Animations: abstract appearance IDs, body yaw, six motion states and interpolation/crossfade descriptors exchanged by the synthetic TCP session; validation pending.
- 0.7.0 NPC Synchronization: host-authoritative synthetic snapshots, generation-aware lifecycle and interpolation implemented; validation pending.
- 0.8.0 Gameplay Synchronization: host-authoritative synthetic interaction requests, shared switch, unique collection and counters implemented; validation pending.
- 0.9.0 World Synchronization: synthetic world object state and lifecycle.
- Later: shared world state, Elizabeth, dialogue, transitions, persistence and stability.

These milestones are targets, not implemented capabilities. No game binaries or assets are distributed. A playable campaign requires verified game integration.
