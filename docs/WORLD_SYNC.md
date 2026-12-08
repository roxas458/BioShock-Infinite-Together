# World synchronization 0.9.0

Protocol v7 adds WORLD_SNAPSHOT (12) immediately after GAMEPLAY_SNAPSHOT with the same sequence/tick. The host derives this full synthetic snapshot from the same authoritative gameplay result. Guests cannot send world snapshots.

An 8-byte header contains tick and count. Each 28-byte record contains uint32 ID, generation, kind and binary state, then XYZ binary32 position, all big-endian. Up to 32 objects fit in a 904-byte payload. World IDs are scoped to this registry and start at 200. Kinds: door, container, item, switch and environment. These are placeholder identifiers, not actual UE3 objects.

The test switch (200), door (210) and environment flag (212) mirror the shared switch; container (211) reflects whether any test item has been collected. Items 201–208 disappear when collected. Decorative object 220 periodically disappears and returns with an incremented generation. These are demonstration rules, not the actual game rules or independent door/container interactions.

The client checks gameplay/world consistency before committing the world registry. It rejects duplicate IDs, invalid fields, stale ticks, stale generations and changing kind within a generation. Full snapshots produce spawn, despawn and update lists. A removed object can return only with a higher generation. History is capped at 4096 IDs. Registry pointers are valid until the next successful apply. There is no chunking, level partitioning, environmental rendering or actual engine interaction.

CTest covers codec/size bounds, invalid records, cross-subsystem consistency, lifecycle and ordering. The loopback fixture compares received snapshots against generated host state and rejects unauthorized world messages. A Windows build and live game integration remain unverified.
