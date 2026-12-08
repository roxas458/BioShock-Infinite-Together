# NPC synchronization 0.9.0

Protocol v7 retains host-to-guest NPC_SNAPSHOT (9) following each PLAYER_SNAPSHOT, with the same frame sequence and tick. GAMEPLAY_SNAPSHOT and WORLD_SNAPSHOT follow the NPC snapshot. Guest NPC messages are rejected by the host. This authority is a protocol role, not authentication.

Each complete snapshot contains an 8-byte header (tick and count, uint32) and 44 bytes per actor: ID, generation, XYZ, yaw, appearance model and variant, motion, phase and playback rate. Values are big-endian uint32 or IEEE binary32 as applicable. NPC IDs start at 100; model and animation identifiers are synthetic. Up to 20 actors fit in one 888-byte payload under the 1024-byte limit. There is no chunking or interest management yet.

The guest registry rejects duplicate IDs, invalid fields, stale ticks and stale generations. A missing actor is removed; reappearance requires an increased generation. Replacing an active generation yields a despawn and a spawn. State updates are transactional, with a history limit of 4096 unique IDs per session. Position, yaw and same-model animation samples interpolate between the last two accepted snapshots; new generations are never blended with old ones.

The CLI host generates NPCs 100 and 101, with periodic despawn/respawn of 101. The guest prints counts and interpolated positions. Updates remain once per second in the demo; no engine AI, actor spawning, combat, rendering, real NPC data or UE3 binding is implemented. A verified live interface and game testing are mandatory before describing this as playable NPC synchronization.

CTest includes codec round-trip and size bounds, malformed fields, lifecycle, generation ordering, interpolation and loopback authority rejection. Windows and two-machine LAN validation remain pending.
