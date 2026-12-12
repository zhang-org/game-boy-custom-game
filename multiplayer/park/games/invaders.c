// Ornament Attack (together; endless outside Party Mode). "Ornament Invaders" in decision 0129, shortened to 16 letters.
// Rows of Christmas ornaments march side to side and step down a little at each edge. Everyone stands on the snow at the
// bottom and throws snowballs up: one snowball in the air each. A hit pops the ornament.
// - Now and then an ornament drops a small bell. It falls slowly and straight down. A bell that hits you knocks you over
//   for a moment and then you blink and are safe for a moment; nothing worse. Snowballs knock bells away too.
// - Four snow walls are shared by everyone. They stop bells (and get chipped), but snowballs fly through them.
//   They are new at every wave.
// - The fewer ornaments are left, the faster they go (at most half again as fast).
// - People pass through each other. 1 or 2 people get 3 rows of 8, 3 to 5 people 4 rows, 6 or more 5 rows.
// - You can tell where you are (0134): a dotted aiming line goes up from you to the ornament you'd hit, and your snowballs
//   are gold while everyone else's are white (only on your own screen).
// - The block starts right under the top line (0134: higher than before, it came too low too soon).
// - Party Mode: 3 waves, each a little faster and starting a little lower. Stars: the waves cleared. An ornament that reaches the snow ends it.
// - Endless: wave after wave, each faster and starting a little lower, with more bells, so it beats everyone in the end.
//   Points are the ornaments popped together. An ornament that reaches the snow ends it (also when nobody plays).
#include "../park.h"

enum { COLS = 8, ROWS = 5, PX = 22, PY = 16, TOP = 22, R = 7, GROUND = 152, FEET = 166, EDGE = 6, DROP = 6 };
enum { WALLS = 4, WCOLS = 8, WROWS = 3, CELL = 4, WALL_Y = 128 };
enum { BELLS = 12, FX = 16, WAVES = 3, INTRO = 80, END = 130 };
enum { WALK = 330, THROW = 900, BELL = 200, WAIT = 10, STUN = 80, SAFE = 60, ARM = 10 };

typedef struct { int32_t x, y, on, owner; } Ball;      // a snowball; owner is the seat
typedef struct { int32_t x, y, on, zero; } Bell;
typedef struct { int32_t x; int16_t stun, safe, wait, arm; uint8_t flip, moving, zero[2]; Ball ball; } Guy; // arm: frames of the throwing picture
typedef struct { int16_t x, y, t, kind; } Fx;          // kind: 0-4 a popped ornament's color, 5 a bell puff
typedef struct {
    int32_t wave, cleared, popped, rows, total, alive;
    int32_t bx, by, dir, intro;     // the block: x of column 0, y of row 0 (fixed point); intro counts down while it comes in from above
    int32_t next_bell, ending, won; // ending counts up once it's over; won: all Party Mode waves are cleared
    int32_t next_fx, knocked;
    uint8_t orn[ROWS][COLS];        // 0: popped, else its color + 1
    uint32_t wall[WALLS];           // one bit per snow cell, WCOLS x WROWS
    Bell bell[BELLS];
    Guy guy[MAXP];
    Fx fx[FX];
    int16_t swats[MAXP];            // bells each person knocked away with a snowball, for the results' fun line (0140)
} Invaders;

static int wall_x(int w) { return 36 + w * 56 - WCOLS * CELL / 2; } // the left edge of a wall
static int col_x(const Invaders *g, int c) { return g->bx / ONE + c * PX; }
static int row_y(const Invaders *g, int r) { return g->by / ONE + r * PY; }

// ---- how hard
static int speed(const Invaders *g, const Match *m) { // fixed point pixels a frame
    int w = g->wave, v = m->endless ? 56 + w * 12 + w * w : 56 + w * 32;
    return v + v * (g->total - g->alive) / (2 * (g->total ? g->total : 1));
}
static int start_y(const Invaders *g, const Match *m) { return TOP + (m->endless ? (g->wave < 8 ? g->wave : 8) * 4 : g->wave * 6); }
static int bell_gap(const Invaders *g, const Match *m) { // frames between bells
    int w = g->wave, base = m->endless ? 120 - (w < 9 ? w : 9) * 8 : 120 - w * 15, n = count_here(m);
    return base * 6 / (6 + n);
}

static void new_wave(Invaders *g, Match *m) {
    g->total = g->alive = g->rows * COLS;
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) g->orn[r][c] = r < g->rows ? (uint8_t)((r + g->wave) % 5 + 1) : 0;
    for (int w = 0; w < WALLS; w++) g->wall[w] = (1u << (WCOLS * WROWS)) - 1;
    g->bx = (GW - (COLS - 1) * PX) / 2 * ONE;
    g->by = (start_y(g, m) - 70) * ONE;
    g->dir = (g->wave & 1) ? -1 : 1;
    g->intro = INTRO;
    g->next_bell = 90;
    memset(g->bell, 0, sizeof g->bell);
}

static void start(void *state, Match *m) {
    Invaders *g = state;
    int n = m->players;
    g->rows = n <= 2 ? 3 : n <= 5 ? 4 : 5;
    for (int p = 0, k = 0; p < MAXP; p++) if (m->here[p]) { g->guy[p].x = (GW * (2 * k + 1) / (2 * n)) * ONE; g->guy[p].flip = k * 2 >= n; k++; }
    new_wave(g, m);
}

static void add_fx(Invaders *g, int x, int y, int kind) { g->fx[g->next_fx] = (Fx){ (int16_t)x, (int16_t)y, 1, (int16_t)kind }; g->next_fx = (g->next_fx + 1) % FX; }

// The snow cell under a point, or -1
static int wall_cell(const Invaders *g, int x, int y, int *w) {
    if (y < WALL_Y || y >= WALL_Y + WROWS * CELL) return -1;
    for (int i = 0; i < WALLS; i++) {
        int c = (x - wall_x(i)) / CELL;
        if (x < wall_x(i) || c >= WCOLS) continue;
        int bit = (y - WALL_Y) / CELL * WCOLS + c;
        if (g->wall[i] >> bit & 1) { *w = i; return bit; }
    }
    return -1;
}

static void step_block(Invaders *g, Match *m) {
    if (g->intro > 0) {
        g->intro--;
        int to = start_y(g, m) * ONE;
        g->by = to - (to - g->by) * g->intro / (g->intro + 1);
        return;
    }
    int lo = COLS, hi = -1, bottom = -1;
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (g->orn[r][c]) { if (c < lo) lo = c; if (c > hi) hi = c; bottom = r; }
    if (hi < 0) return;
    g->bx += g->dir * speed(g, m);
    int left = col_x(g, lo) - R, right = col_x(g, hi) + R;
    if (left < EDGE || right > GW - EDGE) {
        g->bx += (left < EDGE ? EDGE - left : GW - EDGE - right) * ONE;
        g->dir = -g->dir;
        g->by += DROP * ONE;
    }
    // ornaments squash the snow walls they reach
    for (int c = lo; c <= hi; c++) {
        if (!g->orn[bottom][c]) continue;
        int x = col_x(g, c), y = row_y(g, bottom) + R;
        for (int dx = -R; dx <= R; dx += 2) { int w, bit; while ((bit = wall_cell(g, x + dx, y, &w)) >= 0) g->wall[w] &= ~(1u << bit); }
    }
    if (row_y(g, bottom) + R >= GROUND) { g->ending = 1; sfx(m, SFX_AWW, EVERYONE); }
}

static void drop_bell(Invaders *g, Match *m) {
    if (g->intro || --g->next_bell > 0) return;
    g->next_bell = bell_gap(g, m) + rnd(m, 30);
    int cols[COLS], n = 0;
    for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (g->orn[r][c]) { cols[n++] = c; break; }
    if (!n) return;
    int c = cols[rnd(m, n)];
    if (m->endless && rnd(m, 100) < (g->wave < 6 ? g->wave * 10 : 60)) { // later waves: from the column nearest to someone
        int k = rnd(m, MAXP), best = 9999;
        for (int i = 0; i < MAXP; i++) {
            int p = (k + i) % MAXP;
            if (!m->here[p]) continue;
            for (int j = 0; j < n; j++) { int d = abs(col_x(g, cols[j]) - g->guy[p].x / ONE); if (d < best) { best = d; c = cols[j]; } }
            break;
        }
    }
    int r = ROWS - 1;
    while (!g->orn[r][c]) r--;
    for (int i = 0; i < BELLS; i++) if (!g->bell[i].on) { g->bell[i] = (Bell){ col_x(g, c) * ONE, (row_y(g, r) + R + 2) * ONE, 1, 0 }; return; }
}

static void step_bells(Invaders *g, Match *m) {
    for (int i = 0; i < BELLS; i++) {
        Bell *b = &g->bell[i];
        if (!b->on) continue;
        b->y += BELL;
        int x = b->x / ONE, y = b->y / ONE, w, bit = wall_cell(g, x, y + 3, &w);
        if (bit >= 0) { g->wall[w] &= ~(1u << bit); b->on = 0; add_fx(g, x, y + 2, 5); continue; }
        if (y > FEET + 6) { b->on = 0; add_fx(g, x, FEET + 6, 5); continue; }
        for (int p = 0; p < MAXP; p++) {
            Guy *u = &g->guy[p];
            if (!m->here[p] || u->stun || u->safe || abs(u->x / ONE - x) > 6 || y < FEET - 14 || y > FEET + 6) continue;
            u->stun = STUN; b->on = 0; g->knocked++;
            add_fx(g, x, y, 5); sfx(m, SFX_HURT, p);
            break;
        }
    }
}

static void pop(Invaders *g, Match *m, int r, int c, int p) {
    add_fx(g, col_x(g, c), row_y(g, r), g->orn[r][c] - 1);
    g->orn[r][c] = 0; g->alive--; g->popped++;
    m->own[p]++; // each person's ornaments popped, for the results (0140)
    if (m->endless) m->points = g->popped;
    sfx(m, SFX_POINT, p);
    if (!g->alive) {
        g->cleared++;
        if (!m->endless) m->stars = g->cleared;
        sfx(m, g->cleared >= WAVES && !m->endless ? SFX_WIN : SFX_BELLS, EVERYONE);
        if (!m->endless && g->cleared >= WAVES) { g->won = 1; g->ending = 1; }
        else { g->wave++; new_wave(g, m); }
    }
}

static void step_guy(Invaders *g, Match *m, int p) {
    Guy *u = &g->guy[p];
    int held = m->held[p];
    if (u->arm) u->arm--;
    if (u->wait) u->wait--;
    if (u->stun) { if (!--u->stun) u->safe = SAFE; }
    else if (u->safe) u->safe--;
    u->moving = 0;
    if (!u->stun && !g->ending) {
        int d = (held & BTN_RIGHT ? 1 : 0) - (held & BTN_LEFT ? 1 : 0);
        if (d) { u->x = clampi(u->x + d * WALK, 8 * ONE, (GW - 8) * ONE); u->flip = d < 0; u->moving = 1; }
        if (m->pressed[p] & BTN_A && !u->ball.on && !u->wait) {
            u->ball = (Ball){ u->x, (FEET - 14) * ONE, 1, p };
            u->arm = ARM; u->wait = WAIT;
            sfx(m, SFX_WHOOSH, p);
        }
    }
    Ball *s = &u->ball;
    if (!s->on) return;
    s->y -= THROW;
    int x = s->x / ONE, y = s->y / ONE;
    if (y < 14) { s->on = 0; return; }
    for (int i = 0; i < BELLS; i++) { // a snowball knocks a bell away
        Bell *b = &g->bell[i];
        if (b->on && abs(b->x / ONE - x) <= 4 && abs(b->y / ONE - y) <= 6) { b->on = 0; s->on = 0; g->swats[p]++; add_fx(g, x, y, 5); sfx(m, SFX_BUMP, p); return; }
    }
    if (g->intro || g->ending) return;
    for (int r = ROWS - 1; r >= 0; r--) for (int c = 0; c < COLS; c++)
        if (g->orn[r][c] && abs(col_x(g, c) - x) <= R && abs(row_y(g, r) - y) <= R + 2) { s->on = 0; pop(g, m, r, c, p); return; }
}

static void step(void *state, Match *m) {
    Invaders *g = state;
    for (int i = 0; i < FX; i++) if (g->fx[i].t) g->fx[i].t = g->fx[i].t < 24 ? g->fx[i].t + 1 : 0;
    if (g->ending) {
        for (int p = 0; p < MAXP; p++) if (m->here[p]) step_guy(g, m, p);
        if (++g->ending > END) m->over = 1;
        return;
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) step_guy(g, m, p);
    if (g->ending) return;
    step_block(g, m);
    if (g->ending) return;
    drop_bell(g, m);
    step_bells(g, m);
}

// ---- drawing
static const uint16_t tint[5][3] = { // light, middle, dark
    { RGB(255, 136, 136), RGB(224, 40, 56), RGB(128, 16, 32) },
    { RGB(255, 240, 136), RGB(232, 176, 32), RGB(144, 96, 16) },
    { RGB(144, 200, 255), RGB(48, 112, 224), RGB(24, 48, 128) },
    { RGB(152, 240, 144), RGB(48, 168, 72), RGB(16, 88, 40) },
    { RGB(232, 168, 255), RGB(152, 72, 200), RGB(80, 32, 120) },
};
static void ornament(int x, int y, int kind, int sway) {
    line(x, y - R - 3, x + sway, y - R - 6, RGB(200, 200, 216));   // the hook
    rect(x - 2, y - R - 2, 5, 3, RGB(208, 176, 64));               // the cap
    rect(x - 1, y - R - 2, 1, 3, RGB(255, 240, 160));
    disc(x, y, R, R, tint[kind][2]);
    disc(x - 1, y - 1, R - 1, R - 1, tint[kind][1]);
    if (kind & 1) { rect(x - R + 1, y - 1, 2 * R - 1, 3, RGB(248, 248, 248)); rect(x - R + 2, y, 2 * R - 3, 1, tint[kind][0]); } // a band
    else for (int i = -1; i <= 1; i++) disc(x + i * 4, y + 1, 1, 1, RGB(248, 248, 248)); // dots
    disc(x - 3, y - 3, 1, 1, tint[kind][0]);
    rect(x - 3, y - 4, 1, 1, RGB(255, 255, 255));
}
static void bell(int x, int y) { // a little gold jingle bell
    disc(x, y, 4, 4, RGB(120, 72, 16));
    disc(x, y - 1, 3, 3, RGB(248, 200, 56));
    rect(x - 4, y + 3, 9, 2, RGB(176, 120, 24));
    rect(x - 1, y + 5, 3, 1, RGB(64, 40, 16));
    rect(x - 1, y - 6, 3, 2, RGB(200, 40, 48));
    rect(x - 2, y - 2, 1, 2, RGB(255, 255, 208));
}
static void snowball(int x, int y, int mine) { // yours gold with a trail, everyone else's white (0134)
    if (mine) {
        disc(x, y + 5, 1, 3, RGB(248, 200, 56)); // a short gold trail
        disc(x, y, 3, 3, RGB(144, 88, 16));
        disc(x, y, 2, 2, RGB(255, 216, 72));
        rect(x - 1, y - 1, 1, 1, RGB(255, 255, 208));
    } else {
        disc(x, y + 4, 1, 2, RGB(152, 168, 208));
        disc(x, y, 3, 3, RGB(96, 120, 168));
        disc(x, y, 2, 2, RGB(248, 248, 255));
        rect(x - 1, y - 1, 1, 1, RGB(255, 255, 255));
    }
}
static void aim(const Invaders *g, const Match *m, int me) { // yours only: dots straight up to the ornament your snowball would hit
    const Guy *u = &g->guy[me];
    int x = u->x / ONE, top = 16, hit = -1;
    if (!g->intro) for (int r = ROWS - 1; r >= 0 && hit < 0; r--) for (int c = 0; c < COLS; c++)
        if (g->orn[r][c] && abs(col_x(g, c) - x) <= R) { top = row_y(g, r) + R + 2; hit = c; break; }
    int color = u->stun ? RGB(96, 104, 144) : RGB(255, 216, 72);
    for (int y = FEET - 22 - m->tick / 3 % 6; y > top; y -= 6) rect(x, y, 1, 3, color);
    if (hit >= 0) { ellipse(x, top - R - 2, R + 2, R + 2, color); }
}
static void walls(const Invaders *g) {
    for (int w = 0; w < WALLS; w++)
        for (int bit = 0; bit < WCOLS * WROWS; bit++) {
            if (!(g->wall[w] >> bit & 1)) continue;
            int x = wall_x(w) + bit % WCOLS * CELL, y = WALL_Y + bit / WCOLS * CELL, top = bit < WCOLS || !(g->wall[w] >> (bit - WCOLS) & 1);
            rect(x, y, CELL, CELL, RGB(168, 200, 232));
            rect(x, y, CELL - 1, CELL - 1, top ? RGB(255, 255, 255) : RGB(224, 236, 248));
        }
}
static void star_icon(int x, int y, int on) {
    static const char *const lit[] = { "...k...", "..kYk..", "kkkYkkk", "kYYYYYk", ".kYYYk.", "kYYkYYk", "kkk.kkk" }, *const off[] = { "...k...", "..kEk..", "kkkEkkk", "kEEEEEk", ".kEEEk.", "kEEkEEk", "kkk.kkk" };
    art(on ? lit : off, 7, x, y, 0);
}
static void scene(void) { // the night, a few stars, the snow
    fill(RGB(16, 24, 64));
    rect(0, 100, GW, 56, RGB(24, 36, 84));
    static const uint8_t sky[][2] = { { 14, 30 }, { 52, 62 }, { 90, 24 }, { 130, 70 }, { 170, 34 }, { 206, 56 }, { 228, 90 }, { 30, 96 }, { 112, 110 }, { 190, 116 } };
    for (unsigned i = 0; i < sizeof sky / sizeof sky[0]; i++) rect(sky[i][0], sky[i][1], 1, 1, RGB(200, 208, 255));
    for (int i = 0; i < 6; i++) { int x = 20 + i * 42; disc(x, 152, 20, 10, RGB(32, 56, 104)); } // far snow hills
    rect(0, 152, GW, 28, RGB(232, 240, 255));
    rect(0, 152, GW, 2, RGB(168, 192, 232));
    for (int i = 0; i < 12; i++) rect(8 + i * 20, 176 - i % 3, 6, 1, RGB(200, 216, 240));
}

static void draw(const void *state, const Match *m, int me) {
    const Invaders *g = state;
    char t[32];
    scene();
    walls(g);
    int sway = m->tick / 20 % 2 ? 1 : -1;
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++)
        if (g->orn[r][c]) ornament(col_x(g, c), row_y(g, r) + ((c + r + m->tick / 20) % 2), g->orn[r][c] - 1, sway);
    if (me >= 0 && m->here[me] && !g->ending) aim(g, m, me);
    for (int i = 0; i < BELLS; i++) if (g->bell[i].on) bell(g->bell[i].x / ONE, g->bell[i].y / ONE);
    for (int i = 0; i < FX; i++) { // pops: a ring and shards; puffs: a little snow
        const Fx *f = &g->fx[i];
        if (!f->t) continue;
        if (f->kind == 5) { if (f->t < 12) disc(f->x, f->y, 2 + f->t / 4, 1 + f->t / 6, RGB(232, 240, 255)); continue; }
        int k = f->t, col = tint[f->kind][1];
        if (k < 8) ellipse(f->x, f->y, 3 + k, 3 + k, tint[f->kind][0]);
        for (int a = 0; a < 6; a++) {
            int ang = a * 43 + f->kind * 11, d = 2 + k * 2 / 3;
            rect(f->x + icos(ang) * d / 256, f->y + isin(ang) * d / 256 + k * k / 40, 2, 2, a & 1 ? col : RGB(255, 255, 255));
        }
    }
    // the people, yours last so it's on top
    for (int k = 0; k <= MAXP; k++) {
        int p = k < MAXP ? k : me;
        if (p < 0 || !m->here[p] || (k < MAXP && p == me)) continue;
        const Guy *u = &g->guy[p];
        if (u->safe && u->safe / 4 % 2) continue;
        int f = u->stun ? MINI_LYING : u->arm ? MINI_THROW + 1 : u->moving ? MINI_SIDE + walk_frame(m->tick) : MINI_DOWN;
        mini(m, p, f, u->x / ONE, FEET - 8 + (u->stun ? 3 : 0), u->moving ? u->flip : 0, me);
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->guy[p].ball.on) snowball(g->guy[p].ball.x / ONE, g->guy[p].ball.y / ONE, p == me);
    // the top line: the sky is painted again first, so ornaments coming in from above slide out from under it
    rect(0, 0, GW, 15, RGB(16, 24, 64));
    shade(0, 0, GW, 15, RGB(0, 0, 24), 20);
    if (m->endless) { snprintf(t, sizeof t, "Wave %d", g->wave + 1); text_at(4, 7, t, WHITE); snprintf(t, sizeof t, "Popped %d", g->popped); text_at(236 - text_width(t), 7, t, YELLOW); }
    else {
        snprintf(t, sizeof t, "Wave %d/%d", g->wave + 1 > WAVES ? WAVES : g->wave + 1, WAVES); text_at(4, 7, t, WHITE);
        for (int i = 0; i < 3; i++) star_icon(212 + i * 10, 7, g->cleared > i);
    }
    // big words
    if (g->ending) {
        shade(0, 66, GW, m->endless && !g->won ? 52 : 36, RGB(0, 0, 24), 22);
        if (g->won) text_big(120, 84, "All clear!", YELLOW, 2);
        else { text_big(120, 84, "They landed!", RED, 2); if (m->endless) { snprintf(t, sizeof t, "%d ornaments popped", g->popped); text(120, 108, t, WHITE); } }
    } else if (g->intro > 20) {
        snprintf(t, sizeof t, !m->endless && g->wave == WAVES - 1 ? "Last wave!" : "Wave %d", g->wave + 1);
        text_big(120, 100, t, YELLOW, 2);
    }
    if (me >= 0 && m->here[me] && g->guy[me].stun && !g->ending) text(120, 118, "Bonk! Hide behind a wall", WHITE);
}

// ---- for the menus
static void icon(int x, int y, int tick) { // two rows of ornaments, a snowball flies up and pops one
    rect(x, y, 48, 32, RGB(16, 24, 64));
    rect(x, y + 27, 48, 5, RGB(232, 240, 255));
    int t = tick % 90, shift = tick / 30 % 2 * 2, popped = t >= 40 && t < 80;
    for (int r = 0; r < 2; r++) for (int c = 0; c < 4; c++) {
        int ox = x + 9 + c * 10 + shift, oy = y + 6 + r * 9;
        if (r == 1 && c == 2 && popped) { for (int a = 0; a < 4; a++) rect(ox + (a & 1 ? 2 : -3) * (1 + (t - 40) / 12), oy + (a & 2 ? 2 : -3), 2, 2, RGB(255, 240, 136)); continue; }
        int k = (r * 2 + c) % 5;
        rect(ox - 1, oy - 5, 3, 2, RGB(208, 176, 64));
        disc(ox, oy, 4, 4, tint[k][2]); disc(ox, oy - 1, 3, 3, tint[k][1]); rect(ox - 2, oy - 2, 1, 1, RGB(255, 255, 255));
    }
    if (t < 40) { int sy = y + 25 - t / 2; disc(x + 29 + shift, sy, 2, 2, RGB(248, 248, 255)); }
    disc(x + 29, y + 26, 3, 2, RGB(224, 40, 56)); // a little thrower's hat
}

// A CPU (and the how-to's people) picks a column for a few seconds, walks under it a bit off, and throws now and then.
// It doesn't look at the bells much: it steps aside only sometimes.
static int luck(const Match *m, int p, int a, int n) { uint32_t h = (m->seed ^ (uint32_t)p * 0x9E3779B1u ^ (uint32_t)a * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int walk_to(const Guy *u, int x) { int dx = x - u->x / ONE; return dx > 3 ? BTN_RIGHT : dx < -3 ? BTN_LEFT : 0; }
static int plan(const Invaders *g, const Match *m, int p, int miss, int lazy, int careful, int hide) {
    const Guy *u = &g->guy[p];
    if (u->stun || g->ending) return 0;
    int x = u->x / ONE, slot = m->tick / 90 + p * 7;
    for (int i = 0; i < BELLS && luck(m, p, m->tick / 40 + 999, 100) < careful; i++) { // a bell coming down on it: step aside
        const Bell *b = &g->bell[i];
        if (b->on && abs(b->x / ONE - x) < 10 && b->y / ONE > FEET - 70 && b->y / ONE < FEET - 10) return b->x / ONE > x || x > GW - 20 ? BTN_LEFT : BTN_RIGHT;
    }
    if (hide) return walk_to(u, wall_x(p % WALLS) + WCOLS * CELL / 2) | (m->tick % 40 < 4 ? BTN_A : 0);
    int cols[COLS], n = 0;
    for (int c = 0; c < COLS; c++) for (int r = 0; r < ROWS; r++) if (g->orn[r][c]) { cols[n++] = c; break; }
    if (!n || g->intro) return walk_to(u, GW * (p % 5 * 2 + 1) / 10);
    int c = cols[luck(m, p, slot, n)], off = luck(m, p, slot + 500, 2 * miss + 1) - miss;
    if (luck(m, p, slot + 900, 3)) for (int i = 0, best = 9999; i < n; i++) { int d = abs(col_x(g, cols[i]) - x); if (d < best) { best = d; c = cols[i]; } } // mostly the nearest column
    int aim = col_x(g, c) + g->dir * speed(g, m) * 30 / ONE + off; // where the column will be when the snowball gets there
    int b = walk_to(u, clampi(aim, 8, GW - 8));
    if (abs(aim - x) < 8 && m->tick % 12 < 3 && luck(m, p, m->tick / 12, 100) >= lazy) b |= BTN_A;
    return b;
}
// Its form (0144): about 1/8 better or worse a step at aiming (miss), throwing when it can (lazy) and stepping aside from bells (careful)
static int cpu(const void *state, const Match *m, int p) { int f = cpu_form(m, p); return plan(state, m, p, 8 - f, 40 - f * 5, 35 + f * 4, 0); }
// Line 0: everyone walks and throws. Line 1: seat 0 and 1 stand behind walls. Line 2: everyone plays
static int demo(const void *state, const Match *m, int p, int line) { return plan(state, m, p, 6, 30, 70, line == 1 && p < 2); }

// The results' fun line (0140): who knocked the most bells away, or how often bells bonked someone
static int fun(const void *state, const Match *m, char *t, int size) {
    const Invaders *g = state;
    int top = -1, tie = 0;
    for (int p = 0; p < MAXP; p++) if (m->who[p] < 10 && g->swats[p] > 0) {
        if (top < 0 || g->swats[p] > g->swats[top]) { top = p; tie = 0; } else if (g->swats[p] == g->swats[top]) tie = 1;
    }
    if (top >= 0 && !tie && g->swats[top] >= 2) snprintf(t, size, "%s hit %d bells away", names[m->who[top]], g->swats[top]);
    else if (g->knocked >= 2) snprintf(t, size, "Bells bonked people %d times", g->knocked);
    else return 0;
    return 1;
}

static const Endless forever = { "Stop the ornaments!", { "+: Move. A: Throw a snowball", "Hide from bells behind walls", "Each wave comes a bit faster" }, "ornaments", 1, 1 };
const GameDef game_invaders = { "Ornament Attack", "Pop 3 waves of ornaments!", { "+: Move. A: Throw a snowball", "Hide from bells behind walls", "Don't let them reach the snow!" },
                                10, 1, SONG_AVALANCHE, GAME(Invaders), start, step, draw, TEAMS_NO, icon, demo, cpu, &forever, .unused = BTN_B,
                                .own = "popped", .fun = fun };
