#!/usr/bin/env python3
"""Transform a COPY of ../cpu.c into exec_slow_op form for the assembly
core in mainloop.s: extract the mainloop switch into a ROM-resident
exec_slow_op(BYTE b), dropping the C mainloop head/tail. The shipped
../cpu.c is never modified; this runs on the work/ copy only."""
import sys

def main(path):
    lines = open(path).read().splitlines(True)
    def find(pred, start=0):
        for i in range(start, len(lines)):
            if pred(lines[i]):
                return i
        raise SystemExit(f"pattern not found in {path}")
    ml = find(lambda l: l.startswith('void __attribute__((section(".iwram"))) mainloop()'))
    wh = find(lambda l: l.strip() == "while (1) {", ml)
    sw = find(lambda l: "switch (b) {" in l, wh)
    swend = find(lambda l: "} /* switch */" in l, sw)
    header = [
        "/* Slow-path single-instruction execution for the assembly core in\n",
        " * mainloop.s. Opcodes without an assembly handler (and all undocumented\n",
        " * opcodes) run here with memory-resident state: the assembly core syncs\n",
        " * registers to a26_cpu_state before the call and reloads them after.\n",
        " * ROM-resident on purpose (cold path). */\n",
        "void exec_slow_op(BYTE b)\n",
        "{\n",
    ]
    # lines after swend: blank, clk+=clkcount;, } /* while... */, } /* mainloop */
    tail = swend + 1
    # skip blank/clk/while-close/mainloop-close lines (4 lines in current cpu.c)
    rest = lines[tail + 4:]
    out = lines[:ml] + header + lines[sw:swend + 1] + ["}\n"] + rest
    open(path, "w").writelines(out)
    print(f"{path}: exec_slow_op extracted (switch lines {sw + 1}..{swend + 1})")

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "cpu.c")
