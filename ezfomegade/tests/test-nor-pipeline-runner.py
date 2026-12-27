#!/usr/bin/env python3
"""Check that failed mGBA window discovery still reaps the process."""
from pathlib import Path
import runpy
import signal
import unittest
from unittest.mock import Mock, patch


PIPELINE = Path(__file__).resolve().parents[1] / "scripts/test-boot-nor-pipeline.py"
MgbaRun = runpy.run_path(str(PIPELINE))["MgbaRun"]


class EmulatorCleanup(unittest.TestCase):
    def test_stop_without_window(self):
        runner = MgbaRun.__new__(MgbaRun)
        runner.window = None
        runner.proc = Mock()
        runner.proc.poll.side_effect = [None, None]

        with patch("subprocess.run") as xdotool:
            runner.stop()

        xdotool.assert_not_called()
        runner.proc.send_signal.assert_called_once_with(signal.SIGINT)
        runner.proc.wait.assert_called_once_with(timeout=5)


if __name__ == "__main__":
    unittest.main()
