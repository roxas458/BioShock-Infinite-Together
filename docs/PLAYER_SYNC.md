# Player synchronization 0.5.0

Protocol v3 adds PLAYER_UPDATE (7) and PLAYER_SNAPSHOT (8). Each contains 28 bytes: participant ID and tick as unsigned 32-bit integers, XYZ position, yaw and pitch as IEEE-754 binary32 values, all in big-endian order.

The host accepts ID 2 only; the guest accepts ID 1 only. State tick must match frame sequence and increase monotonically. Non-finite or out-of-range values and incorrect payload sizes are rejected. Coordinates are abstract test units and angles are degrees.

The guest transmits generated test movement and receives a generated host state once per second in the CLI demo. The host tracks guest state. PlayerTrack retains two snapshots and supports clamped linear position/pitch interpolation and shortest-arc yaw interpolation. The CLI displays the midpoint as a diagnostic; no adaptive jitter buffer, real-time render loop or extrapolation is implemented.

This is synthetic bidirectional TCP replication, not real player synchronization in BioShock Infinite. No real engine objects are read, spawned or modified. A verified live engine adapter remains a prerequisite. Protocol v3 is incompatible with v2.

The new CTest cases cover encoding, validation, ordering and interpolation. The socket selftest also covers malformed player payloads and mismatched participant IDs.
