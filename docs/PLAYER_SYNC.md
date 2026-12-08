# Player synchronization 0.9.0

Protocol v7 retains the v4 layout for PLAYER_UPDATE (7) and PLAYER_SNAPSHOT (8) to 52 bytes, all big-endian. Wire layout (offsets in bytes):

| Offset | Field | Type |
| --- | --- | --- |
| 0, 4 | participant ID, tick | uint32 |
| 8, 12, 16 | XYZ position | binary32 |
| 20, 24 | view yaw, pitch | binary32 |
| 28 | body yaw | binary32 |
| 32, 36 | abstract model, variant | uint32 |
| 40 | motion | uint32 |
| 44, 48 | normalized phase, playback rate | binary32 |

Model IDs 1–16 and variants 0–15 are placeholders, not actual game assets. Motion values 0–5 are idle, walk, run, jump, crouch and crouch_walk. Phase is in [0,1] and playback rate in [0,4]. No skeletal meshes, game animation clips or UE3 bindings are available.

PlayerTrack blends body and view yaw over the shortest arc. Same-motion cyclic phases use shortest circular interpolation; jump phase is linear. Different motions produce a crossfade descriptor (from, to, weight); no renderer consumes it yet. Appearance changes switch discretely at the midpoint and do not crossfade across models. The CLI logs the descriptor and placeholder appearance. The demo is still one update per second, not a real-time animation system.

The host accepts ID 2 only; the guest accepts ID 1 only. State tick must match frame sequence and increase monotonically. Non-finite or out-of-range values and incorrect payload sizes are rejected. Coordinates are abstract test units and angles are degrees.

The guest transmits generated test movement and receives a generated host state once per second in the CLI demo. The host tracks guest state. PlayerTrack retains two snapshots and supports clamped linear position/pitch interpolation and shortest-arc yaw interpolation. The CLI displays the midpoint as a diagnostic; no adaptive jitter buffer, real-time render loop or extrapolation is implemented.

This is synthetic bidirectional TCP replication, not real player synchronization in BioShock Infinite. No real engine objects are read, spawned or modified. A verified live engine adapter remains a prerequisite. Protocol v7 is incompatible with earlier versions. A gameplay request follows each player update; the host returns player, NPC, gameplay and world snapshots.

The new CTest cases cover encoding, validation, ordering, interpolation, appearance validation, animation validation and blend descriptors. The socket selftest also covers malformed player payloads and mismatched participant IDs and invalid animation enum values.
