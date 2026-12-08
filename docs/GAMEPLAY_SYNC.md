# Gameplay synchronization 0.9.0

Protocol v7 retains GAMEPLAY_REQUEST (10) and GAMEPLAY_SNAPSHOT (11). Each player update must be followed by a matching request (including explicit no-action). The host replies with player, NPC, gameplay and world snapshots in that order. Each uses the same sequence/tick.

The 16-byte request consists of actor ID, tick, action and target (big-endian uint32). Supported synthetic actions: no action (target 0), toggle a shared switch (target 200), or collect one of eight placeholder items (201–208). The 36-byte result contains tick, guest outcome, guest target, shared switch, collected mask, two interaction counters and two inventory counters.

The host binds the guest request to actor 2 and computes all state changes. Duplicate/stale ticks and malformed requests are rejected; collected items cannot be granted twice. Host action is processed first at a given tick, then the guest. The guest validates response layout and sequence. This is connection-role authority, not authentication. There is no proximity check, real inventory, combat, real object mapping, persistence, or engine adapter. The example uses generated data only and resets when a session ends.

CTest adds codec, validation, authority, contested collection and shared state tests. The loopback selftest exercises the new round trip, forged actor and malformed action rejection, and unauthorized client snapshots. The reference authority used in selftest is only a deterministic fixture, not an independent engine simulation. Windows validation remains manual. See [world synchronization](WORLD_SYNC.md) for consistency rules.
