#!/usr/bin/env bash
set -euo pipefail

if (($#)); then
    echo "The external raw-image arguments are retired; use python3 harnesses/run.py." >&2
    exit 2
fi

echo "The shared raw-image profiles are retired; running the offline repository-wide harness."
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
exec python3 "$root/harnesses/run.py"
