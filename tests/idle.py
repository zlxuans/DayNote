"""Sample Linux process memory and CPU while DayNote is idle."""
import json
import os
import sys
import time
from pathlib import Path

proc = Path("/proc") / str(int(sys.argv[1]))
seconds = float(sys.argv[2]) if len(sys.argv) > 2 else 30


def read():
    stats = (proc / "stat").read_text().split()
    switches = sum(int(line.split()[1]) for t in (proc / "task").iterdir()
                   for line in (t / "status").read_text().splitlines()
                   if line.startswith(("voluntary_ctxt_switches:", "nonvoluntary_ctxt_switches:")))
    return time.monotonic(), int(stats[13]) + int(stats[14]), switches


start, ticks, changes = read()
time.sleep(seconds)
end, after, finish = read()
metrics = {line.split(":")[0]: int(line.split()[1]) for line in
           (proc / "smaps_rollup").read_text().splitlines()
           if line.startswith(("Rss:", "Pss:", "Pss_Anon:", "Private_Dirty:", "Private_Clean:"))}
print(json.dumps(dict(seconds=round(end-start, 3), ticks=after-ticks,
                      tick_hz=os.sysconf("SC_CLK_TCK"),
                      cpu_percent=round(100*(after-ticks)/os.sysconf("SC_CLK_TCK")/(end-start), 4),
                      context_switches=finish-changes, memory_KiB=metrics), indent=2))
