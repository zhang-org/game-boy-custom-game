#!/usr/bin/env python3
"""Reads the Two Dots logs from two real Miyoos: device.py HOST.log JOIN.log

Both devices number the frames the same way, but their clocks differ. The clock difference is
taken as the one that makes both directions equally quick on average.
"""
import sys

FRAME = 1e6 / 60


def load(path):
    runs, live, depth, top = {}, {}, [], -1
    last = None
    for line in open(path):
        at, f, a, b = map(int, line.split())
        runs.setdefault(f, []).append((at, (a, b)))
        if f > top:
            live[f] = at
            top = f
        elif last is not None and f <= last:
            depth.append(top - f + 1)  # a rollback starts here
        last = f
    return runs, live, depth


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(len(v) * p / 100))]


(ra, la, da), (rb, lb, db) = load(sys.argv[1]), load(sys.argv[2])
first = min(lb) + 120
frames = [f for f in range(first, min(max(la), max(lb)) - 120) if f in la and f in lb]
final = lambda runs, f: runs[f][-1][1]
bad = sum(final(ra, f) != final(rb, f) for f in frames)
print(f"{len(frames)} shared frames ({len(frames) / 3600:.1f} min), {bad} where the two devices disagree")


def lags(here, there, player):
    out = []
    for f in frames[1:]:
        pad = final(here, f)[player]
        if pad != final(here, f - 1)[player]:
            known = next((at for at, pads in there[f] if pads[player] == pad), None)
            if known:
                out.append(known - here[f][0][0])
    return out


ab, ba = lags(ra, rb, 0), lags(rb, ra, 1)
if ab and ba:
    off = (sum(ab) / len(ab) - sum(ba) / len(ba)) / 2
    lag = [(x - off) / 1000 for x in ab] + [(x + off) / 1000 for x in ba]
    print(f"press -> known on the other Miyoo: average {sum(lag) / len(lag):.0f}  median {pct(lag, 50):.0f}  95% {pct(lag, 95):.0f}  99% {pct(lag, 99):.0f}  worst {max(lag):.0f} ms  ({len(lag)} button changes)")
for name, live, depth in (("host", la, da), ("join", lb, db)):
    t = [live[f] for f in frames]
    gaps = [(b - a) / 1000 for a, b in zip(t, t[1:])]
    m = (t[-1] - t[0]) / 6e7
    print(f"{name}: {len(t) / m / 60:.1f} fps, gaps over 35 ms {sum(g > 35 for g in gaps) / m:.1f} a minute, over 50 ms {sum(g > 50 for g in gaps) / m:.1f}, longest {max(gaps):.0f} ms; "
          + (f"{len(depth) / m:.0f} rollbacks a minute, typical {pct(depth, 50)} frames, deepest {max(depth)}" if depth else "no rollbacks"))
