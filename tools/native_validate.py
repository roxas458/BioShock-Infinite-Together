"""Collect read-only, path-redacted runtime evidence from a local game installation."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys

from runtime_probe import locate, probe, ProbeError

PROCESS_QUERY = (
    "$ErrorActionPreference='Stop'; "
    "[Console]::OutputEncoding=[System.Text.UTF8Encoding]::new($false); "
    "$rows=@(Get-Process -Name BioShockInfinite -ErrorAction SilentlyContinue | "
    "ForEach-Object { $p=$null; try {$p=$_.Path} catch {}; "
    "[pscustomobject]@{path=$p} }); "
    "ConvertTo-Json -InputObject $rows -Compress"
)


def observe_process(executable):
    if os.name != "nt":
        return {"status": "unsupported_platform", "matching": 0, "other": 0, "unreadable": 0}
    try:
        # Fixed query; no game paths or user input are inserted into the command.
        root = Path(os.environ.get("SystemRoot", r"C:\Windows"))
        ps = root / "System32" / "WindowsPowerShell" / "v1.0" / "powershell.exe"
        result = subprocess.run(
            [str(ps), "-NoProfile", "-NonInteractive", "-Command", PROCESS_QUERY],
            capture_output=True, timeout=15, check=True,
        )
        rows = json.loads(result.stdout.decode("utf-8-sig"))
        if not isinstance(rows, list) or len(rows) > 1024:
            raise ValueError("unexpected process query result")
        return classify_processes(executable, rows)
    except (OSError, ValueError, subprocess.SubprocessError):
        return {"status": "query_failed", "matching": 0, "other": 0, "unreadable": 0}


def classify_processes(executable, rows):
    counts = {"matching": 0, "other": 0, "unreadable": 0}
    for row in rows:
        path = row.get("path") if isinstance(row, dict) else None
        if not isinstance(path, str) or not path:
            counts["unreadable"] += 1
            continue
        try:
            same = os.path.samefile(executable, path)
        except (OSError, ValueError):
            counts["unreadable"] += 1
            continue
        counts["matching" if same else "other"] += 1
    status = ("matching_process" if counts["matching"] else
              "unverified_process" if counts["unreadable"] else
              "different_installation" if counts["other"] else "not_running")
    return {"status": status, **counts}


def validate(game_path, check_running=False):
    executable = locate(game_path)
    report = probe(executable)
    process = (observe_process(executable) if check_running else
               {"status": "not_requested", "matching": 0, "other": 0, "unreadable": 0})
    candidate = report["status"] == "unverified_candidate"
    # Observation is not proof of an engine interface or that the game is playable.
    return {
        "schema": 1,
        "tool_version": "0.9.1",
        "executable": report,
        "process_observation": process,
        "checks": {
            "x86_candidate": candidate,
            "matching_running_image": process["status"] == "matching_process",
            "engine_version_verified": False,
            "live_object_reader_verified": False,
            "native_adapter_verified": False,
        },
        "native_status": "awaiting_engine_interface" if candidate else "incompatible_candidate",
        "gameplay_ready": False,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game_path", help="Game root or executable path")
    parser.add_argument("--running", action="store_true", help="Observe an already-running game")
    parser.add_argument("--out", type=Path, help="Create a new JSON report; never overwrite")
    args = parser.parse_args()
    try:
        report = validate(args.game_path, args.running)
    except (OSError, ProbeError):
        report = {"schema": 1, "tool_version": "0.9.1", "native_status": "probe_failed",
                  "gameplay_ready": False}
    output = json.dumps(report, indent=2, ensure_ascii=True) + "\n"
    if args.out:
        try:
            with args.out.open("x", encoding="utf-8") as file:
                file.write(output)
        except OSError:
            print("Cannot create report; choose a new output file.", file=sys.stderr)
            return 2
    print(output, end="")
    return 0 if report["native_status"] == "awaiting_engine_interface" else 2


if __name__ == "__main__":
    sys.exit(main())
