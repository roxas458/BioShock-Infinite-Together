import hashlib
import io
from pathlib import Path
import struct
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from runtime_probe import ProbeError, parse_pe, probe


def fixture(machine=0x14C, magic=0x10B, flags=2):
    data = bytearray(512)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 60, 64)
    data[64:68] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", data, 68, machine, 1, 123, 0, 0, 224, flags)
    struct.pack_into("<H", data, 88, magic)
    return bytes(data)


class RuntimeTests(unittest.TestCase):
    def test_x86(self):
        data = fixture()
        self.assertTrue(parse_pe(io.BytesIO(data), len(data))["x86_candidate"])

    def test_x64(self):
        data = fixture(0x8664, 0x20B)
        self.assertFalse(parse_pe(io.BytesIO(data), len(data))["x86_candidate"])

    def test_dll(self):
        data = fixture(flags=0x2002)
        self.assertFalse(parse_pe(io.BytesIO(data), len(data))["x86_candidate"])

    def test_truncated(self):
        data = fixture()[:100]
        with self.assertRaises(ProbeError):
            parse_pe(io.BytesIO(data), len(data))

    def test_bad_signature(self):
        with self.assertRaises(ProbeError):
            parse_pe(io.BytesIO(bytes(512)), 512)

    def test_invalid_section(self):
        data = bytearray(fixture())
        struct.pack_into("<II", data, 88 + 224 + 16, 512, 400)
        with self.assertRaises(ProbeError):
            parse_pe(io.BytesIO(data), len(data))

    def test_missing(self):
        with tempfile.TemporaryDirectory() as temp:
            with self.assertRaises(ProbeError):
                probe(temp)

    def test_candidate_not_approved(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            executable = root / "Binaries" / "Win32" / "BioShockInfinite.exe"
            executable.parent.mkdir(parents=True)
            data = fixture()
            executable.write_bytes(data)
            with patch("runtime_probe.file_version", return_value=None):
                report = probe(root)
                self.assertEqual(report["status"], "unverified_candidate")
                self.assertEqual(report["sha256"], hashlib.sha256(data).hexdigest())
                self.assertEqual(report["runtime_integration"], "not_implemented")
                other = root / "Other.exe"
                other.write_bytes(data)
                self.assertEqual(probe(other)["status"], "incompatible")


if __name__ == "__main__":
    unittest.main()
