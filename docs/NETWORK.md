# BIT network architecture 0.9.0

Standalone TCP prototype. One host (ID 1) and one guest (ID 2) per session. Protocol v7 is incompatible with earlier versions.

Each message starts with a 12-byte header: BIT magic, version 7, type, reserved zero, big-endian payload length and big-endian nonzero sequence. Payload limit: 1024 bytes. HELLO/WELCOME assigns fixed session-local IDs, then PING/PONG exchanges maintain the connection, and LEAVE/BYE closes it. Invalid message types, sequence mismatches and transport failures close the session. No reconnect, encryption, authentication or real gameplay data yet. See [player synchronization](PLAYER_SYNC.md) for the new synthetic state messages.

Loopback is default. On trusted private LANs only, specify the host's own private IPv4 address when hosting and the same address when joining. Do not expose the port to the internet. No port forwarding is required or supported. Only RFC1918 and loopback addresses are accepted as explicit destinations/bind addresses; this is not peer authentication.

    bit_session host 27500
    bit_session join 27500 127.0.0.1 30

Each player update must be followed by GAMEPLAY_REQUEST; the host responds with PLAYER_SNAPSHOT, NPC_SNAPSHOT, GAMEPLAY_SNAPSHOT and WORLD_SNAPSHOT in order using the request sequence. See [gameplay synchronization](GAMEPLAY_SYNC.md) and [world synchronization](WORLD_SYNC.md). See [NPC synchronization](NPC_SYNC.md). The guest sends one synthetic player update per second, with configurable count from 1 to 3600. The host waits up to 60 seconds for the initial connection. Send and receive operations have 5-second socket timeouts (per call, not total frame deadlines). One session per host process. There is no live engine connection.

CTest covers codec validation, a valid multi-message session, malformed header, sequence mismatch, malformed player payload, incorrect participant ID, invalid motion state, unauthorized guest NPC/gameplay/world snapshots, forged gameplay actor, malformed gameplay action, and abrupt disconnect on loopback. LAN needs separate two-machine validation.
