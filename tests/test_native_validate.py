import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from native_validate import classify_processes, validate
from test_runtime_probe import fixture


class NativeValidationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.game = Path(self.temp.name) / "BioShockInfinite.exe"
        self.game.write_bytes(fixture())

    def test_candidate_not_native(self):
        report = validate(self.game)
        self.assertEqual(report["native_status"], "awaiting_engine_interface")
        self.assertTrue(report["checks"]["x86_candidate"])
        self.assertFalse(report["checks"]["native_adapter_verified"])
        self.assertFalse(report["gameplay_ready"])
        self.assertEqual(report["process_observation"]["status"], "not_requested")
        self.assertNotIn(self.temp.name, json.dumps(report))

    def test_matching_process_not_native(self):
        with patch("native_validate.observe_process", return_value={
            "status": "matching_process", "matching": 1, "other": 0, "unreadable": 0
        }):
            report = validate(self.game, True)
        self.assertTrue(report["checks"]["matching_running_image"])
        self.assertFalse(report["checks"]["live_object_reader_verified"])
        self.assertFalse(report["gameplay_ready"])

    def test_process_classification(self):
        other = self.game.with_name("Other.exe")
        other.write_bytes(b"other")
        self.assertEqual(classify_processes(self.game, [])["status"], "not_running")
        self.assertEqual(classify_processes(self.game, [{"path": str(other)}])["status"],
                         "different_installation")
        self.assertEqual(classify_processes(self.game, [{"path": None}])["status"],
                         "unverified_process")
        result = classify_processes(self.game, [{"path": str(self.game)},
                                              {"path": str(other)}, {"path": None}])
        self.assertEqual(result, {"status": "matching_process", "matching": 1,
                                  "other": 1, "unreadable": 1})

    def test_incompatible(self):
        self.game.write_bytes(fixture(0x8664, 0x20B))
        report = validate(self.game)
        self.assertEqual(report["native_status"], "incompatible_candidate")
        self.assertFalse(report["checks"]["x86_candidate"])

    def test_cli_no_overwrite(self):
        output = self.game.with_name("report.json")
        script = Path(__file__).resolve().parents[1] / "tools" / "native_validate.py"
        command = [sys.executable, str(script), str(self.game), "--out", str(output)]
        first = subprocess.run(command, capture_output=True, timeout=10)
        self.assertEqual(first.returncode, 0, first.stderr)
        saved = output.read_bytes()
        second = subprocess.run(command, capture_output=True, timeout=10)
        self.assertEqual(second.returncode, 2)
        self.assertEqual(output.read_bytes(), saved)
        self.assertFalse(json.loads(saved)["gameplay_ready"])


if __name__ == "__main__":
    unittest.main()
