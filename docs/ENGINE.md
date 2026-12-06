# Engine object model (0.3.0)

This is a portable model and test harness, not a BioShock Infinite UE3 binding. The source interface exposes complete read-only snapshots, while the registry tracks object IDs, categories, display names and optional coordinates. IDs are local abstract identifiers, not memory addresses or verified engine handles.

Epoch changes reset identities; sequence numbers must increase within an epoch. Duplicate IDs, invalid names, non-finite positions and oversized snapshots are rejected without changing registry state. Delta IDs are deterministic. Registry pointers remain valid only until the next successful apply. The registry is single-threaded.

Run bit_engine_probe synthetic for a three-object fixture. Run bit_engine_probe live to explicitly report that no verified provider exists (exit 3). The synthetic data never represents actual Booker, Elizabeth or level objects.

A verified game build report and a supported or independently validated engine interface are required before a live provider can be implemented. No guessed offsets, game hooks or process inspection are included.
