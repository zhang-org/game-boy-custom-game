#!/usr/bin/env python3
"""Checks wifitest + analyze.py on this Mac through a fake bad network:
5 ms each way, 2% loss, and a 120 ms freeze every 5 s. The report should show those."""
import heapq, pathlib, random, select, socket, subprocess, sys, tempfile, time

here = pathlib.Path(__file__).parent
tmp = pathlib.Path(tempfile.mkdtemp())
subprocess.run(["clang", "-O2", "-Wall", "-Wextra", "-o", tmp / "wifitest", here / "wifitest.c"], check=True)
random.seed(1)
# A (7101) talks to proxy 7201, B (7102) to proxy 7202.
pa, pb = (socket.socket(socket.AF_INET, socket.SOCK_DGRAM) for _ in range(2))
pa.bind(("127.0.0.1", 7201))
pb.bind(("127.0.0.1", 7202))
run = lambda port, peer, log: subprocess.Popen([tmp / "wifitest", str(port), "127.0.0.1", str(peer), "20", "7", tmp / log])
procs = [run(7101, 7201, "a.log"), run(7102, 7202, "b.log")]
queue, t0, n = [], time.monotonic(), 0
while any(p.poll() is None for p in procs):
    wait = max(0, min(0.05, queue[0][0] - time.monotonic())) if queue else 0.05
    for s in select.select([pa, pb], [], [], wait)[0]:
        data = s.recv(2000)
        if random.random() < 0.02:
            continue
        now = time.monotonic()
        due, phase = now + 0.005, (now - t0) % 5
        if 2 <= phase < 2.12:
            due += 2.12 - phase
        n += 1
        heapq.heappush(queue, (due, n, data, s is pa))
    while queue and queue[0][0] <= time.monotonic():
        _, _, data, from_a = heapq.heappop(queue)
        (pb if from_a else pa).sendto(data, ("127.0.0.1", 7102 if from_a else 7101))
sys.exit(subprocess.run([sys.executable, here / "analyze.py", tmp / "a.log", tmp / "b.log"]).returncode)
