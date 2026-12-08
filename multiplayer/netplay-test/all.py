#!/usr/bin/env python3
"""Every scenario and method, three times each, on this Mac (about 15 minutes)."""
import json, pathlib, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

here = pathlib.Path(__file__).parent
cases = [(s, m) for _ in range(3) for s in ("good", "hiccups", "loss", "bad") for m in ("udp", "ra0", "ra2")]


def one(case):
    out = subprocess.run([here / "run.sh", *case], capture_output=True, text=True)
    line = next((l for l in out.stdout.splitlines() if l.startswith("RESULT ")), None)
    if not line:
        print("FAILED", case, out.stdout[-1500:], out.stderr[-500:], file=sys.stderr)
    return line and json.loads(line[7:])


pool = {}
with ThreadPoolExecutor(3) as ex:
    for r in ex.map(one, cases):
        if r:
            p = pool.setdefault(r["case"], {"runs": 0, "lag": [], "gaps": [], "replays": 0})
            p["runs"] += 1
            for k in ("lag", "gaps", "replays"):
                p[k] += r[k]
pct = lambda v, q: sorted(v)[min(len(v) - 1, int(len(v) * q / 100))] / 1000
print("case         runs |  press to other screen, ms: mean  95%  99% worst | own screen per minute: gaps>25ms  >50ms  longest ms | replayed frames/s")
for s, m in dict.fromkeys(cases):
    p = pool.get(f"{s} {m}")
    if p:
        minutes = sum(p["gaps"]) / 6e7
        print(f"{s:<8}{m:<5}{p['runs']:>4} | {sum(p['lag']) / len(p['lag']) / 1000:>32.0f} {pct(p['lag'], 95):>4.0f} {pct(p['lag'], 99):>4.0f} {max(p['lag']) / 1000:>5.0f} |"
              f" {sum(g > 25000 for g in p['gaps']) / minutes:>32.1f} {sum(g > 50000 for g in p['gaps']) / minutes:>6.1f} {max(p['gaps']) / 1000:>11.0f} | {p['replays'] / minutes / 60:.1f}")
