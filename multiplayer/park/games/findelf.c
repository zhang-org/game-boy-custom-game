// Find the Elf (versus, 0132): a crowd of elves, and a wanted poster at the top: "Red hat and a cookie". Everyone hunts
// the same poster with their own cursor. The first to press A on the right elf gets a point, and a new poster comes up
// with a bigger crowd. The first to find 3 elves wins.
// - Every poster has a bigger crowd (a few more with many people, 24 at most), from the 3rd poster some elves walk
//   around a little, and more of them look almost the same (the same hat, or the same thing in their hands).
// - Exactly one elf has the hat AND the thing on the poster.
// - A on a wrong elf: "Not me!", and your cursor is frozen for 2 seconds. A on just snow does nothing (a little puff).
// - No clock: the poster stays until someone finds the elf.
// - Fair start (0143), in every game, teams or not: while the poster comes up it covers the whole crowd (nobody can look
//   early), the cursors can't move, and everyone's cursor waits in the middle of the picture, all together. The hunt
//   starts when the cover goes away.
// - On your own screen your cursor has a dark and white edge and the others' are pale, so you always see yours.
// - Results: places by elves found (m->score), and next to them how many elves each person clicked (m->shown).
// - Teams (0142, .add_up): everyone hunts the same way, but the elves you find go in m->own and your team's score is its
//   people's elves added up (the room evens the teams with CPUs). The first team to 5 wins. The poster bar shows the two
//   teams' elves; the results page everyone's own. No best for the fewest clicks in teams.
#include "../park.h"

enum { WIN = 3, TEAM_WIN = 5, INTRO = 100, FOUND_T = 150, FROZEN = 120, SHAKE = 50 };
enum { MAXE = 32, HATS = 4, ITEMS = 4 };
enum { SPEED = 440 };                                 // the cursor, in ONEs a frame
enum { TOP = 38, BOTTOM = 162, LEFT = 4, RIGHT = 236 }; // the crowd's field; the cursor stays inside
enum { INTRO_P, HUNT, FOUND };
typedef struct {
    int32_t level, phase, t;                          // level: which poster, 0 the first. t: frames in this phase
    int32_t count, target, finder, zoom;              // zoom: always 2 (big elves); the crowd never goes above 24
    uint8_t hat[MAXE], item[MAXE], walks[MAXE], ph[MAXE];
    int16_t ex[MAXE], ey[MAXE];                       // where each elf stands (the middle), in pixels
    int32_t cx[MAXP], cy[MAXP];                       // cursors, in ONEs
    int16_t frozen[MAXP], wrong[MAXP], wrong_t[MAXP], misses[MAXP]; // misses: wrong elves on this poster
    int16_t puff[MAXP];                               // A on just snow: a little puff at your cursor, so you see it counted
    int32_t fast_t, fast_p;                           // the quickest find (frames after GO) and who (seat + 1, 0: nobody yet), for the results page (0140)
} Find;

static const char *const hat_name[HATS] = { "Red", "Blue", "Gold", "Pink" };
static const char *const item_name[ITEMS] = { "a cookie", "a present", "a candy cane", "a bell" };
static const char hat_light[HATS] = { 'R', 'B', 'Y', 'P' }, hat_dark[HATS] = { 'r', 'b', 'y', 'p' };

// ---- where the elves are. From the 3rd poster some walk a little to the side and back; the same in step() and draw()
static int amp(const Find *g) { return g->level >= 4 ? 7 : g->level >= 2 ? 5 : 0; }
static int wander(const Find *g, int i, int tick) {
    if (!g->walks[i] || !amp(g)) return 0;
    int per = 300, t = (tick + g->ph[i] * 5) % per, tri = t < per / 2 ? t : per - t; // 0 .. 150 .. 0
    return tri * 2 * amp(g) / (per / 2) - amp(g);
}
static int facing_left(const Find *g, int i, int tick) {
    if (!g->walks[i] || !amp(g)) return g->ph[i] & 1;
    return (tick + g->ph[i] * 5) % 300 >= 150;
}
static int elf_x(const Find *g, const Match *m, int i) { return g->ex[i] + wander(g, i, m->tick); }

// the elf under a point, the closest one, -1: none
static int elf_at(const Find *g, const Match *m, int x, int y) {
    int best = -1, far = 999;
    for (int i = 0; i < g->count; i++) {
        int dx = abs(x - elf_x(g, m, i)), dy = abs(y - g->ey[i]);
        if (dx <= 4 * g->zoom + 3 && dy <= 7 * g->zoom + 3 && dx + dy < far) { far = dx + dy; best = i; }
    }
    return best;
}
static int under(const Find *g, const Match *m, int p) { return elf_at(g, m, g->cx[p] / ONE, g->cy[p] / ONE); }

static void next_poster(Find *g, Match *m) {
    // never more than 24, so the elves always stay big (zoom 2): 4 rows of 6 at the most
    int people = count_here(m);
    g->count = clampi(8 + 2 * g->level + people / 2, 4, 24);
    int rows = g->count <= 9 ? 2 : g->count <= 16 ? 3 : 4, cols = (g->count + rows - 1) / rows;
    int cw = (RIGHT - LEFT) / cols, ch = (BOTTOM - TOP) / rows;
    g->zoom = 2;
    int th = rnd(m, HATS), ti = rnd(m, ITEMS), share = clampi(30 + g->level * 10, 30, 80); // percent of decoys that look half like the wanted elf
    g->target = rnd(m, g->count);
    for (int i = 0; i < g->count; i++) {
        int r = i / cols, c = i % cols, in_row = r == rows - 1 ? g->count - r * cols : cols;
        int x0 = LEFT + (RIGHT - LEFT - in_row * cw) / 2 + c * cw + cw / 2; // the last row is centered
        g->walks[i] = g->level >= 2 && rnd(m, 3) > 0;
        g->ph[i] = rnd(m, 60);
        int stagger = rows == 4 ? (r % 2 ? cw / 5 : -cw / 5) : 0; // 4 tight rows: every other row a little to the side, so
        x0 += stagger;                                              // an elf never stands right behind the one below
        int wamp = g->walks[i] ? amp(g) : 0, room = cw / 2 - 14 - wamp - abs(stagger);
        g->ex[i] = clampi(x0 + (room > 0 ? rnd(m, room * 2 + 1) - room : 0), LEFT + 14 + wamp, RIGHT - 14 - wamp);
        g->ey[i] = TOP + r * ch + ch / 2; // big elves: straight rows, no overlap
        if (i == g->target) { g->hat[i] = th; g->item[i] = ti; continue; }
        int h = rnd(m, HATS), k = rnd(m, ITEMS);
        if (rnd(m, 100) < share) { if (rnd(m, 2)) h = th; else k = ti; }
        if (h == th && k == ti) { if (rnd(m, 2)) h = (h + 1 + rnd(m, HATS - 1)) % HATS; else k = (k + 1 + rnd(m, ITEMS - 1)) % ITEMS; }
        g->hat[i] = h; g->item[i] = k;
    }
    for (int p = 0; p < MAXP; p++) g->frozen[p] = g->wrong_t[p] = g->misses[p] = g->puff[p] = 0, g->wrong[p] = -1;
    for (int p = 0; p < MAXP; p++) g->cx[p] = (LEFT + RIGHT) / 2 * ONE, g->cy[p] = (TOP + BOTTOM) / 2 * ONE; // everyone in the middle, together (0143)
    g->phase = INTRO_P;
    g->t = 0;
    g->finder = -1;
}

static void start(void *state, Match *m) { next_poster(state, m); } // it puts the cursors in the middle

static void move(Find *g, const Match *m, int p) {
    int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP);
    int speed = dx && dy ? SPEED * 7 / 10 : SPEED;
    g->cx[p] = clampi(g->cx[p] + dx * speed, LEFT * ONE, RIGHT * ONE);
    g->cy[p] = clampi(g->cy[p] + dy * speed, TOP * ONE, BOTTOM * ONE);
}
static int goal(const Match *m) { return m->teams ? TEAM_WIN : WIN; } // elves to win: yours, or in teams your team's added up
static int one_more(const Match *m) { // someone (a team) needs just one more elf
    for (int p = 0; p < MAXP; p++) if (m->here[p] && m->score[p] == goal(m) - 1) return 1;
    return 0;
}

static void step(void *state, Match *m) {
    Find *g = state;
    g->t++;
    for (int p = 0; p < MAXP; p++) {
        if (g->frozen[p]) g->frozen[p]--;
        if (g->wrong_t[p]) g->wrong_t[p]--;
        if (g->puff[p]) g->puff[p]--;
        if (m->here[p] && !g->frozen[p] && g->phase != INTRO_P) move(g, m, p); // not while the poster covers the crowd: everyone starts in the middle (0143)
    }
    if (g->phase == INTRO_P) {
        if (g->t == 1) sfx(m, one_more(m) ? SFX_WHISTLE : SFX_SELECT, EVERYONE);
        if (g->t < INTRO) return;
        g->phase = HUNT;
        g->t = 0;
        sfx(m, SFX_GO, EVERYONE);
    } else if (g->phase == HUNT) {
        int first = m->tick % MAXP; // two on the same frame: a different seat goes first every frame
        for (int k = 0; k < MAXP; k++) {
            int p = (first + k) % MAXP;
            if (!m->here[p] || g->frozen[p] || !(m->pressed[p] & BTN_A)) continue;
            int i = under(g, m, p);
            if (i < 0) { // just snow: only a puff and a blip, so you know the press counted
                g->puff[p] = 16;
                sfx(m, SFX_SELECT, p);
                continue;
            }
            m->shown[p]++; // the clicks on the results page
            if (i == g->target) {
                if (!g->fast_p || g->t < g->fast_t) { g->fast_t = g->t; g->fast_p = p + 1; }
                g->finder = p;
                if (m->teams) { m->own[p]++; team_sum(m); } else m->score[p]++;
                g->phase = FOUND;
                g->t = 0;
                sfx(m, SFX_PERFECT, p);
                sfx(m, SFX_CHEER, EVERYONE);
                return;
            }
            g->wrong[p] = i;
            g->wrong_t[p] = SHAKE;
            g->frozen[p] = FROZEN;
            g->misses[p]++;
            sfx(m, SFX_MISS, p);
        }
    } else if (g->t >= FOUND_T) {
        if (g->finder >= 0 && m->score[g->finder] >= goal(m)) { m->over = 1; return; }
        g->level++;
        next_poster(g, m);
    }
}

// ---- pictures
static const char *const elf_rows[] = {
    ".....ww..",
    "....khk..",
    "...kHHk..",
    "..kHHHHk.",
    ".kHHHHHhk",
    ".wwwwwww.",
    "tTTTTTTTt",
    ".TkTTTkT.",
    "..TTnTT..",
    "...TTT...",
    ".kGGGGGk.",
    "TGgGGGgGT",
    ".GnyYynG.",
    "..GG.GG..",
    "..kk.kk..",
};
static const char *const items[ITEMS][6] = {
    { ".NNN.", "NnNNN", "NNNnN", "NnNNN", ".NNN.", "....." },  // a cookie
    { ".Y.Y.", "..Y..", "BBYBB", "YYYYY", "BBYBB", "BBYBB" },  // a present
    { ".RwR.", "wR.wR", "Rw...", "wR...", "Rw...", "wR..." },  // a candy cane
    { "..n..", ".YYY.", ".YyY.", ".YYY.", "YYYYY", "..n.." },  // a bell
};
// art() made z times bigger: every letter becomes z x z
static void art_zoom(const char *const *src, int count, int cx, int cy, int flip, int z) {
    char rows[45][28];
    const char *r[45];
    int w = strlen(src[0]);
    for (int i = 0; i < count * z; i++) {
        for (int j = 0; j < w * z; j++) rows[i][j] = src[i / z][j / z];
        rows[i][w * z] = 0;
        r[i] = rows[i];
    }
    art(r, count * z, cx, cy, flip);
}
static void draw_elf(int hat, int item, int x, int y, int flip, int z) {
    char rows[15][10];
    const char *r[15];
    for (int i = 0; i < 15; i++) {
        for (int j = 0; j < 9; j++) {
            char c = elf_rows[i][j];
            rows[i][j] = c == 'H' ? hat_light[hat] : c == 'h' ? hat_dark[hat] : c;
        }
        rows[i][9] = 0;
        r[i] = rows[i];
    }
    art_zoom(r, 15, x, y, flip, z);
    art_zoom(items[item], 6, x + (flip ? -6 : 6) * z, y + 3 * z, 0, z);
}

enum { SNOW = RGB(226, 234, 246), INK = RGB(32, 24, 40) };
static void draw_field(void) {
    rect(0, 35, GW, 131, SNOW);
    for (int i = 0; i < 70; i++) { // a few bumps in the snow, always the same
        int x = (i * 97 + 13) % GW, y = 38 + (i * 53 + 7) % 124;
        rect(x, y, 3, 1, RGB(198, 212, 234));
    }
}
static int mix(int a, int b, int k) { // k of 32 of the way from color a to color b
    int r = ((a >> 11) * (32 - k) + (b >> 11) * k) / 32, gr = ((a >> 5 & 63) * (32 - k) + (b >> 5 & 63) * k) / 32, bl = ((a & 31) * (32 - k) + (b & 31) * k) / 32;
    return r << 11 | gr << 5 | bl;
}
// an arrow with its tip on x, y, so it hides little of the crowd. grow 1 and 2: an edge around it
static void arrow(int x, int y, int grow, int c) {
    for (int r = 0; r < 10 + grow * 2; r++) rect(x - grow, y + r - grow, r * 2 / 3 + 1 + grow * 2, 1, c);
    rect(x + 2 - grow, y + 10, 1 + grow * 2, 3 + grow, c);
}
// yours: dark and white edges, on top of everything. Everyone else's is pale on your screen (0132). Frozen: icy blue
static void draw_cursor(const Find *g, const Match *m, int p, int me) {
    int x = g->cx[p] / ONE, y = g->cy[p] / ONE, mine = p == me;
    int pale = me >= 0 && m->here[me] && !mine && !(g->phase == FOUND && p == g->finder);
    int fill = g->frozen[p] ? RGB(168, 208, 240) : color_of(m, p), edge = INK;
    if (pale) fill = mix(fill, SNOW, 18), edge = mix(edge, SNOW, 20);
    if (mine) { arrow(x, y, 2, INK); arrow(x, y, 1, RGB(248, 248, 248)); } else arrow(x, y, 1, edge);
    arrow(x, y, 0, fill);
    rect(x, y, 1, 1, edge);
    if (mine && g->frozen[p]) { // how long you still wait
        rect(x - 3, y + 17, 18, 4, INK);
        rect(x - 2, y + 18, g->frozen[p] * 16 / FROZEN, 2, RGB(168, 208, 240));
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Find *g = state;
    char t[48];
    draw_field();
    // the crowd, with a shadow each; everyone hops when the elf is found
    for (int i = 0; i < g->count; i++) {
        int x = elf_x(g, m, i), y = g->ey[i], hop = 0;
        if (g->phase == FOUND) hop = (g->t / 6 + i) % 4 < 2 ? 2 : 0;
        if (g->phase == FOUND && i == g->target) hop = g->t / 5 % 2 * 4;
        disc(x, y + 8 * g->zoom, 6 * g->zoom, 2 * g->zoom, RGB(190, 204, 228));
        int shake = 0;
        for (int p = 0; p < MAXP; p++) if (g->wrong_t[p] && g->wrong[p] == i) shake = (g->wrong_t[p] / 3 % 2) * 2 - 1;
        draw_elf(g->hat[i], g->item[i], x + shake, y - hop, facing_left(g, i, m->tick), g->zoom);
    }
    // the right one, when it's found
    if (g->phase == FOUND) {
        int x = elf_x(g, m, g->target), y = g->ey[g->target], r = 6 + 8 * g->zoom;
        ellipse(x, y, r, r, RGB(248, 208, 48)); ellipse(x, y, r + 1, r + 1, RGB(248, 208, 48));
        for (int k = 0; k < 4; k++) sprite(&art_stars, (g->t / 6 + k) % 3, x + isin(k * 64 + g->t * 2) * 18 / 256, y + icos(k * 64 + g->t * 2) * 18 / 256, 0);
    }
    // "Not me!" over a wrong one: only the 3 newest, one per elf, so a crowd of wrong presses doesn't hide the others
    for (int p = 0; p < MAXP; p++)
        if (g->wrong_t[p] && g->wrong[p] >= 0 && g->wrong[p] < g->count) {
            int newer = 0, again = 0;
            for (int q = 0; q < MAXP; q++) {
                if (q == p || !g->wrong_t[q]) continue;
                int is_newer = g->wrong_t[q] > g->wrong_t[p] || (g->wrong_t[q] == g->wrong_t[p] && q < p);
                newer += is_newer;
                if (is_newer && g->wrong[q] == g->wrong[p]) again = 1;
            }
            if (newer >= 3 || again) continue;
            int x = elf_x(g, m, g->wrong[p]), y = clampi(g->ey[g->wrong[p]] - 10 * g->zoom - 4, 44, GH);
            int w = text_width("Not me!") + 4;
            rect(x - w / 2, y - 6, w, 12, RGB(248, 240, 208));
            frame(x - w / 2, y - 6, w, 12, INK);
            text(x, y, "Not me!", RED);
        }
    // a puff of snow where someone pressed A on no elf
    for (int p = 0; p < MAXP; p++)
        if (m->here[p] && g->puff[p]) {
            int x = g->cx[p] / ONE, y = g->cy[p] / ONE, r = 2 + (16 - g->puff[p]) / 3;
            for (int k = 0; k < 4; k++) rect(x + (k & 1 ? r : -r) - 1, y + (k & 2 ? r : -r) - 1, 2, 2, RGB(248, 248, 248));
        }
    // the cursors: yours last, on top
    for (int p = 0; p < MAXP; p++) if (m->here[p] && p != me) draw_cursor(g, m, p, me);
    if (me >= 0 && m->here[me]) draw_cursor(g, m, me, me);

    // the wanted poster at the top, and everyone's elves found
    int th = g->hat[g->target], ti = g->item[g->target];
    rect(0, 0, GW, 32, RGB(120, 28, 40));
    rect(0, 30, GW, 5, RGB(72, 16, 24));
    rect(3, 2, 28, 27, INK);
    rect(4, 3, 26, 25, RGB(248, 240, 208));
    if (g->phase != INTRO_P || g->t >= 20) draw_elf(th, ti, 15, 16, 0, 1);
    else text(17, 16, "?", DARK);
    if (g->phase == INTRO_P && g->t < 20) snprintf(t, sizeof t, "Who is it this time?"); // the same moment as the big card's "?"
    else snprintf(t, sizeof t, "%s hat and %s", hat_name[th], item_name[ti]);
    text_at(36, 9, t, YELLOW);
    for (int b = 0; m->teams && b < 2; b++) { // teams: each team's elves added up, "3 of 5"
        int x = 41 + b * 78, y = 23, total = 0;
        for (int p = 0; p < MAXP; p++) if (m->team[p] == b && m->own[p] != OWN_NONE) total += m->own[p];
        snprintf(t, sizeof t, "%d of %d", total, TEAM_WIN);
        if (me >= 0 && m->here[me] && m->team[me] == b) { frame(x - 7, y - 7, text_width(t) + 22, 15, RGB(248, 248, 248)); frame(x - 6, y - 6, text_width(t) + 20, 13, RGB(248, 248, 248)); }
        disc(x, y, 5, 5, INK);
        disc(x, y, 4, 4, b ? RGB(56, 112, 232) : RGB(224, 56, 56));
        text_at(x + 8, y, t, total == TEAM_WIN - 1 ? YELLOW : WHITE);
    }
    for (int p = 0, k = 0; p < MAXP && !m->teams; p++) {
        if (!m->here[p]) continue;
        int x = 41 + k++ * 20, y = 23;
        if (p == me) { frame(x - 7, y - 7, 21, 15, RGB(248, 248, 248)); frame(x - 6, y - 6, 19, 13, RGB(248, 248, 248)); }
        disc(x, y, 5, 5, INK);
        disc(x, y, 4, 4, color_of(m, p));
        snprintf(t, sizeof t, "%d", (int)m->score[p]);
        text_at(x + 6, y, t, m->score[p] == WIN - 1 ? YELLOW : WHITE);
    }

    // the poster comes up big at the start, on a curtain that covers the whole crowd (0143): nobody can look early
    if (g->phase == INTRO_P) {
        rect(0, 35, GW, 131, RGB(120, 28, 40));
        for (int x = 0; x < GW; x += 16) { rect(x + 10, 35, 4, 131, RGB(96, 20, 32)); rect(x + 3, 35, 1, 131, RGB(150, 44, 56)); } // folds
        rect(0, 35, GW, 3, RGB(72, 16, 24));
        box(64, 56, 112, 88); // the middle of the crowd's field (35 to 166)
        text(120, 70, "Wanted!", DARK);
        disc(120, 100, 22, 22, SNOW);
        if (g->t >= 20) draw_elf(th, ti, 116, 100, 0, 2); // 116: the elf and the thing in its hand together are centred
        else text(120, 100, "?", DARK);
        snprintf(t, sizeof t, "%s hat and", hat_name[th]);
        if (g->t >= 20) { text(120, 126, t, DARK); text(120, 137, item_name[ti], DARK); } // "Blue hat and / a cookie", like the line at the top
    }

    // your own line at the bottom
    rect(0, 166, GW, 14, INK);
    if (me < 0 || !m->here[me]) return;
    const char *say = t;
    int ink = WHITE;
    if (g->phase == INTRO_P) say = g->level == 0 ? (m->teams ? "Find the elf! First team to 5" : "Find the elf! First to 3 wins") : m->score[me] == goal(m) - 1 ? (m->teams ? "One more elf for your team!" : "One more elf and you win!") : "A bigger crowd this time!";
    else if (g->phase == HUNT) {
        say = g->frozen[me] ? "Wrong elf! Wait a moment" : "A: That's the one!";
        if (g->frozen[me]) ink = RED;
    } else if (g->finder == me) {
        if (m->score[me] >= goal(m)) say = m->teams ? "Your team wins!" : "You win!"; else snprintf(t, sizeof t, m->teams ? "You found them! Team: %d of %d" : "You found them! %d of %d", (int)m->score[me], goal(m));
        ink = YELLOW;
    } else if (g->finder >= 0 && m->teams && m->score[g->finder] >= goal(m)) say = m->team[g->finder] == m->team[me] ? "Your team wins!" : m->team[g->finder] ? "The blue team wins!" : "The red team wins!";
    else if (g->finder >= 0) snprintf(t, sizeof t, m->score[g->finder] >= WIN ? "%s wins!" : "%s found them!", names[m->who[g->finder]]);
    text(120, 173, say, ink);
}

static void icon(int x, int y, int tick) { // a cursor glides over three elves and stops on the right one
    int t = tick % 180, cx;
    rect(x, y, 48, 32, RGB(226, 234, 246));
    rect(x, y, 48, 6, RGB(120, 28, 40));
    draw_elf(1, 1, x + 9, y + 19, 0, 1);
    draw_elf(0, 0, x + 24, y + 19, 0, 1);
    draw_elf(2, 3, x + 39, y + 20, 1, 1);
    cx = t < 60 ? x + 9 + t * 30 / 60 : t < 90 ? x + 39 - (t - 60) * 15 / 30 : x + 24;
    ellipse(cx, y + 18, 5, 5, RGB(32, 24, 40));
    ellipse(cx, y + 18, 4, 4, RGB(232, 48, 64));
    if (t >= 100 && t / 8 % 2) ellipse(x + 24, y + 19, 9, 9, RGB(248, 208, 48));
}

// ---- CPUs and the how-to's people. A CPU looks around the crowd for a while (longer in a big crowd), and one time
// in three it presses an elf that only looks half right first (frozen 2 s), then goes to the right one. Slow on purpose
static int luck(uint32_t seed, int a, int b, int n) { uint32_t h = (seed ^ a * 0x9E3779B1u ^ b * 0x85EBCA6Bu) * 0xC2B2AE35u; h = (h ^ h >> 15) * 0x27D4EB2Fu; return (int)((h ^ h >> 13) % (uint32_t)n); }
static int go_to(const Find *g, int p, int x, int y) { // close by, only small taps, like a person aiming
    int dx = x - g->cx[p] / ONE, dy = y - g->cy[p] / ONE;
    if (abs(dx) < 16 && abs(dy) < 16 && g->t % 4) return 0;
    return (dx > 2 ? BTN_RIGHT : dx < -2 ? BTN_LEFT : 0) | (dy > 2 ? BTN_DOWN : dy < -2 ? BTN_UP : 0);
}
static int press_on(const Find *g, const Match *m, int p, int i, int when) { // walk to elf i, and press A on them from frame `when` on
    int b = go_to(g, p, elf_x(g, m, i), g->ey[i]);
    if (under(g, m, p) == i && g->t >= when && g->t % 12 == 0) b = BTN_A;
    return b;
}
static int decoy(const Find *g, uint32_t s, int p) { // an elf that looks half right, -1: none
    int start = luck(s, p, 9, g->count);
    for (int k = 0; k < g->count; k++) {
        int i = (start + k) % g->count;
        if (i != g->target && (g->hat[i] == g->hat[g->target] || g->item[i] == g->item[g->target])) return i;
    }
    return -1;
}
static int look_around(const Find *g, const Match *m, uint32_t s, int p) { // drift from elf to elf, no A
    int i = luck(s, p, 20 + g->t / 100, g->count);
    return go_to(g, p, elf_x(g, m, i), g->ey[i] + 12);
}
// How good it is this game (0144): cpu_form() (f, -2 to 2) makes each step spot the elf about 1/8 sooner (or later)
static int cpu(const void *state, const Match *m, int p) {
    const Find *g = state;
    uint32_t s = m->seed + g->level * 977 + m->luck;
    if (g->phase != HUNT || g->frozen[p]) return g->phase == INTRO_P ? look_around(g, m, s, p) : 0;
    int seen = 120 + luck(s, p, 1, 240) + luck(s, p, 2, 240) + g->count * 10, f = cpu_form(m, p); // about 3 to 12 seconds
    seen -= f * seen / 8;
    if (g->t < seen) return look_around(g, m, s, p);
    int d = luck(s, p, 3, 3) ? -1 : decoy(g, s, p);   // one in three times a wrong guess first
    if (d >= 0 && !g->misses[p]) return press_on(g, m, p, d, seen);
    return press_on(g, m, p, g->target, seen + 30);
}
// Line 0: everyone looks around. Line 1: seat 0 goes to the right elf and presses A. Line 2: seat 1 presses a wrong one
static int demo(const void *state, const Match *m, int p, int line) {
    const Find *g = state;
    uint32_t s = m->seed + g->level * 977;
    if (g->phase != HUNT || g->frozen[p]) return g->phase == INTRO_P ? look_around(g, m, s, p) : 0;
    if (line == 1 && p == 0) return press_on(g, m, p, g->target, 0);
    if (line == 2 && p == 1 && !g->misses[p]) { int d = decoy(g, s, p); if (d >= 0) return press_on(g, m, p, d, 0); }
    if (line == -1 && g->t > 240 + p * 120) return press_on(g, m, p, g->target, 0);
    return look_around(g, m, s, p);
}

// Records (0140): the fewest clicks, only for the winner (who found all 3): fewer clicks without winning isn't a better game
static int clicks(const void *state, const Match *m, int p) { (void)state; return !m->teams && m->score[p] >= WIN ? m->shown[p] : 0; } // not in teams
// The results page (0140): the quickest find
static int fun(const void *state, const Match *m, char *t, int size) {
    const Find *g = state;
    if (!g->fast_p) return 0;
    int f = g->fast_t;
    snprintf(t, size, "Fastest find: %s, %d.%d s", names[m->who[g->fast_p - 1]], f / 60, f % 60 / 6);
    return 1;
}

const GameDef game_findelf = { "Find the Elf", "Be the first to find the elf!",
                               { "+: Move your cursor", "A: That's the one! First to 3", "Wrong elf: you wait 2 seconds" },
                               10, 0, SONG_VAULT, GAME(Find), start, step, draw, TEAMS_CAN, icon, demo, cpu,
                               .shows = SHOWS_NUMBER, .unit = "clicks", .unused = BTN_B,
                               .best_of = clicks, .best_low = 1, .best_unit = "clicks", .fun = fun,
                               .own = "found", .add_up = 1, .team_goal = "First team to find 5 elves!",
                               .team_how = { "+: Move your cursor", "A: That's the one! Team to 5", "Wrong elf: you wait 2 seconds" } };
