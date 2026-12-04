#!/usr/bin/env python3
"""Run DSSMM's repository-wide offline verification and record its evidence."""
import argparse
from collections import deque
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time


ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT / "build" / "harnesses"
DEFAULT_STEP_TIMEOUT = 7200
TERMINATE_GRACE_SECONDS = 5
STEPS = [
    ("shared-checks", ["make", "check-agent"]),
    ("all-kernel-verifiers", ["make", "verify-all"]),
    ("arm-compositor-benchmark", [
        sys.executable,
        "superfw/scripts/test-artwork-compositor-arm.py",
        "--benchmark",
    ]),
]
CARD_STEPS = [
    (lane, ["make", f"verify-{lane}"])
    for lane in ("ezfomegade", "ezfomega", "ezfblue", "ezfair")
] + [
    (f"superfw-{board}", ["bash", "superfw/scripts/verify.sh", board])
    for board in ("chis", "sd", "lite")
]
VERSION_COMMANDS = (
    ("python3", ["--version"]),
    ("make", ["--version"]),
    ("gcc", ["--version"]),
    ("g++", ["--version"]),
    ("mkfs.vfat", ["--help"]),
    ("mmd", ["-V"]),
    ("mcopy", ["-V"]),
    ("arm-none-eabi-gcc", ["--version"]),
    ("arm-none-eabi-g++", ["--version"]),
    ("lcov", ["--version"]),
    ("node", ["--version"]),
    ("mgba", ["--version"]),
)
ENVIRONMENT_KEYS = (
    "DEVKITARM",
    "DSSMM_ARM_IGM",
    "DSSMM_VERBOSE",
    "DSSMM_SUPERFW_BUILD_JOBS",
    "DSSMM_SUPERFW_CHECK_JOBS",
    "DSSMM_UPKR_CACHE",
    "DSSMM_UPKR_NO_CACHE",
    "DSSMM_SATORU_CACHE",
    "DSSMM_SATORU_NO_CACHE",
    "MGBA_BIN",
)


class HarnessSignal(Exception):
    def __init__(self, signum):
        self.signum = signum
        super().__init__(f"received signal {signum}")


def handle_sigterm(signum, _frame):
    raise HarnessSignal(signum)


def command_version(name, arguments, timeout_seconds=10):
    executable = shutil.which(name)
    if executable is None and name == "mgba":
        candidate = os.environ.get("MGBA_BIN", "/usr/games/mgba")
        if Path(candidate).is_file() and os.access(candidate, os.X_OK):
            executable = candidate
    if executable is None:
        return {"status": "missing"}
    try:
        result = subprocess.run(
            [executable, *arguments],
            cwd=ROOT,
            check=False,
            capture_output=True,
            text=True,
            stdin=subprocess.DEVNULL,
            timeout=timeout_seconds,
        )
    except subprocess.TimeoutExpired:
        return {
            "executable": executable,
            "status": "timeout",
            "timeout_seconds": timeout_seconds,
        }
    except OSError as error:
        return {
            "executable": executable,
            "status": "error",
            "error": f"{type(error).__name__}: {error}",
        }
    output = (result.stdout or result.stderr).strip().splitlines()
    if name == "mkfs.vfat":
        version = next(
            (line for line in reversed(output) if line.startswith("mkfs.fat ")),
            output[0] if output else "",
        )
    else:
        version = output[0] if output else ""
    return {
        "executable": executable,
        "exit_code": result.returncode,
        "version": version,
        "status": "ok" if result.returncode == 0 else "error",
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
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    os.replace(temporary, path)


def stop_process_tree(process):
    if process.poll() is not None:
        return
    try:
        if os.name == "posix":
            os.killpg(process.pid, signal.SIGTERM)
        else:
            process.terminate()
    except ProcessLookupError:
        pass
    try:
        process.wait(timeout=TERMINATE_GRACE_SECONDS)
        return
    except subprocess.TimeoutExpired:
        pass
    try:
        if os.name == "posix":
            os.killpg(process.pid, signal.SIGKILL)
        else:
            process.kill()
    except ProcessLookupError:
        pass
    process.wait()


def run_step(command, log_path, timeout_seconds):
    with log_path.open("w", encoding="utf-8") as log:
        try:
            process = subprocess.Popen(
                command,
                cwd=ROOT,
                stdin=subprocess.DEVNULL,
                stdout=log,
                stderr=subprocess.STDOUT,
                start_new_session=(os.name == "posix"),
            )
        except OSError as error:
            message = f"Could not start command: {type(error).__name__}: {error}\n"
            log.write(message)
            return {"exit_code": 127, "error": message.strip()}
        try:
            return_code = process.wait(
                timeout=timeout_seconds if timeout_seconds else None
            )
        except subprocess.TimeoutExpired:
            stop_process_tree(process)
            message = f"Step timed out after {timeout_seconds} seconds.\n"
            log.write(message)
            return {
                "exit_code": 124,
                "timed_out": True,
                "error": message.strip(),
            }
        except (KeyboardInterrupt, HarnessSignal) as interruption:
            stop_process_tree(process)
            log.write(f"Step interrupted: {interruption}\n")
            raise
    return {"exit_code": return_code}


def tail_lines(path, count):
    with path.open(encoding="utf-8", errors="replace") as stream:
        return list(deque(stream, maxlen=count))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--step-timeout",
        type=int,
        default=DEFAULT_STEP_TIMEOUT,
        metavar="SECONDS",
        help="per-step limit; 0 disables it (default: %(default)s)",
    )
    parser.add_argument("--card-timings", action="store_true",
                        help="time seven card verifiers individually in a fixed order")
    parser.add_argument("--budget-seconds", type=int, metavar="SECONDS",
                        help="fail after the card sweep if any passing verifier exceeds this budget")
    args = parser.parse_args(argv)
    if args.budget_seconds is not None and (not args.card_timings or args.budget_seconds <= 0):
        parser.error("--budget-seconds requires --card-timings and a positive limit")
    if args.step_timeout < 0:
        parser.error("--step-timeout must be zero or a positive number")

    timestamp = datetime.now(timezone.utc)
    run_id = f"{timestamp.strftime('%Y%m%dT%H%M%SZ')}-{os.getpid()}"
    run_dir = RESULTS / run_id
    run_dir.mkdir(parents=True, exist_ok=False)
    manifest_path = run_dir / "run.json"
    started = time.monotonic()
    dirty_paths = git_value(
        "status", "--porcelain", "--untracked-files=normal"
    ).splitlines()
    manifest = {
        "run_id": run_id,
        "started_utc": timestamp.isoformat(),
        "source_commit": git_value("rev-parse", "HEAD"),
        "source_branch": git_value("branch", "--show-current") or None,
        "working_tree_dirty": bool(dirty_paths),
        "dirty_paths": dirty_paths,
        "network_policy": (
            "The runner uses local fixtures and vendored sources; child "
            "processes are not network-isolated."
        ),
        "environment": {
            key: os.environ[key] for key in ENVIRONMENT_KEYS if key in os.environ
        },
        "tools": {},
        "steps": [],
        "logical_cpus": len(os.sched_getaffinity(0)),
        "card_timings": args.card_timings,
        "budget_seconds": args.budget_seconds,
        "current_step": None,
        "step_timeout_seconds": args.step_timeout or None,
        "status": "running",
    }
    save_manifest(manifest_path, manifest)

    previous_sigterm = signal.signal(signal.SIGTERM, handle_sigterm)
    exit_code = 1
    try:
        for name, arguments in VERSION_COMMANDS:
            manifest["tools"][name] = command_version(name, arguments)
        save_manifest(manifest_path, manifest)

        card_failure = None
        steps = CARD_STEPS if args.card_timings else STEPS
        for name, command in steps:
            log_path = run_dir / f"{name}.log"
            step_started_utc = datetime.now(timezone.utc)
            step_started = time.monotonic()
            manifest["current_step"] = {
                "name": name,
                "command": command,
                "started_utc": step_started_utc.isoformat(),
            }
            save_manifest(manifest_path, manifest)
            print(f"START {name}; log: {log_path.relative_to(ROOT)}", flush=True)
            try:
                result = run_step(command, log_path, args.step_timeout)
            except (KeyboardInterrupt, HarnessSignal) as interruption:
                result = {
                    "exit_code": (
                        128 + interruption.signum
                        if isinstance(interruption, HarnessSignal)
                        else 130
                    ),
                    "interrupted": True,
                }
                manifest["status"] = "interrupted"
            step = {
                "name": name,
                "command": command,
                "log": str(log_path.relative_to(ROOT)),
                "started_utc": step_started_utc.isoformat(),
                "duration_seconds": round(time.monotonic() - step_started, 3),
                **result,
            }
            if args.budget_seconds is not None:
                step["within_budget"] = (
                    step["exit_code"] == 0 and step["duration_seconds"] <= args.budget_seconds
                )
            manifest["steps"].append(step)
            manifest["current_step"] = None
            save_manifest(manifest_path, manifest)

            outcome = "PASS" if step["exit_code"] == 0 else "FAIL"
            print(
                f"{outcome} {name} ({step['duration_seconds']}s); "
                f"log: {step['log']}"
                + (" (over budget)" if outcome == "PASS" and step.get("within_budget") is False else "")
            )
            if step["exit_code"] != 0:
                print("".join(tail_lines(log_path, 40)), file=sys.stderr)
                if manifest["status"] != "interrupted":
                    manifest["status"] = "failed"
                exit_code = step["exit_code"] or 1
                if args.card_timings and manifest["status"] != "interrupted":
                    card_failure = card_failure or exit_code
                    continue
                break
        else:
            exceeded = any(step.get("within_budget") is False for step in manifest["steps"])
            if card_failure:
                manifest["status"] = "failed"
                exit_code = card_failure
            else:
                manifest["status"] = "over-budget" if exceeded else "passed"
                exit_code = int(exceeded)
    except (KeyboardInterrupt, HarnessSignal) as interruption:
        manifest["status"] = "interrupted"
        manifest["current_step"] = None
        exit_code = (
            128 + interruption.signum
            if isinstance(interruption, HarnessSignal)
            else 130
        )
    finally:
        if manifest["status"] == "running":
            manifest["status"] = "incomplete"
        manifest["current_step"] = None
        manifest["duration_seconds"] = round(time.monotonic() - started, 3)
        manifest["completed_utc"] = datetime.now(timezone.utc).isoformat()
        save_manifest(manifest_path, manifest)
        signal.signal(signal.SIGTERM, previous_sigterm)

    print(f"Run manifest: {manifest_path.relative_to(ROOT)}")
    return exit_code


if __name__ == "__main__":
    raise SystemExit(main())
