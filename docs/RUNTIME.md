# Runtime diagnostics (0.2.0)

The runtime probe is a standalone read-only tool. It accepts a game directory or executable path and records file size, SHA-256, PE architecture, COFF timestamp, section count and Windows file version metadata when available.

Run:

    py -3 tools/runtime_probe.py "C:\Games\BioShock Infinite"

Exit codes: 0 = unverified candidate; 1 = incompatible name or architecture; 2 = missing, unreadable or malformed executable. A candidate is not an approved build. Version metadata and file names do not prove authenticity. No verified build hashes are available yet.

The tool neither launches nor modifies the game, and does not access process memory. No UE3 object addresses, hooks, native engine bindings or gameplay synchronization are implemented.

Tests use synthetic PE headers only, not proprietary game files. The next step is obtaining a report from a legitimate installed copy and validating an engine interface.

For a path-redacted report and optional observation of a running installation, see [Native Runtime Validation](NATIVE_VALIDATION.md). The original executable probe is reused unchanged.
