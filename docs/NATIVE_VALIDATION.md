# Native Runtime Validation 0.9.1

This checkpoint collects evidence from a legitimate local installation; it does not supply an engine adapter. The game need not be modified, and no administrator access, injection, process-memory scanning or proprietary binaries are required.

1. Extract the project or Windows validation artifact.
2. Launch BioShock Infinite normally and load a save or start a new game.
3. In a separate Command Prompt, run (replace the example installation path):

       py -3 tools\native_validate.py "C:\Games\BioShock Infinite" --running --out BIT-runtime.json

   If using Steam, the installation path can be found through the game's local files menu. Python 3 must be installed. The report can be generated without --running if process observation is unavailable. Use a new report filename on repeated runs.

4. Share only BIT-runtime.json for review, not the executable or game files. Review the report before sharing. The report contains the executable basename, hash, PE architecture, version metadata and process match counts, but not absolute paths or PIDs. A matching process only means that a process image points to the same local file at observation time. It does not prove that the loaded code matches the current on-disk bytes or that a gameplay scene is active.

The probe returns exit 0 for an unverified x86 candidate with a successfully collected report; exit 2 for probe/output failure or an incompatible candidate. The process status separately reports matching_process, not_running, different_installation, unverified_process, query_failed, unsupported_platform or not_requested. No matching process is required for exit 0.

## Acceptance gates

- Executable identity: obtain and review a real SHA-256, PE architecture and version report.
- Process observation: confirm the installed executable can be observed while the user is playing.
- Engine interface: identify a legitimate, independently verified integration interface for that build; an EXE version is not an engine version.
- Read-only live validation: demonstrate repeatable, real player and level observations correlated with in-game changes, without using synthetic fixtures.
- Adapter validation: test lifetime, scene changes, failures and clean shutdown before adding writes or multiplayer replication.

Only the diagnostic tooling and synthetic tests are implemented now. The last three gates are blocked by the absence of a verified interface; the first two await local evidence. No supported game builds are declared. The existing engine demo still returns unavailable in live mode. Windows CI validates standalone code, not actual in-game behavior.
