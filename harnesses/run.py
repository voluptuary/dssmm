#!/usr/bin/env python3
"""Run DSSMM's repository-wide offline verification and record its evidence."""
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time


ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT / "build" / "harnesses"
STEPS = [
    ("shared-checks", ["make", "check-agent"]),
    ("all-kernel-verifiers", ["make", "verify-all"]),
    ("arm-compositor-benchmark", [
        sys.executable,
        "superfw/scripts/test-artwork-compositor-arm.py",
        "--benchmark",
    ]),
]


def command_version(name, arguments):
    executable = shutil.which(name)
    if executable is None and name == "mgba":
        candidate = os.environ.get("MGBA_BIN", "/usr/games/mgba")
        if Path(candidate).is_file():
            executable = candidate
    if executable is None:
        return None
    result = subprocess.run(
        [executable, *arguments],
        cwd=ROOT,
        check=False,
        capture_output=True,
        text=True,
        timeout=10,
    )
    output = (result.stdout or result.stderr).strip().splitlines()
    return {
        "executable": executable,
        "exit_code": result.returncode,
        "version": output[0] if output else "",
    }


def git_value(*arguments):
    return subprocess.run(
        ["git", *arguments],
        cwd=ROOT,
        check=True,
        capture_output=True,
        text=True,
    ).stdout.strip()


def save_manifest(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def main():
    timestamp = datetime.now(timezone.utc)
    run_id = f"{timestamp.strftime('%Y%m%dT%H%M%SZ')}-{os.getpid()}"
    run_dir = RESULTS / run_id
    run_dir.mkdir(parents=True, exist_ok=False)
    manifest_path = run_dir / "run.json"
    started = time.monotonic()
    manifest = {
        "run_id": run_id,
        "started_utc": timestamp.isoformat(),
        "source_commit": git_value("rev-parse", "HEAD"),
        "working_tree_dirty": bool(git_value("status", "--porcelain")),
        "network_access": "not used by this runner",
        "tools": {
            name: command_version(name, arguments)
            for name, arguments in (
                ("python3", ["--version"]),
                ("make", ["--version"]),
                ("gcc", ["--version"]),
                ("mkfs.vfat", ["--help"]),
                ("mcopy", ["-V"]),
                ("arm-none-eabi-gcc", ["--version"]),
                ("mgba", ["--version"]),
            )
        },
        "steps": [],
        "status": "running",
    }
    save_manifest(manifest_path, manifest)

    for name, command in STEPS:
        log_path = run_dir / f"{name}.log"
        step_started = time.monotonic()
        with log_path.open("w", encoding="utf-8") as log:
            result = subprocess.run(
                command,
                cwd=ROOT,
                stdout=log,
                stderr=subprocess.STDOUT,
                check=False,
                text=True,
            )
        step = {
            "name": name,
            "command": command,
            "log": str(log_path.relative_to(ROOT)),
            "duration_seconds": round(time.monotonic() - step_started, 3),
            "exit_code": result.returncode,
        }
        manifest["steps"].append(step)
        save_manifest(manifest_path, manifest)
        outcome = "PASS" if result.returncode == 0 else "FAIL"
        print(f"{outcome} {name} ({step['duration_seconds']}s); log: {step['log']}")
        if result.returncode != 0:
            tail = log_path.read_text(encoding="utf-8", errors="replace").splitlines()[-40:]
            print("\n".join(tail), file=sys.stderr)
            manifest["status"] = "failed"
            break
    else:
        manifest["status"] = "passed"

    manifest["duration_seconds"] = round(time.monotonic() - started, 3)
    manifest["completed_utc"] = datetime.now(timezone.utc).isoformat()
    save_manifest(manifest_path, manifest)
    print(f"Run manifest: {manifest_path.relative_to(ROOT)}")
    return 0 if manifest["status"] == "passed" else 1


if __name__ == "__main__":
    raise SystemExit(main())
