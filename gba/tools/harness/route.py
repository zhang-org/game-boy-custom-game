"""Prints harness commands that walk from the start square to a place's doorstep on the town map.

    python3 tools/harness/route.py 4           # doorstep '4' (Gingerbread Jump); 1..7 as in sb_games.h
    python3 tools/harness/route.py 12,16       # to the cell x=12, y=16
    python3 tools/harness/route.py 4 15,17     # from the cell x=15, y=17 instead of the start cell 'P'
Assumes a fresh walk from the start cell 'P' (the first map visit) unless a start cell is given. One cell =
8 frames. The route never steps on the pond: the ice is slippery (you slide until something stops you), so
walking routes keep to the snow and paths.
"""
import re
import sys
from collections import deque

layout = re.findall(r'"([^"]{32})"', open(__file__.replace("tools/harness/route.py", "include/sb_world_layout.h")).read())
BLOCKED = "T~#oBNH"


def find(spec):
    if "," in spec:
        x, y = spec.split(",")
        return int(x), int(y)
    return next((x, y) for y, row in enumerate(layout) for x, c in enumerate(row) if c == spec)


def route(target, start="P"):
    start = find(start)
    goal = find(target)
    prev = {start: None}
    q = deque([start])
    while q:
        cur = q.popleft()
        if cur == goal:
            break
        for dx, dy, name in ((0, -1, "UP"), (0, 1, "DOWN"), (-1, 0, "LEFT"), (1, 0, "RIGHT")):
            nx, ny = cur[0] + dx, cur[1] + dy
            c = layout[ny][nx]
            if (nx, ny) not in prev and (c not in BLOCKED or (nx, ny) == goal):
                prev[(nx, ny)] = (cur, name)
                q.append((nx, ny))
    if goal not in prev:
        sys.exit(f"no walking route to {goal}")
    steps = []
    cur = goal
    while prev[cur]:
        cur, name = prev[cur]
        steps.append(name)
    steps.reverse()
    out = []
    for name in steps:
        if out and out[-1][0] == name:
            out[-1][1] += 1
        else:
            out.append([name, 1])
    return [f"hold {n} {k * 8}" for n, k in out]


if __name__ == "__main__":
    print("\n".join(route(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "P")))
