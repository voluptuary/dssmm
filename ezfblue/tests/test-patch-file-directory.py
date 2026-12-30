#!/usr/bin/env python3
from pathlib import Path


source = (Path(__file__).resolve().parents[1] / "targets/blue/source/GBApatch.c").read_bytes().decode("latin-1")
check_start = source.index("u32 Check_pat(")
make_start = source.index("void Make_pat_file(", check_start)
make_end = source.index("\n//------------------------------------------------------------------", make_start)
check_pat = source[check_start:make_start]
make_pat = source[make_start:make_end]

assert 'f_chdir("/SYSTEM/PATCH")' in check_pat
assert 'f_mkdir("/SYSTEM/PATCH")' in make_pat
assert 'f_chdir("/SYSTEM/PATCH")' in make_pat
assert '"/PATCH"' not in check_pat + make_pat
print("BLUE per-ROM patch files use /SYSTEM/PATCH for reads and writes.")
