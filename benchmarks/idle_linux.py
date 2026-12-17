"""Run under an isolated Xvfb display: xvfb-run -a python3 benchmarks/idle_linux.py old/uwf_minimal_example new/uwf_minimal_example
Linux only. No rendering/gamepads. Reports process CPU and context switches, not system-wide CPU.
"""
import os, subprocess, sys, time
from pathlib import Path

def stats(pid):
    fields = Path(f'/proc/{pid}/stat').read_text().rsplit(') ', 1)[1].split()
    values = dict(line.split(':', 1) for line in Path(f'/proc/{pid}/status').read_text().splitlines() if ':' in line)
    return (int(fields[11])+int(fields[12]), int(values['voluntary_ctxt_switches'])+int(values['nonvoluntary_ctxt_switches']), values.get('VmRSS','').strip())

for executable in sys.argv[1:]:
    p = subprocess.Popen([executable])
    try:
        time.sleep(0.4)
        a = stats(p.pid)
        start = time.monotonic()
        time.sleep(3)
        b = stats(p.pid)
        elapsed = time.monotonic()-start
        print(executable, f'CPU one core: {100*(b[0]-a[0])/os.sysconf("SC_CLK_TCK")/elapsed:.3f}%; switches/s: {(b[1]-a[1])/elapsed:.2f}; RSS: {b[2]}')
    finally:
        p.terminate(); p.wait()
