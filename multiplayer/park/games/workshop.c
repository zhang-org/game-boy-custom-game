// Toy Workshop (together, 2 to 4 people): make the toys on the cards before their time runs out. 2 minutes and 30 seconds.
// Wood goes to the saw, cloth to the sewing machine. Put the parts on a hammer table, wrap the toy and bring it to the sleigh.
// A: take, put down, give or throw. B (hold): work; two people on one machine are twice as fast.
// A toy is 2 points (a race car 3), and 1 more if its card is still green. Halfway the belt on the floor turns around.
// Endless: no clock and no stars. After a calm first minute the cards come faster and wait less all the time; every toy counts, and the third late card is the end.
#include "../park.h"

enum { NONE, LOG, CLOTH, WHEELS, PAINT, PLANK, PATCH, TRAIN, TEDDY, BOAT, CAR, GIFT }; // a wrapped toy is toy + 4: GIFT is a train
enum { SAW, SEW, BENCH, BENCH2, WRAP, STATIONS };
enum { DOWN, UP, LEFT, RIGHT };
enum { ROWS = 9, COLS = 15, TOP = 36, LOOSE = 20, POPS = 6, END = 150 * 60, TURN = 75 * 60, SPEED = 410, LIVES = 3 };
enum { SAY_NONE, SAY_FULL, SAY_WRONG, SAY_WRAP, SAY_ORDER, SAY_THANKS, SAY_TRADE };
enum { POP_LATE = 1, POP_TOY = 5, POP_PUFF = 10 }; // 2, 3, 4: points. POP_TOY: one more, in the endless version
static const char *const says[] = { "", "It's full!", "Not here!", "Wrap it!", "No order!", "Got it!", "Swap!" };

// + counter, | the counter in the middle, = belt, S saw, N sewing machine, A B hammer tables, G wrapping, F fire, D sleigh,
// W wood, C cloth, H wheels, P paint. The third square of a machine has its B light, so nothing can lie there
static const char room[ROWS][COLS + 1] = {
    "#W+SSS+#H+AAAP#",
    "+      |      +",
    "+      |      +",
    "F      |      D",
    "F   =======   D",
    "F      |      D",
    "+      |      +",
    "+      |      +",
    "#C+NNN+#+BBBGGG",
};
static const uint8_t station_row[STATIONS] = { 0, 8, 0, 8, 8 }, station_col[STATIONS] = { 3, 3, 10, 9, 12 };
static const int8_t dir_x[4] = { 0, 0, -1, 1 }, dir_y[4] = { 1, -1, 0, 0 };
static const uint8_t work_time[STATIONS] = { 90, 80, 70, 70, 75 };
static const int8_t recipe[4][4] = { { 1, 0, 1, 0 }, { 0, 2, 0, 0 }, { 1, 1, 0, 0 }, { 1, 0, 1, 1 } }; // planks, patches, wheels, paint
static const int32_t new_at[4] = { 0, 5 * 60, 40 * 60, 75 * 60 };    // when each toy is ordered for the first time: the second card is a teddy
static const uint8_t three_stars[5] = { 16, 16, 28, 40, 49 };        // points, by people (see star_at for one and two stars)
static const int16_t order_every[5] = { 1000, 1000, 620, 460, 370 };
static const int16_t endless_every[5] = { 1560, 1560, 1000, 760, 620 }; // at the start: see pace()
static const uint8_t endless_wait[5] = { 85, 85, 75, 70, 70 };

typedef struct { int32_t x, y, vx, vy, what, t, from; } Thing;        // t: frames it still flies
typedef struct { int32_t toy, left, total, age, is_new; } Order;
typedef struct { int32_t x, y, kind, t; } Pop;
typedef struct { int32_t x, y, face, hold, walk, say, say_t, work, lift; } Man;
typedef struct {
    Man man[MAXP];
    uint8_t slot[ROWS][COLS];
    uint8_t part[STATIONS][3];
    int32_t parts[STATIONS], done[STATIONS], busy[STATIONS];          // done: frames of work
    Thing loose[LOOSE];
    Order order[4];
    Pop pop[POPS];
    int32_t orders, next_order, toys_known, last_toy, points, sent, need, next_pop, next_loose, cheer,
        three;                                                        // points for three stars. If people leave it goes down for the time that is left
    int32_t late, crew;                                               // endless: cards that were too late, and how many people there were
} Shop;

// ---- the room
static char cell(int r, int c) { return r < 0 || c < 0 || r >= ROWS || c >= COLS ? '#' : room[r][c]; }
static int row_of(int y) { return y < TOP ? -1 : (y - TOP) / 16; }
static int col_of(int x) { return x < 0 ? -1 : x / 16; }
static int solid(int x, int y) { char k = cell(row_of(y), col_of(x)); return k != ' ' && k != '='; }
static int station(char k) { return k == 'S' ? SAW : k == 'N' ? SEW : k == 'A' ? BENCH : k == 'B' ? BENCH2 : k == 'G' ? WRAP : -1; }
static int crate(char k) { return k == 'W' ? LOG : k == 'C' ? CLOTH : k == 'H' ? WHEELS : k == 'P' ? PAINT : NONE; }
static int is_toy(int what) { return what >= TRAIN && what <= CAR; }
static int free_at(int x, int y) { // a person's feet are 10 wide and 11 tall
    x >>= 8; y >>= 8;
    return !solid(x - 5, y - 4) && !solid(x + 4, y - 4) && !solid(x - 5, y + 6) && !solid(x + 4, y + 6);
}
static int belt(const Match *m) { return (m->endless ? m->tick / TURN & 1 : m->tick >= TURN) ? -1 : 1; }
static int turned(const Match *m) { return m->endless && m->tick >= TURN ? m->tick % TURN : m->tick - TURN; } // frames since the belt turned around

// ---- what fits where
static void add_parts(int n[4], int what) {
    if (what >= PLANK && what <= PATCH) n[what - PLANK]++;
    else if (what == WHEELS || what == PAINT) n[what == WHEELS ? 2 : 3]++;
    else if (is_toy(what)) for (int i = 0; i < 4; i++) n[i] += recipe[what - TRAIN][i];
    else n[0] = 9; // never fits
}
// Is this bench, with one more thing, on the way to a toy? whole: gives the toy that is complete now, or 0
static int bench_fits(const Shop *g, int s, int more, int whole) {
    int n[4] = { 0 };
    for (int i = 0; i < g->parts[s]; i++) add_parts(n, g->part[s][i]);
    if (more) add_parts(n, more);
    for (int t = 0; t < 4; t++) {
        int ok = 1;
        for (int i = 0; i < 4; i++) if (whole ? n[i] != recipe[t][i] : n[i] > recipe[t][i]) ok = 0;
        if (ok) return TRAIN + t;
    }
    return 0;
}
static int makes(const Shop *g, int s) { // what working here gives now, or 0
    int w = g->part[s][0];
    if (!g->parts[s]) return 0;
    if (s == SAW) return w == LOG ? PLANK : 0;
    if (s == SEW) return w == CLOTH ? PATCH : 0;
    if (s == WRAP) return is_toy(w) ? w + 4 : 0;
    return g->parts[s] > 1 ? bench_fits(g, s, 0, 1) : 0;
}
static int order_for(const Shop *g, int toy) { // the most urgent card with this toy, or -1
    int best = -1;
    for (int i = 0; i < g->orders; i++) if (g->order[i].toy == toy && (best < 0 || g->order[i].left < g->order[best].left)) best = i;
    return best;
}
static int accepts(const Shop *g, int r, int c, int what) {
    char k = cell(r, c);
    int s = station(k);
    if (k == '+' || k == '|') return !g->slot[r][c];
    if (k == 'F') return 1;
    if (k == 'D') return what >= GIFT && order_for(g, what - 4) >= 0;
    if (crate(k)) return what == crate(k); // put it back
    if (s == BENCH || s == BENCH2) return g->parts[s] < 3 && bench_fits(g, s, what, 0);
    return s >= 0 && !g->parts[s] && (s == SAW ? what == LOG : s == SEW ? what == CLOTH : is_toy(what));
}
// A patch takes the place of lone wheels or paint, and any part that of a finished toy: you get that in your hands.
// So two tables with only wheels can't stop the teddies. Not the other way around, or people would undo each other's work
static int trades(const Shop *g, int s, int what) {
    if ((s != BENCH && s != BENCH2) || g->parts[s] != 1 || bench_fits(g, s, what, 0)) return 0;
    int there = g->part[s][0];
    return is_toy(there) ? what == PLANK || what == PATCH || what == WHEELS || what == PAINT : what == PATCH && (there == WHEELS || there == PAINT);
}
static int has_something(const Shop *g, int r, int c) {
    char k = cell(r, c);
    int s = station(k);
    return k == '+' || k == '|' ? g->slot[r][c] : s >= 0 ? g->parts[s] : crate(k);
}
// The counter in front of you. It also looks a little to both sides for one where the button does something.
enum { TO_USE, TO_WORK };
static int front(const Shop *g, const Man *a, int why, int *r, int *c) {
    int x = (a->x >> 8) + dir_x[a->face] * 13, y = (a->y >> 8) + (a->face == UP ? -11 : a->face == DOWN ? 14 : 2);
    for (int i = 0; i < 3; i++) {
        int off = i == 0 ? 0 : i == 1 ? -8 : 8;
        *r = row_of(y + dir_x[a->face] * off); *c = col_of(x + dir_y[a->face] * off);
        int s = station(cell(*r, *c));
        if (i && cell(*r, *c) == 'F') continue; // the fire only burns what you hold right in front of it
        if (why == TO_WORK ? s >= 0 && makes(g, s) : a->hold ? accepts(g, *r, *c, a->hold) : has_something(g, *r, *c)) return 1;
    }
    *r = row_of(y); *c = col_of(x);
    return 0;
}
static int near_loose(const Shop *g, const Man *a) {
    int best = 14 * 14, found = -1;
    for (int i = 0; i < LOOSE; i++) {
        const Thing *l = &g->loose[i];
        int dx = (l->x - a->x) / ONE - dir_x[a->face] * 6, dy = (l->y - a->y) / ONE - 3 - dir_y[a->face] * 6;
        if (l->what && !l->t && dx * dx + dy * dy < best) { best = dx * dx + dy * dy; found = i; }
    }
    return found;
}

// ---- doing things
static void pop(Shop *g, int x, int y, int kind) { g->pop[g->next_pop] = (Pop){ x, y, kind, 50 }; g->next_pop = (g->next_pop + 1) % POPS; }
static void say(Man *a, int what) { a->say = what; a->say_t = 50; }

static void add_loose(Shop *g, Thing t) {
    int i = 0;
    while (i < LOOSE && g->loose[i].what) i++;
    if (i == LOOSE) { // too much mess: an old one disappears
        i = g->next_loose; g->next_loose = (i + 1) % LOOSE;
        pop(g, g->loose[i].x >> 8, g->loose[i].y >> 8, POP_PUFF);
    }
    g->loose[i] = t;
}
static void put(Shop *g, Match *m, int r, int c, int what, int p) {
    char k = cell(r, c);
    int s = station(k), x = c * 16 + 8, y = TOP + r * 16 + 8;
    if (k == '+' || k == '|') g->slot[r][c] = what;
    else if (k == 'F') { pop(g, x + 6, y, POP_PUFF); sfx(m, SFX_CRUMBLE, p); return; }
    else if (k == 'D') {
        int i = order_for(g, what - 4), won = (what == CAR + 4 ? 3 : 2) + (g->order[i].left * 2 > g->order[i].total);
        g->points += won; g->sent++; g->cheer = 45;
        for (g->orders--; i < g->orders; i++) g->order[i] = g->order[i + 1];
        if (g->orders < (m->endless && count_here(m) < 2 ? 1 : 2) && g->next_order > 90) g->next_order = 90;
        pop(g, 212, y - 8, m->endless ? POP_TOY : won);
        sfx(m, SFX_ORDER_OK, EVERYONE);
        return;
    } else if (s >= 0) { g->part[s][g->parts[s]++] = what; g->done[s] = 0; }
    sfx(m, SFX_LAND, p);
}
static int take(Shop *g, int r, int c) {
    char k = cell(r, c);
    int s = station(k), what = crate(k);
    if (k == '+' || k == '|') { what = g->slot[r][c]; g->slot[r][c] = 0; }
    else if (s >= 0 && g->parts[s] > 0) { what = g->part[s][--g->parts[s]]; g->part[s][g->parts[s]] = 0; g->done[s] = 0; }
    return what;
}
// Somebody right in front of you (or across the middle counter) with empty hands who looks at you
static int partner(const Shop *g, const Match *m, int p, int across) {
    static const uint8_t opposite[4] = { UP, DOWN, RIGHT, LEFT };
    const Man *a = &g->man[p];
    int reach = across ? 28 : 15, best = 13 * 13, found = -1;
    for (int q = 0; q < MAXP; q++) {
        const Man *b = &g->man[q];
        if (q == p || !m->here[q] || b->hold || m->held[q] & BTN_B || b->face != opposite[a->face]) continue;
        int dx = (b->x - a->x) / ONE - dir_x[a->face] * reach, dy = (b->y - a->y) / ONE - dir_y[a->face] * reach;
        if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; found = q; }
    }
    return found;
}
static void press_a(Shop *g, Match *m, int p) {
    Man *a = &g->man[p];
    int r, c, ok = front(g, a, TO_USE, &r, &c);
    char k = cell(r, c);
    a->lift = 8;
    if (!a->hold) {
        int i = near_loose(g, a);
        if (i >= 0) { a->hold = g->loose[i].what; g->loose[i].what = 0; }
        else if (ok) a->hold = take(g, r, c);
        if (a->hold) sfx(m, SFX_SELECT, p);
        return;
    }
    int open = k == ' ' || k == '=', q = open || k == '|' ? partner(g, m, p, k == '|') : -1;
    if (q >= 0) {
        g->man[q].hold = a->hold; g->man[q].lift = 8; say(&g->man[q], SAY_THANKS);
        a->hold = 0;
        sfx(m, SFX_CATCH, p); sfx(m, SFX_CATCH, q);
    } else if (ok) { put(g, m, r, c, a->hold, p); a->hold = 0; }
    else if (trades(g, station(k), a->hold)) { int got = take(g, r, c); put(g, m, r, c, a->hold, p); a->hold = got; say(a, SAY_TRADE); }
    else if (open || k == '|') { // throw it
        add_loose(g, (Thing){ a->x, a->y, dir_x[a->face] * 560, dir_y[a->face] * 560, a->hold, 20, p });
        a->hold = 0;
        sfx(m, SFX_WHOOSH, p);
    } else {
        int s = station(k);
        say(a, k == 'D' ? a->hold >= GIFT ? SAY_ORDER : is_toy(a->hold) ? SAY_WRAP : SAY_WRONG : (s >= 0 && g->parts[s]) || k == '+' ? SAY_FULL : SAY_WRONG);
        sfx(m, SFX_BUMP, p);
    }
}
static void fly(Shop *g, Match *m, Thing *l) {
    for (int q = 0; q < MAXP; q++) {
        Man *b = &g->man[q];
        if (q == l->from || !m->here[q] || b->hold || abs(b->x - l->x) > 11 * ONE || abs(b->y - l->y) > 11 * ONE) continue;
        b->hold = l->what; b->lift = 8; l->what = 0;
        say(b, SAY_THANKS);
        sfx(m, SFX_CATCH, q);
        return;
    }
    int r = row_of((l->y + l->vy) >> 8), c = col_of((l->x + l->vx) >> 8);
    char k = cell(r, c);
    l->t--;
    if (k != ' ' && k != '=' && k != '|') { // hits a counter: lands on it, or in front of it. Only A right at the fire burns things
        if (k != 'F' && accepts(g, r, c, l->what)) { put(g, m, r, c, l->what, l->from); l->what = 0; return; }
        l->t = 0;
    } else { l->x += l->vx; l->y += l->vy; }
    r = row_of(l->y >> 8); c = col_of(l->x >> 8);
    if (l->t || cell(r, c) != '|') return;
    if (!g->slot[r][c]) { g->slot[r][c] = l->what; l->what = 0; }
    else if (l->vx) l->t = 1;             // no room here: a bit further
    else l->x = (6 * 16 + 8) * ONE;
}

static void walk(Shop *g, Match *m, int p) {
    Man *a = &g->man[p];
    int h = m->held[p], dx = !!(h & BTN_RIGHT) - !!(h & BTN_LEFT), dy = !!(h & BTN_DOWN) - !!(h & BTN_UP);
    if (dx || dy) {
        // diagonal: keep looking the way you already did, if that is one of the two
        if (!(dir_x[a->face] ? dir_x[a->face] == dx : dir_y[a->face] == dy)) a->face = dx ? dx > 0 ? RIGHT : LEFT : dy > 0 ? DOWN : UP;
        a->walk++;
    } else a->walk = 0;
    int v = dx && dy ? SPEED * 181 / 256 : SPEED;
    for (int n = 0; n < 2; n++) { // two small steps, so you stop right at the counter
        int x = a->x + dx * v / 2, y = a->y + dy * v / 2;
        if (dx) {
            if (free_at(x, a->y)) a->x = x;
            else if (!dy) for (int i = 1; i <= 6; i++) { // slide around corners
                if (free_at(x, a->y - i * ONE)) { a->y -= ONE; break; }
                if (free_at(x, a->y + i * ONE)) { a->y += ONE; break; }
            }
        }
        if (dy) {
            if (free_at(a->x, y)) a->y = y;
            else if (!dx) for (int i = 1; i <= 6; i++) {
                if (free_at(a->x - i * ONE, y)) { a->x -= ONE; break; }
                if (free_at(a->x + i * ONE, y)) { a->x += ONE; break; }
            }
        }
    }
    int push = belt(m) * 120;
    if (cell(row_of((a->y >> 8) + 3), col_of(a->x >> 8)) == '=' && free_at(a->x + push, a->y)) a->x += push;
}

// Endless: every time gets shorter, but not in the first minute (CALM). Then half of it after SLOWER frames, a third after twice that
enum { CALM = 60 * 60, SLOWER = 200 * 60 };
static int pace(const Match *m, int time) { return m->tick < CALM ? time : time * SLOWER / (SLOWER + m->tick - CALM); }
static int every(const Match *m) { int n = clampi(count_here(m), 1, 4); return m->endless ? pace(m, endless_every[n]) : order_every[n]; }
static void new_order(Shop *g, Match *m) {
    int toy = -1, n = g->toys_known;
    if (n < 4 && m->tick >= new_at[n]) { toy = n; g->toys_known++; }
    Order *o = &g->order[g->orders++];
    o->is_new = toy >= 0;
    if (toy < 0) toy = rnd(m, n);
    if (!o->is_new && toy == g->last_toy) toy = rnd(m, n); // less often the same
    g->last_toy = toy;
    o->toy = TRAIN + toy;
    o->left = o->total = (toy == 3 ? 65 : m->tick < 20 * 60 ? 70 : 55) * 60; // more time while everyone learns
    if (m->endless) o->left = o->total = pace(m, (endless_wait[clampi(count_here(m), 1, 4)] + (toy == 3 ? 10 : 0)) * 60);
    o->age = 0;
    g->next_order = every(m);
    sfx(m, o->is_new ? SFX_GLINT : SFX_DOORMAT, EVERYONE);
}
static void more_time(Order *o, int left) { if (o->left < left) o->left = left; if (o->total < o->left) o->total = o->left; }
static int star_at(int goal3, int star) { return star == 3 ? goal3 : star == 2 ? (goal3 * 55 + 99) / 100 : (goal3 * 18 + 99) / 100; }

static void start(void *state, Match *m) {
    Shop *g = state;
    static const uint8_t col[4] = { 3, 11, 3, 11 }, row[4] = { 2, 2, 6, 6 };
    int n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        g->man[p].x = (col[n & 3] * 16 + 8) * ONE;
        g->man[p].y = (TOP + row[n & 3] * 16 + 8) * ONE;
        n++;
    }
    g->three = three_stars[clampi(n, 1, 4)]; g->crew = n;
    new_order(g, m);
    g->next_order = 7 * 60;
}

static void step(void *state, Match *m) {
    Shop *g = state;
    int workers[STATIONS] = { 0 }, r, c;
    for (int p = 0; p < MAXP; p++) {
        Man *a = &g->man[p];
        a->work = 0;
        if (!m->here[p]) {
            if (a->hold) { add_loose(g, (Thing){ a->x, a->y + 3 * ONE, 0, 0, a->hold, 0, p }); a->hold = 0; }
            continue;
        }
        if (a->say_t) a->say_t--;
        if (a->lift) a->lift--;
        walk(g, m, p);
        if (m->pressed[p] & BTN_A) press_a(g, m, p);
        if (m->held[p] & BTN_B && front(g, a, TO_WORK, &r, &c)) { a->work = 1 + station(cell(r, c)); workers[a->work - 1]++; }
    }
    for (int s = 0; s < STATIONS; s++) {
        static const uint8_t noise[STATIONS] = { SFX_SAW, SFX_SEW, SFX_HAMMER, SFX_HAMMER, SFX_SNOW_ROLL }, every[STATIONS] = { 30, 30, 24, 24, 26 };
        g->busy[s] = workers[s];
        if (!workers[s]) continue;
        int was = g->done[s], ready = (g->done[s] += workers[s]) >= work_time[s];
        for (int p = 0; p < MAXP; p++) if (g->man[p].work == s + 1 && (ready || !was || was / every[s] != g->done[s] / every[s])) sfx(m, !ready ? noise[s] : s == SAW || s == SEW ? SFX_POINT : SFX_TOY_DONE, p);
        if (!ready) continue;
        g->part[s][0] = makes(g, s); g->part[s][1] = g->part[s][2] = 0;
        g->parts[s] = 1; g->done[s] = 0;
        pop(g, station_col[s] * 16 + 16, TOP + station_row[s] * 16 + 8, POP_PUFF);
    }
    for (int i = 0; i < LOOSE; i++) {
        Thing *l = &g->loose[i];
        if (!l->what) continue;
        if (l->t) fly(g, m, l);
        else if (cell(row_of(l->y >> 8), col_of(l->x >> 8)) == '=') l->x += belt(m) * 160;
    }
    for (int i = 0; i < POPS; i++) if (g->pop[i].t) g->pop[i].t--;
    if (g->cheer) g->cheer--;
    // the cards
    for (int i = 0; i < g->orders; i++) { g->order[i].age++; g->order[i].left--; }
    for (int i = 0; i < g->orders; i++) if (g->order[i].left <= 0) {
        for (int k = i; k < g->orders - 1; k++) g->order[k] = g->order[k + 1];
        g->orders--;
        pop(g, 24 + i * 44, 62, POP_LATE); // on the floor under the cards, not on the card that slides into its place
        sfx(m, SFX_ORDER_FAIL, EVERYONE);
        g->late++;
        if (m->endless) for (int k = 0; k < g->orders; k++) more_time(&g->order[k], 10 * 60); // never three at once
        break;
    }
    if (g->next_order) g->next_order--;
    if (!g->next_order && g->orders < ((m->endless ? count_here(m) : m->players) > 2 ? 4 : 3) && (m->endless || m->tick < END - 15 * 60)) new_order(g, m);
    // the end, and the stars
    if (!turned(m)) sfx(m, SFX_RUMBLE, EVERYONE);
    if (m->endless) {
        int n = count_here(m);
        if (n < g->crew) for (int i = 0; i < g->orders; i++) more_time(&g->order[i], g->order[i].total); // someone left: the cards start again
        if (n < g->crew && g->next_order) g->next_order = every(m);
        g->crew = n;
        if (g->sent > m->points && g->sent % 10 == 0) sfx(m, SFX_PERFECT, EVERYONE);
        m->points = g->sent;
        if (g->late >= LIVES) m->over = 1;
        return;
    }
    if (m->tick >= END - 600 && m->tick < END && m->tick % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
    int now = three_stars[clampi(count_here(m), 1, 4)], stars = 0;
    g->need += now;
    g->three = (g->need + (END - m->tick - 1) * now + END - 1) / END;
    while (stars < 3 && g->points >= star_at(g->three, stars + 1)) stars++;
    if (stars > m->stars) sfx(m, SFX_PERFECT, EVERYONE);
    m->stars = stars;
    if (m->tick >= END - 1) m->over = 1;
}

// ---- the pictures
#define ART(a, x, y) art(a, sizeof a / sizeof *a, x, y, 0)
static const char *const log_art[] = {
    "..kkkkkkkk..", ".kNNNNNkTTk.", "kNnnNNkTttTk", "kNNNNNkTtntk", "kNNnnNkTttTk", "knnNNNkTTTtk", ".knnnnnkttk.", "..kkkkkkkk..", };
static const char *const cloth_art[] = {
    ".kkkkkkkkkk.", "kPPPPPPPPkwk", "kPwPPwPPkwPw", "kPPPPPPPkwpk", "kPPwPPwPkwPk", "kPPPPPPPPkwk", "kppppppppkk.", ".kkkkkkkk...", };
static const char *const wheels_art[] = {
    "..kkk..kkk..", ".keeekkeeek.", "keEEeekEEeek", "keEYEekEYEek", "keEEeekEEeek", ".keeekkeeek.", "..kkk..kkk..", };
static const char *const paint_art[] = {
    "..kkkkkkk...", ".kBBBBBBBk..", "kCBBBBBBBBk.", "kkkkkkkkkkk.", "kEBBEEEEEek.", "kEEBEEEEEek.", "kEBBBEEEeek.", "kEEBEEEEeek.", ".keeeeeeek..", "..kkkkkkk...", };
static const char *const plank_art[] = {
    "............", ".kkkkkkkkkkk", "kTTTTTTTTTtk", "ktttNNttttNk", "kkkkkkkkkkkk", "kTTTTTTTTTtk", "kttNNtttNtNk", "kkkkkkkkkkk.", };
static const char *const patch_art[] = {
    "kkk......kkk", "kPPkkkkkkPPk", "kPwPwPwPwPPk", ".kPPPPPPPwk.", ".kwPPPPPPPk.", ".kPPPPPPPwk.", ".kwPwPwPwPk.", ".kppppppppk.", "..kkkkkkkk..", };
static const char *const train_art[] = {
    ".kkkk....kkk..", ".kttk....kNk..", "kkkkkkk..kNk..", "ktttttk..kNk..", ".kCCtkkkkkNkk.", ".kCCtttttttttk", ".kttNNtttttYYk", ".kttttttttttNk", "knNNNNNNNNNNnk", "kkkekkkkkekkkk", ".keEek.keEek..",
    "..kek...kek...", };
static const char *const teddy_art[] = {
    ".kkk....kkk.", "kPPPkkkkPPPk", "kPwPPPPPPwPk", ".kPPkPPkPPk.", ".kPPPwwPPPk.", ".kPPwkkwPPk.", "..kPPwwPPk..", ".kPPPkkPPPk.", "kPPkTTTTkPPk", "kPkPTTTTPkPk", ".kPPPTTPPPk.", "kPPPkkkkPPPk", ".kkk....kkk.", };
static const char *const boat_art[] = {
    "......kk......", ".....kPnk.....", "....kPPnPk....", "...kPPPnPPk...", "..kPwPPnPPPk..", ".kPPPPPnPwPPk.", ".kkkkkknkkkkk.", "......knk.....", "kkkkkkknkkkkkk", "kTTTTTTTTTTTTk", ".kttttttttttk.", "..kNNNNNNNNk..", "...kkkkkkkk...", };
static const char *const car_art[] = {
    "....kkkkkk....", "...kCCkCCBk...", "..kCCCkCCCBk..", "kkkBBBkBBBBkkk", "kBBBBBBBBBBBYk", "kBwwwwwwwwwBBk", "kbBBBBBBBBBBbk", "kbkkkbbbbkkkbk", "kkeeekkkkeeekk", ".keEek..keEek.", "..kkk....kkk..", };
static const char *const bow_art[] = { ".YY..YY.", "Y.yYYy.Y", ".YYyyYY.", };
static const char *const hint_art[] = { "..kkkkk..", "..kYYYk..", "..kYYYk..", "kkkYYYkkk", "kYYYYYYYk", ".kYYYYYk.", "..kYYYk..", "...kYk...", "....k....", };
static const char *const hint_up_art[] = { "....k....", "...kYk...", "..kYYYk..", ".kYYYYYk.", "kYYYYYYYk", "kkkYYYkkk", "..kYYYk..", "..kYYYk..", "..kkkkk..", };
static const char *const star_art[] = { "...k...", "..kYk..", "kkkYkkk", "kYYYYYk", ".kYYYk.", "kYYkYYk", "kkk.kkk", };
static const char *const dull_art[] = { "...k...", "..kek..", "kkkekkk", "keeeeek", ".keeek.", "keekeek", "kkk.kkk", };
static const char *const heart_art[] = { "..kkk...kkk..", ".kRRRk.kRRRk.", "kRwwRRkRRRRRk", "kRwRRRRRRRRRk", "kRRRRRRRRRRRk", "kRRRRRRRRRRrk", ".kRRRRRRRRrk.", "..kRRRRRRrk..", "...kRRRRrk...", "....kRRrk....", ".....krk.....", "......k......", };
static const char *const lost_art[] = { "..kkk...kkk..", ".keeek.keeek.", "keeeeekeeeeek", "keeeeeeeeeeek", "keeeeeeeeeeek", "keeeeeeeeeeek", ".keeeeeeeeek.", "..keeeeeeek..", "...keeeeek...", "....keeek....", ".....kek.....", "......k......", };
static const char *const b_art[] = { "kkk.", "k..k", "kkk.", "k..k", "k..k", "kkk.", };
static const char *const blade_art[] = { "..k..kk..k...", ".kwkkwwkkwk..", "..kwwwwwwwwk.", "kkwwwSSSSwwk.", "kwwwSSSSSSwwk", ".kwwSSkkSSwwk", "kwwSSkRRkSSwk", "kwwSSkRRkSSwk", "kkkkkkkkkkkkk", };
static const char *const sewing_art[] = { ".kkkkkkkkkk.", "kwwwwwwwwwRk", "kwSSSSSSSwwk", "kwkkkkkkkwwk", "kwk....kkwSk", "kek....kkwSk", ".e.....kkwSk", "kkkkkkkkkwSk", "kSSSSSSSSSSk", "kkkkkkkkkkkk", };
static const char *const hammer_art[] = { ".kkkkkk.", "kEEEEEEk", "keeeeeek", ".kkNNkk.", "..kNNk..", "..kNNk..", "..kNNk..", "..knnk..", "...kk...", };
static const char *const paper_art[] = { ".kkkkk.", "kRwRwRk", "kwRwRwk", "kRwRwRk", "kwRwRwk", "kRwRwRk", "kwRwRwk", "kRwRwRk", ".kkkkk.", };

static void thing(int what, int x, int y);
static void gift(int what, int x, int y, int up) { // the toy looks out of its box
    static const uint16_t paper[4] = { RGB(48, 168, 72), RGB(232, 48, 48), RGB(120, 48, 168), RGB(248, 144, 32) };
    thing(what - 4, x, y - up);
    rect(x - 7, y - 1, 14, 9, RGB(32, 24, 40)); rect(x - 6, y, 12, 7, paper[what - GIFT]); rect(x - 1, y, 2, 7, RGB(248, 224, 48));
    ART(bow_art, x, y);
}
static void thing(int what, int x, int y) {
    if (what >= GIFT) gift(what, x, y, 5);
    else if (what == LOG) ART(log_art, x, y);
    else if (what == CLOTH) ART(cloth_art, x, y);
    else if (what == WHEELS) ART(wheels_art, x, y);
    else if (what == PAINT) ART(paint_art, x, y);
    else if (what == PLANK) ART(plank_art, x, y);
    else if (what == PATCH) ART(patch_art, x, y);
    else if (what == TRAIN) ART(train_art, x, y);
    else if (what == TEDDY) ART(teddy_art, x, y);
    else if (what == BOAT) ART(boat_art, x, y);
    else if (what == CAR) ART(car_art, x, y);
}

static void draw_counter(int r, int c) {
    int ink = RGB(32, 24, 40);
    int x = c * 16, y = TOP + r * 16, mid = c == 7;
    if (!solid(x, y)) return;
    int below = r < ROWS - 1 && !solid(x, y + 16);
    rect(x, y, 16, 16, mid ? RGB(200, 56, 56) : RGB(64, 136, 112)); // the top
    if (mid) { rect(x + 2, y, 1, 16, RGB(248, 208, 176)); rect(x + 13, y, 1, 16, RGB(248, 208, 176)); }
    if (below) { rect(x, y + 12, 16, 4, mid ? RGB(128, 24, 40) : RGB(32, 80, 72)); rect(x, y + 11, 16, 1, mid ? RGB(248, 208, 176) : RGB(120, 192, 152)); rect(x, y + 15, 16, 1, ink); }
    if (r && !solid(x, y - 1)) { rect(x, y, 16, 1, ink); rect(x, y + 1, 16, 1, mid ? RGB(248, 208, 176) : RGB(120, 192, 152)); }
    if (c && !solid(x - 1, y)) rect(x, y, 1, 16, ink);
    if (c < COLS - 1 && !solid(x + 16, y)) rect(x + 15, y, 1, 16, ink);
    if (crate(room[r][c])) { // an open box
        rect(x, y, 16, 15, ink); rect(x + 1, y + 1, 14, 13, RGB(152, 88, 40)); rect(x + 2, y + 2, 12, 8, RGB(80, 40, 16));
        thing(crate(room[r][c]), x + 8, y + 6);
        rect(x + 1, y + 11, 14, 3, RGB(208, 152, 88));
    }
}
static void draw_floor(const Match *m) {
    int ink = RGB(32, 24, 40);
    for (int y = TOP; y < GH; y += 8) { // planks
        rect(0, y, GW, 8, RGB(216, 168, 112)); rect(0, y + 7, GW, 1, RGB(184, 136, 88));
        for (int x = (y / 8 * 37) % 56; x < GW; x += 56) rect(x, y, 1, 7, RGB(184, 136, 88));
    }
    for (int i = 0; i < 4; i++) { // rugs
        int x = i & 1 ? 176 : 64, y = i & 2 ? 140 : 76;
        disc(x, y, 26, 13, RGB(184, 88, 72)); disc(x, y, 23, 11, RGB(240, 216, 176)); disc(x, y, 20, 9, RGB(200, 104, 88));
        ellipse(x, y, 12, 5, RGB(240, 216, 176));
    }
    rect(64, 100, 112, 16, ink); rect(64, 102, 112, 12, RGB(88, 96, 120)); // the belt
    for (int i = 0; i < 7; i++) {
        int go = m->tick * 160 / ONE % 16, x = 64 + i * 16 + (belt(m) > 0 ? go : 15 - go);
        for (int k = 0; k < 5; k++) { int at = x - belt(m) * k; if (at >= 65 && at < 174) { rect(at, 108 - k, 2, 1, RGB(248, 224, 48)); rect(at, 108 + k, 2, 1, RGB(248, 224, 48)); } }
    }
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) draw_counter(r, c);
    // the fire
    rect(0, 84, 16, 48, ink); rect(0, 85, 15, 46, RGB(168, 72, 56));
    for (int i = 0; i < 6; i++) { rect(0, 92 + i * 8, 15, 1, RGB(112, 40, 40)); rect(i & 1 ? 4 : 10, 85 + i * 8, 1, 7, RGB(112, 40, 40)); }
    rect(2, 92, 14, 32, ink);
    int f = m->tick / 7 % 3;
    disc(9, 111, 5, 9 + f, RGB(232, 48, 48)); disc(9, 113, 4, 6 + (f + 1) % 3, RGB(248, 144, 32)); disc(9, 116, 2, 3 + f, RGB(248, 224, 48));
    rect(3, 120, 12, 3, RGB(152, 88, 40));
}
static void draw_sleigh(const Shop *g, const Match *m) {
    rect(224, 84, 16, 48, RGB(32, 24, 40)); rect(226, 86, 14, 44, RGB(40, 56, 120)); // an open door to the night
    for (int i = 0; i < 7; i++) rect(227 + i * 5 % 12, 86 + (i * 13 + m->tick / 5) % 30, 1, 1, RGB(248, 248, 248));
    rect(226, 122, 14, 8, RGB(224, 232, 248));
    int hop = g->cheer / 6 % 2 * 2;
    for (int i = 0; i < 3 && i < g->sent; i++) sprite(&art_present, i, 235 - i % 2 * 3, 106 - i * 7 - hop, 0);
    rect(227, 106 - hop, 13, 14, RGB(32, 24, 40)); rect(228, 107 - hop, 12, 12, RGB(232, 48, 48)); rect(228, 107 - hop, 12, 2, RGB(248, 224, 48));
    rect(227, 122 - hop, 13, 2, RGB(192, 136, 16)); rect(231, 120 - hop, 2, 2, RGB(192, 136, 16));
}
static void draw_station(const Shop *g, int s, int tick) {
    int x = station_col[s] * 16, y = TOP + station_row[s] * 16, shake = g->busy[s] ? tick / 3 & 1 : 0, ink = RGB(32, 24, 40);
    static const uint16_t top[STATIONS] = { RGB(112, 128, 160), RGB(248, 200, 216), RGB(232, 184, 112), RGB(232, 184, 112), RGB(208, 224, 248) };
    rect(x, y, 32, 16, ink); rect(x + 1, y + 1, 30, 11, top[s]); rect(x + 1, y + 12, 30, 3, RGB(96, 64, 64));
    if (s == SAW) ART(blade_art, x + 9, y + 5 + shake);
    if (s == SEW) ART(sewing_art, x + 8, y + 6 + shake);
    if (s == WRAP) ART(paper_art, x + 5, y + 6);
    if ((s == BENCH || s == BENCH2) && (g->busy[s] || !g->parts[s])) ART(hammer_art, x + (g->parts[s] ? 4 : 16), y + 6 - shake * 4);
    if (s == BENCH || s == BENCH2) for (int i = 0; i < g->parts[s]; i++) thing(g->part[s][i], x + 16 + (i * 2 - g->parts[s] + 1) * (g->parts[s] == 3 ? 5 : 7), y + 6);
    else if (g->parts[s]) thing(g->part[s][0], x + 21, y + 6 + (s == SAW ? shake : 0));
}
static void draw_badge(const Shop *g, int s, int tick) { // the B light of a machine: on when there is work to do, with a ring that fills
    int left = station_col[s] * 16 + 32, top = TOP + station_row[s] * 16, on = makes(g, s), x = left + 8, y = top + 8 - (on && !g->busy[s] ? tick / 16 & 1 : 0);
    rect(left - 1, top, 17, 16, RGB(32, 24, 40)); rect(left, top + 1, 15, 14, RGB(96, 64, 64));
    disc(x, y, on ? 8 : 6, on ? 8 : 6, RGB(32, 24, 40)); disc(x, y, 5, 5, on ? RGB(248, 208, 48) : RGB(168, 152, 152));
    ART(b_art, x + 1, y);
    for (int i = 0; on && i < 24; i++) if (i * work_time[s] < g->done[s] * 24) { int a = i * 256 / 24 - 64; rect(x + (isin(a + 64) * 7 + 128) / 256, y + (isin(a) * 7 + 128) / 256, 2, 2, RGB(96, 232, 112)); }
}
static void draw_orders(const Shop *g, const Match *m) {
    char t[20];
    rect(0, 0, GW, TOP, RGB(32, 40, 80));
    for (int i = 0; i < 20; i++) { // a string of lights
        static const uint16_t bulb[4] = { RGB(232, 48, 48), RGB(248, 224, 48), RGB(48, 168, 72), RGB(96, 224, 240) };
        rect(i * 12, 34, 12, 1, RGB(16, 88, 40));
        rect(i * 12 + 5, 34, 2, 2, (i + m->tick / 30) % 4 ? bulb[i & 3] : RGB(248, 248, 248));
    }
    for (int i = 0; i < 4; i++) {
        int x = 2 + i * 44, y = 0;
        if (i >= g->orders) continue;
        const Order *o = &g->order[i];
        if (o->age < 12) y -= (12 - o->age) * 3;
        int low = o->left < o->total / 4, w = o->left * 38 / o->total, n = 0, parts = o->toy == CAR ? 3 : 2;
        if (low && o->left / 8 & 1) x++;
        rect(x, y, 42, 34, RGB(32, 24, 40));
        rect(x + 1, y + 1, 40, 32, o->is_new && o->age < 240 && o->age / 10 & 1 ? RGB(248, 224, 48) : low ? RGB(248, 184, 168) : RGB(248, 240, 208));
        thing(o->toy, x + (o->is_new && o->age < 240 ? 11 : 21), y + 9);
        if (o->is_new && o->age < 240) text(x + 29, y + 9, "New", RED);
        rect(x + 3, y + 17, 36, 1, RGB(208, 152, 88));
        for (int k = 0; k < 4; k++) for (int j = 0; j < recipe[o->toy - TRAIN][k]; j++, n++)
            thing(k == 0 ? PLANK : k == 1 ? PATCH : k == 2 ? WHEELS : PAINT, x + 21 + (n * 2 - parts + 1) * (parts == 3 ? 13 : 16) / 2, y + 23);
        rect(x + 1, y + 29, 40, 4, RGB(32, 24, 40));
        rect(x + 2, y + 30, w, 3, o->left * 2 > o->total ? RGB(48, 168, 72) : low ? RGB(232, 48, 48) : RGB(248, 144, 32));
        if (!m->endless) rect(x + 21, y + 29, 1, 4, RGB(248, 248, 248)); // past this line: no extra point
    }
    if (m->endless) { // the toys, and how many cards may still be late
        int fresh = 0;
        for (int i = 0; i < POPS; i++) fresh |= g->pop[i].kind == POP_LATE && g->pop[i].t / 6 & 1;
        snprintf(t, sizeof t, g->sent == 1 ? "%d toy" : "%d toys", (int)g->sent);
        text(209, 8, t, g->cheer ? YELLOW : WHITE);
        for (int i = 0; i < LIVES; i++) {
            int on = i < LIVES - g->late || (i == LIVES - g->late && fresh), y = 25 - (on && g->late == LIVES - 1 && m->tick / 12 & 1); // the last one beats
            if (on) ART(heart_art, 193 + i * 16, y); else ART(lost_art, 193 + i * 16, y);
        }
        return;
    }
    int left = (END - m->tick + 59) / 60, three = g->three;
    snprintf(t, sizeof t, "%d:%02d", left / 60, left % 60);
    text(209, 8, t, left <= 10 && m->tick / 15 & 1 ? RED : WHITE);
    rect(181, 25, 56, 7, RGB(16, 16, 40)); rect(182, 26, clampi(g->points * 54 / three, 0, 54), 5, RGB(248, 144, 32));
    for (int s = 1; s <= 3; s++) {
        int x = clampi(182 + star_at(three, s) * 54 / three, 182, 235), y = 20;
        rect(x, 25, 1, 7, RGB(248, 248, 248));
        if (m->stars >= s) ART(star_art, x, y); else ART(dull_art, x, y);
    }
}
static void hint(int r, int c, int wide, int tick) { // "bring it here"
    int x = c * 16 + (wide ? 16 : 8), hop = tick / 8 % 3;
    if (r) ART(hint_art, x, TOP + r * 16 - 7 + hop);
    else ART(hint_up_art, x, TOP + 22 - hop);
}
static void corners(int x, int y, int w, int h, int color) {
    for (int i = 0; i < 4; i++) {
        int cx = i & 1 ? x + w : x, cy = i & 2 ? y + h : y;
        rect(i & 1 ? cx - 5 : cx, i & 2 ? cy - 2 : cy, 5, 2, color);
        rect(i & 1 ? cx - 2 : cx, i & 2 ? cy - 5 : cy, 2, 5, color);
    }
}
static int wanted(const Shop *g, int toy) { return toy && (order_for(g, toy) >= 0 || (toy == TRAIN && order_for(g, CAR) >= 0)); }
static int finishes(const Shop *g, int s, int what) { return what && !is_toy(what) && g->parts[s] && g->parts[s] < 3 && wanted(g, bench_fits(g, s, what, 1)); }
static void first_jobs(const Shop *g, const Match *m, int me) { // where to begin. Everyone gets something else to do
    int rank = 0, n = count_here(m), start = m->tick < 15 * 60 && !g->sent;
    for (int p = 0; p < me; p++) rank += m->here[p];
    if (start && rank < 2) {
        if ((!rank || n < 2) && !g->parts[SAW]) hint(0, 1, 0, m->tick);
        if ((rank || n < 2) && !g->parts[BENCH] && !g->parts[BENCH2]) hint(0, 8, 0, m->tick);
    }
    int cloth = start && rank > 1, paint = 0;
    for (int i = 0; i < g->orders; i++) if (g->order[i].is_new && g->order[i].age < 600) {
        if (g->order[i].toy == TEDDY && rank == (n > 2 ? 2 : 0) && !start) cloth = 1;
        if (g->order[i].toy == CAR && rank == n - 1) paint = 1;
    }
    if (cloth && !g->parts[SEW]) hint(8, 1, 0, m->tick);
    if (paint) hint(0, 13, 0, m->tick);
}
static int lie_y(const Thing *l) { // a thing on the floor is drawn in front of the counter below it, not half behind it
    int y = l->y >> 8;
    return y > 156 ? 156 : y > 110 && cell(row_of(y), col_of(l->x >> 8)) == '=' ? 110 : y;
}
static void draw_help(const Shop *g, const Match *m, int me) {
    const Man *a = &g->man[me];
    int r, c, i = a->hold ? -1 : near_loose(g, a), bright = m->tick / 12 & 1 ? RGB(248, 248, 248) : RGB(248, 224, 48);
    // what your buttons would use now
    if (i >= 0) corners((g->loose[i].x >> 8) - 9, lie_y(&g->loose[i]) - 8, 18, 16, bright);
    else if (front(g, a, TO_USE, &r, &c) || front(g, a, TO_WORK, &r, &c)) {
        int s = station(cell(r, c)), tall = cell(r, c) == 'F' || cell(r, c) == 'D';
        if (s >= 0) corners(station_col[s] * 16, TOP + r * 16, 48, 16, bright);
        else corners(c * 16, tall ? 84 : TOP + r * 16, 16, tall ? 48 : 16, bright);
    }
    // where to go with the thing you hold, or what is ready to pick up
    int h = a->hold;
    if (h >= GIFT) { if (order_for(g, h - 4) >= 0) hint(3, 14, 0, m->tick); return; }
    int swap = h && !accepts(g, 0, 10, h) && !accepts(g, 8, 9, h), more = h == TRAIN && order_for(g, TRAIN) < 0 && order_for(g, CAR) >= 0; // this train becomes a race car
    for (int s = 0; s < STATIONS; s++) {
        int bench = s == BENCH || s == BENCH2;
        if (h ? (is_toy(h) && bench && !more) || (more && s == WRAP) || !(accepts(g, station_row[s], station_col[s], h) || (swap && trades(g, s, h))) : !g->parts[s] || makes(g, s) || (bench && !is_toy(g->part[s][0]))) continue;
        if (h && bench && !finishes(g, s, h) && finishes(g, BENCH + BENCH2 - s, h)) continue; // it completes a toy on the other table
        if (!front(g, a, TO_USE, &r, &c) || station(cell(r, c)) != s) hint(station_row[s], station_col[s], 1, m->tick); // not when you're there
    }
    if (h) return;
    for (int s = BENCH; s <= BENCH2; s++) // a lonely part that completes the toy on the other table
        if (g->parts[s] == 1 && finishes(g, BENCH + BENCH2 - s, g->part[s][0])) { hint(station_row[s], station_col[s], 1, m->tick); break; }
    first_jobs(g, m, me);
}
static void draw_held(const Man *a) { thing(a->hold, a->x / ONE + dir_x[a->face] * 7, a->y / ONE + (a->face == DOWN ? 4 : 3) - a->lift / 3); }
static int at_counter(const Man *a) { // right behind the counter at the bottom, or the one below the belt: what you hold is above it. Gives that counter's place in the order
    int x = a->x >> 8, y = a->y >> 8;
    return y >= 154 ? 158 : y >= 106 && y < 110 && abs(x - 120) < 18 ? 110 : 0;
}
static void draw_man(const Shop *g, const Match *m, int p) {
    const Man *a = &g->man[p];
    int x = a->x >> 8, y = a->y >> 8, f = a->face == UP ? MINI_UP : a->face == DOWN ? MINI_DOWN : MINI_SIDE;
    if (a->walk) f += walk_frame(a->walk);
    if (a->work) y -= m->tick / 5 & 1;
    if (g->cheer && !a->walk && !a->work && !a->hold) { f = MINI_CHEER; y -= g->cheer / 6 & 1; }
    if (a->hold && a->face == UP) thing(a->hold, x + 8, y - 1 - a->lift / 3);
    mini(m, p, f, x, y, a->face == LEFT, -1); // the arrow comes later
    if (a->hold && a->face != UP && !at_counter(a)) draw_held(a);
}
static int apart(const int16_t *a, const int16_t *b) { return abs(a[0] - b[0]) >= a[2] + b[2] || abs(a[1] - b[1]) >= a[3] + b[3]; } // boxes: middle and half size

static void draw(const void *state, const Match *m, int me) {
    const Shop *g = state;
    char t[8];
    draw_floor(m);
    draw_sleigh(g, m);
    for (int s = 0; s < STATIONS; s++) if (!station_row[s]) { draw_station(g, s, m->tick); draw_badge(g, s, m->tick); }
    // on the counter at the top: a present is a bit lower, or the cards hide the toy's head
    for (int c = 0; c < COLS; c++) if (g->slot[0][c] >= GIFT) gift(g->slot[0][c], c * 16 + 8, TOP + 8, 3); else thing(g->slot[0][c], c * 16 + 8, TOP + 7);
    int16_t fly_x[LOOSE], fly_y[LOOSE];
    for (int i = 0; i < LOOSE; i++) if (g->loose[i].what) { // shadows, under everyone
        const Thing *l = &g->loose[i];
        fly_x[i] = (l->x >> 8) + (l->vy < 0 ? 8 : l->vx > 0 ? 7 : l->vx < 0 ? -7 : 0) * l->t / 20; // it starts in the hands
        fly_y[i] = lie_y(l) + (l->vy < 0 ? -1 : 3) * l->t / 20 - isin(l->t * 128 / 20) * 12 / 256;
        if (l->t) disc(fly_x[i], lie_y(l) + 6, 5, 2, RGB(96, 64, 48)); else disc(fly_x[i], lie_y(l) + 5, 6, 2, RGB(152, 104, 64));
    }
    // from back to front: the counters below people, what lies on them and on the floor, and people (you last when you stand in the same place)
    enum { HELD = MAXP, LIES = HELD + MAXP, SLOT = LIES + LOOSE, LOW = SLOT + ROWS * COLS, LOWEST, ALL };
    int key[ALL], n = 0;
    for (int i = 0; i < ALL; i++) {
        int y, sub = 0, k;
        if (i < LIES) {
            const Man *a = &g->man[i % MAXP];
            if (!m->here[i % MAXP] || (i >= HELD && (!a->hold || a->face == UP || !at_counter(a)))) continue;
            y = a->y >> 8; sub = (i % MAXP == me ? 3 : 2) + (i < HELD ? 0 : 3); // what you carry along the counter comes right after you, so someone lower down is in front of it
        } else if (i < SLOT) {
            const Thing *l = &g->loose[i - LIES];
            if (!l->what) continue;
            y = lie_y(l); sub = l->t && l->vy < 0 ? 1 : 4;
            if (l->t && abs((l->x >> 8) - 120) < 18) y += 16; // over the counter in the middle
        } else if (i < LOW) {
            int r = (i - SLOT) / COLS;
            if (!r || !g->slot[r][(i - SLOT) % COLS]) continue;
            y = TOP + r * 16 + 8;
        } else y = i == LOW ? 105 : 153; // the counters come before whoever stands at them (and what they carry), and after everyone behind them
        int at = (y * 8 + sub) * 256 + i;
        for (k = n++; k && key[k - 1] > at; k--) key[k] = key[k - 1];
        key[k] = at;
    }
    for (int k = 0; k < n; k++) {
        int i = key[k] & 255;
        if (i < HELD) draw_man(g, m, i);
        else if (i < LIES) draw_held(&g->man[i - HELD]);
        else if (i < SLOT) thing(g->loose[i - LIES].what, fly_x[i - LIES], fly_y[i - LIES]);
        else if (i < LOW) thing(g->slot[(i - SLOT) / COLS][(i - SLOT) % COLS], (i - SLOT) % COLS * 16 + 8, TOP + (i - SLOT) / COLS * 16 + 7);
        else if (i == LOW) draw_counter(5, 7);
        else {
            for (int c = 0; c < COLS; c++) draw_counter(ROWS - 1, c);
            for (int s = 0; s < STATIONS; s++) if (station_row[s]) { draw_station(g, s, m->tick); draw_badge(g, s, m->tick); }
        }
    }
    if (me >= 0 && m->here[me] && !g->man[me].say_t) { // your arrow, over everyone. Not on the thing at the top that you can use now: that has bright corners
        const Man *a = &g->man[me];
        int r = 1, c, top = !m->over && (a->y >> 8) < 64 && (a->hold || near_loose(g, a) < 0) && (front(g, a, TO_USE, &r, &c) || front(g, a, TO_WORK, &r, &c)) && !r;
        if (!top) sprite(&art_arrow, m->tick / 16 & 1, a->x >> 8, (a->y >> 8) - 14, 0);
    }
    if (turned(m) > 0 && turned(m) < 50 && m->tick / 6 & 1) shade(0, TOP, GW, GH - TOP, RGB(16, 16, 56), 14); // the lights blink while the belt turns around
    if (turned(m) > 0 && turned(m) < 90) { shade(66, 66, 108, 16, RGB(16, 16, 56), 28); text(120, 74, "The belt turns!", YELLOW); } // above the belt, so you see who is on it
    draw_orders(g, m);
    if (me >= 0 && m->here[me] && !m->over) draw_help(g, m, me);
    int16_t used[POPS + MAXP + 1][4] = { { 120, 74, 54, 8 } }; // where words are: never two on top of each other
    int words = turned(m) > 0 && turned(m) < 90;
    for (int i = 0; i < POPS; i++) {
        const Pop *o = &g->pop[i];
        if (!o->t) continue;
        if (o->kind != POP_PUFF) { int16_t *u = used[words++]; u[0] = o->x - (o->kind == POP_LATE ? 0 : 4); u[1] = o->y - (o->kind == POP_LATE ? 0 : 6); u[2] = 19; u[3] = o->kind == POP_LATE ? 8 : 18; }
        if (o->kind == POP_PUFF) { for (int k = 0; k < 6 && o->t > 26; k++) sprite(&art_puff, clampi((50 - o->t) / 8, 0, 2), o->x + isin(k * 43) * (50 - o->t) / 400, o->y + icos(k * 43) * (50 - o->t) / 500, 0); }
        else if (o->kind == POP_LATE) { rect(o->x - 19, o->y - 8, 38, 16, RGB(32, 24, 40)); text(o->x, o->y, "Late!", WHITE); }
        else { snprintf(t, sizeof t, "+%d", o->kind == POP_TOY ? 1 : (int)o->kind); text_big(o->x - 4, o->y - (50 - o->t) / 4, t, YELLOW, 2); }
    }
    for (int i = -1; i < MAXP; i++) { // yours first
        int p = i < 0 ? me : i, ok = 0;
        if (p < 0 || (i == me && i >= 0) || !m->here[p] || !g->man[p].say_t) continue;
        const Man *a = &g->man[p];
        if (p != me && a->say != SAY_THANKS) continue;
        int w = text_width(says[a->say]) / 2, y = a->y >> 8;
        int16_t *u = used[words];
        u[0] = clampi(a->x >> 8, w + 2, GW - w - 2); u[2] = w; u[3] = 6;
        for (int k = 0; k < 2 && !ok; k++) { // above you, or below if there are words already
            u[1] = k ? y + 18 : y < 63 ? 45 : y - 18;
            ok = 1;
            for (int j = 0; j < words; j++) ok &= apart(u, used[j]);
            if (p != me) break;
        }
        if (ok || p == me) { text(u[0], u[1], says[a->say], WHITE); words++; }
    }
}

// ---- the game list and the how-to
static void icon(int x, int y, int tick) { // a hammer builds a toy train
    int ink = RGB(32, 24, 40), hit = tick % 40 < 12, red = RGB(232, 48, 48), gold = RGB(248, 208, 48);
    rect(x, y, 48, 32, RGB(96, 168, 200));
    rect(x, y + 26, 48, 6, RGB(152, 88, 40)); rect(x, y + 26, 48, 1, RGB(232, 184, 112));
    rect(x + 2, y + 6, 13, 3, ink); rect(x + 3, y + 8, 11, 14, ink); rect(x + 4, y + 9, 9, 12, RGB(48, 168, 72)); rect(x + 6, y + 11, 5, 4, RGB(248, 240, 208)); // cabin
    rect(x + 13, y + 13, 17, 9, ink); rect(x + 13, y + 14, 16, 7, red); rect(x + 13, y + 15, 16, 2, RGB(248, 128, 112));
    rect(x + 21, y + 8, 6, 6, ink); rect(x + 22, y + 9, 4, 5, gold); // chimney
    for (int i = 0; i < 2; i++) { disc(x + 8 + i * 15, y + 22, 4, 4, ink); disc(x + 8 + i * 15, y + 22, 2, 2, gold); }
    if (hit) { // down: the head is on the train's nose
        rect(x + 34, y + 12, 13, 5, ink); rect(x + 34, y + 13, 12, 3, RGB(232, 184, 112));
        rect(x + 29, y + 7, 8, 14, ink); rect(x + 30, y + 8, 6, 12, RGB(200, 208, 224));
        for (int i = 0; i < 3; i++) rect(x + 29 + i * 5, y + 3 - (i & 1) * 2, 2, 2, gold);
    } else {
        rect(x + 38, y + 9, 5, 16, ink); rect(x + 39, y + 9, 3, 15, RGB(232, 184, 112));
        rect(x + 33, y + 2, 14, 8, ink); rect(x + 34, y + 3, 12, 6, RGB(200, 208, 224));
    }
}
// Walks to x, y (the two halves are only open at the belt), looks at "face", and then presses a button
static int go(const Shop *g, const Match *m, int p, int x, int y, int face, int button) {
    static const uint8_t way[4] = { BTN_DOWN, BTN_UP, BTN_LEFT, BTN_RIGHT };
    const Man *a = &g->man[p];
    int px = a->x >> 8, py = a->y >> 8, b = 0;
    if ((px < 120) != (x < 120) || (px > 107 && px < 133)) y = 106;
    if (abs(x - px) > 2) b |= x > px ? BTN_RIGHT : BTN_LEFT;
    if (abs(y - py) > 2) b |= y > py ? BTN_DOWN : BTN_UP;
    if (b) return b;
    if (a->face != face) return way[face];
    return button == BTN_A && (m->tick + p * 5) % 16 > 2 ? 0 : button;
}
static int go_crate(const Shop *g, const Match *m, int p, int what) { return go(g, m, p, what == WHEELS ? 136 : 24, what == CLOTH ? 156 : 57, what == CLOTH ? DOWN : UP, BTN_A); }
static int go_station(const Shop *g, const Match *m, int p, int s, int button) {
    return go(g, m, p, station_col[s] * 16 + 8 + (p & 1) * 16, station_row[s] ? 156 : 57, station_row[s] ? DOWN : UP, button);
}
// The first two people make trains, the other two teddies. The even one likes the end of the work best, the odd one the beginning.
static int demo(const void *state, const Match *m, int p, int line) {
    const Shop *g = state;
    const Man *a = &g->man[p];
    int h = a->hold, teddy = p > 1, bench = teddy ? BENCH2 : BENCH, machine = teddy ? SEW : SAW, raw = teddy ? CLOTH : LOG, part = teddy ? PATCH : PLANK;
    if (a->lift && m->held[p] & BTN_A) return BTN_A; // so you can see the button
    if (!line && !(p & 1) && (!h || (h == LOG && !p))) { // A: you take wood, put it down, take it again and throw or give it to somebody
        int near = m->tick / 540 & 1, beat = m->tick % 32 < 3 ? BTN_A : 0, ready = !g->man[2].hold && abs((g->man[2].y >> 8) - 70) < 4 && g->man[2].x >> 8 < 90 && g->man[2].face == LEFT;
        if (p) return go(g, m, p, near ? 46 : 84, 70, LEFT, 0);
        if (!h) return g->slot[1][0] ? go(g, m, p, 24, 62, LEFT, beat) : go_crate(g, m, p, LOG);
        return m->tick % 120 < 60 && !g->slot[1][0] ? go(g, m, p, 24, 62, LEFT, beat) : go(g, m, p, 30, 70, RIGHT, ready ? beat : 0);
    }
    if (h >= TRAIN && order_for(g, h >= GIFT ? h - 4 : h) < 0) return go(g, m, p, 22, 106, LEFT, BTN_A); // nobody wants it
    if (h >= GIFT) return go(g, m, p, 218, 106, RIGHT, BTN_A);
    if (h >= TRAIN) return go_station(g, m, p, WRAP, g->parts[WRAP] ? 0 : BTN_A);
    if (h == LOG || h == CLOTH) { int s = h == LOG ? SAW : SEW; return g->parts[s] ? go_crate(g, m, p, h) : go_station(g, m, p, s, BTN_A); }
    if (h) return go_station(g, m, p, h == PATCH ? BENCH2 : BENCH, accepts(g, station_row[h == PATCH ? BENCH2 : BENCH], station_col[h == PATCH ? BENCH2 : BENCH], h) ? BTN_A : 0);
    for (int i = 0; i < 8; i++) {
        int job = p & 1 ? 7 - i : i, top = g->part[bench][0], more = g->parts[bench] < 3 && bench_fits(g, bench, part, 0);
        if (job == 0 && g->part[WRAP][0] >= GIFT) return go_station(g, m, p, WRAP, BTN_A);
        if (job == 1 && makes(g, WRAP)) return go_station(g, m, p, WRAP, BTN_B);
        if (job == 2 && is_toy(top) && g->man[p ^ 1].hold != top) return go_station(g, m, p, bench, BTN_A);
        if (job == 3 && makes(g, bench)) return go_station(g, m, p, bench, BTN_B);
        if (job == 4 && g->part[machine][0] == part && more && g->man[p ^ 1].hold != part) return go_station(g, m, p, machine, BTN_A);
        if (job == 5 && makes(g, machine)) return go_station(g, m, p, machine, BTN_B);
        if (job == 6 && !g->parts[machine] && g->man[p ^ 1].hold != raw) return go_crate(g, m, p, raw);
        if (job == 7 && p == 1 && g->parts[bench] < 2 && accepts(g, 0, 10, WHEELS)) return go_crate(g, m, p, WHEELS);
    }
    return 0;
}

// ---- the CPU players: they do what is nearest and most useful, leave a job to someone who is closer to it, and stop to think now and then
typedef struct { int cost, r, c, loose, button; } Plan;
static uint32_t luck(const Match *m, int p, int k) { uint32_t h = (m->seed ^ (uint32_t)k * 2246822519u) + (uint32_t)(m->who[p] + 1) * 2654435761u; h = (h ^ h >> 15) * 3266489917u; return (h ^ h >> 13) & 0xFFFF; }
static int part_of(int what) { return what == LOG || what == PLANK ? 0 : what == CLOTH || what == PATCH ? 1 : what == WHEELS ? 2 : what == PAINT ? 3 : -1; }
static int far(const Man *a, int x, int y) { // how far to walk: the only way to the other half is the belt
    int px = a->x >> 8, py = a->y >> 8;
    return abs(px - x) + ((px < 120) == (x < 120) ? abs(py - y) : abs(py - 106) + abs(y - 106));
}
static int stand(const Man *a, int r, int c, int *x, int *y) { // where you stand to use this counter, and where you look
    int s = station(cell(r, c)), px = a->x >> 8;
    if (s >= 0 && px > station_col[s] * 16 + 16) c++; // a machine is two squares wide
    *x = c == 0 ? 22 : c == COLS - 1 && s < 0 ? 218 : c == 7 ? px < 120 ? 105 : 135 : c * 16 + 8;
    *y = r == 0 ? 57 : r == ROWS - 1 ? 156 : r == 4 ? 106 : TOP + r * 16 + 8;
    return r == 0 ? UP : r == ROWS - 1 ? DOWN : c == 0 || (c == 7 && px >= 120) ? LEFT : RIGHT;
}
static void consider(const Shop *g, const Match *m, int p, Plan *best, int r, int c, int loose, int button, int cost) {
    const Man *a = &g->man[p];
    int x, y, mine;
    if (loose >= 0) { x = g->loose[loose].x >> 8; y = (g->loose[loose].y >> 8) - 3; } else stand(a, r, c, &x, &y);
    mine = far(a, x, y);
    cost += mine;
    if (cost >= best->cost) return;
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && !g->man[q].hold) { // someone else is closer, and busy with it or on the way
        const Man *b = &g->man[q];
        int theirs = far(b, x, y);
        if (theirs < 26 && !b->walk ? theirs < mine + 12 : b->walk && theirs < mine + (q < p ? 40 : -40)) // almost the same: the first seat goes, or they would dance around each other
            cost += button == BTN_B && theirs < 26 ? 35 : 70;
    }
    if (cost < best->cost) *best = (Plan){ cost, r, c, loose, button };
}
static int cpu_go(const Shop *g, const Match *m, int p, const Plan *t) {
    const Man *a = &g->man[p];
    int x, y, r, c, face = a->face, ok;
    if (t->loose >= 0) {
        if (near_loose(g, a) == t->loose) return m->held[p] & BTN_A ? 0 : BTN_A;
        x = clampi(g->loose[t->loose].x >> 8, 22, 218); y = clampi((g->loose[t->loose].y >> 8) - 3, 57, 156);
        if (abs(y - 106) > 5 && abs(x - 120) < 16) x = x < 120 ? 104 : 136; // not inside the opening in the middle
        return go(g, m, p, x, y, face, 0);
    }
    face = stand(a, t->r, t->c, &x, &y);
    int b = go(g, m, p, x, y, face, BTN_B);
    if (b != BTN_B || t->button != BTN_A) return b;
    ok = front(g, a, TO_USE, &r, &c) && (station(cell(r, c)) >= 0 ? station(cell(r, c)) == station(cell(t->r, t->c)) : cell(r, c) == 'D' || cell(r, c) == 'F' || (r == t->r && c == t->c));
    return ok && !(m->held[p] & BTN_A) && (m->tick + p * 5) % 12 < 3 ? BTN_A : 0;
}
static int cpu(const void *state, const Match *m, int p) {
    const Shop *g = state;
    const Man *a = &g->man[p];
    int h = a->hold, slow = luck(m, p, 0) % 3, have[8] = { 0 }, need[4] = { 0 }, hands[4] = { 0 }, made[4] = { 0 }, lack[2][4] = { { 0 } }, plan[2] = { 0 }, covered = 0, waiting = 0, k;
    if (a->lift) return a->lift > 4 ? m->held[p] & BTN_A : 0;
    k = m->tick + luck(m, p, 1) % 180;
    if (!a->work && !a->walk && (m->tick < 60 + slow * 20 || k % 180 < 90 + slow * 10 + (int)luck(m, p, k / 180 + 2) % 40)) return 0; // hmm, what now? Only when they stand still anyway
    // what there is. What someone holds who just stands there counts too, but not forever
    #define COUNT(what, n) do { int w_ = (what); if (w_ >= TRAIN) have[w_ - TRAIN]++; else if (w_) n[part_of(w_)]++; } while (0)
    for (int q = 0; q < MAXP; q++) if (m->here[q] && q != p && (g->man[q].walk || g->man[q].lift || m->tick % 900 < 600)) COUNT(g->man[q].hold, hands);
    for (int s = 0; s < STATIONS; s++) if (s == SAW || s == SEW || s == WRAP || is_toy(g->part[s][0])) COUNT(g->part[s][0], made);
    for (int i = 0; i < LOOSE; i++) COUNT(g->loose[i].what, made);
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (g->slot[r][c]) COUNT(g->slot[r][c], made);
    if (h >= TRAIN) have[h - TRAIN]++;
    #undef COUNT
    for (int i = 0; i < g->orders; i++) { int t = g->order[i].toy - TRAIN; if (have[t] || have[t + 4]) { have[have[t + 4] ? t + 4 : t]--; covered |= 1 << i; } }
    // which toy each table is for: first the tables with something on them, then the empty ones
    int more = order_for(g, TRAIN) < 0 && order_for(g, CAR) >= 0; // a train becomes a race car
    if (more) for (int i = 0; i < g->orders; i++) if (g->order[i].toy == CAR && covered >> i & 1) more = 0;
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < g->orders; i++) {
        int got = -1;
        if (covered >> i & 1 || (pass && g->order[i].left < 480)) continue;
        for (int b = 0; b < 2; b++) {
            int s = BENCH + b, n[4] = { 0 }, ok = !plan[b] && (g->parts[s] == 0) == pass && !(is_toy(g->part[s][0]) && !(more && g->part[s][0] == TRAIN));
            for (int j = 0; j < g->parts[s]; j++) add_parts(n, g->part[s][j]);
            for (int j = 0; j < 4; j++) ok &= n[j] <= recipe[g->order[i].toy - TRAIN][j];
            if (ok && (got < 0 || g->parts[s] > g->parts[BENCH + got])) got = b;
        }
        if (got < 0) { waiting += pass; continue; }
        int n[4] = { 0 };
        for (int j = 0; j < g->parts[BENCH + got]; j++) add_parts(n, g->part[BENCH + got][j]);
        for (int j = 0; j < 4; j++) need[j] += lack[got][j] = recipe[g->order[i].toy - TRAIN][j] - n[j];
        plan[got] = g->order[i].toy; covered |= 1 << i;
    }
    Plan best = { 1 << 20, 0, 0, -1, 0 };
    #define AT(s, button, cost) consider(g, m, p, &best, station_row[s], station_col[s], -1, button, cost)
    if (h) {
        int s = h == LOG ? SAW : h == CLOTH ? SEW : is_toy(h) && !(h == TRAIN && more) && order_for(g, h) >= 0 ? WRAP : -1, x, y, room_left = 0;
        if (h >= GIFT && order_for(g, h - 4) >= 0) best = (Plan){ 0, 4, 14, -1, BTN_A };
        else if (s >= 0 && (!g->parts[s] || g->busy[s])) best = (Plan){ 0, station_row[s], station_col[s], -1, g->parts[s] ? 0 : BTN_A }; // wait while someone works there
        else if (h < GIFT && s < 0) for (int b = 0; b < 2; b++) {
            k = part_of(h);
            if (plan[b] && accepts(g, station_row[BENCH + b], station_col[BENCH + b], h) && (k >= 0 ? lack[b][k] > 0 : h == TRAIN && plan[b] == CAR && lack[b][0] && lack[b][2])) {
                stand(a, station_row[BENCH + b], station_col[BENCH + b], &x, &y);
                int cost = far(a, x, y) - g->parts[BENCH + b] * 150;
                if (cost < best.cost) best = (Plan){ cost, station_row[BENCH + b], station_col[BENCH + b], -1, BTN_A };
            }
        }
        if (best.cost == 1 << 20) { // not now: on the nearest free counter, or back in its box. No room left: the fire
            for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
                char w = cell(r, c);
                int counter = w == '+' || w == '|';
                if (!(counter || crate(w)) || !accepts(g, r, c, h)) continue;
                room_left += counter;
                stand(a, r, c, &x, &y);
                int cost = far(a, x, y);
                if (cost < best.cost) best = (Plan){ cost, r, c, -1, BTN_A };
            }
            if (room_left < 6 && !crate(cell(best.r, best.c)) && (h < TRAIN || !room_left)) best = (Plan){ 0, 4, 0, -1, BTN_A };
        }
        return cpu_go(g, m, p, &best);
    }
    int fresh[STATIONS] = { 0 }; // just made, by someone who is still there: they take it themselves
    for (int s = 0; s < STATIONS; s++) for (int i = 0; i < POPS; i++) if (g->pop[i].t && g->pop[i].kind == POP_PUFF && g->pop[i].x == station_col[s] * 16 + 16 && g->pop[i].y == TOP + station_row[s] * 16 + 8)
        for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && far(&g->man[q], g->pop[i].x, station_row[s] ? 156 : 57) < 26 && far(a, g->pop[i].x, station_row[s] ? 156 : 57) >= (q < p ? 0 : 26)) fresh[s] = 200;
    for (int s = 0; s < STATIONS; s++) {
        int top = g->part[s][0], b = s - BENCH, bench = b == 0 || b == 1, at = a->work == s + 1 ? -60 : 0;
        if (!g->parts[s]) continue;
        if (makes(g, s)) {
            int use = s == WRAP ? order_for(g, top) >= 0 : bench ? plan[b] == makes(g, s) : need[s] > 0;
            if (g->busy[s] && !at) { int x, y; stand(a, station_row[s], station_col[s], &x, &y); if (far(a, x, y) > work_time[s] - g->done[s]) continue; } // almost ready
            if (use || !bench || !plan[b]) AT(s, BTN_B, at + (use ? 0 : 90));
            if (use || !bench || !waiting) continue;
        }
        if (s == WRAP) { if (top >= GIFT) AT(s, BTN_A, fresh[s] + (order_for(g, top - 4) >= 0 ? 0 : 60)); }
        else if (!bench) { if (top == (s == SAW ? PLANK : PATCH) && need[s] > hands[s]) AT(s, BTN_A, 15 + fresh[s]); }
        else if (is_toy(top) && g->parts[s] == 1 && !plan[b] && order_for(g, top) >= 0) { if (!g->parts[WRAP]) AT(s, BTN_A, fresh[s]); }
        else if (!plan[b] && waiting && !makes(g, s)) AT(s, BTN_A, 60 + fresh[s]); // nobody wants this, and the table is needed
    }
    for (int i = 0; i < LOOSE + ROWS * COLS; i++) { // things on the floor and on the counters
        int r = (i - LOOSE) / COLS, c = (i - LOOSE) % COLS, what = i < LOOSE ? g->loose[i].t ? 0 : g->loose[i].what : g->slot[r][c];
        if (!what) continue;
        k = part_of(what);
        int use = what >= GIFT ? order_for(g, what - 4) >= 0 : what >= TRAIN ? order_for(g, what) >= 0 && !g->parts[WRAP] : need[k] > hands[k] && !(what == LOG && g->parts[SAW]) && !(what == CLOTH && g->parts[SEW]);
        if (use) consider(g, m, p, &best, r, c, i < LOOSE ? i : -1, BTN_A, 15);
    }
    static const uint8_t box_row[4] = { 0, 8, 0, 0 }, box_col[4] = { 1, 1, 8, 13 };
    for (k = 0; k < 4; k++) if (need[k] > hands[k] + made[k] && !(k < 2 && g->parts[k])) consider(g, m, p, &best, box_row[k], box_col[k], -1, BTN_A, 30);
    #undef AT
    return best.cost == 1 << 20 ? 0 : cpu_go(g, m, p, &best);
}

static const Endless endless = { "Make toys until 3 are late", { NULL }, "toys", 1, 0 };
const GameDef game_workshop = { "Toy Workshop", "Make the toys on the cards", { "A: Take, put down, give, throw", "B: Hold to saw, sew, build, wrap", "Saw wood, sew cloth, build, wrap" },
                                4, 1, SONG_WORKSHOP, GAME(Shop), start, step, draw, TEAMS_NO, icon, demo, cpu, &endless };
