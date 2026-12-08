#!/usr/bin/env python3
"""Runs inside Docker (see run.sh): compare.py SCENARIO METHOD

METHOD ra0 / ra2: two real RetroArch 1.15.0 copies playing twodots over netplay,
with 0 or 2 frames of netplay input delay. METHOD udp: two wifitest copies.
Both go through the same made-up Wi-Fi. A player changes one button every 6 frames.
"""
import fcntl, heapq, json, os, random, select, socket, struct, subprocess, sys, threading, time
from bisect import bisect_left

FRAME = 1e6 / 60
SECONDS = 60
# one-way delay ms, extra random ms, % lost, freeze ms, seconds between freezes
SCENARIOS = {
    "good": (2, 2, 0, 0, 1),
    "hiccups": (2, 2, 0, 80, 3),
    "loss": (2, 2, 1, 0, 1),
    "bad": (4, 6, 3, 150, 2),
}


def sh(cmd):
    subprocess.run(cmd, shell=True, check=True)


def tun(name, ip):
    fd = os.open("/dev/net/tun", os.O_RDWR | os.O_NONBLOCK)
    fcntl.ioctl(fd, 0x400454CA, struct.pack("16sH", name.encode(), 0x1001))  # TUN, no header
    sh(f"ip netns add {name} && ip link set {name} netns {name} && ip -n {name} link set lo up && "
       f"ip -n {name} addr add {ip}/24 dev {name} && ip -n {name} link set {name} up")
    return fd


def relay(a, b, scenario):
    """Wi-Fi keeps packets in order and holds them all during a freeze, so this does too."""
    base, jitter, loss, freeze, every = SCENARIOS[scenario]
    rnd, queue, last, n, t0 = random.Random(5), [], {a: 0, b: 0}, 0, time.monotonic()
    while True:
        wait = max(0, queue[0][0] - time.monotonic()) if queue else 0.1
        for fd in select.select([a, b], [], [], wait)[0]:
            data = os.read(fd, 4000)
            if data[0] >> 4 != 4 or rnd.random() * 100 < loss:
                continue
            now = time.monotonic()
            due = now + (base + rnd.random() * jitter) / 1000
            into = (now - t0) % every
            if into < freeze / 1000:
                due += freeze / 1000 - into
            out = b if fd == a else a
            due = last[out] = max(due, last[out])
            n += 1
            heapq.heappush(queue, (due, n, out, data))
        while queue and queue[0][0] <= time.monotonic():
            _, _, out, data = heapq.heappop(queue)
            os.write(out, data)


GRAY_BITS = [4, 5, 6, 7, 8, 0]  # up down left right A B


def press_buttons(ns):
    """Gray code: one button changes at a time, so the buttons say which press this is."""
    code = ("import socket,struct,time\n"
            "s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)\n"
            f"bits={GRAY_BITS}\nold=0;i=0;t=time.monotonic()\n"
            "while 1:\n"
            " i=(i+1)%64;g=i^(i>>1);d=g^old;b=d.bit_length()-1;old=g\n"
            " s.sendto(struct.pack('iiiiHxx',0,1,0,bits[b],g>>b&1),('127.0.0.1',55400))\n"
            " t+=0.1;time.sleep(max(0,t-time.monotonic()))\n")
    return subprocess.Popen(["ip", "netns", "exec", ns, "python3", "-c", code])


def report(lag, gaps, replays):
    print("RESULT " + json.dumps({"case": f"{scenario} {method}", "lag": lag, "gaps": gaps, "replays": replays}))


def live(path):
    """First time each frame ran = what the player saw. Repeats are replays."""
    rows, replays, top = [], 0, -1
    for line in open(path):
        at, frame, p1, p2 = map(int, line.split())
        if frame > top:
            rows.append((at, frame, (p1, p2)))
            top = frame
        else:
            replays += 1
    return rows, replays


def changes(rows, player):
    out, old = [], None
    for at, _, pads in rows:
        if pads[player] != old:
            out.append((at, pads[player]))
            old = pads[player]
    return out


def retroarch(delay):
    procs, press = [], []
    for ns, args in (("A", ["--host"]), ("B", ["--connect", "10.9.0.1"])):
        os.makedirs(f"/tmp/{ns}", exist_ok=True)
        with open(f"/tmp/{ns}/ra.cfg", "w") as f:
            f.write(('video_driver="null"\naudio_driver="null"\ninput_driver="null"\ninput_joypad_driver="null"\nmenu_driver="null"\n'
                    'audio_enable="false"\nvideo_vsync="false"\nvrr_runloop_enable="true"\nconfig_save_on_exit="false"\npause_nonactive="false"\n'
                    'network_remote_enable="true"\nnetwork_remote_enable_user_p1="true"\nnetplay_public_announce="false"\n'
                    'netplay_nat_traversal="false"\nnetplay_use_mitm_server="false"\n'
                    'libretro_directory="/tmp/cores"\nlibretro_info_path="/tmp/cores"\n'
                    f'netplay_input_latency_frames_min="{delay}"\nnetplay_input_latency_frames_range="0"\n').replace('="', ' = "'))
        env = dict(os.environ, HOME=f"/tmp/{ns}", TWODOTS_LOG=f"/tmp/{ns}/log", TWODOTS_FRAMES=str((SECONDS + 10) * 60))
        procs.append(subprocess.Popen(["ip", "netns", "exec", ns, "/ra/retroarch", "-v", "-c", f"/tmp/{ns}/ra.cfg", "-L", "/tmp/cores/twodots_libretro.so", *args],
                                      env=env, stdout=open(f"/tmp/{ns}/out", "w"), stderr=subprocess.STDOUT))
        press.append(press_buttons(ns))
        time.sleep(2)
    end = time.time() + SECONDS + 25
    while time.time() < end and all(p.poll() is None for p in procs):
        time.sleep(0.2)
    time.sleep(1)
    for p in procs + press:
        p.terminate()
    for p in procs:
        p.wait()
    (ra, na), (rb, nb) = live("/tmp/A/log"), live("/tmp/B/log")
    start, stop = rb[0][0] + 5_000_000, min(ra[-1][0], rb[-1][0]) - 1_000_000  # skip the joining
    cut = lambda rows: [r for r in rows if start <= r[0] <= stop]
    ra, rb = cut(ra), cut(rb)
    lag = []
    for player, here, there in ((0, ra, rb), (1, rb, ra)):
        seen = changes(there, player)
        presses = changes(here, player)[1:]
        times = []
        for at, pad in presses:  # the same buttons come back only after 6.4 s
            times.append(next((s for s, p in seen if p == pad and -200_000 < s - at < 3_000_000), None))
        for i in range(len(presses) - 20):
            # A short press can be skipped on the other screen after a freeze: then the next one counts.
            shown = next((t for t in times[i:i + 20] if t), None)
            lag.append(shown - presses[i][0] if shown else 3_000_000)
    gaps = [y[0] - x[0] for r in (ra, rb) for x, y in zip(r, r[1:])]
    report(lag, gaps, na + nb)


def udp():
    procs = []
    for ns, peer in (("A", "10.9.0.2"), ("B", "10.9.0.1")):
        time.sleep(random.random() / 60)  # the two devices' beats never line up the same way
        procs.append(subprocess.Popen(["ip", "netns", "exec", ns, "/tmp/wifitest", "7000", peer, "7000", str(SECONDS), "1", f"/tmp/{ns}.log"], stdout=subprocess.DEVNULL))
    for p in procs:
        p.wait()
    logs = []
    for ns in "AB":
        sent, got = {}, {}
        for line in open(f"/tmp/{ns}.log"):
            f = line.split()
            if f[0] == "S":
                sent[int(f[1])] = int(f[3])
            elif f[0] == "R":
                got.setdefault(int(f[1]), int(f[2]))
        logs.append((sent, got))
    lag = []
    for (sent, _), (other, got) in (logs, logs[::-1]):
        beats = sorted(other.values())
        for s in range(min(got) + 60, max(got) - 60, 6):
            t = [got[k] for k in range(s, s + 8) if k in got]  # each packet repeats the last 8 inputs
            i = bisect_left(beats, min(t)) if t else len(beats)
            lag.append(beats[i] - sent[s] if i < len(beats) else 3_000_000)
    gaps = []
    for sent, _ in logs:
        v = sorted(sent.values())
        gaps += [b - a for a, b in zip(v, v[1:])]
    report(lag, gaps, 0)


scenario, method = sys.argv[1:]
sh("mkdir -p /tmp/cores && cp /w/core/twodots_libretro.info /tmp/cores/ && gcc -O2 -Wall -shared -fPIC -o /tmp/cores/twodots_libretro.so /w/core/twodots.c && gcc -O2 -o /tmp/wifitest /w/wifi-test/wifitest.c")
fds = tun("A", "10.9.0.1"), tun("B", "10.9.0.2")
threading.Thread(target=relay, args=(*fds, scenario), daemon=True).start()
try:
    udp() if method == "udp" else retroarch(int(method[2:]))
except Exception as e:
    print("FAILED", repr(e))
    for ns in "AB":
        if os.path.exists(f"/tmp/{ns}/out"):
            print(ns, open(f"/tmp/{ns}/out").read()[-2500:])
