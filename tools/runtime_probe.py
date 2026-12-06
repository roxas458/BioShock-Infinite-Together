"""Read-only BioShock Infinite executable diagnostics. No process access."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import sys


class ProbeError(ValueError):
    pass


def parse_pe(stream, size):
    def read_at(offset, length):
        if offset < 0 or offset + length > size:
            raise ProbeError("truncated PE structure")
        stream.seek(offset)
        data = stream.read(length)
        if len(data) != length:
            raise ProbeError("short read")
        return data

    dos = read_at(0, 64)
    if dos[:2] != b"MZ":
        raise ProbeError("missing DOS signature")
    offset = struct.unpack_from("<I", dos, 60)[0]
    if offset < 64 or offset > 16 * 1024 * 1024:
        raise ProbeError("invalid PE offset")
    header = read_at(offset, 24)
    if header[:4] != b"PE\0\0":
        raise ProbeError("missing PE signature")
    machine, sections, timestamp, _, _, opt_size, flags = struct.unpack_from(
        "<HHIIIHH", header, 4)
    if not 1 <= sections <= 96:
        raise ProbeError("invalid section count")
    if opt_size < 96 or opt_size > 4096:
        raise ProbeError("invalid optional header length")
    optional = read_at(offset + 24, opt_size)
    magic = struct.unpack_from("<H", optional)[0]
    if magic not in (0x10B, 0x20B):
        raise ProbeError("unknown optional header format")
    if magic == 0x20B and opt_size < 112:
        raise ProbeError("truncated PE32+ optional header")
    table = read_at(offset + 24 + opt_size, 40 * sections)
    for i in range(sections):
        raw_size, raw_offset = struct.unpack_from("<II", table, i * 40 + 16)
        if raw_size and (not raw_offset or raw_offset + raw_size > size):
            raise ProbeError("section data outside file")
    return {
        "machine": f"0x{machine:04x}",
        "format": "PE32" if magic == 0x10B else "PE32+",
        "coff_timestamp": timestamp,
        "sections": sections,
        "executable": bool(flags & 0x0002),
        "dll": bool(flags & 0x2000),
        "x86_candidate": machine == 0x14C and magic == 0x10B
                         and bool(flags & 2) and not bool(flags & 0x2000),
    }


def file_version(path):
    if os.name != "nt":
        return None
    import ctypes as c
    from ctypes import wintypes as w
    api = c.WinDLL("version", use_last_error=True)
    get_size = api.GetFileVersionInfoSizeW
    get_size.argtypes = [w.LPCWSTR, c.POINTER(w.DWORD)]
    get_size.restype = w.DWORD
    read = api.GetFileVersionInfoW
    read.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, c.c_void_p]
    read.restype = w.BOOL
    query = api.VerQueryValueW
    query.argtypes = [c.c_void_p, w.LPCWSTR, c.POINTER(c.c_void_p),
                      c.POINTER(w.UINT)]
    query.restype = w.BOOL
    handle = w.DWORD()
    size = get_size(str(path), c.byref(handle))
    if not 52 <= size <= 16 * 1024 * 1024:
        return None
    buffer = c.create_string_buffer(size)
    if not read(str(path), 0, size, buffer):
        return None
    ptr, length = c.c_void_p(), w.UINT()
    if not query(buffer, "\\", c.byref(ptr), c.byref(length)):
        return None
    if not ptr.value or length.value < 52:
        return None
    signature, _, ms, ls = struct.unpack_from("<IIII", c.string_at(ptr, 16))
    if signature != 0xFEEF04BD:
        return None
    return ".".join(str(n) for n in (ms >> 16, ms & 65535, ls >> 16, ls & 65535))


def locate(root):
    root = Path(root)
    candidates = [root / "Binaries" / "Win32" / "BioShockInfinite.exe",
                  root / "BioShockInfinite.exe"]
    if root.is_file():
        return root
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    raise ProbeError("executable not found; pass the game root or executable path")


def probe(root):
    path = locate(root)
    with path.open("rb") as stream:
        initial = os.fstat(stream.fileno())
        pe = parse_pe(stream, initial.st_size)
        stream.seek(0)
        digest = hashlib.sha256()
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
        final = os.fstat(stream.fileno())
        if (initial.st_size, initial.st_mtime_ns) != (final.st_size, final.st_mtime_ns):
            raise ProbeError("file changed during inspection")
    named = path.name.lower() == "bioshockinfinite.exe"
    return {
        "schema": 1,
        "tool_version": "0.2.0",
        "file_name": path.name,
        "size_bytes": initial.st_size,
        "sha256": digest.hexdigest(),
        "file_version": file_version(path),
        "pe": pe,
        "status": "unverified_candidate" if named and pe["x86_candidate"]
                  else "incompatible",
        "runtime_integration": "not_implemented",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game_path", help="Game root or executable path")
    args = parser.parse_args()
    try:
        report = probe(args.game_path)
    except (OSError, ProbeError) as error:
        print(json.dumps({"schema": 1, "status": "error",
                          "error": str(error)}, indent=2))
        return 2
    print(json.dumps(report, indent=2))
    return 0 if report["status"] == "unverified_candidate" else 1


if __name__ == "__main__":
    sys.exit(main())
