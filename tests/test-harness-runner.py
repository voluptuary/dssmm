#!/usr/bin/env python3
"""Exercise the shared harness runner's failure and interruption evidence."""
from contextlib import redirect_stderr, redirect_stdout
import importlib.util
import io
import json
from pathlib import Path
import sys
from subprocess import CompletedProcess
import tempfile
import unittest
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[1]
RUNNER_PATH = ROOT / "harnesses/run.py"
SPEC = importlib.util.spec_from_file_location("dssmm_harness_runner", RUNNER_PATH)
runner = importlib.util.module_from_spec(SPEC)
sys.modules[SPEC.name] = runner
SPEC.loader.exec_module(runner)


class HarnessRunner(unittest.TestCase):
    def setUp(self):
        build_dir = ROOT / "build"
        build_dir.mkdir(exist_ok=True)
        self.tempdir = tempfile.TemporaryDirectory(dir=build_dir)
        self.previous_results = runner.RESULTS
        self.previous_steps = runner.STEPS
        self.previous_versions = runner.VERSION_COMMANDS
        runner.RESULTS = Path(self.tempdir.name)
        runner.STEPS = []
        runner.VERSION_COMMANDS = []

    def tearDown(self):
        runner.RESULTS = self.previous_results
        runner.STEPS = self.previous_steps
        runner.VERSION_COMMANDS = self.previous_versions
        self.tempdir.cleanup()

    def run_main(self, steps, timeout=5):
        runner.STEPS = steps
        output = io.StringIO()
        with redirect_stdout(output), redirect_stderr(io.StringIO()):
            result = runner.main(["--step-timeout", str(timeout)])
        run_dirs = list(Path(self.tempdir.name).iterdir())
        self.assertEqual(len(run_dirs), 1)
        manifest_path = run_dirs[0] / "run.json"
        manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
        self.assertFalse(manifest_path.with_suffix(".json.tmp").exists())
        return result, manifest, run_dirs[0], output.getvalue()

    def test_version_probe_reports_missing_tools(self):
        with patch("shutil.which", return_value=None):
            self.assertEqual(
                {"status": "missing"},
                runner.command_version("not-installed", ["--version"]),
            )

    def test_version_probe_records_timeout(self):
        with patch("shutil.which", return_value=sys.executable):
            result = runner.command_version(
                "python", ["-c", "import time; time.sleep(1)"], timeout_seconds=0.02
            )
        self.assertEqual("timeout", result["status"])
        self.assertEqual(0.02, result["timeout_seconds"])

    def test_mkfs_help_probe_extracts_its_version(self):
        response = CompletedProcess(
            ["mkfs.vfat", "--help"],
            0,
            stdout="Usage: mkfs.vfat ...\nmkfs.fat 4.2 (2021-01-31)\n",
            stderr="",
        )
        with patch("shutil.which", return_value="/usr/sbin/mkfs.vfat"), patch(
            "subprocess.run", return_value=response
        ):
            result = runner.command_version("mkfs.vfat", ["--help"])
        self.assertEqual("ok", result["status"])
        self.assertEqual("mkfs.fat 4.2 (2021-01-31)", result["version"])

    def test_failure_is_recorded_with_bounded_log_reference(self):
        result, manifest, _, _ = self.run_main([
            ("intentional-failure", [
                sys.executable,
                "-c",
                "print('expected failure'); raise SystemExit(7)",
            ]),
        ])
        self.assertEqual(7, result)
        self.assertEqual("failed", manifest["status"])
        self.assertEqual(7, manifest["steps"][0]["exit_code"])
        self.assertIn(
            "expected failure",
            (ROOT / manifest["steps"][0]["log"]).read_text(encoding="utf-8"),
        )

    def test_timeout_is_recorded_as_failure(self):
        result, manifest, _, _ = self.run_main([
            ("intentional-timeout", [
                sys.executable, "-c", "import time; time.sleep(5)"
            ]),
        ], timeout=1)
        self.assertEqual(124, result)
        self.assertEqual("failed", manifest["status"])
        self.assertTrue(manifest["steps"][0]["timed_out"])
        self.assertIsNone(manifest["current_step"])

    def test_budget_failure_preserves_passing_card_verdicts(self):
        cards = [("card-a", ["unused"]), ("card-b", ["unused"])]

        def pass_check(_command, log_path, _timeout):
            log_path.write_text("verification passed\n", encoding="utf-8")
            return {"exit_code": 0}

        with (patch.object(runner, "CARD_STEPS", cards),
              patch.object(runner, "run_step", pass_check),
              patch.object(runner.time, "monotonic", side_effect=[0, 0, 2, 2, 2.5, 2.5]),
              redirect_stdout(io.StringIO())):
            result = runner.main(["--card-timings", "--budget-seconds", "1"])
        run_dir = next(Path(self.tempdir.name).iterdir())
        manifest = json.loads((run_dir / "run.json").read_text(encoding="utf-8"))
        self.assertEqual(result, 1)
        self.assertEqual(manifest["status"], "over-budget")
        self.assertEqual([step["exit_code"] for step in manifest["steps"]], [0, 0])
        self.assertEqual([step["within_budget"] for step in manifest["steps"]], [False, True])

    def test_card_sweep_times_later_cards_after_a_failure(self):
        cards = [("card-a", [sys.executable, "-c", "raise SystemExit(7)"]),
                 ("card-b", [sys.executable, "-c", "print('verified')"])]
        with (patch.object(runner, "CARD_STEPS", cards),
              redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO())):
            result = runner.main(["--card-timings"])
        run_dir = next(Path(self.tempdir.name).iterdir())
        manifest = json.loads((run_dir / "run.json").read_text(encoding="utf-8"))
        self.assertEqual(result, 7)
        self.assertEqual(manifest["status"], "failed")
        self.assertEqual([step["exit_code"] for step in manifest["steps"]], [7, 0])

    def test_interrupt_is_not_reported_as_success(self):
        runner.STEPS = [("interrupted", ["unused"])]
        def interrupt(_command, log_path, _timeout):
            log_path.write_text("interrupted test\n", encoding="utf-8")
            raise KeyboardInterrupt()

        with patch.object(runner, "run_step", interrupt):
            output = io.StringIO()
            with redirect_stdout(output), redirect_stderr(io.StringIO()):
                result = runner.main(["--step-timeout", "5"])
        run_dir = next(Path(self.tempdir.name).iterdir())
        manifest = json.loads((run_dir / "run.json").read_text(encoding="utf-8"))
        self.assertEqual(130, result)
        self.assertEqual("interrupted", manifest["status"])
        self.assertTrue(manifest["steps"][0]["interrupted"])


if __name__ == "__main__":
    unittest.main()
