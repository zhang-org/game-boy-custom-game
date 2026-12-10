// Paint the Snow: the snow takes your color where you walk. The most snow after 60 seconds wins.
// A throws a paint snowball: a small splat. Hit someone and it's a big one: they slide back, and for a moment they are
// covered in your paint, so wherever they walk they paint for you! Their own snowballs and presents stay their own color.
// Until they stop blinking after that, snowballs fly right past them.
// Power-ups: star (big brush), skates (faster), present (paint bomb, a huge splat at once).
// The last 10 seconds it rains presents (with a smaller splat) and the standings on top are hidden. Then the snow is counted.
// In teams a team has one color and one score, and the smaller team has a wider brush. The results list how much snow
// each person painted (paint someone covered in yours puts down counts for you).
// The field grows with more people (up to 10). When it's bigger than the picture a camera follows you, and who is off the picture
// shows at its edge, in their color.
#include "../park.h"

enum { MAXW = 80, MAXH = 56, TILE = 4, TIME = 3600, SECRET = 600, COUNTING = 140, COUNT_TIME = 215, ITEMS = 6, FX = 10 };
enum { EDGE = 8, SPEED = 350, BRUSH = 6, BIGGER = 5, SPLAT = 11, BIG_SPLAT = 17, BOMB = 27, RAIN_BOMB = 22, RELOAD = 90, SOON = 8, FLY = 30, BALL_SPEED = 512, STUN = 24, COVERED = 110, SAFE = 210, POWER = 300, DROP = 40 };
enum { NONE, STAR, SKATES, PRESENT };
enum { MISSED, HIT, BOOM, BIG_BRUSH, FAST }; // what an Fx says
typedef struct {
    int32_t x, y, vx, vy;                               // in the field, ONE is a pixel; x, y is the feet
    int16_t reload, stun, safe, big, skates;            // frames left
    int8_t dx, dy, moving, turn;                        // where they look. turn: see move()
    int16_t covered, boss;                              // covered in their paint: frames left
    int16_t soon;                                       // A was just pressed: frames left
    int32_t bx, by, bvx, bvy, fly;                      // their snowball, fly: frames left
} Painter;
typedef struct { int16_t x, y, kind, t; } Item;
typedef struct { int16_t x, y, r, got; int32_t tick; int16_t who, what; } Fx; // r 0: only words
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

static int paint(Paint *g, Match *m, int who, int x, int y, int r) { // a round spot of who's paint, in pixels. Returns how many tiles are new
    int s = side(m, who), got = 0, x1 = clampi((x + r) / TILE, 0, g->w - 1), y1 = clampi((y + r) / TILE, 0, g->h - 1);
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
    m->own[who] += got; // for the results in teams: how much snow each person painted (painted over later or not)
    return got;
}
static void splat(Paint *g, Match *m, int who, int x, int y, int r, int what) {
    int got = r ? paint(g, m, who, x, y, r) : 0;
    g->fx[g->next_fx] = (Fx){ x, y, r, got, m->tick + 1, who, what };
    g->next_fx = (g->next_fx + 1) % FX;
}

static void start(void *state, Match *m) {
    Paint *g = state;
    int k = m->players; // about as much snow for everyone: 2 to 4 people fit on the picture, more scroll
    g->w = k <= 2 ? 44 : k <= 4 ? 50 : k <= 6 ? 64 : k <= 8 ? 72 : 80;
    g->h = k <= 2 ? 31 : k <= 4 ? 35 : k <= 6 ? 44 : k <= 8 ? 50 : 56;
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
        paint(g, m, order[i], a->x / ONE, a->y / ONE, BRUSH);
    }
    for (int i = 0; i < n; i++) { m->score[order[i]] = g->tiles[side(m, order[i])]; m->own[order[i]] = 0; } // the first spot is a gift: it isn't anyone's painting
}

// They looked diagonally and hold only one of those two directions now: probably letting go of both
static int letting_go(const Painter *a, int held) {
    int dx = !!(held & BTN_RIGHT) - !!(held & BTN_LEFT), dy = !!(held & BTN_DOWN) - !!(held & BTN_UP);
    return a->dx && a->dy && (dy ? !dx && dy == a->dy : dx == a->dx);
}
static void move(Paint *g, Painter *a, int held) {
    int dx = !!(held & BTN_RIGHT) - !!(held & BTN_LEFT), dy = !!(held & BTN_DOWN) - !!(held & BTN_UP);
    int speed = a->skates ? SPEED * 3 / 2 : SPEED;
    if (a->stun) dx = dy = 0;
    if (dx && dy) speed = speed * 181 / 256;
    a->moving = dx || dy;
    if (a->moving) {
        if (!letting_go(a, held) || ++a->turn > 5) { a->dx = dx; a->dy = dy; a->turn = 0; } // they look and throw diagonally for 5 more frames, like in Snow Fort
        a->vx += (dx * speed - a->vx) / 6;
        a->vy += (dy * speed - a->vy) / 6;
    } else { a->vx = a->vx * 7 / 8; a->vy = a->vy * 7 / 8; a->turn = 0; }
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
    int hit = 0, wall = a->bx < 0 || a->by < 0 || a->bx >= g->w * TILE * ONE || a->by >= g->h * TILE * ONE;
    for (int q = 0; q < MAXP; q++) {
        Painter *b = &g->p[q];
        if (side(m, q) == side(m, p) || !m->here[q] || b->safe || abs(b->x - a->bx) > 9 * ONE || abs(b->y - a->by) > 9 * ONE) continue;
        hit = 1;
        b->vx = a->bvx; b->vy = a->bvy;
        b->stun = STUN; b->safe = SAFE; b->covered = COVERED; b->boss = p;
        sfx(m, SFX_HURT, q);
        sfx(m, SFX_POINT, p);
    }
    if (--a->fly && !hit && !wall) return;
    a->fly = 0;
    splat(g, m, p, clampi(a->bx / ONE, 0, g->w * TILE - 1), clampi(a->by / ONE, 0, g->h * TILE - 1), hit ? BIG_SPLAT : SPLAT, hit ? HIT : MISSED);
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
        if (it->kind == PRESENT) { splat(g, m, who, it->x, it->y, m->tick < TIME - SECRET ? BOMB : RAIN_BOMB, BOOM); sfx(m, SFX_SMASH, EVERYONE); }
        else {
            if (it->kind == STAR) g->p[who].big = POWER; else g->p[who].skates = POWER;
            splat(g, m, who, it->x, it->y, 0, it->kind == STAR ? BIG_BRUSH : FAST);
            sfx(m, SFX_CATCH, who);
        }
        it->kind = NONE;
    }
    if (--g->next_item > 0 || m->tick > TIME - 120) return;
    int rain = m->tick >= TIME - SECRET;
    g->next_item = rain ? 130 - 10 * m->players : 390 - 30 * m->players;
    for (int i = 0; i < (m->players <= 4 ? 4 : ITEMS); i++) { // more room: more of them at once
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

static int painter(const Paint *g, const Match *m, int p) { return covered(m, &g->p[p]) ? g->p[p].boss : p; } // whose paint and brush p walks with
static int brush(const Paint *g, const Match *m, int p) {
    int r = BRUSH;
    if (m->teams) { // three against two: the two paint twice as wide. Just enough: the three also throw more
        int mine = team_count(m, m->team[p]), others = team_count(m, !m->team[p]);
        if (mine && others > mine) r = clampi(BRUSH * (2 * others - mine) / mine, BRUSH, 3 * BRUSH);
    }
    return r + (g->p[p].big ? BIGGER : 0);
}

static void step(void *state, Match *m) {
    Paint *g = state;
    if (m->tick >= TIME) { // counting
        int t = m->tick - TIME;
        if (t < COUNTING && t > 30 && t % 8 == 0) sfx(m, SFX_SELECT, EVERYONE);
        if (t == COUNTING) for (int p = 0; p < MAXP; p++) if (m->here[p]) sfx(m, g->tiles[side(m, p)] == most(g, m) ? SFX_RECORD : SFX_AWW, p);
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
        if (m->pressed[p] & BTN_A) a->soon = SOON + 1; else if (a->soon) a->soon--; // a tap just before the ball is ready counts
        // holding A works too: it throws as soon as the next ball is ready
        if ((m->held[p] & BTN_A || a->soon) && !a->reload && !a->stun) {
            a->soon = 0;
            int v = a->skates ? BALL_SPEED * 5 / 4 : BALL_SPEED; // on skates you'd catch up with it
            if (a->dx && a->dy) v = v * 181 / 256;
            a->bx = a->x; a->by = a->y; a->bvx = a->dx * v; a->bvy = a->dy * v;
            a->fly = FLY;
            a->reload = RELOAD;
            sfx(m, SFX_WHOOSH, p);
        }
    }
    push_apart(g, m);
    for (int k = 0; k < MAXP; k++) { // the first seat rotates, and the order turns around: of any two people each paints last as often
        int turn = m->tick >> 3, p = ((turn & 1 ? MAXP - 1 - k : k) + (turn >> 1)) % MAXP;
        int who = painter(g, m, p);
        if (m->here[p]) paint(g, m, who, g->p[p].x / ONE, g->p[p].y / ONE, brush(g, m, who));
    }
    for (int k = 0; k < MAXP; k++) fly(g, m, (k + m->tick) % MAXP);
    items(g, m);
    for (int p = 0; p < MAXP; p++) m->score[p] = g->tiles[side(m, p)];
    int left = TIME - 1 - m->tick;
    if (left == SECRET) { g->next_item = 20; sfx(m, SFX_BELLS, EVERYONE); }
    else if (left && left < SECRET && left % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
    else if (!left) sfx(m, SFX_WHISTLE, EVERYONE);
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

#define BAR(x, y, w, h) (x) | (y) << 2, (w) | (h) << 3
static const uint8_t pattern[8][4] = { // two little bars on every other tile
    { BAR(0, 1, 4, 1) }, { BAR(1, 1, 1, 1) }, { BAR(1, 0, 1, 4) }, { 0 }, { BAR(1, 0, 1, 3), BAR(0, 1, 3, 1) }, { BAR(1, 1, 2, 2) }, { BAR(0, 0, 2, 1), BAR(2, 1, 2, 1) }, { BAR(1, 1, 1, 1), BAR(3, 3, 1, 1) },
};
static void draw_field(const Paint *g, const Match *m, int ox, int oy) {
    int base[MAXP + 1], light[MAXP + 1], dark[MAXP + 1];
    base[0] = RGB(232, 240, 248); light[0] = RGB(248, 252, 248); dark[0] = RGB(200, 216, 240);
    for (int p = 0; p < MAXP; p++) {
        int c = color_of(m, member(m, p));
        base[p + 1] = mix(c, 0xFFFF, 2);
        light[p + 1] = mix(c, 0xFFFF, 4);
        dark[p + 1] = mix(c, shade_of(m, member(m, p)), 4);
    }
    int x0 = clampi(-ox / TILE, 0, g->w), x1 = clampi((GW - ox) / TILE + 1, 0, g->w), y0 = clampi((15 - oy) / TILE, 0, g->h), y1 = clampi((GH - oy) / TILE + 1, 0, g->h); // only what's on the picture
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            const uint8_t *t = &g->tile[y * MAXW + x];
            int c = *t, px = ox + x * TILE, py = oy + y * TILE, bits = (x * 37 + y * 101 + x * y * 7) & 15;
            rect(px, py, TILE, TILE, base[c]);
            if (c && (x + y) & 1) { // every color has its own pattern, for who can't tell red from green
                const uint8_t *q = pattern[(m->teams ? c * 2 - 2 : c - 1) % 8];
                for (int i = 0; i < 4; i += 2) if (q[i + 1]) rect(px + (q[i] & 3), py + (q[i] >> 2), q[i + 1] & 7, q[i + 1] >> 3, mix(base[c], dark[c], 5));
            } else if (c) ;
            else if (bits == 3) rect(px + 1, py + 1, 2, 1, light[c]); // snow texture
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
    static const uint8_t what[4] = { 0, 1, 4, 1 };
    if (w > 224) for (int i = 0; i * 40 < h + 40; i++) for (int side = 0; side < 2; side++) // a big field: trees all around it, they scroll with it
        sprite(&art_obstacles, what[(i + side) & 3], side ? ox + w + 16 : ox - 16, oy + 18 + i * 40, side);
    else if (ox >= 20) for (int i = 0; i < 8; i++) {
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

static const Match both = { .teams = 1, .team = { 0, 1 } }; // to ask for the colors of the teams themselves, even an empty one

// In teams: Hockey's top bar. Each team's name in its color, "(you)" on yours, its share of the snow, and the clock between.
static void draw_team_bar(const Paint *g, const Match *m, int me, int left) {
    char t[24];
    int hidden = TIME - m->tick <= SECRET, all = g->w * g->h, my = me >= 0 ? m->team[me] : -1;
    rect(0, 0, GW, 15, RGB(24, 32, 64));
    for (int i = 0; i < 2; i++) {
        int bx = i ? GW - 100 : 0;
        rect(bx, 0, 100, 13, shade_of(&both, i));
        rect(bx, 0, 100, 2, color_of(&both, i));
        snprintf(t, sizeof t, "%s%s", i ? "Blue" : "Red", i == my ? " (you)" : "");
        text(i ? GW - 64 : 36, 8, t, i == my ? YELLOW : WHITE);
        if (hidden) snprintf(t, sizeof t, "?%%");
        else snprintf(t, sizeof t, "%d%%", g->tiles[i] * 100 / all);
        text(i ? GW - 16 : 84, 8, t, hidden ? YELLOW : WHITE);
    }
    if (!hidden) { // a thin line under it: how much of the snow each team has
        int a = g->tiles[0] * GW / all, b = g->tiles[1] * GW / all;
        rect(0, 13, GW, 2, RGB(232, 240, 248));
        rect(0, 13, a, 2, color_of(&both, 0));
        rect(GW - b, 13, b, 2, color_of(&both, 1));
        snprintf(t, sizeof t, "%d", left);
        text(120, 8, t, WHITE);
    } else { // wrapped up like a present, with the countdown in the middle
        for (int i = 0; i < 40; i++) for (int y = 0; y < 13; y++) rect(100 + i, y, 1, 1, (i + y + m->tick / 4) / 6 & 1 ? RGB(240, 240, 248) : RGB(208, 40, 56));
        if (left > 8) {
            rect(70, 15, 100, 12, RGB(24, 32, 64));
            text(120, 21, "Present rain!", YELLOW);
        } else if (left) {
            int near = left * 60 - (TIME - m->tick);
            disc(120, 7, 10 + (near < 8), 8, RGB(24, 32, 64));
            sprite(&art_count, clampi(left, 1, 10) - 1, 120, 7, 0);
        }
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
    } else if (m->teams) {
        draw_team_bar(g, m, me, left);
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
    int my = me < 0 ? -1 : side(m, me), n = m->teams ? playing(m, 0) + playing(m, 1) : count_here(m), step = n > 8 ? 13 : 15, h = (n * step + 46) / 8 * 8, x = 16, y = 98 - h / 2, t = m->tick - TIME, best = most(g, m), all = g->w * g->h, row = y + 33;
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
        row += step;
    }
}

// Everything that stands, falls or flies is drawn from the back to the front, by where it is (or comes down) on the ground
enum { A_PERSON, AN_ITEM, A_BALL, A_DROP };
typedef struct { int16_t y; uint8_t what, i, k; } Thing;
static int add(Thing *list, int n, int y, int what, int i, int k) {
    int at = n;
    for (; at && list[at - 1].y > y; at--) list[at] = list[at - 1]; // just as low: always in the same order
    list[at] = (Thing){ y, what, i, k };
    return n + 1;
}
static int look_x(const Painter *a, int ox) { return ox + a->x / ONE + (a->stun / 2 & 1); }
static void spot(const Paint *g, int ox, int oy, int x, int y, int rx, int ry, int c) { // a disc that stays on the field
    for (int dy = -ry; dy <= ry; dy++) {
        int w = isqrt(rx * rx * (ry * ry - dy * dy) / (ry * ry)), l = clampi(x - w, ox, GW), r = clampi(x + w + 1, 0, ox + g->w * TILE);
        if (y + dy >= oy && y + dy < oy + g->h * TILE) rect(l, y + dy, r - l, 1, c);
    }
}
static void draw_ground(const Paint *g, const Match *m, int ox, int oy, int me) { // what lies on the snow, so it's never over anyone's feet
    for (int i = 0; i < ITEMS; i++) {
        const Item *it = &g->item[i];
        if (it->kind) { disc(ox + it->x, oy + it->y + 4, 10, 6, RGB(40, 48, 88)); disc(ox + it->x, oy + it->y + 4, 9, 5, it->t / 8 & 1 ? RGB(248, 232, 120) : 0xFFFF); }
    }
    for (int pass = 0; pass < 3; pass++) for (int p = 0; p < MAXP; p++) { // the dark edges, the brushes, the rings
        const Painter *a = &g->p[p];
        if (!m->here[p]) continue;
        int x = look_x(a, ox), y = oy + a->y / ONE, who = painter(g, m, p), big = g->p[who].big, wide = (brush(g, m, who) - BRUSH) * 2 / 3;
        if (big && big < 60 && m->tick / 5 & 1) wide = 0; // almost over
        if (pass == 0) spot(g, ox, oy, x, y, 11 + wide, 6 + wide / 2, RGB(24, 24, 48));
        else if (pass == 1) spot(g, ox, oy, x, y, 10 + wide, 5 + wide / 2, big && m->tick / 4 & 1 ? RGB(248, 224, 48) : covered(m, a) ? color_of(m, a->boss) : 0xFFFF);
        else { ellipse(x, y + 1, 9, 4, shade_of(m, p)); ellipse(x, y, 9, 4, color_of(m, p)); ellipse(x, y, 8, 3, color_of(m, p)); } // like mini()
    }
    if (me >= 0 && m->here[me] && g->p[me].reload && m->tick < TIME) { // your next snowball
        const Painter *a = &g->p[me];
        int x = look_x(a, ox), y = oy + a->y / ONE;
        rect(x - 8, y + 8, 16, 4, RGB(24, 24, 48)); rect(x - 7, y + 9, 14 * (RELOAD - a->reload) / RELOAD, 2, m->held[me] & BTN_A && m->tick / 4 & 1 ? RGB(248, 96, 96) : 0xFFFF);
    }
    for (int p = 0; p < MAXP; p++) if (g->p[p].fly && m->here[p] && m->tick < TIME) spot(g, ox, oy, ox + g->p[p].bx / ONE, oy + g->p[p].by / ONE, 5, 2, RGB(64, 72, 112));
}
static int has_crown(const Paint *g, const Match *m, int p, int me) { return !m->teams && p != me && g->tiles[side(m, p)] == most(g, m) && m->tick > 120 && TIME - m->tick > SECRET; }
static void draw_person(const Paint *g, const Match *m, int p, int ox, int oy, int me) {
    const Painter *a = &g->p[p];
    int x = look_x(a, ox), y = oy + a->y / ONE - 5, f = a->dx ? MINI_SIDE : a->dy < 0 ? MINI_UP : MINI_DOWN, wet = covered(m, a);
    if (a->stun) f = MINI_HIT;
    else if (a->reload > RELOAD - 12) f = MINI_THROW + (a->dx ? 2 : a->dy < 0);
    else if (a->moving && !a->skates && m->tick < TIME) f += walk_frame(m->tick);
    if (a->skates && a->moving && (a->skates > 60 || m->tick / 5 & 1)) for (int k = -1; k < 2; k++) { // wind
        int wx = x - a->dx * 13 - a->dy * k * 5, wy = y + 1 - a->dy * 12 + a->dx * k * 5, l = 4 + (m->tick / 3 + k + 3) % 3;
        line(wx, wy, wx - a->dx * l, wy - a->dy * l, 0xFFFF);
    }
    sprite(&art_mini[m->who[p]], f, x, y, a->dx < 0);
    if (a->safe && !wet && (m->tick & 7) < 3) sprite_flat(&art_mini[m->who[p]], f, x, y, a->dx < 0, 0xFFFF); // can't be hit
    if (wet) { // a blob of paint on their head, dripping
        int c = color_of(m, a->boss), d = shade_of(m, a->boss), drip = m->tick / 6 % 4;
        disc(x, y - 6, 7, 4, RGB(24, 24, 48)); disc(x, y - 6, 6, 3, c); rect(x - 3, y - 8, 3, 1, 0xFFFF);
        rect(x - 6, y - 4, 2, 3 + drip, c); rect(x + 4, y - 4, 2, 6 - drip, c); rect(x + 1, y - 3, 2, 2, d);
    }
    if (has_crown(g, m, p, me)) art(crown, 6, x, y - 11, 0);
}
static int ball_up(const Painter *a) { return 5 + a->fly * (FLY - a->fly) / 16; }
static void draw_ball(const Match *m, int p, int x, int y) { disc(x, y, 6, 6, RGB(24, 24, 48)); disc(x, y, 5, 5, 0xFFFF); disc(x, y, 4, 4, color_of(m, p)); rect(x - 2, y - 2, 2, 2, 0xFFFF); }

// The camera. A field for 2 to 4 people fits on the picture; a bigger one follows you (or, if you watch, who has the most snow)
static void camera(const Paint *g, const Match *m, int me, int *ox, int *oy) {
    int w = g->w * TILE, h = g->h * TILE, see = me >= 0 && m->here[me] ? me : -1;
    *ox = (GW - w) / 2; *oy = 20 + (156 - h) / 2;
    if (w <= 224 && h <= 156) return;
    for (int p = 0; p < MAXP && see < 0; p++) if (m->here[p] && g->tiles[side(m, p)] == most(g, m)) see = p;
    if (see < 0) return;
    *ox = clampi(120 - g->p[see].x / ONE, GW - w - 10, 10);
    *oy = clampi(100 - g->p[see].y / ONE, GH - h - 8, 23);
}
static int on_picture(int x, int y) { return x > -4 && x < GW + 4 && y > 18 && y < GH + 8; }
// people outside the picture: a face in their color at the edge, pointing at them. The nearest first, never on top of each other
static void draw_badges(const Paint *g, const Match *m, int ox, int oy, int me) {
    int bx[MAXP], by[MAXP], n = 0, tried = me >= 0 ? 1 << me : 0;
    for (;;) {
        int best = -1, near = 1 << 30, clear = 1;
        for (int p = 0; p < MAXP; p++) {
            int px = look_x(&g->p[p], ox), py = oy + g->p[p].y / ONE - 5, d = (px - 120) * (px - 120) + (py - 97) * (py - 97);
            if (!m->here[p] || tried >> p & 1 || on_picture(px, py) || d > near) continue;
            best = p; near = d;
        }
        if (best < 0) return;
        tried |= 1 << best;
        int px = look_x(&g->p[best], ox), py = oy + g->p[best].y / ONE - 5, x = clampi(px, 12, GW - 13), y = clampi(py, 28, GH - 12), a = iatan(py - y, px - x);
        for (int i = 0; i < n; i++) if (abs(bx[i] - x) < 17 && abs(by[i] - y) < 17) clear = 0;
        if (!clear) continue;
        bx[n] = x; by[n++] = y;
        int c = color_of(m, best);
        for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 7; i++) { // a small arrow
            int r = (6 - i) / 2 + !pass;
            disc(x + icos(a) * (i + 6) / 256, y + isin(a) * (i + 6) / 256, r, r, pass ? c : RGB(24, 24, 48));
        }
        disc(x, y, 9, 9, RGB(24, 24, 48)); disc(x, y, 8, 8, c);
        Sheet head = art_mini[m->who[best]]; // the top of the person looking at you
        head.h = 11;
        sprite(&head, 0, x, y, 0);
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Paint *g = state;
    char s[20];
    Thing list[2 * MAXP + ITEMS + FX * 10];
    int ox, oy, n = 0;
    camera(g, m, me, &ox, &oy);
    for (int i = 0; i < FX; i++) if (g->fx[i].what == BOOM && m->tick - g->fx[i].tick < 12) oy += m->tick / 2 & 1 ? 1 : -1; // the ground shakes
    draw_around(g, m, ox, oy);
    draw_field(g, m, ox, oy);
    draw_ground(g, m, ox, oy, me);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) n = add(list, n, g->p[p].y / ONE, A_PERSON, p, 0);
    for (int i = 0; i < ITEMS; i++) if (g->item[i].kind) n = add(list, n, g->item[i].y, AN_ITEM, i, 0);
    for (int p = 0; p < MAXP; p++) if (g->p[p].fly && m->here[p] && m->tick < TIME) n = add(list, n, g->p[p].by / ONE, A_BALL, p, 0);
    for (int i = 0; i < FX; i++) { // drops flying out of every splat
        const Fx *f = &g->fx[i];
        int age = m->tick - f->tick;
        if (f->r && age >= 0 && age <= 18) for (int k = 0; k < 10; k++) n = add(list, n, f->y + isin(k * 26 + i * 9) * (f->r * (6 + age) / 18 + k % 3 * 2) / 256, A_DROP, i, k);
    }
    for (int j = 0; j < n; j++) {
        int i = list[j].i, k = list[j].k, y = oy + list[j].y;
        if (list[j].what == A_PERSON) draw_person(g, m, i, ox, oy, me);
        else if (list[j].what == AN_ITEM) {
            const Item *it = &g->item[i];
            int x = ox + it->x, up = it->t < DROP ? (DROP - it->t) * (DROP - it->t) / 14 : it->t / 16 & 1;
            if (it->kind == STAR) sprite(&art_ornaments, 21, x, y - 3 - up, 0);
            if (it->kind == SKATES) art(skate, 11, x, y - 3 - up, 0);
            if (it->kind == PRESENT) sprite(&art_present, 0, x, y - 3 - up, 0);
        } else if (list[j].what == A_BALL) draw_ball(m, i, ox + g->p[i].bx / ONE, y - ball_up(&g->p[i]));
        else {
            const Fx *f = &g->fx[i];
            int age = m->tick - f->tick, r = age < 8 ? 2 : 1, x = ox + f->x + icos(k * 26 + i * 9) * (f->r * (6 + age) / 18 + k % 3 * 2) / 256;
            y -= age * (18 - age) / 12;
            disc(x, y, r, r, shade_of(m, f->who)); rect(x - r + 1, y - r + 1, r, r, color_of(m, f->who));
        }
    }
    draw_badges(g, m, ox, oy, me);
    draw_hud(g, m, me); // over what flies, but never over a crown or your arrow
    for (int p = 0; p < MAXP; p++) if (m->here[p] && oy + g->p[p].y / ONE < 35 && has_crown(g, m, p, me)) art(crown, 6, look_x(&g->p[p], ox), oy + g->p[p].y / ONE - 16, 0);
    if (me >= 0 && m->here[me]) {
        const Painter *a = &g->p[me];
        int feet = oy + a->y / ONE, ball = oy + a->by / ONE - ball_up(a);
        sprite(&art_arrow, m->tick / 16 & 1, look_x(a, ox), feet - 19, 0);
        if (a->fly && m->tick < TIME && ball > 20 && ball < feet - 12) draw_ball(m, me, ox + a->bx / ONE, ball); // thrown up: your arrow doesn't hide it
    }
    const Fx *say = 0; // words only for what you did, and only the newest: with 8 people the snow is busy enough
    for (int i = 0; i < FX; i++) {
        const Fx *f = &g->fx[i];
        if (f->tick && f->who == me && m->tick - f->tick <= 36 && (f->what || f->got) && (!say || f->tick >= say->tick)) say = f;
    }
    if (say) {
        static const char *const words[] = { "", "Splat!", "Boom!", "Big brush!", "Fast skates!" };
        if (say->what) snprintf(s, sizeof s, "%s", words[say->what]); else snprintf(s, sizeof s, "+%d", say->got);
        int half = text_width(s) / 2 + 2, y = oy + g->p[me].y / ONE, up = (m->tick - say->tick) / 6; // above your arrow, or below you
        text(clampi(ox + g->p[me].x / ONE, half, GW - half), y < 58 ? y + 22 - up : y - 32 - up, s, say->what > HIT ? YELLOW : WHITE);
    }
    if (m->tick >= TIME + 30) {
        shade(0, 15, GW, GH - 15, RGB(24, 32, 64), 20);
        draw_count(g, m, me);
    }
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // someone walks and leaves a red stripe, next to a big blue splat
    static const int8_t drop[5][3] = { { -10, -6, 2 }, { 7, -8, 3 }, { 8, 5, 2 }, { -9, 6, 3 }, { 1, 10, 2 } };
    int red = RGB(240, 72, 72), dark = RGB(160, 24, 40), blue = RGB(72, 128, 248), navy = RGB(32, 64, 160), cx = x + 36, cy = y + 13, hop = tick / 20 & 1;
    rect(x, y, 48, 32, RGB(240, 246, 252));
    for (int e = 1; e >= 0; e--) { // e: the dark edge
        disc(cx, cy, 8 + e, 8 + e, e ? navy : blue);
        for (int i = 0; i < 5; i++) disc(cx + drop[i][0], cy + drop[i][1], drop[i][2] + e, drop[i][2] + e, e ? navy : blue);
    }
    rect(cx - 4, cy - 5, 4, 2, 0xFFFF);
    disc(x + 20, y + 24, 6, 6, dark); rect(x, y + 18, 20, 13, dark); disc(x + 20, y + 24, 5, 5, red); rect(x, y + 19, 20, 11, red);
    for (int i = 0; i < 3; i++) rect(x + (i * 7 + 20 - tick / 6 % 7) % 14, y + 21 + i * 3, 3, 1, RGB(255, 168, 160));
    sprite(&art_mini[ADAM], MINI_SIDE + walk_frame(tick), x + 18, y + 17 - hop, 0);
}

static int go(int dx, int dy) { return (dx > 3 ? BTN_RIGHT : dx < -3 ? BTN_LEFT : 0) | (dy > 3 ? BTN_DOWN : dy < -3 ? BTN_UP : 0); }
// Everyone walks to where the snow isn't theirs yet. Line 1 and 2: seat 0 walks up to someone and throws, the others don't.
static int demo(const void *state, const Match *m, int p, int line) {
    static const int8_t way[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };
    const Paint *g = state;
    const Painter *a = &g->p[p];
    int x = a->x / ONE, y = a->y / ONE, best = -1, b = 0, near = 1 << 20, fx = 0, fy = 0;
    if (line > 0 ? !p : line < 0) for (int q = 0; q < MAXP; q++) { // the nearest one who can be hit
        int dx = g->p[q].x / ONE - x, dy = g->p[q].y / ONE - y;
        if (m->here[q] && side(m, q) != side(m, p) && !g->p[q].safe && dx * dx + dy * dy < near) { near = dx * dx + dy * dy; fx = dx; fy = dy; }
    }
    if (near < (line > 0 ? 1 << 20 : 50 * 50) && a->reload < 30 && !a->stun) {
        int in_line = abs(fx) < 6 || abs(fy) < 6 || abs(abs(fx) - abs(fy)) < 6;
        b = abs(fx) < 6 ? go(0, fy) : abs(fy) < 6 ? go(fx, 0) : go(fx, fy);
        return b | (in_line && near < 46 * 46 && !a->reload && !letting_go(a, b) ? BTN_A : 0);
    }
    b = m->held[p] & BTN_A && a->reload > RELOAD - 14 ? BTN_A : 0; // long enough to see it on the buttons
    if ((m->tick + p * 5) % 20 && m->held[p] & 15) return (m->held[p] & 15) | b;
    for (int k = 0; k < 8; k++) {
        int v = way[k][0] == a->dx && way[k][1] == a->dy ? 4 : 0;
        for (int i = 2; i < 14; i++) for (int s = -1; s < 2; s++) {
            int tx = x / TILE + way[k][0] * i - way[k][1] * s, ty = y / TILE + way[k][1] * i + way[k][0] * s;
            if (tx > 0 && ty > 0 && tx < g->w - 1 && ty < g->h - 1) v += g->tile[ty * MAXW + tx] == side(m, painter(g, m, p)) + 1 ? 0 : i < 8 ? 2 : 1;
        }
        if (v > best) { best = v; fx = way[k][0] * 9; fy = way[k][1] * 9; }
    }
    return go(fx, fy) | b;
}

// ---- a CPU player. It decides again a few times a second and holds its buttons until then, like a person.
// Weak on purpose (decision 0129): it often stands and looks around, picks its way loosely and rarely chases anyone,
// so someone playing for the first time beats it about half the time
enum { IDLE = 35, NOISE = 60, CHASE = 30 }; // percent of half-seconds it stands, how loosely it picks a way, how often it goes after someone
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u; // not m->seed: that changes with every rnd()
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int cpu(const void *state, const Match *m, int p) {
    static const int8_t way[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };
    const Paint *g = state;
    const Painter *a = &g->p[p];
    int k = (m->tick + p * 5) % 10, x = a->x / ONE, y = a->y / ONE, near = 1 << 20, fx = 0, fy = 0, mine = side(m, p);
    if (m->tick >= TIME) return 0;
    if (k) return k < 7 ? m->held[p] : m->held[p] & 15;
    unsigned form = luck(m, p, 99, 0);
    int all = 0, sides = 0; // ahead of the others: it gets lazy
    for (int s = 0; s < MAXP; s++) if (playing(m, s)) { all += g->tiles[s]; sides++; }
    int lead = all ? clampi((g->tiles[mine] * sides - all) * 25 / all, -5, 18) : 0;
    if (a->stun || (int)luck(m, p, 1, m->tick / 30) < IDLE + lead) return 0; // looks around for a moment
    for (int q = 0; q < MAXP; q++) { // the nearest one it can hit
        int dx = g->p[q].x / ONE - x, dy = g->p[q].y / ONE - y;
        if (m->here[q] && side(m, q) != mine && !g->p[q].safe && dx * dx + dy * dy < near) { near = dx * dx + dy * dy; fx = dx; fy = dy; }
    }
    if (near < 52 * 52 && a->reload < 10 && luck(m, p, 2, m->tick / 60) < CHASE - form / 4) { // go and get them
        int ax = abs(fx), ay = abs(fy), line = ax < 8 || ay < 8 || abs(ax - ay) < 8;
        int b = ax < 8 ? go(0, fy) : ay < 8 ? go(fx, 0) : go(fx, fy);
        return b | (line && !a->reload && !letting_go(a, b) && luck(m, p, 3, m->tick) < 60 ? BTN_A : 0);
    }
    for (int i = 0; i < ITEMS; i++) { // a present, if it's the nearest one to it, more or less
        const Item *it = &g->item[i];
        int dx = it->x - x, dy = it->y - y, d = abs(dx) + abs(dy), go_on = it->kind && it->t > 15 && d < 110 && luck(m, p, it->x, it->y) < 60;
        for (int q = 0; q < MAXP && go_on; q++) if (q != p && m->here[q] && abs(g->p[q].x / ONE - it->x) + abs(g->p[q].y / ONE - it->y) < d - 15) go_on = 0;
        if (go_on) return d < 12 ? m->held[p] & 15 : go(dx, dy);
    }
    if ((m->tick + p * 5) % 20 && m->held[p] & 15) return m->held[p] & 15;
    int best = -1, boss = side(m, painter(g, m, p)), now = -1;
    fx = fy = 0;
    for (int i = 0; i < 8; i++) if (way[i][0] == a->dx && way[i][1] == a->dy) now = i;
    int tx = (int)luck(m, p, 4, m->tick / 150) * g->w * TILE / 100 - x, ty = (int)luck(m, p, 5, m->tick / 150) * g->h * TILE / 100 - y; // it likes some part of the field
    for (int i = 0; i < 8; i++) { // where is the most snow that isn't ours?
        int turn = now < 0 ? 0 : abs((i - now + 12) % 8 - 4), v = (turn == 4 ? 0 : turn == 0 ? 16 : 8) + (way[i][0] * tx + way[i][1] * ty > 0 ? 6 : 0) + luck(m, p, 10 + i, m->tick / 20) * (NOISE + form / 8) / 100;
        for (int j = 2; j < 16; j++) for (int s = -1; s < 2; s++) {
            int cx = x / TILE + way[i][0] * j - way[i][1] * s, cy = y / TILE + way[i][1] * j + way[i][0] * s;
            if (cx > 0 && cy > 0 && cx < g->w - 1 && cy < g->h - 1) v += g->tile[cy * MAXW + cx] == boss + 1 ? 0 : j < 8 ? 2 : 1;
        }
        if (v > best) { best = v; fx = way[i][0] * 9; fy = way[i][1] * 9; }
    }
    return go(fx, fy);
}

// The results page: how much of the snow is yours (in teams, your team's)
static int result(const void *state, const Match *m, int p, char *t, int size) {
    const Paint *g = state;
    int all = g->w * g->h, have = all ? g->tiles[side(m, p)] : 0;
    if (!all) return 0;
    snprintf(t, (size_t)size, "%d.%d%%", have * 100 / all, have * 1000 / all % 10);
    return 1;
}

const GameDef game_paint = { "Paint the Snow", "Color the most snow!", { "+: Walk to paint", "A: Throw paint at someone", "Hit them: they paint for you!" },
                             10, 0, SONG_FLAPPY, GAME(Paint), start, step, draw, TEAMS_CAN, icon, demo, cpu, .result = result, .unused = BTN_B, .own = "spots" };
