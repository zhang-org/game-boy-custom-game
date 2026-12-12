#!/usr/bin/env python3
"""A pretend Miyoo for the Park server: shows a ticket, then talks net.c's packets. Only for tests (test.sh).
   test_client.py HOST PORT KEY [TICKET]   KEY: the test key the server was started with, never the real one.
   TICKET: an opener ticket made by the room code service's code (../relay/test.mjs), to check both sides agree."""
import hashlib, hmac, socket, struct, sys, time

HOST, PORT, KEY = sys.argv[1], int(sys.argv[2]), sys.argv[3].encode()
GIVEN = sys.argv[4] if len(sys.argv) > 4 else None
TICKET_MAGIC, WELCOME_MAGIC, PIECE_MAGIC, NET_MAGIC = 0x54504358, 0x57504358, 0x50504358, 0x31504358
HELLO, INPUT, STATE, ROWS, OLD = 1, 2, 4, 5, 7
CHOICE = 2  # games/list.h: the opener's choice. Not 0 (Ping Pong): a server that ignored the ticket's game and fell back to game 0 would pass
WELCOME = ["ok", "bad ticket", "no such room", "full", "busy"]
failed = 0
welcome_version = None  # net_version() in the WELCOME


def ticket(code, role, rid, expires=None, key=KEY):
    body = f"{code}.{expires or int(time.time()) + 3600}.{role}.{rid}"
    return body + "." + hmac.new(key, b"park-server-1:" + body.encode(), hashlib.sha256).hexdigest()[:32]


class Miyoo:
    def __init__(self, device_id):
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.s.settimeout(0.3)
        self.id = device_id

    def send(self, data):
        self.s.sendto(data, (HOST, PORT))

    def show(self, t, chr_=1, game=0):
        global welcome_version
        self.send(struct.pack("<IBBbBI80s", TICKET_MAGIC, 1, chr_, game, 0, self.id, t.encode()))
        for _ in range(10):
            d = self.recv()
            if d and len(d) == 16 and struct.unpack_from("<I", d)[0] == WELCOME_MAGIC:
                welcome_version = struct.unpack_from("<I", d, 12)[0]
                return WELCOME[d[4]]
        return "silence"

    def recv(self):
        try:
            return self.s.recvfrom(4096)[0]
        except socket.timeout:
            return None

    def up(self, kind, version, frame=0, have=0, chr_=1):
        return struct.pack("<IIBBBBiiiI22H", NET_MAGIC, version, kind, chr_, 0, 0, frame, have, 0, self.id, *([0] * 22))

    def packets(self, seconds):
        """everything net.c sends, with link.c's pieces put together"""
        end, parts, out = time.time() + seconds, {}, []
        while time.time() < end:
            d = self.recv()
            if not d or len(d) < 12:
                continue
            magic = struct.unpack_from("<I", d)[0]
            if magic == PIECE_MAGIC:
                _, pid, at, count, size, _ = struct.unpack_from("<IHBBHH", d)
                parts.setdefault(pid, {})[at] = d[12:]
                if len(parts[pid]) == count:
                    out.append(b"".join(parts[pid][i] for i in range(count))[:size])
            elif magic == NET_MAGIC:
                out.append(d)
        return out


def check(what, ok, detail=""):
    global failed
    print(("ok   " if ok else "FAIL ") + what + (f" ({detail})" if detail else ""))
    failed += not ok


code = f"{int(time.time()) % 10000:04d}"
rid = f"{int(time.time() * 1000) & 0xffffffff:08x}"
opener, guest, stranger = Miyoo(101), Miyoo(102), Miyoo(103)

check("a forged ticket is refused", opener.show(ticket(code, "h", rid, key=b"not-the-family-key")) == "bad ticket")
check("an old ticket is refused", opener.show(ticket(code, "h", rid, expires=int(time.time()) - 5)) == "bad ticket")
check("a joiner can't open a room", guest.show(ticket(code, "j", rid)) == "no such room")

stranger.send(stranger.up(HELLO, 0))
check("no answer without a ticket", stranger.recv() is None)

if GIVEN:
    code, rid = GIVEN.split(".")[0], GIVEN.split(".")[3]
    check("the service's ticket opens a room", opener.show(GIVEN, game=CHOICE) == "ok", GIVEN.split(".")[0])
else:
    check("the opener's ticket opens a room", opener.show(ticket(code, "h", rid), game=CHOICE) == "ok")

# net.c: an older version is told to update, and the answer says which version is right
opener.send(opener.up(HELLO, 0))
old = [p for p in opener.packets(0.5) if p[8] == OLD]
check("a wrong version hears OLD", bool(old))
version = struct.unpack_from("<I", old[0], 4)[0] if old else 0
check("the WELCOME says the same version (a Miyoo can say \"update\" before it joins)", welcome_version == version and version != 0)

def join(m, seat_wanted):
    m.send(m.up(HELLO, version))
    states = [p for p in m.packets(1.0) if p[8] == STATE]
    check(f"seat {seat_wanted}: the server sends the whole room (STATE)", bool(states), f"{len(states[0])} bytes" if states else "")
    if not states:
        return
    seat, frame = states[-1][9], struct.unpack_from("<i", states[-1], 12)[0]
    game = struct.unpack_from("<i", states[-1], 24 + 3 * 4)[0]  # State: 20 bytes, 4 to line Room up, then Room: frame, phase, timer, game
    check(f"seat {seat_wanted}: the room plays the opener's game", game == CHOICE, f"game {game}")
    check(f"seat {seat_wanted}: the right seat", seat == seat_wanted, f"seat {seat}, frame {frame}")
    for f in range(frame, frame + 30):  # play half a second: nothing pressed
        m.send(m.up(INPUT, version, frame=f, have=frame - 1))
        time.sleep(1 / 60)
    rows = [p for p in m.packets(0.5) if p[8] == ROWS]
    check(f"seat {seat_wanted}: frames come in (ROWS)", len(rows) > 5, f"{len(rows)} packets")

join(opener, 0)  # the server has no seat: the first one in gets seat 0
check("a joiner with a ticket for the room gets in", guest.show(ticket(code, "j", rid)) == "ok")
join(guest, 1)  # the server takes no seat: the joiner gets seat 1
check("a ticket for the same code but another room is refused while it plays", Miyoo(104).show(ticket(code, "h", "00000001")) == "busy")
print("FAILED" if failed else "all good")
sys.exit(1 if failed else 0)
