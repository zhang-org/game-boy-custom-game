#!/usr/bin/env python3
"""Turn the two logs of one wifitest run into numbers: analyze.py A.log B.log

Each device's times are only ever subtracted from that same device's times,
except in "game simulation", which lines the clocks up from the fastest packets.
"""
import sys
from bisect import bisect_left

FRAME = 1e6 / 60


def load(path):
    sent, got, done = {}, {}, False
    late = []
    for line in open(path):
        f = line.split()
        if f[0] == "S":
            sent[int(f[1])] = int(f[3])
            late.append(int(f[3]) - int(f[2]))
        elif f[0] == "R":
            got.setdefault(int(f[1]), int(f[2]))
        elif f[0] == "END":
            done = True
            if int(f[1]):
                print(f"  note: {path} had {f[1]} send errors")
    if not done or not sent or not got:
        sys.exit(f"{path} is incomplete")
    return sent, got, late


def pct(v, p):
    v = sorted(v)
    return v[min(len(v) - 1, int(len(v) * p / 100))]


def ms(us):
    return f"{us / 1000:.1f}"


def row(name, v):
    print(f"  {name:<26} median {ms(pct(v, 50)):>6}   95% {ms(pct(v, 95)):>6}   99% {ms(pct(v, 99)):>6}   worst {ms(max(v)):>6} ms")


def round_trips(sa, ga, sb, gb):
    """A's packet n reaches B; B's next packet that reaches A closes the loop. B's wait is subtracted."""
    back = sorted((sb[m], ga[m]) for m in ga if m in sb)
    times = [b[0] for b in back]
    out = []
    for n, arrived in gb.items():
        i = bisect_left(times, arrived)
        # Only the packet B sent right after: a later one would hide a lost reply.
        if n in sa and i < len(back) and times[i] - arrived < 1.5 * FRAME:
            out.append((back[i][1] - sa[n]) - (times[i] - arrived))
    return out


def lateness(sent, got):
    """One-way delay above the best seen within about 5 s, so clock drift doesn't count."""
    seqs = sorted(s for s in got if s in sent)
    raw = [got[s] - sent[s] for s in seqs]
    size = 300
    lows = [min(raw[i:i + size]) for i in range(0, len(raw), size)]
    return seqs, [r - min(lows[max(0, i // size - 1):i // size + 2]) for i, r in enumerate(raw)]


def direction(name, sent, got):
    print(f"\n{name}")
    seqs, late = lateness(sent, got)
    span = [s for s in sent if seqs[0] <= s <= seqs[-1]]
    lost = len(span) - len(seqs)
    print(f"  lost {lost} of {len(span)} ({100 * lost / len(span):.2f}%)")
    row("late by", late)
    arrivals = sorted(got.values())
    gaps = [b - a for a, b in zip(arrivals, arrivals[1:])]
    hic = [g for g in gaps if g > 50000]
    minutes = (arrivals[-1] - arrivals[0]) / 6e7
    print(f"  silences over 50 ms: {len(hic)} ({len(hic) / minutes:.1f} a minute)", end="")
    print(f", typical {ms(pct(hic, 50))}, longest {ms(max(hic))} ms" if hic else f", longest gap {ms(max(gaps))} ms")
    for lo, hi in ((50, 100), (100, 200), (200, 10**9)):
        c = sum(lo * 1000 < g <= hi * 1000 for g in hic)
        if c:
            print(f"    {lo}{'-' + str(hi) if hi < 10**9 else '+'} ms: {c}")
    return seqs, late


def simulate(late_by_seq, one_way):
    """Each packet repeats the last 8 inputs. When does each frame's input really arrive?"""
    first, last = min(late_by_seq), max(late_by_seq)
    need = []
    for s in range(first, last - 8):
        t = [late_by_seq[k] + (k - s) * FRAME for k in range(s, s + 8) if k in late_by_seq]
        need.append((min(t) + one_way) / FRAME if t else 99)
    return need


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    sa, ga, la = load(sys.argv[1])
    sb, gb, lb = load(sys.argv[2])
    rtt = round_trips(sa, ga, sb, gb)
    print("Round trip (there and back)")
    row("", rtt)
    print("\nProgram woke up late (the device being busy, not Wi-Fi)")
    row("A", la)
    row("B", lb)
    ab = direction("A to B", sa, gb)
    ba = direction("B to A", sb, ga)
    base = max(0, min(rtt)) / 2
    need = simulate(dict(zip(*ab)), base) + simulate(dict(zip(*ba)), base)
    print("\nGame simulation: how many frames late the other player's input is")
    for f in (1, 2, 3, 4, 6, 8, 10, 12):
        bad = sum(x > f for x in need)
        print(f"  more than {f:>2} frames: {100 * bad / len(need):6.2f}%")


main()
