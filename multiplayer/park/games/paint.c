// Paint the Snow: the snow takes your color where you walk. The most snow after 60 seconds wins.
// A throws a paint snowball: a small splat. Hit someone and it's a big one: they slide back, and for a couple of seconds
// they are covered in your paint, so wherever they walk they paint for you! Their own snowballs stay their own color.
// Power-ups: star (big brush), skates (faster), present (paint bomb, a huge splat at once).
// The last 10 seconds it rains presents and the standings on top are hidden. Then the snow is counted.
// In teams a team has one color and one score, and the smaller team has a wider brush.
#include "../park.h"

enum { MAXW = 56, MAXH = 39, TILE = 4, TIME = 3600, SECRET = 600, COUNTING = 140, COUNT_TIME = 215, ITEMS = 4, FX = 10 };
enum { EDGE = 8, SPEED = 350, BRUSH = 6, BIGGER = 5, SPLAT = 11, BIG_SPLAT = 17, BOMB = 27, RELOAD = 90, FLY = 24, BALL_SPEED = 640, STUN = 24, COVERED = 144, SAFE = 210, POWER = 300, DROP = 40 };
enum { NONE, STAR, SKATES, PRESENT };
typedef struct {
    int32_t x, y, vx, vy;                               // in the field, ONE is a pixel; x, y is the feet
    int16_t reload, stun, safe, big, skates;            // frames left
    int8_t dx, dy, moving;                              // where they look
    int16_t covered, boss;                              // covered in their paint: frames left
    int32_t bx, by, bvx, bvy, fly;                      // their snowball, fly: frames left
} Painter;
typedef struct { int16_t x, y, kind, t; } Item;
typedef struct { int16_t x, y, r, got; int32_t tick; int8_t who, hit; } Fx;
typedef struct {
    int32_t w, h;                                       // the field in tiles: smaller with fewer people
    Painter p[MAXP];
    Item item[ITEMS];
    Fx fx[FX];
    int32_t next_fx, next_item, last_kind;
    int32_t tiles[MAXP];                                // how much snow every side has
    uint8_t tile[MAXH * MAXW];                          // 0 snow, else side + 1
} Paint;

// ---- rules
// A side is a seat, or a team (0 or 1) when playing in teams
static int side(const Match *m, int p) { return m->teams ? m->team[p] : p; }
static int playing(const Match *m, int s) { return m->teams ? s < 2 && team_count(m, s) : m->here[s]; }
static int covered(const Match *m, const Painter *a) { return a->covered && m->here[a->boss]; } // if the thrower left, it's over

static int paint(Paint *g, int s, int x, int y, int r) { // a round spot, in pixels. Returns how many tiles are new
    int got = 0, x1 = clampi((x + r) / TILE, 0, g->w - 1), y1 = clampi((y + r) / TILE, 0, g->h - 1);
    for (int ty = clampi((y - r) / TILE, 0, g->h); ty <= y1; ty++)
        for (int tx = clampi((x - r) / TILE, 0, g->w); tx <= x1; tx++) {
            int dx = tx * TILE + 2 - x, dy = ty * TILE + 2 - y;
            uint8_t *t = &g->tile[ty * MAXW + tx];
            if (*t == s + 1 || dx * dx + dy * dy > r * r + r) continue;
            if (*t) g->tiles[*t - 1]--;
            *t = s + 1;
            got++;
        }
    g->tiles[s] += got;
    return got;
}
static void splat(Paint *g, Match *m, int who, int x, int y, int r, int hit) {
    int got = paint(g, side(m, who), x, y, r);
    g->fx[g->next_fx] = (Fx){ x, y, r, got, m->tick + 1, who, hit };
    g->next_fx = (g->next_fx + 1) % FX;
}

static void start(void *state, Match *m) {
    Paint *g = state;
    g->w = m->players <= 2 ? 44 : m->players <= 4 ? 50 : 56;
    g->h = m->players <= 2 ? 31 : m->players <= 4 ? 35 : 39;
    g->next_item = 240;
    // everyone on a ring around the middle, in a random order
    int order[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) order[n++] = p;
    for (int i = n - 1; i > 0; i--) { int j = rnd(m, i + 1), t = order[i]; order[i] = order[j]; order[j] = t; }
    for (int i = 0; i < n; i++) {
        Painter *a = &g->p[order[i]];
        int c = icos(i * 256 / n + 128), s = isin(i * 256 / n + 128);
        a->x = (g->w / 2 + c * g->w * 3 / 8 / 256) * TILE * ONE; // on a tile corner, so everyone's first spot is as big
        a->y = (g->h / 2 + s * g->h * 3 / 8 / 256) * TILE * ONE;
        a->dx = c > 80 ? -1 : c < -80;
        a->dy = s > 80 ? -1 : s < -80;
        paint(g, side(m, order[i]), a->x / ONE, a->y / ONE, BRUSH);
    }
    for (int i = 0; i < n; i++) m->score[order[i]] = g->tiles[side(m, order[i])];
}

static void move(Paint *g, Painter *a, int held) {
    int dx = !!(held & BTN_RIGHT) - !!(held & BTN_LEFT), dy = !!(held & BTN_DOWN) - !!(held & BTN_UP);
    int speed = a->skates ? SPEED * 3 / 2 : SPEED;
    if (a->stun) dx = dy = 0;
    if (dx && dy) speed = speed * 181 / 256;
    a->moving = dx || dy;
    if (a->moving) {
        a->dx = dx; a->dy = dy;
        a->vx += (dx * speed - a->vx) / 6;
        a->vy += (dy * speed - a->vy) / 6;
    } else { a->vx = a->vx * 7 / 8; a->vy = a->vy * 7 / 8; }
    a->x = clampi(a->x + a->vx, EDGE * ONE, (g->w * TILE - EDGE) * ONE);
    a->y = clampi(a->y + a->vy, EDGE * ONE, (g->h * TILE - EDGE) * ONE);
}

static void push_apart(Paint *g, const Match *m) {
    int px[MAXP] = { 0 }, py[MAXP] = { 0 };
    for (int p = 0; p < MAXP; p++)
        for (int q = p + 1; q < MAXP; q++) {
            if (!m->here[p] || !m->here[q]) continue;
            int dx = g->p[q].x - g->p[p].x, dy = g->p[q].y - g->p[p].y;
            if (abs(dx) >= 11 * ONE || abs(dy) >= 11 * ONE) continue;
            int d = isqrt((int64_t)dx * dx + dy * dy);
            if (d >= 11 * ONE) continue;
            if (!d) { dx = icos(m->tick * 8); dy = isin(m->tick * 8); d = 256; }
            int push = (11 * ONE - d) / 4;
            px[p] -= dx * push / d; py[p] -= dy * push / d;
            px[q] += dx * push / d; py[q] += dy * push / d;
        }
    for (int p = 0; p < MAXP; p++) {
        Painter *a = &g->p[p];
        if (!m->here[p]) continue;
        a->x = clampi(a->x + px[p], EDGE * ONE, (g->w * TILE - EDGE) * ONE);
        a->y = clampi(a->y + py[p], EDGE * ONE, (g->h * TILE - EDGE) * ONE);
    }
}

static void fly(Paint *g, Match *m, int p) {
    Painter *a = &g->p[p];
    if (!m->here[p]) a->fly = 0; // someone who left takes their snowball with them
    if (!a->fly) return;
    a->bx += a->bvx; a->by += a->bvy;
    int hit = 0, real = 0, wall = a->bx < 0 || a->by < 0 || a->bx >= g->w * TILE * ONE || a->by >= g->h * TILE * ONE;
    for (int q = 0; q < MAXP; q++) {
        Painter *b = &g->p[q];
        if (side(m, q) == side(m, p) || !m->here[q] || abs(b->x - a->bx) > 9 * ONE || abs(b->y - a->by) > 9 * ONE) continue;
        hit = 1;
        if (b->safe) continue; // hit a moment ago
        b->vx = a->bvx; b->vy = a->bvy;
        b->stun = STUN; b->safe = SAFE; b->covered = COVERED; b->boss = p;
        real = 1;
        sfx(m, SFX_HURT, q);
        sfx(m, SFX_POINT, p);
    }
    if (--a->fly && !hit && !wall) return;
    a->fly = 0;
    splat(g, m, p, clampi(a->bx / ONE, 0, g->w * TILE - 1), clampi(a->by / ONE, 0, g->h * TILE - 1), real ? BIG_SPLAT : SPLAT, real);
    sfx(m, SFX_SPLASH, p);
}

static void items(Paint *g, Match *m) {
    for (int i = 0; i < ITEMS; i++) {
        Item *it = &g->item[i];
        if (!it->kind || ++it->t < DROP) continue;
        int best = 13 * 13, who = -1; // the nearest one gets it
        for (int k = 0; k < MAXP; k++) {
            int p = (k + m->tick) % MAXP, dx = g->p[p].x / ONE - it->x, dy = g->p[p].y / ONE - it->y;
            if (m->here[p] && !g->p[p].stun && dx * dx + dy * dy < best) { best = dx * dx + dy * dy; who = p; }
        }
        if (who < 0) continue;
        if (it->kind == STAR) g->p[who].big = POWER;
        if (it->kind == SKATES) g->p[who].skates = POWER;
        if (it->kind == PRESENT) { splat(g, m, who, it->x, it->y, BOMB, 0); sfx(m, SFX_SMASH, EVERYONE); }
        else sfx(m, SFX_CATCH, who);
        it->kind = NONE;
    }
    if (--g->next_item > 0 || m->tick > TIME - 120) return;
    int rain = m->tick >= TIME - SECRET;
    g->next_item = rain ? 130 - 10 * m->players : 390 - 30 * m->players;
    for (int i = 0; i < ITEMS; i++) {
        Item *it = &g->item[i];
        if (it->kind) continue;
        int best = -1;
        for (int n = 0; n < 6; n++) { // of six spots, the one farthest from everyone
            int x = 14 + rnd(m, g->w * TILE - 28), y = 14 + rnd(m, g->h * TILE - 28), near = 1 << 20;
            for (int p = 0; p < MAXP; p++) {
                int dx = g->p[p].x / ONE - x, dy = g->p[p].y / ONE - y;
                if (m->here[p] && dx * dx + dy * dy < near) near = dx * dx + dy * dy;
            }
            for (int j = 0; j < ITEMS; j++) if (g->item[j].kind && abs(g->item[j].x - x) < 20 && abs(g->item[j].y - y) < 20) near = 0;
            if (near > best) { best = near; it->x = x; it->y = y; }
        }
        g->last_kind = (g->last_kind + rnd(m, 2)) % 3 + 1; // never the same twice in a row
        it->kind = rain ? PRESENT : g->last_kind;
        it->t = 0;
        sfx(m, SFX_GLINT, EVERYONE);
        return;
    }
}

static int most(const Paint *g, const Match *m) {
    int best = 0;
    for (int p = 0; p < MAXP; p++) if (playing(m, p) && g->tiles[p] > best) best = g->tiles[p];
    return best;
}

static int brush(const Match *m, int p) {
    int r = BRUSH;
    if (m->teams) { // three against two: the two paint one and a half times as wide
        int mine = team_count(m, m->team[p]), others = team_count(m, !m->team[p]);
        if (mine && others > mine) r = clampi(BRUSH * others / mine, BRUSH, 2 * BRUSH);
    }
    return r;
}

static void step(void *state, Match *m) {
    Paint *g = state;
    if (m->tick >= TIME) { // counting
        int t = m->tick - TIME;
        if (t < COUNTING && t > 30 && t % 8 == 0) sfx(m, SFX_SELECT, EVERYONE);
        if (t == COUNTING) for (int p = 0; p < MAXP; p++) if (m->here[p]) sfx(m, g->tiles[side(m, p)] == most(g, m) ? SFX_RECORD : SFX_BELLS, p);
        if (t >= COUNT_TIME) m->over = 1;
        return;
    }
    for (int p = 0; p < MAXP; p++) {
        Painter *a = &g->p[p];
        if (!m->here[p]) continue;
        if (a->reload) a->reload--;
        if (a->stun) a->stun--;
        if (a->safe) a->safe--;
        if (a->big) a->big--;
        if (a->skates) a->skates--;
        if (a->covered) a->covered--;
        move(g, a, m->held[p]);
        // holding A works too: it throws as soon as the next ball is ready
        if ((m->held[p] & BTN_A) && !a->reload && !a->stun) {
            int v = a->dx && a->dy ? BALL_SPEED * 181 / 256 : BALL_SPEED;
            a->bx = a->x; a->by = a->y; a->bvx = a->dx * v; a->bvy = a->dy * v;
            a->fly = FLY;
            a->reload = RELOAD;
            sfx(m, SFX_WHOOSH, p);
        }
    }
    push_apart(g, m);
    for (int k = 0; k < MAXP; k++) { // the first seat rotates, so every seat sometimes paints last
        int p = (k + (m->tick >> 3)) % MAXP;
        const Painter *a = &g->p[p];
        if (m->here[p]) paint(g, side(m, covered(m, a) ? a->boss : p), a->x / ONE, a->y / ONE, brush(m, p) + (a->big ? BIGGER : 0));
    }
    for (int k = 0; k < MAXP; k++) fly(g, m, (k + m->tick) % MAXP);
    items(g, m);
    for (int p = 0; p < MAXP; p++) m->score[p] = g->tiles[side(m, p)];
    int left = TIME - 1 - m->tick;
    if (left == SECRET) { g->next_item = 20; sfx(m, SFX_BELLS, EVERYONE); }
    else if (left && left < SECRET && left % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
    else if (!left) sfx(m, SFX_GO, EVERYONE);
}

// ---- picture
static const char *const skate[] = {
    "..kkkkk.....", "..kRRRk.....", "..kwwRk.....", "..kRRRk.....", "..kwwRkkk...", "..kRRRRRRkk.", "..kRRRRRRRRk", "..kkkkkkkkkk", "...ek...ek..", ".kEEEEEEEEEk", "..kkkkkkkkk.",
};
static const char *const crown[] = { "k..k..k", "kkkYkkk", "kYkYkYk", "kYYYYYk", "kyyyyyk", "kkkkkkk" };

static int mix(int a, int b, int n) { // n of 8 parts b
    int r = (a >> 11) * (8 - n) + (b >> 11) * n, g = (a >> 5 & 63) * (8 - n) + (b >> 5 & 63) * n, l = (a & 31) * (8 - n) + (b & 31) * n;
    return r >> 3 << 11 | g >> 3 << 5 | l >> 3;
}

static int member(const Match *m, int s) { // someone of this side, for the color
    if (m->teams) for (int p = 0; p < MAXP; p++) if (m->team[p] == s) return p;
    return s;
}

static void draw_field(const Paint *g, const Match *m, int ox, int oy) {
    int base[MAXP + 1], light[MAXP + 1], dark[MAXP + 1];
    base[0] = RGB(232, 240, 248); light[0] = RGB(248, 252, 248); dark[0] = RGB(200, 216, 240);
    for (int p = 0; p < MAXP; p++) {
        int c = color_of(m, member(m, p));
        base[p + 1] = mix(c, 0xFFFF, 2);
        light[p + 1] = mix(c, 0xFFFF, 4);
        dark[p + 1] = mix(c, shade_of(m, member(m, p)), 4);
    }
    for (int y = 0; y < g->h; y++)
        for (int x = 0; x < g->w; x++) {
            const uint8_t *t = &g->tile[y * MAXW + x];
            int c = *t, px = ox + x * TILE, py = oy + y * TILE, bits = (x * 37 + y * 101 + x * y * 7) & 15;
            rect(px, py, TILE, TILE, base[c]);
            if (bits == 3) rect(px + 1, py + 1, 2, 1, light[c]); // snow texture
            else if (bits == 9) rect(px + 2, py + 2, 1, 1, dark[c]);
            else if (bits == 12) rect(px, py + 2, 1, 1, light[c]);
            if (!c) continue;
            // a light edge on top, a darker one on the other sides, round corners
            int up = y ? t[-MAXW] : c, down = y < g->h - 1 ? t[MAXW] : c, left = x ? t[-1] : c, right = x < g->w - 1 ? t[1] : c;
            if (left != c) rect(px, py, 1, TILE, dark[c]);
            if (right != c) rect(px + 3, py, 1, TILE, dark[c]);
            if (up != c) rect(px, py, TILE, 1, light[c]);
            if (down != c) rect(px, py + 3, TILE, 1, dark[c]);
            if (up != c && up == left) { rect(px, py, 2, 1, base[up]); rect(px, py + 1, 1, 1, base[up]); }
            if (up != c && up == right) { rect(px + 2, py, 2, 1, base[up]); rect(px + 3, py + 1, 1, 1, base[up]); }
            if (down != c && down == left) { rect(px, py + 3, 2, 1, base[down]); rect(px, py + 2, 1, 1, base[down]); }
            if (down != c && down == right) { rect(px + 2, py + 3, 2, 1, base[down]); rect(px + 3, py + 2, 1, 1, base[down]); }
        }
}

static void draw_around(const Paint *g, const Match *m, int ox, int oy) { // night snow, trees, and a fence with lights
    static const uint16_t bulbs[4] = { RGB(248, 72, 72), RGB(248, 216, 64), RGB(88, 216, 104), RGB(104, 176, 248) };
    int w = g->w * TILE, h = g->h * TILE;
    fill(RGB(48, 64, 120));
    for (int i = 0; i < 90; i++) rect(i * 67 % GW, 18 + i * 41 % 162, 1 + i % 2, 1, RGB(80, 104, 168));
    if (ox >= 20) for (int i = 0; i < 8; i++) {
        static const uint8_t what[4] = { 0, 1, 4, 1 };
        int side = i & 1, at = ox >= 30 ? 14 : 8;
        sprite(&art_obstacles, what[(i / 2 + side) & 3], side ? GW - at : at, 38 + i / 2 * 40, side);
    }
    rect(ox - 4, oy - 4, w + 8, h + 9, RGB(24, 32, 64));
    rect(ox - 3, oy - 3, w + 6, h + 6, RGB(160, 184, 224));
    for (int i = 0; i * 8 <= w; i++) {
        int c = bulbs[(i + m->tick / 30) & 3];
        rect(ox + i * 8 - 1, oy - 3, 2, 2, c); rect(ox + i * 8 - 1, oy + h + 1, 2, 2, c);
    }
    for (int i = 1; i * 8 < h; i++) {
        int c = bulbs[(i + m->tick / 30) & 3];
        rect(ox - 3, oy + i * 8 - 1, 2, 2, c); rect(ox + w + 1, oy + i * 8 - 1, 2, 2, c);
    }
}

static void draw_hud(const Paint *g, const Match *m, int me) {
    char t[40];
    int my = me < 0 ? -1 : side(m, me), left = clampi((TIME - m->tick + 59) / 60, 0, 60), x = 34, w = 200;
    rect(0, 0, GW, 15, RGB(24, 32, 64));
    rect(x - 1, 3, w + 2, 10, RGB(8, 8, 24));
    if (TIME - m->tick > SECRET && me >= 0 && m->here[me] && covered(m, &g->p[me])) { // you're working for someone else
        const Painter *a = &g->p[me];
        snprintf(t, sizeof t, "%d", left);
        text(16, 8, t, WHITE);
        rect(x, 4, w, 8, shade_of(m, a->boss));
        snprintf(t, sizeof t, "Oops! You paint for %s!", names[m->who[a->boss]]);
        text(x + w / 2, 8, t, WHITE);
    } else if (TIME - m->tick > SECRET) {
        int all = g->w * g->h, sum = 0, best = most(g, m);
        snprintf(t, sizeof t, "%d", left);
        text(16, 8, t, WHITE);
        rect(x, 4, w, 8, RGB(232, 240, 248));
        for (int p = 0; p < MAXP; p++) {
            if (!playing(m, p)) continue;
            int a = x + sum * w / all, b = x + (sum + g->tiles[p]) * w / all;
            sum += g->tiles[p];
            rect(a, 4, b - a, 8, color_of(m, member(m, p)));
            rect(a, 10, b - a, 2, shade_of(m, member(m, p)));
            if (p == my && b - a > 2) frame(a, 4, b - a, 8, 0xFFFF);
            if (m->tick > 120 && g->tiles[p] == best && b - a > 8) art(crown, 6, (a + b) / 2, 8, 0);
        }
    } else { // wrapped up like a present
        for (int i = 0; i < w; i++) for (int y = 0; y < 8; y++) rect(x + i, 4 + y, 1, 1, (i + y + m->tick / 4) / 6 & 1 ? RGB(240, 240, 248) : RGB(208, 40, 56));
        if (left > 8) {
            rect(x + 50, 2, 100, 12, RGB(24, 32, 64));
            text(x + w / 2, 8, "Present rain!", YELLOW);
        } else if (left) {
            int near = left * 60 - (TIME - m->tick);
            disc(x + w / 2, 8, 10 + (near < 8), 8, RGB(24, 32, 64));
            sprite(&art_count, clampi(left, 1, 10) - 1, x + w / 2, 8, 0);
        }
        text(16, 8, "???", YELLOW);
    }
}

static void draw_count(const Paint *g, const Match *m, int me) {
    int my = me < 0 ? -1 : side(m, me), n = m->teams ? playing(m, 0) + playing(m, 1) : count_here(m), h = (n * 15 + 46) / 8 * 8, x = 16, y = 98 - h / 2, t = m->tick - TIME, best = most(g, m), all = g->w * g->h, row = y + 33;
    int now = clampi(best * (t - 30) / (COUNTING - 30), 0, best); // everyone's bar grows just as fast, the longest one goes on
    char s[20];
    box(x, y, 208, h);
    text(120, y + 16, t < COUNTING ? "Counting the snow..." : "The most snow!", t < COUNTING ? DARK : RED);
    for (int p = 0; p < MAXP; p++) {
        if (!playing(m, p)) continue;
        int have = g->tiles[p] < now ? g->tiles[p] : now, won = t >= COUNTING && g->tiles[p] == best, len = best ? have * 78 / best : 0;
        person_tag(m, member(m, p), x + 14, row, -1);
        text_at(x + 21, row, m->teams ? p ? "Blue" : "Red" : names[m->who[p]], p == my ? RED : DARK);
        rect(x + 73, row - 5, 80, 10, RGB(56, 48, 64));
        rect(x + 74, row - 4, 78, 8, RGB(232, 240, 248));
        rect(x + 74, row - 4, len, 8, won && t / 6 & 1 ? mix(color_of(m, member(m, p)), 0xFFFF, 4) : color_of(m, member(m, p)));
        rect(x + 74, row + 2, len, 2, shade_of(m, member(m, p)));
        if (won) art(crown, 6, x + 113, row - (t / 8 & 1), 0);
        snprintf(s, sizeof s, "%d.%d%%", have * 100 / all, have * 1000 / all % 10);
        text(x + 179, row, s, won ? RED : DARK);
        row += 15;
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Paint *g = state;
    char s[20];
    int ox = (GW - g->w * TILE) / 2, oy = 20 + (156 - g->h * TILE) / 2, best = most(g, m);
    for (int i = 0; i < FX; i++) if (g->fx[i].r == BOMB && m->tick - g->fx[i].tick < 12) oy += m->tick / 2 & 1 ? 1 : -1; // the ground shakes
    draw_around(g, m, ox, oy);
    draw_field(g, m, ox, oy);
    for (int i = 0; i < ITEMS; i++) {
        const Item *it = &g->item[i];
        if (!it->kind) continue;
        int x = ox + it->x, y = oy + it->y, up = it->t < DROP ? (DROP - it->t) * (DROP - it->t) / 14 : it->t / 16 & 1;
        disc(x, y + 4, 10, 6, RGB(40, 48, 88)); disc(x, y + 4, 9, 5, it->t / 8 & 1 ? RGB(248, 232, 120) : 0xFFFF);
        if (it->kind == STAR) sprite(&art_ornaments, 21, x, y - 3 - up, 0);
        if (it->kind == SKATES) art(skate, 11, x, y - 3 - up, 0);
        if (it->kind == PRESENT) sprite(&art_present, 0, x, y - 3 - up, 0);
    }
    // drops flying out of every splat
    for (int i = 0; i < FX; i++) {
        const Fx *f = &g->fx[i];
        int age = m->tick - f->tick;
        if (!f->r || age < 0 || age > 18) continue;
        for (int k = 0; k < 10; k++) {
            int d = f->r * (6 + age) / 18 + k % 3 * 2, x = ox + f->x + icos(k * 26 + i * 9) * d / 256, y = oy + f->y + isin(k * 26 + i * 9) * d / 256 - age * (18 - age) / 12;
            int r = age < 8 ? 2 : 1;
            disc(x, y, r, r, shade_of(m, f->who)); rect(x - r + 1, y - r + 1, r, r, color_of(m, f->who));
        }
    }
    draw_hud(g, m, me); // before the people, so your arrow is never behind it
    // people, the lowest on the screen in front
    int order[MAXP], n = 0;
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        int i = n++;
        for (; i && g->p[order[i - 1]].y > g->p[p].y; i--) order[i] = order[i - 1];
        order[i] = p;
    }
    for (int i = 0; i < n; i++) {
        int p = order[i];
        const Painter *a = &g->p[p];
        int x = ox + a->x / ONE, y = oy + a->y / ONE - 5, f = a->dx ? MINI_SIDE : a->dy < 0 ? MINI_UP : MINI_DOWN;
        if (a->stun) { f = MINI_HIT; x += a->stun / 2 & 1; }
        else if (a->reload > RELOAD - 12) f = MINI_THROW + (a->dx ? 2 : a->dy < 0);
        else if (a->moving && !a->skates && m->tick < TIME) f += walk_frame(m->tick);
        int wet = covered(m, a), wide = (a->big ? 4 : 0) + (brush(m, p) - BRUSH) / 2;
        disc(x, y + 5, 11 + wide, 6 + wide / 2, RGB(24, 24, 48));
        disc(x, y + 5, 10 + wide, 5 + wide / 2, a->big && m->tick / 4 & 1 ? RGB(248, 224, 48) : wet ? color_of(m, a->boss) : 0xFFFF);
        if (a->skates && a->moving) for (int k = -1; k < 2; k++) { // wind
            int wx = x - a->dx * 13 + (a->dy ? k * 5 : 0), wy = y + 1 - a->dy * 12 + (a->dx ? k * 5 : 0), l = 4 + (m->tick / 3 + k) % 3;
            line(wx, wy, wx - a->dx * l, wy - a->dy * l, 0xFFFF);
        }
        mini(m, p, f, x, y, a->dx < 0, me);
        if (wet) { // a blob of paint on their head, dripping
            int c = color_of(m, a->boss), d = shade_of(m, a->boss), drip = m->tick / 6 % 4;
            disc(x, y - 6, 7, 4, RGB(24, 24, 48)); disc(x, y - 6, 6, 3, c); rect(x - 3, y - 8, 3, 1, 0xFFFF);
            rect(x - 6, y - 4, 2, 3 + drip, c); rect(x + 4, y - 4, 2, 6 - drip, c); rect(x + 1, y - 3, 2, 2, d);
        }
        if (!m->teams && p != me && g->tiles[side(m, p)] == best && m->tick > 120 && TIME - m->tick > SECRET) art(crown, 6, x, y - 11, 0);
        if (p == me && a->reload && m->tick < TIME) { // the next snowball
            rect(x - 8, y + 13, 16, 4, RGB(24, 24, 48)); rect(x - 7, y + 14, 14 * (RELOAD - a->reload) / RELOAD, 2, 0xFFFF);
        }
    }
    for (int p = 0; p < MAXP; p++) {
        const Painter *a = &g->p[p];
        if (!a->fly || !m->here[p] || m->tick >= TIME) continue;
        int x = ox + a->bx / ONE, y = oy + a->by / ONE, up = 5 + a->fly * (FLY - a->fly) / 16;
        disc(x, y, 4, 2, RGB(64, 72, 112));
        disc(x, y - up, 4, 4, RGB(24, 24, 48)); disc(x, y - up, 3, 3, color_of(m, p)); rect(x - 2, y - up - 2, 2, 2, 0xFFFF);
    }
    for (int i = 0; i < FX; i++) { // "Splat!" for everyone, your new tiles for you
        const Fx *f = &g->fx[i];
        int age = m->tick - f->tick, x = clampi(ox + f->x, 24, GW - 24), y = clampi(oy + f->y - 18 - age / 3, 24, GH);
        if (!f->r || age < 0 || age > 36) continue;
        if (f->r == BOMB) text(x, y, "Boom!", YELLOW);
        else if (f->hit) text(x, y, "Splat!", WHITE);
        else if (f->who == me && f->got) { snprintf(s, sizeof s, "+%d", f->got); text(x, y, s, WHITE); }
    }
    if (m->tick >= TIME + 30) draw_count(g, m, me);
}

const GameDef game_paint = { "Paint the Snow", "Color the most snow in 60 seconds", { "+: Walk to paint", "A: Throw paint at someone", "Hit? Then they paint for you!" },
                             8, 0, SONG_FLAPPY, GAME(Paint), start, step, draw, TEAMS_CAN };
