"""Makes and reads Christmas Park .sav files for the harness's save tests (save_test.sh). Standard library only.

  save_tool.py make OUT.sav [file=SPEC ...] [last=1..3]   SPEC: <sequence>,<intro 0|1>,<best Jingle Flap score>,<presents 0-5>
        e.g. make a.sav 1=20,1,50,2 3=7,1,10,0 last=3. Files not named stay empty (0xFF).
  save_tool.py show IN.sav                                one line per file: what the game would load
"""
import struct
import sys

BASES, SIZE, LAST = (0, 4096, 6144), 1012, 11264
TOP, TOP_COPY, TOP_SIZE = 8192, 512, 8 + 4 + 12 * 5 * 8 + 4
MASK = 0xFFFFFFFF


def checksum(data):
    total = 0x1234567
    for byte in data:
        total = (total * 33 + byte) & MASK
    return total


def entry(score=0, character=-1, name=b""):
    return struct.pack("<ii8s", score, character, name)


def main_copy(sequence, intro, best, presents):
    data = b"SNOWBRY8" + struct.pack("<i", sequence)
    data += (entry(best, 1, b"Charly") if best else entry()) + entry() * 7
    data += struct.pack("<ii", 1, 1)
    extra = [entry()] * 50
    extra[22] = entry(intro << 14 | ((1 << presents) - 1) << 16)
    data += b"".join(extra) + bytes(60)
    return data + struct.pack("<I", checksum(data))


def top_copy(sequence, best):
    rows = [(0, -1)] * 60
    if best:
        rows[0] = (best, 1)
    data = b"SBTOP501" + struct.pack("<i", sequence) + b"".join(struct.pack("<ii", *row) for row in rows)
    return data + struct.pack("<I", checksum(data))


def make(path, args):
    sram = bytearray(b"\xff" * 32768)
    for arg in args:
        key, value = arg.split("=")
        if key == "last":
            sram[LAST:LAST + 16] = b"SBFILE01" + struct.pack("<ii", int(value) - 1, ~(int(value) - 1))
            continue
        file = int(key) - 1
        sequence, intro, best, presents = map(int, value.split(","))
        for s in (sequence - 1, sequence):
            at = BASES[file] + 1024 * (s & 1)
            sram[at:at + SIZE] = main_copy(s, intro, best, presents)
        for s in (1, 2):
            at = TOP + (file * 2 + (s & 1)) * TOP_COPY
            sram[at:at + TOP_SIZE] = top_copy(s, best)
    with open(path, "wb") as out:
        out.write(sram)


def show(path):
    with open(path, "rb") as source:
        sram = source.read().ljust(32768, b"\xff")
    for file in range(3):
        copies = []
        for copy in range(2):
            data = sram[BASES[file] + 1024 * copy:][:SIZE]
            if data[:8] == b"SNOWBRY8" and checksum(data[:-4]) == struct.unpack("<I", data[-4:])[0]:
                state = struct.unpack("<i", data[148 + 22 * 16:][:4])[0]
                copies.append((struct.unpack("<i", data[8:12])[0], struct.unpack("<i", data[12:16])[0], state >> 14 & 1,
                               bin(state >> 16 & 31).count("1")))
        top = [struct.unpack("<i", c[12:16])[0] for c in (sram[TOP + (file * 2 + i) * TOP_COPY:][:TOP_SIZE] for i in range(2))
               if c[:8] == b"SBTOP501" and checksum(c[:-4]) == struct.unpack("<I", c[-4:])[0]]
        if copies:
            sequence, best, intro, presents = max(copies)
            print(f"file {file + 1}: flap {best} intro {intro} presents {presents} top {max(top, default=None)} "
                  f"sequence {sequence} copies {len(copies)}")
        else:
            print(f"file {file + 1}: empty")
    print("last file:", struct.unpack("<i", sram[LAST + 8:LAST + 12])[0] + 1 if sram[LAST:LAST + 8] == b"SBFILE01" else None)


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "make":
        make(sys.argv[2], sys.argv[3:])
    elif len(sys.argv) == 3 and sys.argv[1] == "show":
        show(sys.argv[2])
    else:
        sys.exit(__doc__)
