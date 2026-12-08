// Gift Vault: everyone together, 6 small rooms seen from the side. Bring the golden key to the vault door, then everybody goes in.
// Walk, jump (A), lift a friend or a present box onto your head and toss them off again (B), throw the key (B).
// Everyone is solid: stand on heads, and the lower one can walk around with the whole pile. With someone on your head you can't jump.
// Heights, weights and buttons follow how many people there are. With 4 only 3 are needed, so one may fool around.
// Find your color with 4: after 45 s everyone can stand on every block.
// Falling down or holding DOWN for 2 s brings you back to the start of the room. A room takes at most 90 s: then the door opens by itself and that room isn't solved.
// Stars: 1 for 3 rooms solved, 2 for 5, 3 for all 6 within 3:15. Ends after 5 minutes.
//
// Physics: bodies are whole pixels and move 1 pixel at a time, taking along whoever stands on them. So a pile never shakes or falls apart,
// and nothing can pass through a wall. Bodies that overlap anyway (someone came back in a full spot) don't block each other.
#include "../park.h"

enum { ROOMS = 6, TOP = 12, LIMIT = 300 * 60, FAST = 195 * 60, TITLE = 120, GIVE_UP = 90 * 60, RESET = 120, LATE = 15 * 60, CLOSING = 60 };
enum { BOX = MAXP, HEAVY, KEY, BODIES };             // bodies: the seats, the present box, the heavy box and the key
enum { PW = 10, PH = 14, WALK = 320, GRAVITY = 38, JUMP = 716, FALL = 900 }; // a jump is 24 pixels high
enum { FIX, SHELF, LIFT, SIDE, COLOR };              // platforms: all can be jumped through from below
enum { STACK, BUTTONS, PUSH, SCALE, COLORS, FINAL };

typedef struct {
    int16_t x, y, w, h, rx, ry, vx, vy; // top left in pixels, the rest of a pixel, speed (256 is 1 pixel a frame)
    int16_t ox, oy;                     // only for the picture: slides to the new place after a lift
    uint8_t on;
    int8_t face, coyote, want, fly, dust; // fly: just tossed, no braking. dust: puff after landing
} Body;
typedef struct { int16_t x, y, w; int8_t kind, owner, dir, wait; } Plat; // owner: only the person with this number can stand on it, -1 all
typedef struct {
    Body b[BODIES];
    Plat plat[6];
    int32_t plats, room, t, solved, closing;
    int32_t open, skip, first_in;       // the door: open since (room time), opened by itself, when the first one went in
    int32_t team, n, here;              // who is here (bits), how many heights and weights count on (1 to 4), and how many are here
    int32_t weight, pressed, gate[2], through; // on the scale; buttons down (bits); gates open; the first one for good
    int32_t holder, key_home, key_wait, thrower, push_rest, pushers;
    int16_t idle[MAXP], down[MAXP], back[MAXP]; // back: frames until they return
    uint8_t in[MAXP], order[MAXP];      // went through the door; mixed order for the colors
} Vault;

typedef struct { const char *title, *hint; int16_t sx, sy, dx, dy, kx, ky; const char *map[21]; } RoomDef; // start, door (left, floor), key (middle)
#define CEIL "##############################"
#define OPEN "#............................#"
static const RoomDef rooms[ROOMS] = {
    { "Reach the key!", "B: Lift a friend, who jumps up", 14, 164, 204, 148, 108, 0, {
        CEIL, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN,
        "#.......................######", "#.......................######", CEIL, CEIL } },
    { "Hold the gate open!", "Stay on buttons, one runs", 12, 84, 206, 164, 30, 150, {
        CEIL,
        "#................G...........#", "#................G...........#", "#................G...........#", "#................G...........#",
        "#................G...........#", "#................G...........#", "#................G...........#", "#................G...........#",
        "#########################....#",
        "#.........H..................#", "#.........H..................#", "#.........H..................#", "#.........H..................#", "#.........H..................#",
        "#.........H..................#", "#.........H..................#", "#.........H..................#", "#.........H..................#",
        CEIL, CEIL } },
    { "Push together!", "Everybody push to the right", 14, 164, 206, 124, 176, 108, {
        CEIL, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN,
        "#.........########...........#", "#.........########...........#", "#.........########...........#", "#.........########...........#",
        "#.........########...........#", "#.........########...........#", "#.........########......######", "#.........########......######",
        "#.......................######", "#.......................######", "#.......................######", CEIL, CEIL } },
    { "Who takes the lift?", "Present and friends on scale", 12, 164, 208, 148, 52, 60, {
        CEIL, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN,
        "#.....................########", "#.....................########", CEIL, CEIL } },
    { "Find your color!", "Heads are steps to your color", 14, 164, 204, 164, 0, 0, {
        CEIL, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, CEIL, CEIL } },
    { "The last vault!", "Jump from the raft to the key", 10, 156, 12, 76, 108, 126, {
        CEIL, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN,
        "#########################....#", OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN, OPEN,
        "########...........###########", "########...........###########", "########...........###########" } },
};
// Buttons: x, floor, and which gate they hold open. The last one is behind the first gate and opens it too.
static const int16_t buttons[7][3] = { { 64, 84, 0 }, { 86, 84, 0 }, { 108, 84, 0 }, { 120, 164, 1 }, { 142, 164, 1 }, { 164, 164, 1 }, { 160, 84, 0 } };
enum { BUTTON_W = 14, BACK_BUTTON = 6 };
static bool has_button(const Vault *g, int i) { return g->room == BUTTONS && (i == BACK_BUTTON || i % 3 < g->here - 1); }
static int scale_x(const Vault *g) { return g->room == SCALE ? 64 : 154; }
static int helpers(const Vault *g) { return g->n < 4 ? g->n - 1 : 2; } // how many must help the one who goes
static int scale_need(const Vault *g) { return helpers(g) + (g->room == SCALE); } // SCALE: the present counts as one
enum { SCALE_W = 46 };
static int owner(const Vault *g, int k) { // the k-th person in the mixed order
    for (int i = 0; i < MAXP; i++) if (g->team >> g->order[i] & 1 && k-- == 0) return g->order[i];
    return -1;
}

// ---- bodies that move one pixel at a time
static int overlap(int a, int aw, int b, int bw) { return (a + aw < b + bw ? a + aw : b + bw) - (a > b ? a : b); }
static char tile(const Vault *g, int x, int y) {
    if (x < 0 || x >= GW || y < TOP) return '#';
    return y >= GH ? '.' : rooms[g->room].map[(y - TOP) >> 3][x >> 3];
}
static bool wall(const Vault *g, int x, int y, int w, int h) {
    for (int yy = y;; yy = yy + 8 < y + h - 1 ? yy + 8 : y + h - 1) {
        for (int xx = x;; xx = xx + 8 < x + w - 1 ? xx + 8 : x + w - 1) {
            char c = tile(g, xx, yy);
            if (c == '#' || (c == 'G' && !g->gate[0]) || (c == 'H' && !g->gate[1])) return true;
            if (xx == x + w - 1) break;
        }
        if (yy == y + h - 1) return false;
    }
}
static bool hits(const Body *a, int x, int y, const Body *b) { return x < b->x + b->w && b->x < x + a->w && y < b->y + b->h && b->y < y + a->h; }
static bool any_block(const Vault *g) { return g->room == COLORS && g->n == 4 && g->t > 45 * 60; } // 4 people had a hard time here
static bool on_plat(const Vault *g, int i, const Plat *f) {
    const Body *b = &g->b[i];
    return f->w && b->y + b->h == f->y && b->vy >= 0 && overlap(b->x, b->w, f->x, f->w) > 0 && (f->owner < 0 || owner(g, f->owner) == i || (i < MAXP && any_block(g)));
}
static bool on_ground(const Vault *g, int i) { // on the floor or a platform, not on a head
    const Body *b = &g->b[i];
    if (wall(g, b->x, b->y + b->h, b->w, 1)) return true;
    for (int k = 0; k < g->plats; k++) if (on_plat(g, i, &g->plat[k])) return true;
    return false;
}
static bool someone(const Vault *g, int i, int x, int y, int but) { // is a body there? "but": bits to leave out
    if (i == KEY) return false;
    for (int k = 0; k < KEY; k++) if (k != i && g->b[k].on && !(but >> k & 1) && hits(&g->b[i], x, y, &g->b[k]) && !hits(&g->b[i], g->b[i].x, g->b[i].y, &g->b[k])) return true;
    return false;
}
static bool blocked(const Vault *g, int i, int dx, int dy) {
    const Body *b = &g->b[i];
    if (dy > 0) for (int k = 0; k < g->plats; k++) if (on_plat(g, i, &g->plat[k])) return true;
    return wall(g, b->x + dx, b->y + dy, b->w, b->h) || someone(g, i, b->x + dx, b->y + dy, 0);
}
static bool above(const Vault *g, int i, int k) { // i touches the top of k
    const Body *a = &g->b[i], *b = &g->b[k];
    return i != k && i != KEY && k != KEY && a->on && b->on && a->vy >= 0 && a->y + a->h == b->y && overlap(a->x, a->w, b->x, b->w) > 0;
}
static int carrier(const Vault *g, int i) { // whose head i stands on (the one with most of the feet), or -1
    int best = 0, who = -1;
    for (int k = 0; k < KEY; k++) if (above(g, i, k)) {
        int o = overlap(g->b[i].x, g->b[i].w, g->b[k].x, g->b[k].w);
        if (o > best) { best = o; who = k; }
    }
    return who >= 0 && !on_ground(g, i) ? who : -1;
}
static int riders(const Vault *g, int i) {
    int mask = 0;
    for (int k = 0; k < KEY; k++) if (above(g, k, i) && carrier(g, k) == i) mask |= 1 << k;
    return mask;
}
static bool move(Vault *g, int i, int dx, int dy);
static void take_along(Vault *g, int mask, int dx, int dy) { // the front one first, whoever that is
    for (bool again = true; again && mask;) {
        again = false;
        for (int k = 0; k < BODIES; k++) if (mask >> k & 1 && move(g, k, dx, dy)) { mask &= ~(1 << k); again = true; }
    }
}
static bool move(Vault *g, int i, int dx, int dy) { // sideways or down, 1 pixel
    if (blocked(g, i, dx, dy)) return false;
    int on = i == KEY ? 0 : riders(g, i);
    g->b[i].x += dx; g->b[i].y += dy;
    if (on) take_along(g, on, dx, dy);
    return true;
}
static int pile(const Vault *g, int mask) { // these bodies and everything on top of them
    for (int was = 0; was != mask;) {
        was = mask;
        for (int i = 0; i < KEY; i++) if (!(mask >> i & 1)) for (int k = 0; k < KEY; k++) if (was >> k & 1 && above(g, i, k)) mask |= 1 << i;
    }
    return mask;
}
static bool shift(Vault *g, int mask, int dx, int dy) { // moves all of these at once, or nothing
    for (int i = 0; i < BODIES; i++) if (mask >> i & 1 && (wall(g, g->b[i].x + dx, g->b[i].y + dy, g->b[i].w, g->b[i].h) || someone(g, i, g->b[i].x + dx, g->b[i].y + dy, mask))) return false;
    for (int i = 0; i < BODIES; i++) if (mask >> i & 1) { g->b[i].x += dx; g->b[i].y += dy; }
    return true;
}
static bool plat_move(Vault *g, Plat *f, int dx, int dy) { // 1 pixel, with everyone on it
    int mask = 0;
    for (int i = 0; i < BODIES; i++) if (g->b[i].on == 1 && !(i == KEY && (g->key_home || g->holder >= 0)) && on_plat(g, i, f) && (dy || !wall(g, g->b[i].x, f->y, g->b[i].w, 1))) mask |= 1 << i;
    if (dy < 0 && !shift(g, pile(g, mask), 0, -1)) { // a head against an edge: slide them to the middle of the lift, and wait
        int side = 0;
        for (int i = 0; i < KEY; i++) if (mask >> i & 1) side += (g->b[i].x < f->x) - (g->b[i].x + g->b[i].w > f->x + f->w);
        if (side) take_along(g, mask, side > 0 ? 1 : -1, 0);
        return side;
    }
    f->x += dx; f->y += dy;
    if (dy >= 0) take_along(g, mask, dx, dy);
    return true;
}

// ---- rooms
static void place(Vault *g, int i, int x, int feet, int w, int h) {
    g->b[i] = (Body){ .x = x, .y = feet - h, .w = w, .h = h, .on = 1, .face = 1 };
}
static void enter(Vault *g, int p) { // at the start of the room, on top of whoever is in the way
    int slot = 0, y = rooms[g->room].sy;
    for (int i = 0; g->order[i] != p; i++) slot += g->b[g->order[i]].w > 0; // w: was in this room
    int x = rooms[g->room].sx + (slot & 3) * 12;
    place(g, p, x, y, PW, PH);
    g->b[p].on = 0;
    for (int k = 0; k < 4; k++, y -= PH) {
        bool free = true;
        for (int i = 0; i < KEY; i++) if (i != p && g->b[i].on && overlap(x, PW, g->b[i].x, g->b[i].w) > 0 && overlap(y - PH, PH, g->b[i].y, g->b[i].h) > 0) free = false;
        if (free) break;
    }
    g->b[p].y = y - PH;
    g->b[p].on = 1;
}
static void key_back(Vault *g) {
    const RoomDef *r = &rooms[g->room];
    int x = r->kx, y = r->ky;
    if (g->room == STACK) y = g->plat[0].y - 10;
    if (g->room == COLORS) { x = g->n > 3 ? 139 : g->plat[g->n - 1].x + 10; y = g->plat[g->n - 1].y - 25; } // 4 people: between the last two blocks
    Body *k = &g->b[KEY];
    *k = (Body){ .x = x - 4, .y = y - 4, .w = 8, .h = 8, .on = 1, .face = 1 };
    g->holder = -1; g->key_home = 1; g->key_wait = 0;
}
static int shelf_y(const Vault *g) { return 164 - (g->n < 2 ? 18 : 18 + helpers(g) * 14); } // 2 people: 32, 3 or 4: 46 high
static void add(Vault *g, int kind, int x, int y, int w, int owner) { g->plat[g->plats++] = (Plat){ .x = x, .y = y, .w = w, .kind = kind, .owner = owner, .dir = 1 }; }
static void color_blocks(Vault *g) { // each head is the step to the next block
    for (int k = 0; k < 4; k++) g->plat[k].w = k < g->n ? 20 : 0;
}
static void count_team(Vault *g, const Match *m) {
    g->team = g->here = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { g->team |= 1 << p; g->here++; }
    g->n = clampi(g->here, 1, 4);
}
static void load(Vault *g, Match *m) {
    g->t = g->open = g->skip = g->first_in = g->closing = g->through = g->plats = g->weight = g->pressed = g->gate[0] = g->gate[1] = g->push_rest = g->pushers = 0;
    memset(g->b, 0, sizeof g->b);
    for (int i = MAXP - 1; i >= 0; i--) { int k = rnd(m, i + 1), o; g->down[i] = g->back[i] = g->in[i] = 0; o = g->order[i]; g->order[i] = g->order[k]; g->order[k] = o; }
    count_team(g, m);
    if (g->room == STACK) add(g, SHELF, 88, shelf_y(g), 40, -1);
    if (g->room == BUTTONS) { add(g, FIX, 184, 144, 14, -1); add(g, FIX, 200, 124, 14, -1); add(g, FIX, 218, 104, 14, -1); }
    if (g->room == PUSH) place(g, HEAVY, 90, 164, 24, 20);
    if (g->room == SCALE) { add(g, LIFT, 124, 164, 28, -1); add(g, FIX, 40, 72, 80, -1); place(g, BOX, 182, 148, 12, 12); }
    if (g->room == COLORS) { for (int k = 0; k < 4; k++) add(g, COLOR, 83 + k * 22, 156 - (k < 3 ? k : 2) * 20, 20, k); color_blocks(g); }
    if (g->room == FINAL) { add(g, LIFT, 200, 156, 32, -1); add(g, SIDE, 66, 156, 40, -1); }
    for (int i = 0; i < MAXP; i++) if (m->here[g->order[i]]) enter(g, g->order[i]);
    key_back(g);
}
static void start(void *state, Match *m) {
    Vault *g = state;
    for (int i = 0; i < MAXP; i++) g->order[i] = i;
    load(g, m);
}

static void platforms(Vault *g, Match *m) {
    int need = scale_need(g), on = 0;
    if (g->room == SCALE || g->room == FINAL) {
        int floor = g->room == SCALE ? 164 : 156;
        for (int i = 0; i < KEY; i++) if (g->b[i].on && g->b[i].y + g->b[i].h == floor && g->b[i].vy >= 0 && overlap(g->b[i].x, g->b[i].w, scale_x(g), SCALE_W) > 2) on |= 1 << i;
        on = pile(g, on);
        g->weight = __builtin_popcount(on);
    }
    for (int k = 0; k < g->plats; k++) {
        Plat *f = &g->plat[k];
        if (f->kind == SHELF && m->tick % 2 == 0 && f->y != shelf_y(g)) plat_move(g, f, 0, f->y < shelf_y(g) ? 1 : -1);
        if (f->kind == SIDE) {
            if (f->wait) f->wait--;
            else if (m->tick % 4) { plat_move(g, f, f->dir, 0); if (f->x <= 66 || f->x >= 110) { f->dir = f->x <= 66 ? 1 : -1; f->wait = 40; } }
        }
        if (f->kind == LIFT) {
            int low = g->room == SCALE ? 164 : 156, high = g->room == SCALE ? 72 : 76, goal;
            if (g->open || need < 1) { // goes by itself
                if (f->wait) { f->wait--; continue; }
                goal = f->dir > 0 ? high : low;
                if (f->y == goal || !plat_move(g, f, 0, f->y < goal ? 1 : -1)) { f->dir = -f->dir; f->wait = 70; } // too full: down again
                continue;
            } else {
                int w = g->weight < need ? g->weight : need;
                goal = low - (low - high) * w * w / (need * need); // the last one on the scale counts most
                bool rider = false; // an empty lift waits below
                for (int p = 0; p < MAXP; p++) rider |= g->b[p].on && g->b[p].y + PH <= f->y && overlap(g->b[p].x, PW, f->x, f->w) > 0;
                if (!rider) goal = low;
            }
            if (f->y != goal && plat_move(g, f, 0, f->y < goal ? 1 : -1) && f->y % 30 == 0) sfx(m, SFX_ELEVATOR, EVERYONE); // lasts 30 frames
        }
    }
    if (g->room == COLORS) color_blocks(g);
    if (any_block(g) && g->t == 45 * 60 + 1) sfx(m, SFX_POINT, EVERYONE);
}
static void gates(Vault *g, Match *m) {
    if (g->room != BUTTONS) return;
    int was = g->pressed, down[2] = { 0, 0 };
    g->pressed = 0;
    for (int p = 0; p < MAXP; p++) g->through |= g->b[p].on && g->b[p].y >= 84; // nobody stays behind
    for (int i = 0; i < 7; i++) if (has_button(g, i)) for (int p = 0; p < MAXP; p++) {
        const Body *b = &g->b[p];
        if (b->on && b->y + b->h == buttons[i][1] && b->vy >= 0 && overlap(b->x, PW, buttons[i][0], BUTTON_W) > 1) { g->pressed |= 1 << i; down[buttons[i][2]]++; break; }
    }
    g->through |= g->pressed >> BACK_BUTTON & 1;
    if (g->pressed & ~was) sfx(m, SFX_BUTTON, EVERYONE);
    for (int k = 0; k < 2; k++) {
        bool open = g->open || down[k] >= helpers(g) || (k == 0 && g->through);
        if (!open && g->gate[k]) for (int i = 0; i < BODIES; i++) // never closes on someone
            if (g->b[i].on && overlap(g->b[i].x, g->b[i].w, k ? 80 : 136, 8) > 0 && (g->b[i].y >= 84) == k) open = true;
        if (open != g->gate[k]) sfx(m, SFX_DOOR, EVERYONE);
        g->gate[k] = open;
    }
}
static void heavy(Vault *g, Match *m) { // moves if everyone pushes it, in a row (3 of 4 are enough)
    Body *h = &g->b[HEAVY];
    if (!h->on) return;
    int mask = 0;
    for (int again = 1; again;) {
        again = 0;
        for (int p = 0; p < MAXP; p++) {
            const Body *b = &g->b[p];
            if (!b->on || mask >> p & 1 || (m->held[p] & (BTN_RIGHT | BTN_LEFT)) != BTN_RIGHT) continue;
            for (int k = 0; k <= HEAVY; k++) if (k == HEAVY || mask >> k & 1) {
                int gap = g->b[k].x - b->x - b->w;
                if (gap >= -1 && gap <= 3 && overlap(b->y, b->h, g->b[k].y, g->b[k].h) > 0) { mask |= 1 << p; again = 1; break; }
            }
        }
    }
    g->pushers = __builtin_popcount(mask);
    if ((g->pushers > helpers(g) || (g->open && g->pushers)) && m->tick % 3 == 0) { // door open: someone may be through already
        g->push_rest = move(g, HEAVY, 1, 0) ? 12 : 0; // for the shake and the dust
        if (g->push_rest && h->x % 10 == 1) sfx(m, SFX_PUSH, EVERYONE); // twice a second
    } else if (g->push_rest) g->push_rest--;
}

static bool lift(Vault *g, int p) { // the friend or box in front of you, with everything on top
    Body *b = &g->b[p];
    int best = 5, who = -1;
    for (int i = 0; i < HEAVY; i++) {
        const Body *o = &g->b[i];
        int gap = b->face > 0 ? o->x - b->x - b->w : b->x - o->x - o->w;
        if (i != p && o->on && gap >= -4 && gap < best && o->y + o->h - b->y - b->h <= 8 && b->y + b->h - o->y - o->h <= (i == BOX ? 16 : 8) && /* a box also from a step */ o->vy >= 0) { best = gap; who = i; }
    }
    if (who < 0) return false;
    int mask = pile(g, 1 << who), dx = b->x + b->w / 2 - g->b[who].x - g->b[who].w / 2, dy = b->y - g->b[who].y - g->b[who].h;
    if (mask >> p & 1) return false;
    if (!shift(g, mask, dx, dy)) { // a box is wider than you: next to a wall it goes a bit to the side
        if (who != BOX) return false;
        if (shift(g, mask, dx - 2, dy)) dx -= 2; else if (shift(g, mask, dx + 2, dy)) dx += 2; else return false;
    }
    for (int i = 0; i < KEY; i++) if (mask >> i & 1) { g->b[i].ox = -dx; g->b[i].oy = -dy; g->b[i].vx = g->b[i].vy = 0; }
    return true;
}
static void press_b(Vault *g, Match *m, int p) {
    Body *b = &g->b[p];
    int on = riders(g, p);
    if (on) { // toss the top one of the pile, as high as a jump
        int top = -1;
        on = pile(g, on);
        for (int i = 0; i < HEAVY; i++) if (on >> i & 1 && (top < 0 || g->b[i].y < g->b[top].y)) top = i;
        Body *o = &g->b[top];
        o->vx = b->face * 440; o->vy = -JUMP; o->ry = 0; o->coyote = 0; o->fly = 24; o->face = b->face;
        sfx(m, SFX_WHOOSH, p);
    } else if (g->holder == p) { // before lifting: friends are often close
        Body *k = &g->b[KEY];
        *k = (Body){ .x = b->x + 1, .y = b->y + 1, .w = 8, .h = 8, .vx = b->face * 640, .vy = -560, .on = 1, .face = b->face };
        g->holder = -1; g->thrower = p; g->key_wait = 0;
        sfx(m, SFX_CAST, p);
    } else sfx(m, b->coyote && lift(g, p) ? SFX_CATCH : SFX_MISS, p);
}
static void fall(Vault *g, Match *m, int i) { // up and down
    Body *b = &g->b[i];
    if (b->vy >= 0 && blocked(g, i, 0, 1)) { b->vy = b->ry = 0; return; }
    b->vy = b->vy + GRAVITY > FALL ? FALL : b->vy + GRAVITY;
    b->ry += b->vy;
    while (b->ry >= ONE) {
        b->ry -= ONE;
        if (move(g, i, 0, 1)) continue;
        if (b->vy > 400) { b->dust = 14; if (i < MAXP) sfx(m, SFX_LAND, i); }
        b->vy = b->ry = 0;
    }
    while (b->ry <= -ONE) {
        b->ry += ONE;
        if (blocked(g, i, 0, -1)) b->vy = b->ry = 0;
        else b->y--;
    }
}
static void people(Vault *g, Match *m) {
    int go[KEY] = { 0 };
    for (int n = 0; n < KEY; n++) {
        int p = n < MAXP ? (n + m->tick) % MAXP : n; // nobody is always first
        Body *b = &g->b[p];
        if (!b->on || p == HEAVY) continue;
        bool stands = b->vy >= 0 && blocked(g, p, 0, 1);
        int dir = 0;
        if (p < MAXP) {
            dir = (m->held[p] & BTN_RIGHT ? 1 : 0) - (m->held[p] & BTN_LEFT ? 1 : 0);
            if (dir) b->face = dir;
            if (stands) b->coyote = 6; else if (b->coyote) b->coyote--;
            if (m->pressed[p] & BTN_A) b->want = 7; else if (b->want) b->want--;
            if (b->want && b->coyote) {
                if (riders(g, p)) { if (b->want == 7) { sfx(m, SFX_BUMP, p); b->want = 0; } }
                else { b->vy = -JUMP; b->ry = 0; b->want = b->coyote = 0; stands = false; sfx(m, SFX_JUMP, p); }
            }
            if (m->pressed[p] & BTN_B) press_b(g, m, p);
        }
        if (stands || dir) b->fly = 0;
        if (b->fly) b->fly--;
        else { int to = dir * WALK, by = dir || stands ? 56 : 28; b->vx = b->vx < to ? (b->vx + by > to ? to : b->vx + by) : (b->vx - by < to ? to : b->vx - by); }
        b->rx += b->vx;
        go[p] = b->rx / ONE;
        b->rx -= go[p] * ONE;
    }
    // sideways: a few rounds, so people who walk in a row don't hold each other up
    for (int round = 0; round < 4; round++) for (int n = 0; n < HEAVY; n++) {
        int p = n < MAXP ? (n + m->tick) % MAXP : n;
        while (go[p]) { int d = go[p] > 0 ? 1 : -1; if (!move(g, p, d, 0)) break; go[p] -= d; }
    }
    for (int p = 0; p < HEAVY; p++) if (go[p] && wall(g, g->b[p].x + (go[p] > 0 ? 1 : -1), g->b[p].y, g->b[p].w, g->b[p].h)) g->b[p].vx = g->b[p].rx = 0;
    for (int n = 0; n < KEY; n++) { int p = n < MAXP ? (n + m->tick) % MAXP : n; if (g->b[p].on) fall(g, m, p); }
}

static void open_door(Vault *g, Match *m) {
    g->open = g->t;
    g->b[KEY].on = 0; g->holder = -1;
    sfx(m, SFX_DOOR_OPEN, EVERYONE);
}
static bool at_door(const Vault *g, const Body *b) {
    const RoomDef *r = &rooms[g->room];
    return abs(b->x + b->w / 2 - r->dx - 12) < 12 && b->y + b->h <= r->dy && b->y + b->h > r->dy - 34; // also on heads in front of it
}
static void key(Vault *g, Match *m) {
    Body *k = &g->b[KEY];
    if (!k->on) return;
    if (g->holder >= 0) {
        const Body *b = &g->b[g->holder];
        if (b->on) { if (at_door(g, b)) open_door(g, m); return; }
        if (g->back[g->holder] && m->here[g->holder]) return; // fell down: comes back with the key
        key_back(g);
    }
    if (g->key_home) key_back(g); // follows the shelf or the last block
    else {
        k->rx += k->vx;
        while (abs(k->rx) >= ONE) { int d = k->rx > 0 ? 1 : -1; k->rx -= d * ONE; if (!move(g, KEY, d, 0)) k->vx = k->rx = 0; }
        fall(g, m, KEY);
        if (blocked(g, KEY, 0, 1)) k->vx = k->vx * 7 / 8;
        if (at_door(g, k)) { open_door(g, m); return; }
        if (++g->key_wait > 600 || k->y > GH) { key_back(g); sfx(m, SFX_GLINT, EVERYONE); }
    }
    for (int n = 0; n < MAXP; n++) {
        int p = (n + m->tick) % MAXP;
        const Body *b = &g->b[p];
        if (!b->on || (!g->key_home && p == g->thrower && g->key_wait < 25) || !hits(b, b->x, b->y, k)) continue;
        g->holder = p; g->key_home = 0; k->vx = k->vy = 0;
        sfx(m, SFX_KEY, EVERYONE);
        break;
    }
}

static void step(void *state, Match *m) {
    Vault *g = state;
    if (m->tick >= LIMIT) { m->over = 1; return; }
    if (LIMIT - m->tick <= 600 && m->tick % 60 == 0) sfx(m, SFX_TICK_FAST, EVERYONE);
    if (g->closing) {
        if (++g->closing < CLOSING) return;
        if (g->room == ROOMS - 1) { m->over = 1; return; }
        g->room++;
        load(g, m);
        return;
    }
    g->t++;
    for (int p = 0; p < MAXP; p++) {
        Body *b = &g->b[p];
        if (!m->here[p]) { b->on = 0; continue; }
        if (m->held[p]) g->idle[p] = 0; else if (!g->in[p] && g->idle[p] < GIVE_UP) g->idle[p]++;
        g->down[p] = m->held[p] == BTN_DOWN && b->on ? g->down[p] + 1 : 0;
        if (b->on && (b->y > GH || g->down[p] >= RESET)) { b->on = 0; g->back[p] = 30; g->down[p] = 0; sfx(m, SFX_HURT, p); }
        else if (g->back[p] && --g->back[p] == 0) { enter(g, p); sfx(m, SFX_DOORMAT, p); }
    }
    count_team(g, m);
    platforms(g, m);
    gates(g, m);
    people(g, m);
    heavy(g, m);
    if (g->b[BOX].on && g->b[BOX].y > GH) place(g, BOX, 182, 148, 12, 12);
    for (int i = 0; i < KEY; i++) { Body *b = &g->b[i]; b->ox = b->ox * 3 / 4; b->oy = b->oy * 3 / 4; if (b->dust) b->dust--; }
    key(g, m);
    if (g->t >= GIVE_UP && !g->open) { open_door(g, m); g->skip = 1; }
    // through the door. When the room's 90 s are over, the last ones are taken along
    bool all = g->open && ((g->skip && g->t > g->open + 180) || (g->first_in && g->t > g->first_in + LATE && g->t >= GIVE_UP));
    int out = 0, went = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p] || g->in[p]) continue;
        if (g->open && g->t > g->open + 20 && (all || (g->b[p].on && at_door(g, &g->b[p])))) {
            g->in[p] = 1; g->b[p].on = 0; g->back[p] = 0;
            if (!g->first_in) g->first_in = g->t;
            went = 1;
        } else out++;
    }
    if (went && !g->skip) sfx(m, SFX_CONFIRM, EVERYONE);
    if (out) return;
    g->closing = 1;
    if (!g->skip) { g->solved++; sfx(m, SFX_BELLS, EVERYONE); }
    m->stars = g->solved >= ROOMS && m->tick <= FAST ? 3 : g->solved >= ROOMS - 1 ? 2 : g->solved >= 3; // doors that opened by themselves are not solved
}

// ---- the picture
static void draw_wall(const Vault *g) { // snowy bricks
    const int dark = RGB(40, 40, 80), brick = RGB(88, 96, 152), light = RGB(120, 136, 192), snow = RGB(240, 248, 248), blue = RGB(176, 208, 240);
    for (int r = 0; r < 21; r++) for (int c = 0; c < 30; c++) {
        if (rooms[g->room].map[r][c] != '#') continue;
        int x = c * 8, y = TOP + r * 8;
        rect(x, y, 8, 8, brick);
        rect(x, y, 8, 1, light); rect(x, y + 7, 8, 1, dark);
        if ((r + c) & 1) rect(x, y, 1, 8, dark);
        if (c && tile(g, x - 1, y) != '#') rect(x, y, 1, 8, dark);
        if (c < 29 && tile(g, x + 8, y) != '#') rect(x + 7, y, 1, 8, dark);
        if (r && tile(g, x, y - 1) != '#') { rect(x, y, 8, 3, snow); rect(x, y + 3, 8, 1, blue); rect(x + (c * 5 & 7) / 2, y + 4, 3, 1, blue); }
    }
}
static void draw_plat(const Vault *g, const Match *m, const Plat *f, int me) {
    if (!f->w) return;
    int p = f->owner >= 0 && !any_block(g) ? owner(g, f->owner) : -1, edge = RGB(32, 24, 48);
    int body = p >= 0 ? seat_color[p] : f->kind == LIFT ? RGB(232, 176, 40) : RGB(200, 64, 64), low = p >= 0 ? seat_shade[p] : f->kind == LIFT ? RGB(160, 104, 24) : RGB(128, 32, 48);
    if (f->kind == LIFT) { // ropes
        line(f->x + 1, TOP + 8, f->x + 1, f->y, RGB(184, 152, 104)); line(f->x + f->w - 2, TOP + 8, f->x + f->w - 2, f->y, RGB(184, 152, 104));
    }
    rect(f->x, f->y, f->w, 7, edge);
    rect(f->x + 1, f->y + 1, f->w - 2, 5, body); rect(f->x + 1, f->y + 5, f->w - 2, 1, low);
    if (p < 0) for (int x = f->x + 3; x < f->x + f->w - 4; x += 8) for (int k = 0; k < 4; k++) rect(x + k, f->y + 4 - k, 2, 1, RGB(248, 240, 232)); // candy stripes
    else rect(f->x + 2, f->y + 1, f->w - 4, 1, RGB(248, 248, 248));
    if (p < 0 || g->open || on_plat(g, p, f)) return;
    rect(f->x + 1, f->y - 17, 18, 17, low); rect(f->x + 2, f->y - 16, 16, 16, RGB(56, 64, 112)); // a poster of whose block it is: not everyone sees colors well
    sprite(&art_mini[m->who[p]], MINI_DOWN, f->x + 10, f->y - 8, 0);
    shade(f->x + 2, f->y - 16, 16, 16, RGB(56, 64, 112), 10);
    if (p == me) sprite(&art_arrow, m->tick / 16 & 1, f->x + 10, f->y - (f->owner == (g->n < 4 ? g->n - 1 : 2) && g->key_home ? 42 : 24), 0); // this one is yours. Not on the key
}
static void draw_door(const Vault *g, const Match *m) {
    int x = rooms[g->room].dx + 12, y = rooms[g->room].dy - 14, dark = RGB(24, 24, 40);
    disc(x, y, 15, 14, dark); disc(x, y, 14, 13, RGB(168, 176, 200)); disc(x, y, 11, 11, dark);
    if (g->open) {
        int r = g->t - g->open < 20 ? (g->t - g->open) / 2 : 10;
        disc(x, y, 10, 10, RGB(120, 72, 24));
        disc(x, y, r, r, m->tick / 8 & 1 ? RGB(248, 224, 112) : RGB(248, 208, 80));
        disc(x, y + 2, r / 2, r / 2, RGB(248, 248, 216));
        sprite(&art_arrow, m->tick / 16 & 1, x, y - 22, 0);
    } else {
        disc(x, y, 10, 10, RGB(216, 160, 48)); disc(x - 1, y - 1, 8, 8, RGB(248, 208, 88));
        line(x - 7, y, x + 7, y, RGB(160, 104, 24)); line(x, y - 7, x, y + 7, RGB(160, 104, 24));
        disc(x, y, 4, 4, RGB(160, 104, 24)); disc(x, y - 1, 1, 1, dark); rect(x, y, 1, 3, dark); // keyhole
        for (int a = 0; a < 8; a++) rect(x + icos(a * 32) * 12 / 256, y + isin(a * 32) * 12 / 256, 2, 2, RGB(96, 104, 136)); // bolts
    }
}
static const char *const key_art[9] = { "..kkkkk..", ".kYYYYyk.", ".kYkkkyk.", ".kYYYyyk.", "..kkYkk..", "...kYk...", "...kYykk.", "...kYyyk.", "...kkkkk." };
static void draw_key(const Match *m, int x, int y, int glow) { // the glow only where nobody holds it: it would go over faces
    int r = 8 + (m->tick / 16 & 1);
    if (glow) ellipse(x, y, r, r, RGB(168, 120, 48));
    art(key_art, 9, x, y, 0);
    if (m->tick / 20 % 3 == 0) { rect(x + 4, y - 5, 1, 3, 0xFFFF); rect(x + 3, y - 4, 3, 1, 0xFFFF); }
}
static void need_lamps(int x, int y, int on, int need) { // one lamp for everyone who is needed
    rect(x - need * 4 - 1, y - 4, need * 8 + 2, 8, RGB(24, 24, 40));
    for (int i = 0; i < need; i++) disc(x - need * 4 + 4 + i * 8, y, 2, 2, i < on ? RGB(96, 232, 96) : RGB(120, 48, 56));
}
static void draw_things(const Vault *g, const Match *m) {
    if (g->room == BUTTONS) {
        for (int k = 0; k < 2; k++) {
            int x = k ? 80 : 136, y = k ? 92 : 20, h = g->gate[k] ? 8 : k ? 72 : 64, down = 0;
            rect(x, y, 8, h, RGB(24, 24, 40));
            for (int i = 0; i < h - 1; i += 8) { rect(x + 1, y + i, 6, 7, RGB(224, 168, 56)); rect(x + 1, y + i, 2, 7, RGB(248, 224, 136)); rect(x + 1, y + i + 6, 6, 1, RGB(152, 96, 32)); }
            for (int i = 0; i < 3; i++) down += g->pressed >> (i + k * 3) & 1;
            if (g->n > 1) need_lamps(x + (k ? 24 : -24), y + 10, down, helpers(g));
        }
        for (int i = 0; i < 7; i++) if (has_button(g, i)) {
            int up = g->pressed >> i & 1 ? 1 : 4, x = buttons[i][0], y = buttons[i][1];
            rect(x - 1, y - up - 1, BUTTON_W + 2, up + 1, RGB(48, 16, 32)); rect(x, y - up, BUTTON_W, up, up == 1 ? RGB(80, 208, 88) : RGB(232, 56, 64)); if (up > 1) rect(x, y - up, BUTTON_W, 1, RGB(248, 160, 152));
            rect(x - 2, y, BUTTON_W + 4, 2, RGB(72, 72, 104));
        }
    }
    if (g->room == SCALE || (g->room == FINAL && g->n > 1)) {
        int x = scale_x(g), y = g->room == SCALE ? 164 : 156;
        rect(x, y - 1, SCALE_W, 5, RGB(32, 24, 48)); rect(x + 1, y, SCALE_W - 2, 3, RGB(232, 176, 40)); rect(x + 1, y, SCALE_W - 2, 1, RGB(248, 232, 144));
        need_lamps(x + SCALE_W / 2, y + 10, g->weight, scale_need(g));
    }
    const Body *h = &g->b[HEAVY];
    if (h->on) {
        int x = h->x, y = h->y - (g->push_rest && m->tick / 3 & 1);
        rect(x, y, 24, 20, RGB(48, 16, 32)); rect(x + 1, y + 1, 22, 18, RGB(48, 144, 88)); rect(x + 1, y + 1, 22, 2, RGB(112, 208, 136)); rect(x + 1, y + 16, 22, 3, RGB(32, 96, 72));
        rect(x + 1, y + 9, 22, 4, RGB(224, 56, 64)); // ribbon, with an arrow: it only goes this way
        for (int i = 0; i < 5; i++) rect(x + 12 + i, y + 6 + i, 1, 10 - i * 2, RGB(248, 240, 232));
        rect(x + 6, y + 9, 6, 4, RGB(248, 240, 232));
        if (g->pushers && !g->open) need_lamps(x + 12, y + 28, g->pushers, helpers(g) + 1);
        if (g->push_rest) sprite(&art_puff, m->tick / 5 % 3, x + 1, h->y + 17, 0);
    }
}
static void draw_person(const Vault *g, const Match *m, int p, int me) {
    const Body *b = &g->b[p];
    const Sheet *s = &art_mini[m->who[p]];
    int x = b->x + PW / 2 + b->ox, y = b->y + PH - 7 + b->oy, flip = b->face < 0, walk = m->held[p] & (BTN_LEFT | BTN_RIGHT);
    int f = MINI_SIDE + (b->vy ? 1 : walk ? walk_frame(m->tick) : 0);
    if (g->idle[p] > 240 && !b->vy) f = MINI_DOWN;
    int color = p == me && m->tick / 16 & 1 ? 0xFFFF : seat_color[p];
    for (int i = 0; i < 4; i++) sprite_flat(s, f, x + (i == 0) - (i == 1), y + (i == 2) - (i == 3), flip, color); // an edge in their color
    sprite(s, f, x, y, flip);
    if (b->dust) { sprite(&art_puff, 2 - b->dust / 5, x - 8 + b->dust / 4, y + 5, 0); sprite(&art_puff, 2 - b->dust / 5, x + 8 - b->dust / 4, y + 5, 1); }
}
// People and the present box. Whoever stands on a head comes after that head, so feet are always in front of hair. Side by side you are the last.
static void draw_bodies(const Vault *g, const Match *m, int me) {
    int left = 0;
    for (int i = 0; i < HEAVY; i++) left |= g->b[i].on ? 1 << i : 0;
    while (left) {
        int next = -1;
        for (int n = 0; n < HEAVY + 1 && next < 0; n++) { // the box, the others, you
            int i = n == 0 ? BOX : n <= MAXP ? n - 1 : me, under = 0;
            if (i < 0 || !(left >> i & 1) || (i == me && n <= MAXP)) continue;
            for (int k = 0; k < HEAVY; k++) under |= left >> k & 1 && above(g, i, k);
            if (!under) next = i;
        }
        if (next < 0) return;
        left &= ~(1 << next);
        if (next == BOX) sprite(&art_present, 0, g->b[BOX].x + 6 + g->b[BOX].ox, g->b[BOX].y + 5 + g->b[BOX].oy, 0);
        else draw_person(g, m, next, me);
    }
}
static const char *line_on_top(const Vault *g) { // what to do now
    const RoomDef *r = &rooms[g->room];
    bool locked = g->room == BUTTONS && !g->gate[1]; // everyone went behind the second gate, and nobody is left to open it
    for (int p = 0; p < MAXP; p++) locked &= !g->b[p].on || (g->b[p].y >= 84 && g->b[p].x < 80);
    if (g->t < TITLE) return r->title;
    if (locked || (g->t > 45 * 60 && g->t / 240 % 3 == 0)) return "Stuck? Hold Down for 2 s";
    if (any_block(g) && g->holder < 0) return "Now stand on any block!";
    if (g->holder >= 0) return g->room == FINAL && g->n > 1 ? "Scale lifts the key carrier" : "Take the key to the door!";
    return g->room == STACK && g->n > 2 ? "B: Lift a friend with one on top" : r->hint; // the shelf is higher
}

static void draw(const void *state, const Match *m, int me) {
    const Vault *g = state;
    const RoomDef *r = &rooms[g->room];
    char t[24];
    backdrop(&art_shop, g->room == FINAL ? 100 : 256 - g->room * 40, 60); // its window is never behind a door
    shade(0, 0, GW, GH, RGB(72, 88, 144), 22); // not too dark: many people have dark hair
    if (g->room == FINAL) { rect(64, 172, 88, 8, RGB(16, 16, 40)); shade(64, 160, 88, 20, RGB(8, 8, 24), 28); }
    draw_wall(g);
    for (int x = 12; x < 232; x += 12) { // fairy lights
        static const uint16_t bulb[4] = { RGB(248, 72, 72), RGB(248, 216, 64), RGB(88, 216, 104), RGB(96, 168, 248) };
        int i = x / 12, y = 21 + (i & 1) * 2;
        line(x - 6, 20, x, y, RGB(32, 80, 56)); line(x, y, x + 6, 20, RGB(32, 80, 56));
        rect(x - 1, y, 3, 3, (m->tick / 30 + i) % 4 ? bulb[i & 3] : RGB(248, 248, 232));
    }
    ellipse(r->sx + 22, r->sy - 14, 15, 13, RGB(40, 48, 88)); ellipse(r->sx + 22, r->sy - 14, 13, 11, RGB(48, 56, 104)); // the closed door behind you
    draw_door(g, m);
    for (int k = 0; k < g->plats; k++) draw_plat(g, m, &g->plat[k], me);
    draw_things(g, m);
    draw_bodies(g, m, me);
    if (me >= 0 && me < MAXP && g->b[me].on) {
        const Body *b = &g->b[me];
        if (!riders(g, me)) sprite(&art_arrow, m->tick / 16 & 1, b->x + PW / 2 + b->ox, b->y - 9 + b->oy - (g->holder == me ? 9 : 0), 0);
        if (g->down[me] > 20) { rect(b->x - 4, b->y + 17, 18, 4, RGB(24, 24, 40)); rect(b->x - 3, b->y + 18, 16 * g->down[me] / RESET, 2, RGB(248, 216, 64)); }
    }
    if (g->b[KEY].on) {
        const Body *k = &g->b[KEY], *h = g->holder >= 0 ? &g->b[g->holder] : NULL;
        if (!h) draw_key(m, k->x + 4, k->y + 4 + (g->key_home ? isin(m->tick * 3) / 128 : 0), 1);
        else if (h->on) { if (riders(g, g->holder)) draw_key(m, h->x + PW / 2 + h->ox + h->face * 5, h->y + 11 + h->oy, 0); else draw_key(m, h->x + PW / 2 + h->ox, h->y - 5 + h->oy, 0); }
    }
    // the line at the top
    rect(0, 0, GW, 14, RGB(24, 24, 56)); rect(0, 14, GW, 1, RGB(232, 176, 40));
    snprintf(t, sizeof t, "%d/%d", (int)g->room + 1, ROOMS);
    text_at(3, 7, t, WHITE);
    int left = (LIMIT - m->tick + 59) / 60, in = 0;
    if (left < 0) left = 0;
    snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60);
    text_at(GW - 3 - text_width(t), 7, t, left <= 30 ? RED : WHITE);
    for (int p = 0; p < MAXP; p++) in += m->here[p] && g->in[p];
    snprintf(t, sizeof t, "Everybody in! %d/%d", in, (int)g->here);
    text(118, 7, g->skip ? "The door opened by itself" : g->open ? t : line_on_top(g), g->open ? GREEN : YELLOW);
    // the vault closes and opens between rooms
    int shut = g->closing > 30 ? (g->closing - 30) * 4 : g->room && g->t < 20 ? (20 - g->t) * 6 : 0;
    if (shut && !m->over) {
        if (g->room == ROOMS - 1 && g->closing) shut = 0;
        rect(0, 15, shut, GH, RGB(24, 24, 56)); rect(GW - shut, 15, shut, GH, RGB(24, 24, 56));
        if (shut) { rect(shut - 1, 15, 2, GH, RGB(232, 176, 40)); rect(GW - shut - 1, 15, 2, GH, RGB(232, 176, 40)); }
    }
    if (g->closing && g->closing <= 40) text_big(120, 60, g->skip ? "Go on!" : "Well done!", YELLOW, 2);
}

// ---- the game list and the how-to
static void icon(int x, int y, int tick) { // a golden key goes to the round vault door
    int ink = RGB(24, 24, 40), gold = RGB(248, 208, 64), k = x + 3 + (tick % 60 < 30 ? tick % 60 / 10 : 2), c = y + 15;
    rect(x, y, 48, 32, RGB(96, 112, 176)); rect(x, y + 28, 48, 4, RGB(240, 248, 248));
    disc(x + 34, c, 13, 13, ink); disc(x + 34, c, 12, 12, RGB(184, 192, 216)); disc(x + 34, c, 9, 9, ink); disc(x + 34, c, 8, 8, RGB(216, 144, 40));
    for (int a = 0; a < 8; a++) rect(x + 34 + icos(a * 32 + 16) * 10 / 256, c + isin(a * 32 + 16) * 10 / 256, 2, 2, RGB(80, 88, 120));
    disc(x + 34, c - 2, 3, 3, ink); rect(x + 33, c, 3, 6, ink); // keyhole
    disc(k + 5, c, 6, 6, ink); rect(k + 10, c - 2, 11, 5, ink); rect(k + 14, c, 7, 7, ink);
    disc(k + 5, c, 5, 5, gold); disc(k + 5, c, 2, 2, ink); rect(k + 10, c - 1, 10, 3, gold); rect(k + 15, c + 2, 2, 4, gold); rect(k + 18, c + 2, 2, 3, gold);
}
static int walk(const Vault *g, const Match *m, int p, int x) { // the middle to x, and hop over what is in the way
    int d = x - g->b[p].x - PW / 2;
    if (abs(d) <= 2) return 0;
    return (d > 0 ? BTN_RIGHT : BTN_LEFT) | (m->tick % 24 < 8 && blocked(g, p, d > 0 ? 1 : -1, 0) ? BTN_A : 0);
}
// Seat 0 is the one to look at. In the first room the friends make stairs: one alone, and one who lifts another. Seat 0 hops up to the key.
static int demo(const void *state, const Match *m, int p, int line) {
    const Vault *g = state;
    const Body *b = &g->b[p];
    int role = 0, mate[4] = { 0 }, n = 0, beat = m->tick % 40 < 8 ? BTN_B : 0, door = rooms[g->room].dx + 12;
    for (int i = 0; i < MAXP; i++) { int q = g->order[i]; if (q && m->here[q] && n < 3) { mate[++n] = q; if (q == p) role = n; } }
    if (!b->on || g->closing) return 0;
    if (line == 2) return p ? 0 : BTN_DOWN;
    if (line == 1 && !p) { // throws the key to the friends, then lifts and tosses the nearest one
        int near = mate[1];
        for (int i = 2; i <= n; i++) if (carrier(g, mate[i]) < 0 && abs(g->b[mate[i]].x - b->x) < abs(g->b[near].x - b->x)) near = mate[i];
        int side = g->b[near].x > b->x ? BTN_RIGHT : BTN_LEFT;
        if (riders(g, 0)) return beat;
        if (g->holder == 0) return m->tick % 40 < 2 ? side : beat;
        if (b->y + PH < 160) return g->room == STACK ? walk(g, m, p, 36) : side;
        if (abs(g->b[near].x - b->x) > PW + 3) return side;
        return beat | (m->tick % 40 > 36 ? side : 0);
    }
    if (line < 0 && (g->open || g->holder >= 0) && (g->open || g->holder == p || g->room != BUTTONS)) return riders(g, p) && p != g->holder ? beat : walk(g, m, p, door);
    if (g->room == BUTTONS) {
        if (p) return b->y >= 84 ? walk(g, m, p, buttons[2 + role][0] + 7) : g->b[0].x > 150 || g->b[0].y >= 84 ? walk(g, m, p, 222) : walk(g, m, p, buttons[role - 1][0] + 7);
        return b->y >= 84 ? walk(g, m, p, 30) : b->x < 162 ? walk(g, m, p, 172) : g->b[mate[1]].x > 144 || g->b[mate[1]].y >= 84 ? walk(g, m, p, 222) : 0;
    }
    if (g->room == PUSH) { // the one in front gets the key
        for (int i = 0; i < MAXP; i++) if (g->b[i].on && g->b[i].x > b->x) return g->b[HEAVY].x < 167 ? BTN_RIGHT : 0;
        return g->b[HEAVY].x < 167 ? BTN_RIGHT : walk(g, m, p, 176) | (b->y + PH <= 144 && m->tick % 24 < 8 ? BTN_A : 0);
    }
    if (g->room != STACK) return walk(g, m, p, 60 + p * 24);
    if (!p) {
        if (riders(g, p)) return beat;
        if (b->y + PH <= g->plat[0].y) return walk(g, m, p, g->key_home ? 108 : 60);
        if (b->x > 80 && b->y + PH > 140) return BTN_DOWN; // jumped too far: start again
        if (!riders(g, mate[2]) || g->b[mate[1]].x < 54) return 0;
        if (carrier(g, p) == mate[3]) return BTN_A & ~m->held[p];
        return (b->y + PH < 124 || b->x < g->b[mate[3]].x - 9 ? BTN_RIGHT : 0) | (m->tick % 24 < 8 ? BTN_A : 0); // lands on the next step, and from the top one on the shelf
    }
    if (line >= 0 && g->holder == p) return m->tick % 40 > 36 ? (g->b[0].x > b->x ? BTN_RIGHT : BTN_LEFT) : beat; // back to seat 0
    if (role == 2 && !riders(g, p) && b->x >= 66) return beat | (b->face < 0 ? BTN_RIGHT : 0);
    return role == 3 && carrier(g, p) == mate[2] ? 0 : walk(g, m, p, role == 1 ? 60 : role == 2 ? 73 : b->y + PH <= g->plat[0].y ? 50 : 86);
}

// ---- CPU players: they do the part that is left over. Whoever has the lowest seat (a real person) may choose: runs for the key, or stays
// on a button or scale ("settled"), and then a CPU runs. idle[] tells who waits on purpose and who only walks past.
static int luck(const Match *m, int p, int every, int n) { // the same for "every" frames
    uint32_t h = m->seed * 31 + p * 7919u + (uint32_t)((m->tick + p * 13) / every) * 2654435761u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    return h % n;
}
static int mid(const Vault *g, int p) { return g->b[p].x + g->b[p].w / 2; }
static int feet(const Vault *g, int p) { return g->b[p].y + g->b[p].h; }
static int tap(const Match *m, int p, int button) { return (m->tick + p * 9) % 26 < 7 ? button : 0; }
static int to(const Vault *g, const Match *m, int p, int x) { // walk there. Hop over what is in the way; with someone on your head: toss them over it
    int d = x - mid(g, p), b = d > 0 ? BTN_RIGHT : BTN_LEFT;
    if (abs(d) <= 2) return 0;
    if (!blocked(g, p, d > 0 ? 1 : -1, 0)) return b;
    return b | tap(m, p, riders(g, p) ? BTN_B : BTN_A);
}
static int awake(const Vault *g, int nth) { for (int q = 0; q < MAXP; q++) if (g->team >> q & 1 && !nth--) return q; return -1; }
static int rank_of(const Vault *g, int p, int but) { int k = 0; for (int q = 0; q < p; q++) k += g->team >> q & 1 && q != but; return k; } // my number among the others
// Who runs? settled: bits of those who wait on a helper's place
static int runner(const Vault *g, int settled) {
    int first = awake(g, 0), last = first, free = -1;
    bool away = g->n > 3 && (g->idle[first] > 480 || g->t > 45 * 60); // 4 people: 3 are enough, so it goes on without them
    if (!(settled >> first & 1) && !away) return first;
    for (int q = first + 1; q < MAXP; q++) if (g->team >> q & 1) { last = q; if (!(settled >> q & 1)) free = q; }
    return free >= 0 ? free : last;
}
static int hop_on(const Vault *g, const Match *m, int p, int q) { // onto their head
    int d = mid(g, q) - mid(g, p), b = d > 0 ? BTN_RIGHT : BTN_LEFT;
    if (!g->b[p].coyote) return feet(g, p) > g->b[q].y + 2 && abs(d) < PW + 1 ? 0 : abs(d) > 2 ? b : 0;
    return abs(d) > 26 ? to(g, m, p, mid(g, q)) : abs(d) < PW + 1 ? (d > 0 ? BTN_LEFT : BTN_RIGHT) : b | tap(m, p, BTN_A);
}
static int grab(const Vault *g, const Match *m, int p, int q) { // lift them
    const Body *b = &g->b[p], *o = &g->b[q];
    int right = mid(g, q) > mid(g, p), gap = right ? o->x - b->x - b->w : b->x - o->x - o->w, side = right ? BTN_RIGHT : BTN_LEFT;
    if (carrier(g, p) == q || (feet(g, p) < o->y + 3 && gap < 0)) return o->x < 200 && !wall(g, o->x + o->w, o->y + o->h - PH, PW, PH) && !someone(g, p, o->x + o->w, o->y + o->h - PH, 0) ? BTN_RIGHT : BTN_LEFT; // I stand on it: down, where there is room
    if (gap >= 4) return to(g, m, p, mid(g, q));
    if (b->coyote && abs(feet(g, p) - feet(g, q)) > 8 && (q != BOX || feet(g, p) - feet(g, q) != 16)) return side | (blocked(g, p, right ? 1 : -1, 0) ? tap(m, p, BTN_A) : 0); // too high: over it
    if (gap < -3) return right ? BTN_LEFT : BTN_RIGHT;
    return b->face != (right ? 1 : -1) ? side : tap(m, p, BTN_B);
}
static int toss(const Vault *g, const Match *m, int p, int side) { return g->b[p].face != side ? side > 0 ? BTN_RIGHT : BTN_LEFT : tap(m, p, BTN_B); }
static int cpu_stack(const Vault *g, const Match *m, int p) {
    const Plat *s = &g->plat[0];
    const Body *b = &g->b[p];
    int x = mid(g, p), on = riders(g, p), up = on ? pile(g, on) & ~(1 << KEY) : 0, high = __builtin_popcount(up), under = carrier(g, p), need = helpers(g), top = -1;
    if (feet(g, p) <= s->y) return to(g, m, p, g->b[KEY].x + 4);
    if (!b->coyote && b->vy < 0 && feet(g, p) - b->vy * b->vy / (GRAVITY * 2 * ONE) < s->y) return x < 100 ? BTN_RIGHT : x > 116 ? BTN_LEFT : 0; // this jump gets there
    if (b->coyote && feet(g, p) - 22 <= s->y) { // high enough: jump onto the shelf
        if (x > 60 && x < 156 && !on) return under >= 0 && g->idle[under] < 20 ? 0 : (x < 100 ? BTN_RIGHT : x > 116 ? BTN_LEFT : 0) | tap(m, p, BTN_A);
        if (g->n == 1) return to(g, m, p, 72);
        if (under >= 0 && g->idle[under] < 240) return 0;
    }
    for (int i = 0; i < MAXP; i++) if (up >> i & 1 && (top < 0 || g->b[i].y < g->b[top].y)) top = i;
    if (high && top < 0) return tap(m, p, BTN_B); // the key or a box? not here
    if (high >= need && under < 0) { // a friend stands high enough on my head: bring them, and toss them up if they don't jump
        if (g->idle[top] > 200 + need * 60) {
            if (need > 1 && g->idle[top] > 360) return toss(g, m, p, -1);
            int from = need < 2 && g->idle[top] > 360 ? 24 : 58; // asleep: put them down below the shelf, as a step
            if (abs(x - from) > 3) return to(g, m, p, from);
            return toss(g, m, p, 1);
        }
        return x > 74 && x < 142 ? 0 : to(g, m, p, x < 108 ? 80 : 136);
    }
    // three: one hops on the second, the third lifts both. Every 20 seconds it's someone else's turn
    int turn = g->t / 1200 + (g->t < 1200 && g->idle[awake(g, 0)] > 300), count = 0, list[4], who[3] = { -1, -1, -1 };
    for (int q = 0; q < MAXP && count < 4; q++) if (g->team >> q & 1) list[count++] = q;
    if (count > 2) for (int i = 0; i < 3; i++) who[i] = list[count > 3 && turn % 2 ? 1 + (i + turn / 2) % 3 : turn % 2 ? (i == 1 ? 0 : 1 + ((i == 2) ^ (turn / 2 & 1))) : i];
    if (need > 1 && under > awake(g, 0) && !high && p != who[0] && b->coyote) return g->n == 3 && g->idle[awake(g, 0)] > 240 ? hop_on(g, m, p, awake(g, 0)) : BTN_RIGHT; // not my turn, I only wanted to pass
    if (need > 1 && high == 1 && under < 0 && g->idle[top] > 300 && g->idle[p] > 20) return toss(g, m, p, -1); // they sleep: as a step they are better
    if (high || under >= 0) return under >= 0 && (g->idle[p] > 900 || (need == 1 && g->idle[under] > 240)) ? BTN_LEFT : 0; // wait for the third one
    if (need < 2) {
        int q = awake(g, awake(g, 0) == p);
        if (q < 0 || !g->b[q].on) return to(g, m, p, 80);
        int there = mid(g, q) > 62 && mid(g, q) < 154 && feet(g, q) == 164, i = g->idle[q];
        if (there && i > (p < q ? 20 : abs(x - 82) < 12 ? 270 : 60)) return hop_on(g, m, p, q);   // they are the step
        if (p < q) return to(g, m, p, 52);                                                        // (only when a CPU has the lowest seat)
        if (i > 360 && feet(g, q) == 164) return grab(g, m, p, q);                                        // they don't know: carry them there
        return to(g, m, p, 82);
    }
    for (int q = 0; q < MAXP; q++) if (q != p && g->team >> q & 1 && g->b[q].on && feet(g, q) == 164 && riders(g, q) && count > 2 && g->idle[__builtin_ctz(riders(g, q))] < 900 && !(riders(g, q) >> list[0] & 1 && g->idle[list[0]] > 300)) { // a pair: lift it
        int best = -1;
        for (int i = 0; i < count; i++) { int o = list[i]; if (i && o != q && g->b[o].on && feet(g, o) == 164 && !riders(g, o) && (best < 0 || (best != p && abs(mid(g, o) - mid(g, q)) < abs(mid(g, best) - mid(g, q))))) best = o; }
        if (best == p) return grab(g, m, p, q);
        return to(g, m, p, 150);
    }
    if (p == who[0]) return hop_on(g, m, p, who[1]);
    if (p == who[1]) return to(g, m, p, 76);
    return to(g, m, p, p == who[2] ? 100 : 150);
}
static int button_for(const Vault *g, int p, int row, int run) { // keep mine, or a free one
    int mine = -1, k = rank_of(g, p, run), count = g->here - 1, taken = 0;
    for (int i = 0; i < count; i++) for (int q = 0; q < MAXP; q++)
        if (g->b[q].on && (feet(g, q) == buttons[row + i][1] || carrier(g, q) == p) && overlap(g->b[q].x, PW, buttons[row + i][0], BUTTON_W) > 1) { if (q == p) mine = i; else if (q != run) taken |= 1 << i; }
    if (mine >= 0 && !(taken >> mine & 1)) return mine;
    for (int i = 0; i < count; i++) if (!(taken >> (k + i) % count & 1)) return (k + i) % count;
    return k % count;
}
static int cpu_buttons(const Vault *g, const Match *m, int p) {
    int low = g->b[p].y >= 84, row = low ? 3 : 0, settled = 0, run = -1, x = mid(g, p);
    if (!low && (g->through || g->n < 2)) return to(g, m, p, 219);
    for (int q = 0; q < MAXP; q++) if (g->team >> q & 1 && g->b[q].on && (g->b[q].y >= 84) == low) {
        for (int i = 0; i < g->here - 1; i++) if (overlap(g->b[q].x, PW, buttons[row + i][0], BUTTON_W) > 1 && g->idle[q] > 45) settled |= 1 << q;
        if (q < p && g->t > 720 && abs(g->b[q].x - g->b[p].x) < 16) settled |= 1 << q; // they want my button
        if (low ? mid(g, q) < 106 : mid(g, q) > 122) if (run < 0 || (low && mid(g, q) < 88 && mid(g, run) >= 88)) run = q; // already at the gate, or behind it
    }
    if (g->holder >= 0) run = g->holder;
    if (run < 0) run = runner(g, settled);
    if (p == run) return low ? (g->gate[1] || x < 90 ? to(g, m, p, g->b[KEY].x + 4) : to(g, m, p, 100)) : g->gate[0] ? to(g, m, p, 168) : to(g, m, p, 128);
    if (g->holder >= 0 && mid(g, run) > 92) return to(g, m, p, 226);
    if (low && x < 80) return to(g, m, p, 100);
    return to(g, m, p, buttons[row + button_for(g, p, row, run)][0] + 7);
}
static int cpu_push(const Vault *g, const Match *m, int p) {
    int front = p, x = mid(g, p);
    if (g->b[HEAVY].x < 168) {
        if (carrier(g, p) >= 0) return BTN_LEFT; // the tunnel is too low for two
        if (riders(g, p) && x < 78) return toss(g, m, p, -1);
        for (int q = 0; q < MAXP; q++) if (x < 66 && q != p && g->b[q].on && g->idle[q] > 120 && abs(mid(g, q) - x - 12) < 8) return grab(g, m, p, q); // in the way, and asleep: behind us
        return g->pushers <= helpers(g) && !luck(m, 0, 50, 4) ? 0 : BTN_RIGHT; // a little rest
    }
    for (int q = 0; q < MAXP; q++) if (g->team >> q & 1 && g->b[q].on && mid(g, q) > mid(g, front)) front = q;
    if (p != front && x < 190 && feet(g, p) > 144 && g->idle[front] < 100 && feet(g, front) > 124) return x > 136 ? 0 : to(g, m, p, 140);
    return to(g, m, p, g->b[KEY].x + 4) | (feet(g, p) <= 144 ? tap(m, p, BTN_A) : 0);
}
static int cpu_scale(const Vault *g, const Match *m, int p) {
    const Plat *l = &g->plat[0];
    const Body *box = &g->b[BOX];
    int settled = 0, at = 0, x = mid(g, p), bx = mid(g, BOX), has = carrier(g, BOX), need = helpers(g), run, fetch;
    if (feet(g, p) <= 80 || (l->y < 140 && on_plat(g, p, l) && g->weight >= scale_need(g))) return l->y <= 74 || feet(g, p) <= 72 ? to(g, m, p, g->b[KEY].x + 4) : 0;
    for (int q = 0; q < MAXP; q++) if (g->team >> q & 1 && g->b[q].on && overlap(g->b[q].x, PW, 64, SCALE_W) > 2 && g->b[q].y > 100) { at++; if (g->idle[q] > 45) settled |= 1 << q; }
    run = runner(g, settled);
    if (run != awake(g, 0)) for (int q = run = awake(g, 1); q < MAXP; q++) if (g->team >> q & 1 && g->b[q].on && abs(mid(g, q) - 138) < abs(mid(g, run) - 138)) run = q; // a CPU: the nearest one
    for (int q = 0; q < MAXP; q++) if (g->b[q].on && on_plat(g, q, l) && g->weight >= scale_need(g)) run = q; // on the way up
    bool done = overlap(box->x, box->w, 64, SCALE_W) > 2 && box->y > 100 && (has < 0 || has != run);
    fetch = -1; // who gets the present: the nearest one who doesn't run, or the runner if the others already wait on the scale
    for (int q = 0; q < MAXP; q++) if (g->team >> q & 1 && g->b[q].on && (q != run || ((run != awake(g, 0) || g->n < 2) && at - (settled >> q & 1) >= need) || (mid(g, q) > 160 && g->idle[q] < 60) || q == has)) {
        int far = abs(mid(g, q) - bx) + (settled >> q & 1) * 300 + (q == run) * 20;
        if (fetch < 0 || far < abs(mid(g, fetch) - bx) + (settled >> fetch & 1) * 300 + (fetch == run) * 20) fetch = q;
    }
    if (has >= 0 && has < MAXP) fetch = has;
    if (riders(g, p) && (has == p ? !done : x < 64 || x > 110)) { // throw it on the scale: with it on your head nobody can get past you
        if (x < 70 ? abs(x - 46) < 4 : x > 108 && x < 122 && feet(g, p) == 164 && !on_plat(g, p, l)) return toss(g, m, p, x < 70 ? 1 : -1);
        return to(g, m, p, x < 70 ? 46 : on_plat(g, p, l) ? 108 : carrier(g, p) >= 0 ? 130 : 116);
    }
    if (!done && has >= 0 && has < MAXP && has != p && g->idle[has] > 150 && run != has && p == runner(g, 1 << has | settled)) return grab(g, m, p, has); // it fell on someone who sleeps: lift both
    if (!done && fetch == p) return grab(g, m, p, BOX);
    if (p == run) return to(g, m, p, done || x > 170 ? 138 : x > 120 ? 160 : 118);
    if (x > 66 && x < 108 && abs(feet(g, p) - 164) < 2) { // on the scale: make room for the others
        bool crowd = false;
        if (riders(g, p) && run != p && feet(g, run) > 130 && mid(g, run) < x && mid(g, run) > x - 24) return toss(g, m, p, -1); // they can't get over two
        for (int q = 0; q < MAXP; q++) crowd |= q != p && g->b[q].on && overlap(g->b[q].x, PW, 108, 10) > 0 && g->b[q].y > 140;
        return crowd && x > 76 && !blocked(g, p, -1, 0) ? BTN_LEFT : 0;
    }
    return to(g, m, p, 92 - rank_of(g, p, run) * 12);
}
static int cpu_colors(const Vault *g, const Match *m, int p) {
    const Body *b = &g->b[p];
    int k = 0, n = g->n, x = mid(g, p), at = feet(g, p), c = carrier(g, p), steps, next = -1;
    while (k < 3 && owner(g, k) != p) k++;
    const Plat *f = &g->plat[k];
    int mine = f->x + 10, last = k == n - 1 || (n > 3 && k == 2);
    if (at == f->y && on_plat(g, p, f)) return last ? to(g, m, p, g->b[KEY].x + 4) | tap(m, p, BTN_A) : abs(x - mine) <= 6 ? 0 : to(g, m, p, mine);
    if (!k) return to(g, m, p, mine) | (b->coyote && at > f->y + 2 && abs(x - mine) < 30 ? tap(m, p, BTN_A) : 0);
    steps = k > 2 ? 2 : k; // the heads before mine
    if (!b->coyote) { // in the air: to my block, or the highest head I can still land on
        if (at <= f->y + 2 && x > f->x - 24) return abs(x - mine) > 2 ? x < mine ? BTN_RIGHT : BTN_LEFT : 0;
        for (int i = 0; i < steps; i++) { const Body *q = &g->b[owner(g, i)]; if (at <= q->y + 4 && abs(q->x - b->x) < 24) next = q->x + 5; }
        if (next < 0 && x < 66) return BTN_RIGHT;
        return next < 0 || abs(next - x) <= 2 ? 0 : next > x ? BTN_RIGHT : BTN_LEFT;
    }
    bool ready = true;
    for (int i = 0; i < steps; i++) { int q = owner(g, i); ready &= g->b[q].on && on_plat(g, q, &g->plat[i]); if (c == q) next = i; }
    int q = owner(g, 0);
    if (n == 2 && !ready && c == q && x > 86 && x < 144) return (x < 112 ? BTN_RIGHT : x > 118 ? BTN_LEFT : 0) | tap(m, p, BTN_A); // their head is high enough for the key, also from the floor
    if (n == 2 && !ready && c < 0 && mid(g, q) > 88 && mid(g, q) < 140 && feet(g, q) == 164 && g->idle[q] > 90) return hop_on(g, m, p, q);
    if (n == 2 && !ready && g->t > 1200) return riders(g, p) || abs(x - 112) < 8 ? 0 : to(g, m, p, 112);  // or they can use mine
    if (riders(g, p) && ready) return tap(m, p, BTN_B);
    if (ready && next < 0 && at == 164 && x > 88 && x < 126 && blocked(g, p, -1, 0)) return BTN_DOWN; // caught below the others: start again
    if (!ready && next < 0) return at == 164 && x < 66 ? 0 : to(g, m, p, 50 - k * 12);
    if (next < 0 && (x > 79 || (at < 164 && x > 66))) return at == 164 && x > 79 ? BTN_LEFT | (blocked(g, p, -1, 0) ? tap(m, p, BTN_A) : 0) : BTN_LEFT;
    if (next < 0 && x < 64) return to(g, m, p, 76);
    next = next + 1 < steps ? g->b[owner(g, next + 1)].x + 5 : mine;
    if (!ready && next == mine && k > 1) return 0;
    return (next > x ? BTN_RIGHT : BTN_LEFT) | tap(m, p, BTN_A);
}
static int over_pit(const Vault *g, const Match *m, int p, int x) { // with the raft
    const Plat *s = &g->plat[1];
    int at = mid(g, p), right = x > 108;
    if (feet(g, p) <= 80) return to(g, m, p, x);
    if (on_plat(g, p, s)) {
        if (x > 66 && x < 150) return to(g, m, p, clampi(x, s->x + 5, s->x + 35));
        return (right ? s->x >= 104 : s->x <= 72) ? to(g, m, p, x) : abs(at - s->x - 20) < 9 ? 0 : to(g, m, p, s->x + 20); 
    }
    if (!g->b[p].coyote) return (right ? at > 128 || at < 60 : at < 88 || at > 156) ? to(g, m, p, x) : to(g, m, p, s->x + 20);
    if (right ? at >= 146 : at <= 70 && x < 66) return to(g, m, p, x);
    if (at > 108) return s->x >= 102 ? to(g, m, p, s->x + 20) : to(g, m, p, 162);
    return s->x <= 74 ? to(g, m, p, s->x + 20) : to(g, m, p, 48);
}
static int cpu_final(const Vault *g, const Match *m, int p) {
    const Plat *l = &g->plat[0];
    int settled = 0, run, x = mid(g, p);
    if (g->open || g->holder == p) {
        if (feet(g, p) <= 80) return to(g, m, p, 24);
        if (!g->open && g->n > 1 && x > 180) for (int q = 0; q < MAXP; q++) // a friend waits on the lift: throw the key to them, and go to the scale
            if (q != p && g->team >> q & 1 && g->b[q].on && on_plat(g, q, l) && g->idle[q] > 60 && g->weight < scale_need(g)) return g->b[p].face < 0 ? BTN_RIGHT : tap(m, p, BTN_B);
        if (!g->open && x > 150 && x < 200 && blocked(g, p, 1, 0)) for (int q = 0; q < MAXP; q++) // can't get past two people: throw it over
            if (q != p && g->b[q].on && riders(g, q) && abs(mid(g, q) - x - 11) < 5) return toss(g, m, p, 1);
        return over_pit(g, m, p, 216);
    }
    for (int q = 0; q < MAXP; q++) if (g->team >> q & 1 && g->b[q].on && mid(g, q) > 150 && g->idle[q] > 60) settled |= 1 << q;
    run = runner(g, settled);
    if (g->holder < 0 && g->t > 30 * 60) for (int q = run; q < MAXP; q++) if (g->team >> q & 1) run = q; // it takes long: a CPU tries it too
    if (g->holder < 0 && !g->key_home) { if (g->b[KEY].y < 160 && abs(x - g->b[KEY].x) < 40 && x > 150) return to(g, m, p, g->b[KEY].x + 4); }
    else if (g->holder < 0 && p == run) return over_pit(g, m, p, 108) | (g->b[p].coyote && on_plat(g, p, &g->plat[1]) && abs(x - 108) < 12 ? tap(m, p, BTN_A) : 0);
    if (x > 158 && x < 198) { // on the scale: make room
        bool crowd = false;
        for (int q = 0; q < MAXP; q++) crowd |= q != p && g->b[q].on && overlap(g->b[q].x, PW, 144, 12) > 0 && g->b[q].y > 130;
        return crowd && x < 186 && !blocked(g, p, 1, 0) ? BTN_RIGHT : 0;
    }
    return over_pit(g, m, p, 164 + rank_of(g, p, g->holder >= 0 ? g->holder : run) * 12);
}
static int cpu(const void *state, const Match *m, int p) {
    const Vault *g = state;
    const Body *b = &g->b[p];
    int door = rooms[g->room].dx + 12, c;
    if (!b->on || g->closing || g->t < 50 + luck(m, p, 1 << 20, 50)) return 0;
    if (g->idle[p] > 1000 + p * 20) return b->face > 0 ? BTN_RIGHT : BTN_LEFT; // still awake
    c = (g->t - 40 * 60) % 1500;
    if (g->down[p] || (g->t >= 40 * 60 && c / 180 == rank_of(g, p, -1) && c % 180 < 30 && g->holder != p && !g->gate[1] && !((g->room == SCALE || g->room == FINAL) && g->plat[0].y < 150))) return BTN_DOWN; // it takes long: start again, one after the other
    if (b->coyote && !luck(m, p, 24, 14)) return 0;                             // looks around
    c = carrier(g, p);
    if (c >= 0 && c < MAXP && g->room != PUSH && m->held[c] & (BTN_LEFT | BTN_RIGHT)) return 0;    // someone carries me: enjoy the ride
    if (g->room == FINAL) return cpu_final(g, m, p);
    if (g->holder == p && g->room == SCALE && !g->open && feet(g, p) == 164 && mid(g, p) > 130 && feet(g, BOX) == 148 && g->b[BOX].x > 160 && g->b[BOX].x < 180 && carrier(g, BOX) < 0) // the present is in the way:
        return mid(g, p) > 153 ? to(g, m, p, 150) : toss(g, m, p, 1);                                                                          // throw the key over it, to the door
    if (g->room == PUSH && mid(g, p) > 144) { // past the wall, but not up yet
        int hx = g->b[HEAVY].x;
        if (feet(g, p) == 164 && b->x >= hx + 24) return hx < 150 ? BTN_DOWN : b->coyote && !(m->held[p] & BTN_A) ? BTN_A : 0; // back on the box, or start again
        if (feet(g, p) == 144 && b->coyote && hx < 167) return BTN_RIGHT | (b->x > hx + 12 && !(m->held[p] & BTN_A) ? BTN_A : 0);
        if (!b->coyote && b->x >= hx + 14 && b->x < 192 && hx < 167) return b->vx > 0 || feet(g, p) <= 124 ? BTN_RIGHT : BTN_LEFT;
    }
    if ((g->open || g->holder == p) && g->room == BUTTONS && b->y >= 84 && feet(g, p) <= 130) return BTN_LEFT; // on a step above the door: down first
    if (g->open && g->room == SCALE && !riders(g, p) && feet(g, p) == 164 && feet(g, BOX) == 148 && g->b[BOX].x - b->x - PW < 4 && mid(g, p) > 160) return b->face < 0 ? BTN_RIGHT : tap(m, p, BTN_B); // the present is in the way: lift it
    if (g->open || g->holder == p) return to(g, m, p, door);
    if (g->holder < 0 && !g->key_home && g->key_wait > 40 && g->room != BUTTONS) { // a key on the floor: the nearest one gets it
        int best = p;
        for (int q = 0; q < MAXP; q++) if (g->team >> q & 1 && g->b[q].on && g->idle[q] < 200 && abs(mid(g, q) - g->b[KEY].x) < abs(mid(g, best) - g->b[KEY].x)) best = q;
        if (best == p) return to(g, m, p, g->b[KEY].x + 4);
    }
    if (g->holder >= 0 && g->room == SCALE) return mid(g, g->holder) < 124 ? 0 : to(g, m, p, door - 90 - rank_of(g, p, g->holder) * 14); // the present may lie at the door
    if (g->holder >= 0 && g->room != BUTTONS) return rank_of(g, p, g->holder) > 1 ? to(g, m, p, door - 90) : to(g, m, p, door + 8 - rank_of(g, p, g->holder) * 10); // past the door, not in front of it
    return g->room == STACK ? cpu_stack(g, m, p) : g->room == BUTTONS ? cpu_buttons(g, m, p) : g->room == PUSH ? cpu_push(g, m, p) : g->room == SCALE ? cpu_scale(g, m, p) : cpu_colors(g, m, p);
}

const GameDef game_vault = { "Gift Vault", "Everyone through the door!", { "A: Jump, also onto heads", "B: Lift or throw a friend or key", "Hold Down: Start again if stuck" },
                             4, 1, SONG_VAULT, GAME(Vault), start, step, draw, TEAMS_NO, icon, demo, .cpu = cpu };
