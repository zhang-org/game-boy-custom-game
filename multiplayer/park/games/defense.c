// Snowman Defense (together, + endless): grumpy yetis waddle in from the edge of the yard to knock over the big snowman.
// +: walk. A: throw a snowball the way you face (holding A keeps throwing); a yeti nearly in line is aimed at by itself.
// A snowball stops a yeti for a moment and pushes it back (a big one only a little: 0140). Yetis take 2 hits, little ones 1
// (but they're quicker), big ones 4.
// Sled yetis hold a sled in front of them: a snowball from the front just bounces off ("Clonk!"), so hit them from the side or
// the back (or while they wind up at the snowman, sled raised). That hit knocks the sled away: then it's a normal yeti.
// Purple yetis burst into 2 or 3 little ones when knocked out (the little ones are dizzy for a second first).
// A yeti that reaches the snowman winds up for a moment (a "!"), then knocks off one of the snowman's 5 hearts and runs off.
// Hit it while it winds up and the heart is saved. Five waves; waves 1 and 2 are busy from the start (0139), and 0144 made waves 2 to 5
// harder (they were too easy): more yetis, closer together, a bit quicker, and a stronger King who calls his helpers sooner.
// Wave 5 is the Yeti King: huge, with a health bar, and every few seconds he roars and helpers pop up from the snow.
// Snowballs don't stop or push him, he only flashes (0140), and once he winds up at the snowman he can't be stopped.
// Wave 3 or 4 has a twist, shown when it starts: "All little!", "Fast yetis!", "From the north only!" or "Big ones only!".
// Power-ups lie in the yard now and then (the first one is always cocoa). Whoever walks over one gets it for 10 seconds,
// shown over their head: cocoa (rapid fire, 3 times as fast), a snow shovel (3 snowballs in a fan), a big snowball (rolls
// through a line of yetis, 2 hits each). Some act at once: an ice crystal (rarer: every yeti stands still for 3 seconds),
// a heart for the snowman (rare, only when it lost one) and a snow helper (a little snowman that throws by itself for 15 s).
// Stars: the hearts that are left. Players are never hurt: the hard part is that yetis come from every side, so the crowd has to spread out.
// More people get more yetis, a little quicker, and a stronger King, so 10 people find it about as hard as 2 (endless just grows with the crowd).
// More people also find more power-ups.
// The yard grows with more people (a camera follows you), so the yetis come from farther away. Friends, yetis and the
// snowman that are off the picture show at its edge.
// At the end everyone's hits show on the picture, best first (the results page has only the stars).
// Endless: waves keep coming until the snowman falls. Every third wave gives it a heart back, every 10th wave is the Yeti King,
// and some waves from the 4th on have a twist ("All little!" is twice as many, quicker, in packs; "Big ones only!" is as many
// big ones as make the hits of a normal wave, two at once from opposite sides: 0141). From wave 7 the waves are 1.5 times
// longer and the yetis come closer together, from wave 9 they grow by one a wave (0141), and the yetis get quicker (up to 250%).
// From wave 7 (most waves after the first King) a wave has a shape that makes the crowd move, shown as it starts:
// big pushes (the wave in 3 groups, 4 from wave 13, 5 from wave 19, each from one side or corner after a red arrow and
// "From the left!"; from wave 12 the next push's arrow comes while the last push still walks in, from another side: 0141),
// escorts (sled yetis walk in front of a big or purple yeti, guarding it: go round to their side) or little packs (little
// yetis from one spot, pack after pack). Packs, escorts and pushes get one yeti bigger about every 5 waves (packs of 3 to 6;
// escorts of 3, then a 4th sled, then a second big or purple one behind, then another sled), and there are at least 3, 4 or 5 of them.
#include "../park.h"

enum { YETIS = 48, BALLS = 64, FXS = 24, POWS = 4, HELPERS = 6, HEARTS = 5, WAVES = 5 };
enum { WALK = 300, WALK_DIAG = 212, COOL = 20, RAPID = 7, BALL_SPEED = 768, LIFE = 37, RANGE = 110,  // speeds in 1/256 pixel a frame, times in frames
       WARN = 60, BONK = 50, DAZE = 26, BREAK = 150, FIRST_BREAK = 90, END = 230, TALLY = 40, SHAKE = 24, // END: the last picture, with everyone's hits from TALLY on
       POWER_TIME = 600, HELPER_TIME = 900, HELPER_COOL = 40, FREEZE_TIME = 180, POW_LIFE = 900, FIRST_POW = 240, // power-ups
       KING_CALL = 540, KING_BONK = 120, TWIST_SHOW = 120, PUSH_WARN = 100 }; // PUSH_WARN: the arrow shows this long before a big push
enum { LAZY_SEE = 4, LAZY_DAWDLE = 3, LAZY_LOOK = 2 }; // a CPU in a big crowd, for each person over 4: frames slower to see, % more dawdling and not looking
enum { NONE, NORMAL, LITTLE, BIG, SHIELD, SPLIT, KING };              // yetis
enum { P_NONE, P_RAPID, P_SHOVEL, P_BIG, P_FREEZE, P_HEART, P_HELPER }; // power-ups
enum { T_NONE, T_LITTLE, T_FAST, T_NORTH, T_BIG, TWISTS };            // wave twists
enum { S_NONE, S_PUSH, S_ESCORT, S_PACKS, SHAPES, S_PAIRS = SHAPES };  // endless wave shapes (0140): big pushes, escorts, little packs. S_PAIRS: "Big ones only!" (0141)
enum { BREATHER, FIGHT };
enum { FX_PUFF = 1, FX_SPLAT, FX_POP, FX_LOST, FX_GOT, FX_POWER, FX_ROAR, FX_CLONK, FX_SLED };

typedef struct { int32_t x, y; int16_t dir, cool, throw, moving, look, flip, power, power_t; } Man; // x, y: the middle of the person. dir 0 to 7: right, down right, down, ...
typedef struct { int32_t x, y; int16_t kind, hp, wait, daze, bonk, flash, age, escort; } Yeti; // x, y: the feet. wait: still a rumbling snow pile. escort: a sled yeti
                                                                                              // guarding a big or purple one walks at its speed (its kind), else 0
typedef struct { int32_t x, y; int16_t vx, vy, left, by, big, last; } Ball;                   // x, y: on the ground; it's drawn higher up. last: the yeti a big one just went through
typedef struct { int16_t x, y, kind, t, by, what; } Fx;
typedef struct { int16_t x, y, kind, t; } Pow;                                                // a power-up lying in the yard. t: frames left
typedef struct { int16_t x, y, t, cool, by, look; } Helper;                                   // a little snowman that throws by itself. x, y: its feet
typedef struct {
    int32_t w, h, sx, sy;               // the yard, and the snowman's feet in it
    int32_t wave, done, hearts, phase, timer, to_spawn, next_spawn, spawned, ending, won, shake, next_fx, last_side;
    int32_t gave_heart, last_hop;       // endless: the snowman got a heart back after this wave (it wasn't full). The tick of the last pop sound
    int32_t twist, last_twist, fight_t; // this wave's twist (T_...), the one before, frames since this wave started
    int32_t freeze, next_pow, pows_dropped, king_full, king_call; // frames the yetis still stand still; power-ups; the Yeti King's full health and his next roar
    int32_t shape, last_shape;          // endless: this wave's shape (S_...), the one before
    int32_t kings, king_by;             // Yeti Kings knocked out, and the seat + 1 of whoever threw the last one's final snowball: for the results (0140)
    int32_t group, group_left, group_wait, spot, warn, gx, gy; // a shaped wave comes in groups: their size, yetis still to come in this one, frames
                                        // until the next one, where it comes from (0 the top, then clockwise to 7 the top left), frames the arrow still shows, its first yeti
    Man man[MAXP];
    Yeti yeti[YETIS];
    Ball ball[BALLS];
    Fx fx[FXS];
    Pow pow[POWS];
    Helper helper[HELPERS];
} Defense;

static const uint8_t keys[8] = { BTN_RIGHT, BTN_RIGHT | BTN_DOWN, BTN_DOWN, BTN_DOWN | BTN_LEFT, BTN_LEFT, BTN_LEFT | BTN_UP, BTN_UP, BTN_UP | BTN_RIGHT };
static const char *const twist_names[TWISTS] = { "", "All little!", "Fast yetis!", "From the north only!", "Big ones only!" };
static const char *const twist_tips[TWISTS] = { "", "Twist: All little, in quick packs!", "", "", "Twist: Big ones, 2 sides at once!" }; // endless (0141)
static const char *const shape_names[SHAPES] = { "", "Big pushes!", "Escorts!", "Little packs!" };
static const char *const shape_tips[SHAPES] = { "", "Big pushes! Watch the arrow", "Escorts! Hit the sleds' sides", "Little packs! Quick ones" };
static const char *const spot_names[8] = { "From the top!", "From the top right!", "From the right!", "From the bottom right!",
                                           "From the bottom!", "From the bottom left!", "From the left!", "From the top left!" };
static const char *const power_names[7] = { "", "Cocoa: fast throws!", "Shovel: 3 at once!", "Big snowball!", "Freeze!", "+1 heart", "Snow helper!" };
static int score_stars(const Defense *g) { return g->hearts <= 0 ? 0 : g->hearts >= HEARTS ? 3 : g->hearts >= 3 ? 2 : 1; }
static int crowd(const Match *m) { int n = count_here(m); return n < 1 ? 1 : n; }
static void effect_what(Defense *g, int kind, int x, int y, int by, int what) {
    g->fx[g->next_fx] = (Fx){ x, y, kind, 1, by, what };
    g->next_fx = (g->next_fx + 1) % FXS;
}
static void effect(Defense *g, int kind, int x, int y, int by) { effect_what(g, kind, x, y, by, 0); }
// inside an ellipse around the snowman's feet
static int near_snowman(const Defense *g, int x, int y, int rx, int ry) {
    int64_t dx = x - g->sx, dy = y - g->sy;
    return dx * dx * ry * ry + dy * dy * rx * rx < (int64_t)rx * rx * ry * ry;
}

// ---- the waves
// More people make it easier, so the normal version sends more and quicker yetis with more people:
// 10 people should find it about as hard as 2 do. Endless grows with the crowd.
static int many(const Match *m) { int n = crowd(m); return m->endless ? 2 * n + 1 : n <= 6 ? 3 * n - 1 : 17 + 7 * (n - 6) / 4; } // 5 with 2 people
static int king_wave(const Defense *g, const Match *m) { return m->endless ? g->wave % 10 == 9 : g->wave == WAVES - 1; }
static int helpers(const Defense *g, const Match *m) { return clampi(many(m) * 2 / 5 - 1 + (m->endless ? g->wave / 10 : 0), 1, 8); } // the King calls this many at a time
// Endless (0140): up to wave 8 it grows as before. Then the yetis get quicker, and the waves get a shape (big pushes, escorts,
// little packs) that makes the crowd move. 0141 (too easy, too samey): from wave 7 1.5 times longer and closer together, from wave 9
// one more a wave (was 2/3), and the shapes come in more and bigger groups
static int endless_base(int w) { return w < 2 ? (3 + w) * 3 / 2 : w < 8 ? 4 + w * 3 / 4 : 9 + (w - 8); } // was 3 + w + w * w / 20 all along; from wave 9 + 2/3 a wave (0140), + 1 (0141)
// Endless (0141): a shaped wave comes in 3 groups, 4 from wave 13, 5 from wave 19; a pack or escort is one bigger about every 5 waves
static int parts(const Defense *g) { return g->wave < 12 ? 3 : g->wave < 18 ? 4 : 5; }
static int grow(const Defense *g) { return clampi((g->wave - 2) / 5, 0, 3); }
// How a wave comes in: its shape, or in endless (0141) "All little!" in packs and "Big ones only!" in pairs from 2 sides at once
static int form(const Defense *g, const Match *m) { return g->shape ? g->shape : !m->endless ? S_NONE : g->twist == T_LITTLE ? S_PACKS : g->twist == T_BIG ? S_PAIRS : S_NONE; }
static int kind_for(const Defense *g, const Match *m, int i);
static int full_hp(const Defense *g, int kind);
static int wave_size(const Defense *g, const Match *m) {
    static const uint8_t base[WAVES] = { 5, 6, 6, 6, 0 }; // waves 1 and 2 were 3 and 4: a busier start (0139)
    static const uint8_t extra[WAVES] = { 0, 1, 1, 2, 0 }; // 0144 (too easy): more in waves 2 to 4, growing less past about 5 people (big crowds were hard enough)
    int w = g->wave, b = m->endless ? endless_base(w) : base[clampi(w, 0, WAVES - 1)];
    if (king_wave(g, m)) return 1 + helpers(g, m); // the King and his first helpers; he calls more
    int n = b * many(m) / 5 + (m->endless ? 0 : extra[clampi(w, 0, WAVES - 1)] * (many(m) < 12 ? many(m) : 12) / 5);
    if (m->endless && w >= 6) n = n * 3 / 2;     // from wave 7 the waves are 1.5 times longer (0141)
    if (m->endless && g->twist == T_BIG) {       // as many big ones as make the hits of a normal wave (0141), in pairs
        Defense plain = *g;
        int hits = 0;
        plain.twist = T_NONE;
        for (int i = 0; i < n; i++) { int k = kind_for(&plain, m, i); hits += k == SPLIT ? 4 : full_hp(&plain, k); } // a purple one: 2, and 2 or 3 little ones
        return clampi((hits + 7) / 8, 1, 20) * 2;
    }
    if (g->twist == T_LITTLE) n = m->endless ? n * 2 : n * 3 / 2; // endless: twice as many (0141)
    if (g->twist == T_BIG) n = n * 2 / 3;
    if (g->twist == T_FAST || g->twist == T_NORTH) n = n * 3 / 4;
    if (g->shape == S_PACKS) n = n * 2;          // little ones: one hit each
    if (g->shape == S_ESCORT) n = n * 2 / 5;     // a big or purple one and its sleds take many hits
    if (g->shape == S_PUSH) n = n * 3 / 4;       // all at once
    return n < 2 ? 2 : n;
}
static int wave_gap(const Defense *g, const Match *m) { // frames between two yetis
    static const uint8_t gap[WAVES] = { 150, 140, 130, 115, 36 }; // waves 1 and 2 were 180 and 165. 0144 (too easy): 150, 150, 150, 135, 40
    int w = g->wave, f = m->endless ? (king_wave(g, m) ? 40 : w < 2 ? 150 - 10 * w : w < 8 ? 180 - 10 * w : clampi(110 - 5 * (w - 8), 45, 110)) : gap[clampi(w, 0, WAVES - 1)]; // quicker from wave 9 (0141: was 2 a wave, down to 60)
    if (g->twist == T_LITTLE) f = f * 2 / 3;
    if (m->endless && w >= 6 && !king_wave(g, m)) f = f * 3 / 4; // from wave 7 the yetis come closer together too (0141), not only more of them
    return f * 5 / many(m);
}
static int pace(const Defense *g, const Match *m) { // in percent
    int w = g->wave, more = m->endless ? 0 : clampi(crowd(m) - 2, 0, 4) * 3; // a little quicker with more people
    int p = m->endless ? (w < 8 ? 100 + 4 * w + w * w / 5 : clampi(140 + 5 * (w - 8), 140, 250)) : 100 + 6 * w + more; // 0144: 5 a wave
    if (m->endless && g->twist == T_LITTLE) return p * 120 / 100 < 250 ? p * 120 / 100 : p > 250 ? p : 250; // "All little!" quicker too, but not past 250% (0141)
    return g->twist == T_FAST ? p * 120 / 100 : p;
}
static int kind_for(const Defense *g, const Match *m, int i) {
    int w = g->wave;
    if (king_wave(g, m)) return i == 0 ? KING : i % 3 == 0 ? LITTLE : NORMAL;
    if (g->twist == T_LITTLE || g->shape == S_PACKS) return LITTLE;
    if (g->twist == T_BIG) return BIG;
    if (m->endless) {
        int every = clampi(6 - w / 6, 3, 6); // at most every third one big (was every second from wave 17)
        if (w >= 4 && i % 6 == 2) return SHIELD;
        if (w >= 3 && i % every == every - 1) return BIG;
        if (w >= 2 && i % 5 == 3) return SPLIT;
        if (w >= 2 && i % (w >= 8 ? 2 : 3) == 1) return LITTLE;
        return NORMAL;
    }
    if (w == 1) return i % 5 == 2 ? SPLIT : i % 3 == 2 ? LITTLE : NORMAL;
    if (w == 2) return i % 4 == 3 ? SHIELD : i % 3 == 1 ? LITTLE : NORMAL;
    if (w == 3) return i % 5 == 4 ? BIG : i % 4 == 1 ? SHIELD : i % 3 == 2 ? SPLIT : NORMAL;
    return NORMAL;
}
static int full_hp(const Defense *g, int kind) { return kind == KING ? g->king_full : kind == BIG ? 4 : kind == LITTLE ? 1 : 2; }
static int speed_of(const Defense *g, const Match *m, int kind) {
    return (kind == KING ? 28 : kind == BIG ? 50 : kind == LITTLE ? 108 : kind == SHIELD ? 62 : 70) * pace(g, m) / 100;
}
static int reach(int kind) { return kind == KING ? 20 : kind == BIG ? 14 : kind == LITTLE ? 8 : 10; } // how wide it is, for snowballs
static int tall(int kind) { return kind == KING ? 51 : kind == BIG ? 26 : kind == LITTLE ? 13 : 17; }
static int ring(int a, int b) { int d = (a - b) & 7; return d > 4 ? 8 - d : d; } // how far apart two spots are, 0 to 4
static void pick_spot(Defense *g, Match *m, int apart) { // a side or a corner, at least apart steps round from the last one
    int s;
    do s = rnd(m, 8); while (g->spot >= 0 && ring(s, g->spot) < apart);
    g->spot = s;
}
static void spot_xy(const Defense *g, int spot, int along, int *x, int *y) { // a place on the edge near a spot. along: how far along the edge, in pixels
    int w = g->w, h = g->h, mid = h / 2 + 7, down = along * h / w;
    int px = spot == 0 || spot == 4 ? w / 2 + along : spot == 2 ? w - 6 : spot == 6 ? 6 : 0, py = spot == 2 || spot == 6 ? mid + down : spot == 0 ? 10 : spot == 4 ? h - 4 : 0;
    if (spot & 1) { // a corner: along one edge or the other
        int right = spot == 1 || spot == 3, top = spot == 1 || spot == 7;
        px = right ? w - 6 : 6; py = top ? 10 : h - 4;
        if (along >= 0) px += right ? -along : along; else py += top ? -down : down;
    }
    *x = clampi(px, 6, w - 6); *y = clampi(py, 10, h - 4);
}
static void pick_twist(Defense *g, Match *m) { // for the wave that comes next: some waves get a twist, and in endless from wave 7 some a shape
    int w = g->wave, twist = 0, shape = S_NONE;
    if (king_wave(g, m)) twist = 0;
    else if (!m->endless) twist = (w == 2 && rnd(m, 2)) || (w == 3 && !g->last_twist);
    else {
        int r = rnd(m, 100), shaped = w >= 10 ? 65 : w >= 6 ? 35 : 0; // most waves after the first King have a shape
        if (r < shaped) { do shape = 1 + rnd(m, SHAPES - 1); while (shape == g->last_shape); g->last_shape = shape; }
        else twist = w >= 3 && !g->last_twist && r < shaped + (100 - shaped) * 2 / 5;
    }
    g->last_twist = g->twist = twist ? 1 + rnd(m, TWISTS - 1) : T_NONE;
    g->shape = shape;
}

static const Yeti *the_king(const Defense *g) { for (int i = 0; i < YETIS; i++) if (g->yeti[i].kind == KING) return &g->yeti[i]; return NULL; }
static Yeti *free_yeti(Defense *g) { for (int i = 0; i < YETIS; i++) if (!g->yeti[i].kind) return &g->yeti[i]; return NULL; }
static int alive(const Defense *g) { int n = 0; for (int i = 0; i < YETIS; i++) n += !!g->yeti[i].kind; return n; }
static void spawn(Defense *g, Match *m) {
    Yeti *y = free_yeti(g);
    if (!y) { g->next_spawn = 20; return; } // too many: a moment later
    int side, at, x, yy, kind = kind_for(g, m, g->spawned), escort = 0, f = form(g, m), k = g->group - g->group_left;
    if (f && f != S_PAIRS) { // a shaped wave: the group comes from its spot
        int wide = g->spot & 1 ? g->w / 4 : g->w / 5, bunch = 8 + g->group; // a bigger pack is a little wider
        if (f == S_PUSH) spot_xy(g, g->spot, rnd(m, 2 * wide + 1) - wide, &x, &yy); // spread along the edge there
        else if (k == 0) { spot_xy(g, g->spot, rnd(m, 2 * wide + 1) - wide, &x, &yy); g->gx = x; g->gy = yy; }
        else if (f == S_PACKS) { x = clampi(g->gx - bunch + rnd(m, 2 * bunch + 1), 6, g->w - 6); yy = clampi(g->gy - bunch * 3 / 4 + rnd(m, bunch * 3 / 2 + 1), 10, g->h - 4); } // bunched up
        else { // escorts: sleds in front of the first one, between it and the snowman (0141: a 4th in the middle, then a second big or purple one behind, then a 6th sled)
            int to = iatan(g->sy - g->gy, g->sx - g->gx), off = k == 1 ? -1 : k == 2 ? 1 : 0, fwd = off ? 16 : k == 3 ? 28 : k == 4 ? -20 : 40;
            x = clampi(g->gx + (icos(to) * fwd + icos(to + 64) * off * 13) / 256, 6, g->w - 6);
            yy = clampi(g->gy + (isin(to) * fwd + isin(to + 64) * off * 13) / 256, 10, g->h - 4);
        }
        if (f == S_ESCORT) { int lead = (g->wave / 3 + g->spawned / g->group) & 1 ? SPLIT : BIG; kind = k && k != 4 ? SHIELD : lead; escort = k && k != 4 ? lead : 0; } // big and purple ones by turns
    } else {
        // a random place on the edge, on another side than the last one (or always the top: "From the north only!").
        // "Big ones only!" in endless: two at once, the second from the other side (0141)
        if (g->twist == T_NORTH) side = 0;
        else if (f == S_PAIRS && k == 1) side = (g->last_side + 2) & 3;
        else do side = rnd(m, 4); while (side == g->last_side && rnd(m, 4));
        g->last_side = side;
        if (side & 1) { at = 14 + rnd(m, g->h - 28); x = side == 1 ? 6 : g->w - 6; yy = at; }
        else { at = 14 + rnd(m, g->w - 28); yy = side == 0 ? 10 : g->h - 4; x = at; }
    }
    const Yeti *kg = the_king(g);
    if (kg && !kg->wait) { // the King's helpers pop up from the snow around him
        int a = iatan(kg->y - g->sy * ONE, kg->x - g->sx * ONE) - 56 + rnd(m, 113);
        x = clampi(kg->x / ONE + icos(a) * 34 / 256, 10, g->w - 10); yy = clampi(kg->y / ONE + isin(a) * 24 / 256, 12, g->h - 6);
        if (near_snowman(g, x, yy, 50, 36)) { x = kg->x / ONE; yy = kg->y / ONE < g->sy ? 12 : g->h - 6; } // not right at the snowman
    }
    *y = (Yeti){ x * ONE, yy * ONE, kind, 0, WARN, 0, 0, 0, 0, escort };
    if (y->kind == KING) { y->wait = WARN * 2; g->king_call = KING_CALL; }
    y->hp = full_hp(g, y->kind);
    g->spawned++;
    g->to_spawn--;
    g->next_spawn = wave_gap(g, m);
    if (!f) return;
    int w = g->wave, few = 5 * 256 / many(m); // in a shaped wave: quickly within a group, then a wait for the next group
    g->next_spawn = f == S_PUSH ? clampi(10 * few / 256, 4, 10) : f == S_PACKS ? 3 : 1;
    if (--g->group_left > 0) return;
    // the next push: a wait, then the arrow. From wave 12 (0141) the wait is short, so the next push comes while the last one still walks in
    g->group_wait = f == S_PUSH ? PUSH_WARN + 1 + (w >= 11 ? clampi(90 - 6 * (w - 11), 30, 90) : clampi(240 - 3 * w, 140, 240)) :
                    f == S_PAIRS ? wave_gap(g, m) * 3 / 2 :
                    (f == S_ESCORT ? clampi(290 - 4 * w, 180, 290) : clampi(110 - 4 * w, 40, 110)) * few / 256; // 0141: was 320 - 4 * wave down to 200, and packs 150 - 3 * wave down to 70
}
// A shaped wave: the groups one after the other. A big push shows its arrow first (and comes at once when the yard is empty).
// The next push's arrow and "From the left!" replace the last one's, from another side or corner
static void step_groups(Defense *g, Match *m) {
    int f = form(g, m);
    if (g->to_spawn <= 0) return;
    if (g->group_left <= 0) {
        if (f == S_PUSH && g->group_wait > PUSH_WARN + 1 && !alive(g)) g->group_wait = PUSH_WARN + 1;
        if (--g->group_wait == PUSH_WARN && f == S_PUSH) { pick_spot(g, m, 2); g->warn = PUSH_WARN + 60; sfx(m, SFX_RUMBLE, EVERYONE); }
        if (g->group_wait > 0) return;
        g->group_left = g->group < g->to_spawn ? g->group : g->to_spawn;
        if (f != S_PUSH) pick_spot(g, m, 1);
        g->next_spawn = 1;
    }
    if (--g->next_spawn <= 0) spawn(g, m);
}
static int yetis_left(const Defense *g) { int n = g->to_spawn; for (int i = 0; i < YETIS; i++) n += !!g->yeti[i].kind; return n; }

static void start(void *state, Match *m) {
    Defense *g = state;
    int n = m->players;
    g->w = n <= 4 ? 224 : n <= 6 ? 288 : n <= 8 ? 336 : 384;
    g->h = n <= 4 ? 140 : n <= 6 ? 200 : n <= 8 ? 232 : 260;
    g->sx = g->w / 2; g->sy = g->h / 2 + 14;
    g->hearts = HEARTS;
    g->phase = BREATHER; g->timer = FIRST_BREAK; g->last_side = -1; g->spot = -1;
    g->next_pow = FIRST_POW;
    int k = 0, all = 0;
    for (int p = 0; p < MAXP; p++) all += !!m->here[p];
    for (int p = 0; p < MAXP; p++) { // in a ring around the snowman
        if (!m->here[p]) continue;
        int a = 64 + 128 / (all > 1 ? all : 2) + k++ * 256 / (all ? all : 1);
        Man *u = &g->man[p];
        u->x = (g->sx + icos(a) * 44 / 256) * ONE; u->y = (g->sy - 7 + isin(a) * 30 / 256) * ONE;
        u->dir = ((a + 16) & 255) / 32;
        u->look = 0;
    }
    m->stars = 3;
}

// ---- power-ups
static void drop_power(Defense *g, Match *m) { // now and then one lies in the yard. More people find more of them
    int n = crowd(m), most = clampi(1 + n / 4, 1, POWS), lying = 0;
    Pow *f = NULL;
    for (int i = 0; i < POWS; i++) { if (g->pow[i].kind) lying++; else if (!f) f = &g->pow[i]; }
    g->next_pow = clampi((480 + rnd(m, 300)) * 4 / (2 + n), 180, 900);
    if (!f || lying >= most) return;
    int x = 0, y = 0, ok = 0;
    for (int k = 0; k < 4 && !ok; k++) { x = 24 + rnd(m, g->w - 48); y = 24 + rnd(m, g->h - 36); ok = !near_snowman(g, x, y, 46, 32); }
    if (!ok) { g->next_pow = 60; return; }
    // the first is always cocoa, to learn it. Then: cocoa and shovel often, the big snowball a bit less, the helper less,
    // the ice crystal rarer, the heart rare (only when the snowman lost one)
    int r = rnd(m, 100), kind = r < 24 ? P_RAPID : r < 48 ? P_SHOVEL : r < 68 ? P_BIG : r < 84 ? P_HELPER : r < 94 ? P_FREEZE : P_HEART;
    if (!g->pows_dropped) kind = P_RAPID;
    if (kind == P_HEART && g->hearts >= HEARTS) kind = P_RAPID;
    *f = (Pow){ x, y, kind, POW_LIFE };
    g->pows_dropped++;
    effect(g, FX_PUFF, x, y, -1);
}
static void pick_up(Defense *g, Match *m, int p) {
    Man *u = &g->man[p];
    int x = u->x / ONE, y = u->y / ONE + 7;
    for (int i = 0; i < POWS; i++) {
        Pow *f = &g->pow[i];
        if (!f->kind || abs(f->x - x) >= 10 || abs(f->y - y) >= 8) continue;
        int k = f->kind;
        f->kind = NONE;
        effect_what(g, FX_POWER, f->x, f->y, k == P_FREEZE || k == P_HEART ? -3 : p, k); // freeze and hearts: everyone sees it
        sfx(m, k == P_HEART ? SFX_RESCUE : SFX_GLINT, k == P_FREEZE || k == P_HEART ? EVERYONE : p);
        if (k == P_FREEZE) g->freeze = FREEZE_TIME;
        else if (k == P_HEART) { if (g->hearts < HEARTS) g->hearts++; m->stars = score_stars(g); }
        else if (k == P_HELPER) {
            Helper *h = &g->helper[0];
            for (int j = 1; j < HELPERS; j++) if (g->helper[j].t < h->t) h = &g->helper[j]; // a free one, or the one that's nearly done
            *h = (Helper){ x, y, HELPER_TIME, 30, p, u->look == 2 ? (u->flip ? -1 : 1) : 0 };
            effect(g, FX_PUFF, x, y, -1);
        } else { u->power = k; u->power_t = POWER_TIME; }
    }
}

// ---- people
static int blocked(const Defense *g, int x, int y) { // the feet can't go there
    return x < 8 || x > g->w - 8 || y < 6 || y > g->h - 3 || near_snowman(g, x, y, 15, 7);
}
static int aim(const Defense *g, const Man *u) { // the way a snowball flies now: a yeti nearly in line is aimed at
    int angle = u->dir * 32, best = 1 << 30, a = angle, x = u->x / ONE, y = u->y / ONE + 7;
    for (int i = 0; i < YETIS; i++) {
        const Yeti *t = &g->yeti[i];
        if (!t->kind || t->wait) continue;
        int dx = t->x / ONE - x, dy = t->y / ONE - y, d = isqrt(dx * dx + dy * dy), to = iatan(dy, dx), off = abs((int8_t)(to - angle));
        if (d < RANGE + 6 && off <= (d < 30 ? 36 : 22) && off * 4 + d / 4 < best) { best = off * 4 + d / 4; a = to; }
    }
    return a;
}
static int throw_ball(Defense *g, int32_t x, int32_t y, int a, int by, int big) { // x, y on the ground, in 1/256 pixels
    for (int i = 0; i < BALLS; i++) if (!g->ball[i].left) {
        g->ball[i] = (Ball){ x, y, icos(a) * BALL_SPEED / 256, isin(a) * BALL_SPEED / 256, big ? LIFE * 3 / 2 : LIFE, by, big, -1 };
        return 1;
    }
    return 0;
}
static void walk(Defense *g, Match *m, int p) {
    Man *u = &g->man[p];
    int b = m->held[p], dx = !!(b & BTN_RIGHT) - !!(b & BTN_LEFT), dy = !!(b & BTN_DOWN) - !!(b & BTN_UP);
    if (u->cool) u->cool--;
    if (u->throw) u->throw--;
    if (u->power_t && --u->power_t == 0) u->power = P_NONE;
    u->moving = dx || dy;
    if (u->moving) {
        u->dir = ((iatan(dy, dx) + 16) & 255) / 32;
        u->look = dx ? 2 : dy < 0;
        if (dx) u->flip = dx < 0;
        int v = dx && dy ? WALK_DIAG : WALK, x = u->x + dx * v, y = u->y + dy * v;
        if (!blocked(g, x / ONE, u->y / ONE + 7)) u->x = x;
        if (!blocked(g, u->x / ONE, y / ONE + 7)) u->y = y;
    }
    if (b & BTN_A && !u->cool && !g->ending) { // throw
        int a = aim(g, u);
        if (!throw_ball(g, u->x, u->y + 7 * ONE, a, p, u->power == P_BIG)) return;
        if (u->power == P_SHOVEL) { throw_ball(g, u->x, u->y + 7 * ONE, a - 14, p, 0); throw_ball(g, u->x, u->y + 7 * ONE, a + 14, p, 0); } // a fan of 3
        u->cool = u->power == P_RAPID ? RAPID : COOL; u->throw = u->power == P_RAPID ? 6 : 10;
        int d = ((a + 16) & 255) / 32; // turn to where it flies
        u->look = d == 2 ? 0 : d == 6 ? 1 : 2;
        if (u->look == 2) u->flip = d >= 3 && d <= 5;
        sfx(m, u->power == P_BIG ? SFX_SNOW_ROLL : SFX_WHOOSH, p);
    }
}
static void apart(Defense *g, const Match *m) { // people in one place slowly slide apart, so everyone stays easy to see
    for (int p = 0; p < MAXP; p++)
        for (int q = p + 1; q < MAXP; q++) {
            Man *a = &g->man[p], *b = &g->man[q];
            int dx = b->x - a->x, dy = b->y - a->y;
            if (!m->here[p] || !m->here[q] || abs(dx) >= 10 * ONE || abs(dy) >= 8 * ONE) continue;
            int x = dx < 0 ? -80 : 80, y = dy < 0 ? -40 : dy > 0 ? 40 : 0;
            if (!blocked(g, (a->x - x) / ONE, (a->y - y) / ONE + 7)) { a->x -= x; a->y -= y; }
            if (!blocked(g, (b->x + x) / ONE, (b->y + y) / ONE + 7)) { b->x += x; b->y += y; }
        }
}
static void step_helper(Defense *g, Match *m, Helper *h) { // throws at the nearest yeti it can reach
    if (--h->t == 0) { effect(g, FX_PUFF, h->x, h->y, -1); return; }
    if (h->cool) { h->cool--; return; }
    int best = -1, near = RANGE;
    for (int i = 0; i < YETIS; i++) {
        const Yeti *t = &g->yeti[i];
        if (!t->kind || t->wait) continue;
        int dx = t->x / ONE - h->x, dy = t->y / ONE - h->y, d = isqrt(dx * dx + dy * dy);
        if (d < near) { near = d; best = i; }
    }
    if (best < 0) return;
    const Yeti *t = &g->yeti[best];
    int dx = t->x / ONE - h->x, dy = t->y / ONE - h->y;
    if (throw_ball(g, h->x * ONE, h->y * ONE, iatan(dy, dx), h->by, 0)) { h->cool = HELPER_COOL; h->look = dx < -4 ? -1 : dx > 4 ? 1 : 0; sfx(m, SFX_WHOOSH, h->by); }
}

// ---- yetis and snowballs
static void hit(Defense *g, Match *m, Yeti *y, int by, int hurt) {
    if (by >= 0 && by < MAXP) m->own[by]++; // every snowball that hits counts, for the results
    y->flash = 10;
    if (y->kind != KING) y->bonk = 0; // saved! (the King can't be stopped once he winds up: knock him out first)
    y->daze = y->kind == KING ? 0 : y->kind == BIG ? DAZE * 2 / 3 : DAZE; // the King only flashes: no stop, no push (0140)
    int a = iatan(y->y - g->sy * ONE, y->x - g->sx * ONE), back = y->kind == KING ? 0 : y->kind == BIG ? 2 : 9; // pushed back, away from the snowman (big ones a little: 0140)
    y->x = clampi(y->x + icos(a) * back, 6 * ONE, (g->w - 6) * ONE);
    y->y = clampi(y->y + isin(a) * back, 10 * ONE, (g->h - 4) * ONE);
    y->hp -= hurt;
    if (y->kind == SHIELD) { y->kind = NORMAL; y->escort = 0; effect(g, FX_SLED, y->x / ONE, y->y / ONE, by); } // the sled flies off: now it's a normal yeti
    if (y->hp > 0) { sfx(m, SFX_BUMP, by); return; }
    int x = y->x / ONE, yy = y->y / ONE, kind = y->kind;
    effect(g, FX_POP, x, yy, by);
    effect(g, FX_GOT, x, yy, by);
    sfx(m, kind == KING ? SFX_CHEER : SFX_POINT, kind == KING ? EVERYONE : by);
    y->kind = NONE;
    if (kind == KING) { g->kings++; g->king_by = by >= 0 && by < MAXP ? by + 1 : 0; }
    if (kind == KING) { effect(g, FX_POP, x - 14, yy - 20, -1); effect(g, FX_POP, x + 14, yy - 20, -1); effect(g, FX_POP, x, yy - 40, -1); }
    if (kind == SPLIT) for (int k = 0, n = rnd(m, 3) ? 2 : 3; k < n; k++) { // it bursts into little ones
        Yeti *l = free_yeti(g);
        if (!l) break;
        int b = a - 40 + k * 80 / (n - 1); // fanned out, away from the snowman
        *l = (Yeti){ clampi(x + icos(b) * 14 / 256, 6, g->w - 6) * ONE, clampi(yy + isin(b) * 10 / 256, 10, g->h - 4) * ONE, LITTLE, 1, 0, 60, 0, 0, 0, 0 };
    }
}
static void step_yeti(Defense *g, Match *m, Yeti *y) {
    if (y->flash) y->flash--;
    if (g->freeze) return; // the ice crystal: everyone stands still
    if (y->wait) {
        if (--y->wait == 0) { // the pop sound at most once a second: with many people yetis pop all the time (the shaking pile already warns)
            effect(g, FX_PUFF, y->x / ONE, y->y / ONE, -1);
            if (y->kind == KING) { effect(g, FX_POP, y->x / ONE, y->y / ONE, -1); sfx(m, SFX_RUMBLE, EVERYONE); }
            else if (!g->last_hop || m->tick - g->last_hop >= 60) { g->last_hop = m->tick; sfx(m, SFX_HOP, EVERYONE); }
        }
        return;
    }
    y->age++;
    if (y->daze) { y->daze--; return; }
    if (y->bonk) {
        if (++y->bonk < (y->kind == KING ? KING_BONK : BONK)) return;
        // the heart is gone, and the yeti runs off laughing (the King stomps back a bit and comes again)
        g->hearts--; g->shake = SHAKE;
        effect(g, FX_LOST, g->sx, g->sy - 60, -1);
        effect(g, FX_POP, y->x / ONE, y->y / ONE, -1);
        sfx(m, SFX_CRUMBLE, EVERYONE);
        if (y->kind == KING) {
            int a = iatan(y->y - g->sy * ONE, y->x - g->sx * ONE);
            y->x = clampi(y->x + icos(a) * 80, 20 * ONE, (g->w - 20) * ONE); y->y = clampi(y->y + isin(a) * 60, 20 * ONE, (g->h - 4) * ONE);
            y->bonk = 0; y->daze = 90;
        } else y->kind = NONE;
        return;
    }
    int dx = g->sx * ONE - y->x, dy = g->sy * ONE - y->y, a = iatan(dy / 16, dx / 16), v = speed_of(g, m, y->escort ? y->escort : y->kind); // sleds keep pace with the one they guard
    if (y->kind == KING ? near_snowman(g, y->x / ONE, y->y / ONE, 36, 24) : near_snowman(g, y->x / ONE, y->y / ONE, 26, 18)) { y->bonk = 1; sfx(m, SFX_TICK, EVERYONE); return; }
    y->x += icos(a) * v / 256; y->y += isin(a) * v / 256;
}
static void step_king(Defense *g, Match *m) { // every few seconds the King roars, and helpers pop up from the snow
    const Yeti *k = the_king(g);
    if (!k || k->wait || g->freeze || --g->king_call > 0) return;
    g->king_call = KING_CALL - 20 * clampi(crowd(m) - 2, 0, 8); // more often with more people
    g->to_spawn += helpers(g, m);
    if (g->next_spawn > 10) g->next_spawn = 10;
    effect(g, FX_ROAR, k->x / ONE, k->y / ONE - 56, -1);
    sfx(m, SFX_RUMBLE, EVERYONE);
}
static void yetis_apart(Defense *g) {
    for (int i = 0; i < YETIS; i++)
        for (int j = i + 1; j < YETIS; j++) {
            Yeti *a = &g->yeti[i], *b = &g->yeti[j];
            if (!a->kind || !b->kind || a->wait || b->wait) continue;
            int dx = b->x - a->x, dy = b->y - a->y, r = (a->kind == KING || b->kind == KING ? 24 : a->kind == BIG || b->kind == BIG ? 16 : 11) * ONE;
            if (abs(dx) >= r || abs(dy) >= r * 2 / 3) continue;
            int x = dx < 0 ? -40 : 40, yy = dy < 0 ? -20 : 20;
            if (!a->bonk && a->kind != KING) { a->x -= x; a->y -= yy; }
            if (!b->bonk && b->kind != KING) { b->x += x; b->y += yy; }
        }
}
static int shielded(const Defense *g, const Yeti *t, const Ball *s) { // a sled yeti, hit from the front: it bounces off
    if (t->kind != SHIELD || t->bonk) return 0; // while it winds up at the snowman the sled is up
    int face = iatan((g->sy * ONE - t->y) / 16, (g->sx * ONE - t->x) / 16), from = iatan(s->vy, s->vx);
    return abs((int8_t)(from - face - 128)) < 40;
}
static void step_ball(Defense *g, Match *m, Ball *s) {
    s->x += s->vx; s->y += s->vy;
    int x = s->x / ONE, y = s->y / ONE;
    for (int i = 0; i < YETIS; i++) {
        Yeti *t = &g->yeti[i];
        int r = reach(t->kind) + (s->big ? 3 : 0);
        if (!t->kind || t->wait || i == s->last || abs(t->x / ONE - x) >= r || abs(t->y / ONE - y) >= r * 3 / 4 + 2) continue;
        if (shielded(g, t, s)) {
            effect(g, FX_SPLAT, x, y, s->by);
            effect(g, FX_CLONK, x, y, s->by);
            sfx(m, SFX_PUCK, s->by);
            s->left = 0;
            return;
        }
        effect(g, FX_SPLAT, x, y, s->by);
        hit(g, m, t, s->by, s->big ? 2 : 1);
        if (s->big) { s->last = i; continue; } // the big one rolls on
        s->left = 0;
        return;
    }
    if (--s->left == 0 || x < -4 || y < -4 || x > g->w + 4 || y > g->h + 4) { s->left = 0; effect(g, FX_SPLAT, x, y, s->by); }
}

static void step(void *state, Match *m) {
    Defense *g = state;
    for (int i = 0; i < FXS; i++) if (g->fx[i].t && ++g->fx[i].t > 60) g->fx[i].t = 0;
    if (g->shake) g->shake--;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { walk(g, m, p); if (!g->ending) pick_up(g, m, p); }
    apart(g, m);
    for (int i = 0; i < BALLS; i++) if (g->ball[i].left) step_ball(g, m, &g->ball[i]);
    if (g->ending) {
        if (++g->ending > END) m->over = 1;
        return;
    }
    for (int i = 0; i < HELPERS; i++) if (g->helper[i].t) step_helper(g, m, &g->helper[i]);
    for (int i = 0; i < POWS; i++) if (g->pow[i].kind && --g->pow[i].t <= 0) { g->pow[i].kind = NONE; effect(g, FX_PUFF, g->pow[i].x, g->pow[i].y, -1); }
    for (int i = 0; i < YETIS; i++) if (g->yeti[i].kind) step_yeti(g, m, &g->yeti[i]);
    yetis_apart(g);
    if (g->freeze) g->freeze--;
    if (g->hearts <= 0) { // the snowman falls
        g->hearts = 0; g->ending = 1;
        m->stars = 0;
        sfx(m, SFX_AWW, EVERYONE);
        return;
    }
    if (g->phase == BREATHER) {
        if (--g->timer > 0) return;
        g->phase = FIGHT; g->fight_t = 0; g->warn = 0; // no arrow left over from the last wave
        g->to_spawn = wave_size(g, m); g->spawned = 0; g->next_spawn = 20;
        int f = form(g, m);
        if (f) { // in groups (0141): pushes split into 3, 4 or 5 groups; escorts and packs of 3, growing by one about every 5 waves (packs 3 to 6),
                 // at least 3, 4 or 5 of them; "Big ones only!" in pairs
            int parts_n = parts(g), size = 3 + grow(g);
            g->group = f == S_PUSH ? (g->to_spawn + parts_n - 1) / parts_n : f == S_PAIRS ? 2 : size;
            if (f == S_PUSH && g->group < size + 1) g->group = size + 1; // a push is at least 4 yetis (more every 5 waves), also with few people
            if (f == S_PUSH) g->to_spawn = g->group * parts_n;
            else g->to_spawn = clampi((g->to_spawn + g->group / 2) / g->group, f == S_PAIRS ? 1 : parts_n, f == S_ESCORT ? 12 : 16) * g->group; // whole groups
            g->group_left = 0; g->group_wait = f == S_PUSH ? PUSH_WARN + 1 : 20; g->spot = -1;
        }
        if (king_wave(g, m)) g->king_full = many(m) * ((m->endless ? 11 : 12) + clampi(crowd(m) - 4, 0, 6) / 2) / 5 /* 0144: 12 in the 5 waves, was 11 */ + (m->endless ? g->wave : 0); // stronger with more people (and in endless every time: was 2 * wave before he stopped being pushed, 0140)
        sfx(m, SFX_WHISTLE, EVERYONE);
        return;
    }
    g->fight_t++;
    if (--g->next_pow <= 0) drop_power(g, m);
    if (g->freeze) return; // no new yetis either (and a push's arrow waits too)
    if (g->warn) g->warn--;
    step_king(g, m);
    if (form(g, m)) step_groups(g, m);
    else if (g->to_spawn > 0 && --g->next_spawn <= 0) spawn(g, m);
    if (yetis_left(g)) return;
    // the wave is over
    g->done = ++g->wave;
    if (m->endless) m->points = g->done;
    if (!m->endless && g->wave >= WAVES) {
        g->won = 1; g->ending = 1;
        m->stars = score_stars(g);
        sfx(m, SFX_CHEER, EVERYONE);
        return;
    }
    g->phase = BREATHER; g->timer = BREAK;
    pick_twist(g, m);
    g->gave_heart = m->endless && g->wave % 3 == 0 && g->hearts < HEARTS;
    if (g->gave_heart) { g->hearts++; effect(g, FX_LOST, g->sx, g->sy - 60, -2); sfx(m, SFX_RESCUE, EVERYONE); }
    else sfx(m, SFX_BELLS, EVERYONE);
    m->stars = score_stars(g);
}

// ---- the picture
// Everyone's hits, best first (equal ones by seat), in one or two columns under "Saved!"
static void draw_hits(const Match *m, int me) {
    int list[MAXP], k = 0;
    char t[16];
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        int at = k++;
        while (at > 0 && m->own[list[at - 1]] < m->own[p]) { list[at] = list[at - 1]; at--; }
        list[at] = p;
    }
    if (!k) return;
    int two = k > 5, rows = two ? (k + 1) / 2 : k, w = two ? 112 : 140, top = 88;
    shade(two ? 6 : 50, top - 2, two ? 228 : 140, rows * 15 + 4, RGB(24, 32, 72), 26);
    for (int i = 0; i < k; i++) {
        int p = list[i], x = two ? 8 + i / rows * 116 : 50, y = top + 7 + i % rows * 15;
        if (p == me) rect(x, y - 7, w - 4, 14, RGB(96, 80, 24));
        sprite(&art_mini[m->who[p]], MINI_DOWN, x + 8, y - 1, 0);
        text_at(x + 18, y, names[m->who[p]], p == me ? YELLOW : WHITE);
        snprintf(t, sizeof t, m->own[p] == 1 ? "%d hit" : "%d hits", (int)m->own[p]);
        text_at(x + w - 8 - text_width(t), y, t, WHITE);
    }
}
static unsigned hash(int x, int y) { unsigned h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
// Yetis are drawn here and not with art(), so they can be bigger and flash
static const char *const yeti_px[2][17] = {
    { ".....kkkkkk.....", "...kkwwwwwwkk...", "..kwwwwwwwwwwk..", "..kwkkkwwkkkwk..", "..kksssssssskk..", "..ksskssssksk...",
      "..kssssssssssk..", "..ksssbbbbsssk..", ".kwkssssssssskk.", "kwwwkkkkkkkkwwwk", "kwwwwwwwwwwwwwwk", "kwEkwwwwwwwwkEwk",
      "ksk.kwwwwwwwk.sk", ".k..kwwwwwwwk..k", "....kwwkkkwwk...", "...kssk..ksskk..", "...kkkk...kkkk.." },
    { ".....kkkkkk.....", "...kkwwwwwwkk...", "..kwwwwwwwwwwk..", "..kwkkkwwkkkwk..", "..kksssssssskk..", "..ksskssssksk...",
      "..kssssssssssk..", "..ksssbbbbsssk..", ".kwkssssssssskk.", "kwwwkkkkkkkkwwwk", "kwwwwwwwwwwwwwwk", "kwEkwwwwwwwwkEwk",
      "ksk.kwwwwwwwk.sk", ".k..kwwwwwwwk..k", "....kwwkkkwwk...", "....kssk.kssk...", "....kkkk.kkkk..." } };
static const char *const little_px[2][13] = {
    { "...kkkkkk...", "..kwwwwwwk..", ".kwkkwwkkwk.", ".kksssssskk.", ".ksksssskskk", ".kssbbbbssk.", "kwkkssssk.wk",
      "kwwwkkkkwwwk", "ksEwwwwwwEsk", ".k.kwwwwk.k.", "...kwkkwk...", "..kssk.kssk.", "..kkkk.kkkk." },
    { "...kkkkkk...", "..kwwwwwwk..", ".kwkkwwkkwk.", ".kksssssskk.", ".ksksssskskk", ".kssbbbbssk.", "kwkkssssk.wk",
      "kwwwkkkkwwwk", "ksEwwwwwwEsk", ".k.kwwwwk.k.", "...kwkkwk...", "...kssk.kssk", "...kkkk.kkkk" } };
static void yeti_skin(const char *const *rows, int n, int cx, int top, int zoom, int flip, int flat, int skin) { // skin: another face color, or -1
    int w = strlen(rows[0]);
    for (int r = 0; r < n; r++)
        for (int c = 0; c < w; c++) {
            char k = rows[r][flip ? w - 1 - c : c];
            int col = k == 'k' ? RGB(32, 24, 48) : k == 'w' ? RGB(248, 248, 248) : k == 'E' ? RGB(192, 200, 224) : k == 's' ? (skin >= 0 ? skin : RGB(112, 152, 216)) : k == 'b' ? RGB(24, 40, 104) : -1;
            if (col < 0) continue;
            if (flat >= 0 && k != 'k') col = flat;
            rect(cx - w * zoom / 2 + c * zoom, top + r * zoom, zoom, zoom, col);
        }
}
static void yeti_art(const char *const *rows, int n, int cx, int top, int zoom, int flip, int flat) { yeti_skin(rows, n, cx, top, zoom, flip, flat, -1); }
static void draw_sled(int x, int y, int a, int flip) { // a sled yeti's shield, held up in front: x, y its middle, a the way the yeti goes
    int side = abs(icos(a)) > abs(isin(a)), ink = RGB(32, 24, 48), wood = RGB(200, 64, 48), light = RGB(240, 120, 88), run = RGB(144, 152, 176);
    if (side) { // seen from the side: a tall board, runners along its edge
        int dx = flip ? -1 : 1;
        rect(x - 2, y - 7, 5, 15, ink); rect(x - 1, y - 6, 3, 13, wood); rect(x - 1, y - 6, 1, 13, light);
        rect(x + dx * 3, y - 7, 1, 15, run); rect(x + dx * 3 - (dx < 0), y - 8, 2, 1, run);
    } else { // from the front or the back: a wide board with two runners
        rect(x - 8, y - 5, 17, 10, ink); rect(x - 7, y - 4, 15, 8, wood); rect(x - 7, y - 4, 15, 1, light);
        for (int i = 0; i < 3; i++) rect(x - 5 + i * 5, y - 2, 1, 5, RGB(144, 40, 32));
        rect(x - 6, y + 5, 2, 2, run); rect(x + 5, y + 5, 2, 2, run);
    }
}
static void draw_yeti(const Defense *g, const Match *m, const Yeti *y, int x, int yy) { // x, yy: the feet on the screen
    if (y->wait) { // a snow pile that shakes more and more (the King's is huge)
        int shake = y->wait < WARN / 2 && m->tick / 2 & 1 ? 1 : 0, r = 7 + (WARN - y->wait % WARN) / 12 + (y->kind == KING ? 10 : 0);
        disc(x + shake, yy - 2, r + 1, r / 2 + 2, RGB(96, 120, 176));
        disc(x + shake, yy - 3, r, r / 2 + 1, RGB(248, 248, 248));
        disc(x + shake - 2, yy - 4, r / 2, r / 4 + 1, RGB(216, 228, 248));
        if (y->wait < WARN / 2 && m->tick / 6 & 1) text(x, yy - 16, "!", RED);
        return;
    }
    int k = y->kind, step = y->daze || y->bonk || g->freeze ? 0 : y->age / 10 & 1, flip = y->x / ONE > g->sx;
    int flat = y->flash & 2 ? RGB(232, 72, 72) : g->freeze ? RGB(168, 220, 248) : -1, skin = k == SPLIT ? RGB(184, 112, 216) : k == KING ? RGB(96, 128, 232) : -1;
    int bob = y->bonk ? (y->bonk / 5 & 1) * 2 : step, top = yy - tall(k) - bob;
    int face = iatan((g->sy * ONE - y->y) / 16, (g->sx * ONE - y->x) / 16), sx = x + icos(face) * 8 / 256, sy = yy - 8 + isin(face) * 4 / 256 - bob;
    int behind = k == SHIELD && !y->bonk && isin(face) < -80; // walking up: the sled is in front, so behind it on the picture
    disc(x, yy, k == KING ? 22 : k == BIG ? 12 : k == LITTLE ? 6 : 8, k == KING ? 6 : k == BIG ? 4 : 3, RGB(136, 160, 208));
    if (behind) draw_sled(sx, sy, face, flip);
    if (k == LITTLE) yeti_skin(little_px[step], 13, x, top, 1, flip, flat, skin);
    else if (k == BIG) yeti_skin(little_px[step], 13, x, top, 2, flip, flat, skin);
    else yeti_skin(yeti_px[step], 17, x, top, k == KING ? 3 : 1, flip, flat, skin);
    if (k == SPLIT) { line(x - 4, top + 9, x - 1, top + 12, RGB(32, 24, 48)); line(x + 3, top + 10, x + 1, top + 13, RGB(32, 24, 48)); } // cracks: it bursts
    if (k == SHIELD && !behind) { if (y->bonk) draw_sled(x, top - 4 - (y->bonk / 6 & 1) * 2, 64, flip); else draw_sled(sx, sy, face, flip); } // up high while it winds up
    if (k == KING) { // a gold crown
        int c = RGB(248, 200, 48), d = RGB(176, 120, 24);
        rect(x - 13, top - 4, 27, 7, RGB(32, 24, 48)); rect(x - 12, top - 3, 25, 5, c); rect(x - 12, top + 1, 25, 1, d);
        for (int i = 0; i < 4; i++) { rect(x - 13 + i * 8, top - 10, 5, 7, RGB(32, 24, 48)); rect(x - 12 + i * 8, top - 9, 3, 6, c); }
        rect(x - 1, top - 2, 3, 3, RGB(232, 48, 48));
    }
    int full = full_hp(g, k);
    if (full > 1 && k != KING) for (int i = 0; i < full; i++) { // its hits left, as little dots over its head (the King has his bar at the top)
        int dx = x - (full - 1) * 3 + i * 6;
        rect(dx - 2, top - 7, 5, 4, RGB(32, 24, 48));
        rect(dx - 1, top - 6, 3, 2, i < y->hp ? RGB(232, 48, 48) : RGB(176, 184, 200));
    }
    if (y->daze && k != KING) for (int i = 0; i < 3; i++) { // stars go round its head
        int a = m->tick * 6 + i * 85;
        rect(x + icos(a) * 8 / 256 - 1, top + 2 + isin(a) * 3 / 256, 2, 2, RGB(248, 224, 48));
    }
    if (g->freeze && m->tick / 10 % 3 == 0) { rect(x - 5, top + 3, 1, 3, RGB(248, 248, 248)); rect(x - 6, top + 4, 3, 1, RGB(248, 248, 248)); } // a glint of ice
    if (y->bonk && (y->bonk < (k == KING ? KING_BONK : BONK) - 16 || m->tick / 3 & 1)) { // about to hit the snowman
        int ey = top - (k == KING ? 16 : 12);
        disc(x, ey, 6, 6, RGB(144, 16, 32)); disc(x, ey, 5, 5, RGB(248, 224, 48));
        rect(x - 1, ey - 4, 2, 5, RGB(144, 16, 32)); rect(x - 1, ey + 3, 2, 2, RGB(144, 16, 32));
    }
}
// The big snowman. It loses a piece with every heart: the hat, an arm, the other arm, the scarf. At 0 it falls over
static void draw_snowman(const Defense *g, const Match *m, int x, int y, int cheer) { // x, y: its feet
    int h = g->hearts, ink = RGB(40, 56, 104), snow = RGB(248, 248, 248), pale = RGB(200, 216, 240), stick = RGB(112, 64, 24), coal = RGB(32, 24, 40);
    disc(x, y, 18, 5, RGB(136, 160, 208));
    if (g->shake) x += (g->shake & 2 ? 2 : -2) * g->shake / 12;
    if (h <= 0) { // fallen over
        disc(x, y - 9, 14, 10, ink); disc(x, y - 9, 13, 9, snow); disc(x - 3, y - 12, 8, 5, snow);
        disc(x + 20, y + 2, 10, 8, ink); disc(x + 20, y + 2, 9, 7, snow);
        disc(x - 22, y + 4, 8, 7, ink); disc(x - 22, y + 4, 7, 6, snow);
        rect(x - 25, y + 2, 2, 2, coal); rect(x - 20, y + 2, 2, 2, coal); rect(x - 29, y + 4, 5, 2, RGB(248, 144, 32));
        rect(x + 30, y - 9, 3, 13, coal); rect(x + 33, y - 7, 11, 9, coal); rect(x + 34, y - 7, 2, 9, RGB(232, 48, 48));
        return;
    }
    int wobble = 0;
    for (int i = 0; i < YETIS; i++) if (g->yeti[i].kind && g->yeti[i].bonk > BONK - 12) wobble = m->tick & 2 ? 1 : -1;
    int tilt = h == 1 ? 3 : 0, bx = x + wobble, mx = bx + tilt / 2, hx = bx + tilt, up = cheer ? (m->tick / 8 & 1) * 2 : 0;
    // bottom, middle, head
    disc(bx, y - 12, 15, 13, ink); disc(bx, y - 12, 14, 12, snow); disc(bx + 4, y - 9, 8, 7, pale); disc(bx - 3, y - 15, 8, 6, snow);
    // arms
    if (h >= 3) { line(mx - 9, y - 30, mx - 22, y - 38 - up, stick); line(mx - 9, y - 29, mx - 22, y - 37 - up, stick); line(mx - 18, y - 36 - up, mx - 21, y - 42 - up, stick); }
    if (h >= 4) { line(mx + 9, y - 30, mx + 22, y - 38 - up, stick); line(mx + 9, y - 29, mx + 22, y - 37 - up, stick); line(mx + 18, y - 36 - up, mx + 21, y - 42 - up, stick); }
    disc(mx, y - 31, 11, 10, ink); disc(mx, y - 31, 10, 9, snow); disc(mx + 3, y - 29, 6, 5, pale); disc(mx - 2, y - 33, 6, 5, snow);
    for (int i = 0; i < 3; i++) rect(mx - 1, y - 36 + i * 5, 2, 2, coal);
    disc(hx, y - 47, 9, 8, ink); disc(hx, y - 47, 8, 7, snow); disc(hx + 2, y - 45, 5, 4, pale); disc(hx - 1, y - 48, 5, 4, snow);
    rect(hx - 4, y - 50, 2, 2, coal); rect(hx + 2, y - 50, 2, 2, coal);
    for (int i = 0; i < 6; i++) rect(hx + 1 + i, y - 47 + i / 3, 1, 2 - i / 3, RGB(248, 144, 32)); // carrot
    for (int i = 0; i < 4; i++) rect(hx - 3 + i * 2, y - 43 + (i == 0 || i == 3 ? 0 : 1), 1, 1, coal); // smile
    if (h >= 2) { // scarf
        rect(hx - 9, y - 41, 17, 4, RGB(144, 16, 32)); rect(hx - 8, y - 41, 15, 3, RGB(232, 48, 48));
        for (int i = 0; i < 4; i++) rect(hx - 6 + i * 4, y - 41, 1, 3, RGB(248, 248, 248));
        rect(hx + 3, y - 38, 4, 9, RGB(144, 16, 32)); rect(hx + 4, y - 38, 2, 8, RGB(232, 48, 48));
    }
    if (h >= 5) { // top hat
        rect(hx - 10, y - 55, 20, 3, coal); rect(hx - 7, y - 68, 14, 14, coal); rect(hx - 6, y - 58, 12, 3, RGB(232, 48, 48));
        rect(hx - 5, y - 67, 2, 8, RGB(72, 64, 88));
    }
}
static void draw_dropped(const Defense *g, int x, int y) { // what the snowman lost, in the snow next to it
    int h = g->hearts, stick = RGB(112, 64, 24);
    if (h < 5 && h > 0) { rect(x - 34, y - 3, 14, 3, RGB(32, 24, 40)); rect(x - 31, y - 12, 9, 10, RGB(32, 24, 40)); rect(x - 30, y - 6, 7, 2, RGB(232, 48, 48)); }
    if (h < 4 && h > 0) { line(x + 22, y + 4, x + 36, y + 1, stick); line(x + 30, y + 2, x + 33, y - 2, stick); }
    if (h < 3 && h > 0) { line(x - 30, y + 7, x - 17, y + 9, stick); line(x - 26, y + 8, x - 28, y + 4, stick); }
    if (h < 2 && h > 0) { rect(x + 18, y - 6, 12, 3, RGB(144, 16, 32)); rect(x + 19, y - 6, 10, 2, RGB(232, 48, 48)); }
}
static void draw_ball(const Ball *s, int ox, int oy) {
    int x = ox + s->x / ONE, y = oy + s->y / ONE;
    if (s->big) { // rolls along the ground
        int a = s->left * 24;
        disc(x, y, 7, 2, RGB(136, 160, 208));
        disc(x, y - 6, 7, 7, RGB(64, 88, 152)); disc(x, y - 6, 6, 6, RGB(248, 248, 248)); disc(x + 2, y - 4, 3, 3, RGB(208, 220, 244));
        rect(x + icos(a) * 4 / 256, y - 6 + isin(a) * 4 / 256, 2, 2, RGB(160, 180, 224));
        return;
    }
    int up = 8 + (LIFE - s->left) * s->left / 120;
    disc(x, y, 3, 1, RGB(136, 160, 208));
    sprite(&art_snowball, 0, x, y - up, 0);
}
// A power-up's picture, about 12x12 around x, y: cocoa, a snow shovel, a big snowball, an ice crystal, a heart, a snow helper
static void power_icon(int kind, int x, int y) {
    const int ink = RGB(32, 24, 48), white = RGB(248, 248, 248);
    if (kind == P_RAPID) { // a mug of hot cocoa with steam
        rect(x - 5, y - 2, 9, 8, ink); rect(x - 4, y - 1, 7, 6, RGB(232, 48, 48)); rect(x - 4, y - 1, 7, 2, RGB(112, 64, 24));
        rect(x + 4, y, 3, 4, ink); rect(x + 4, y + 1, 1, 2, RGB(232, 48, 48)); rect(x - 3, y + 2, 1, 2, RGB(248, 152, 152));
        rect(x - 3, y - 5, 1, 2, white); rect(x, y - 6, 1, 2, white); rect(x - 2, y - 7, 1, 1, white);
    } else if (kind == P_SHOVEL) { // a snow shovel
        line(x - 6, y - 6, x, y, ink); line(x - 4, y - 6, x + 1, y - 1, ink); line(x - 5, y - 6, x, y - 1, RGB(160, 96, 40)); line(x - 5, y - 5, x, y, RGB(160, 96, 40));
        rect(x - 8, y - 8, 5, 3, ink); rect(x - 7, y - 7, 3, 1, RGB(160, 96, 40)); // the grip
        rect(x - 2, y - 1, 8, 7, ink); rect(x - 1, y, 6, 5, RGB(64, 168, 232)); rect(x - 1, y, 6, 1, RGB(168, 216, 248));
    } else if (kind == P_BIG) { // a big snowball
        disc(x, y, 6, 6, RGB(64, 88, 152)); disc(x, y, 5, 5, white); disc(x + 2, y + 2, 2, 2, RGB(208, 220, 244)); rect(x - 2, y - 3, 2, 1, RGB(208, 220, 244));
    } else if (kind == P_FREEZE) { // an ice crystal
        int c = RGB(40, 136, 224);
        for (int i = 0; i < 3; i++) { int a = i * 43; line(x - icos(a) * 6 / 256, y - isin(a) * 6 / 256, x + icos(a) * 6 / 256, y + isin(a) * 6 / 256, c); }
        rect(x - 1, y - 1, 3, 3, white); rect(x - 1, y - 7, 3, 1, c); rect(x - 1, y + 6, 3, 1, c);
    } else if (kind == P_HEART) sprite(&art_heart, 0, x, y, 0);
    else if (kind == P_HELPER) { // a little snowman
        disc(x, y + 2, 5, 4, ink); disc(x, y + 2, 4, 3, white); disc(x, y - 4, 4, 3, ink); disc(x, y - 4, 3, 2, white);
        rect(x - 2, y - 5, 1, 1, ink); rect(x + 1, y - 5, 1, 1, ink); rect(x, y - 4, 3, 1, RGB(248, 144, 32)); rect(x - 3, y - 1, 7, 1, RGB(232, 48, 48));
    }
}
static void draw_pow(const Pow *f, int x, int y, int tick) { // one lying in the yard: it glows, and blinks when it's nearly gone
    if (f->t < 120 && tick / 4 & 1) return;
    int bob = tick / 12 & 1;
    disc(x, y, 8, 3, RGB(168, 188, 228));
    ellipse(x, y, 9 + (tick / 8 & 1), 4, RGB(248, 208, 48));
    disc(x, y - 9 - bob, 8, 8, RGB(255, 244, 192));
    power_icon(f->kind, x, y - 9 - bob);
}
static void draw_helper(const Helper *h, int x, int y, int tick) { // a little snowman that throws: x, y its feet
    if (h->t < 120 && tick / 4 & 1) return;
    const int ink = RGB(40, 56, 104), snow = RGB(248, 248, 248), coal = RGB(32, 24, 40);
    int arm = h->cool > HELPER_COOL - 8 ? -4 : 0, d = h->look;
    disc(x, y, 8, 3, RGB(136, 160, 208));
    disc(x, y - 6, 7, 6, ink); disc(x, y - 6, 6, 5, snow);
    disc(x, y - 15, 5, 5, ink); disc(x, y - 15, 4, 4, snow);
    rect(x - 2 + d, y - 17, 1, 2, coal); rect(x + 1 + d, y - 17, 1, 2, coal); rect(x + (d < 0 ? -3 : 0) + d, y - 15, 3, 1, RGB(248, 144, 32));
    rect(x - 5, y - 21, 11, 2, coal); rect(x - 3, y - 26, 7, 5, coal); rect(x - 3, y - 22, 7, 1, RGB(48, 168, 72)); // a little green hat
    line(x + 5, y - 8, x + 10, y - 11 + arm, RGB(112, 64, 24)); line(x - 5, y - 8, x - 10, y - 11, RGB(112, 64, 24));
}
static void draw_man(const Defense *g, const Match *m, int p, int x, int y, int me) {
    const Man *u = &g->man[p];
    int f = u->look == 2 ? MINI_SIDE : u->look ? MINI_UP : MINI_DOWN;
    if (g->ending && g->won) f = MINI_CHEER;
    else if (u->throw) f = (u->throw > 5 ? MINI_WINDUP : MINI_THROW) + (u->look == 2 ? 2 : u->look);
    else if (u->moving) f += walk_frame(m->tick);
    int up = g->ending && g->won ? (g->ending / 6 + p) % 2 * 3 : 0;
    mini(m, p, f, x, y - up, (u->look == 2 || u->throw) && u->flip, me);
    if (u->power && !g->ending && (u->power_t > 120 || m->tick / 4 & 1)) { // the power-up, over their head (blinks at the end)
        int iy = y - up - (p == me ? 30 : 21);
        disc(x, iy, 8, 8, RGB(32, 24, 48)); disc(x, iy, 7, 7, RGB(255, 244, 192));
        power_icon(u->power, x, iy);
        rect(x - 7, iy + 9, 15, 3, RGB(32, 24, 48)); rect(x - 6, iy + 10, u->power_t * 13 / POWER_TIME, 1, RGB(248, 200, 48)); // the time left
    }
}
static void pointer(int x, int y, int angle, int color) { // a small arrow
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 8; i++) { int r = (7 - i) / 2 + !pass; disc(x + icos(angle) * i / 256, y + isin(angle) * i / 256, r, r, pass ? color : RGB(32, 24, 40)); }
}
static void big_arrow(int x, int y, int angle, int color) { // the big push's warning arrow, about 30 long: its tip points the way of angle
    int cx = icos(angle), sy = isin(angle), px = -sy, py = cx; // along it, and across it
    for (int pass = 0; pass < 2; pass++) for (int i = -32; i <= 28; i++) { // in half pixels from the middle: the shaft, then the head
        int half = i < 4 ? 3 : (28 - i) * 11 / 24, ink = pass ? color : RGB(32, 24, 40);
        if (!pass) half += 2;
        int ax = x + cx * i / 512, ay = y + sy * i / 512;
        line(ax - px * half / 256, ay - py * half / 256, ax + px * half / 256, ay + py * half / 256, ink);
        line(ax - px * half / 256 + 1, ay - py * half / 256, ax + px * half / 256 + 1, ay + py * half / 256, ink); // no gaps on a slant
    }
}
static int seen(int x, int y) { return x > -4 && x < GW + 4 && y > 16 && y < GH + 4; }
// Who and what is off the picture: friends as a face in their color, yetis as a red arrow, the snowman as a white one
static void draw_edges(const Defense *g, const Match *m, int me, int ox, int oy) {
    int bx[12], by[12], n = 0, tried = me >= 0 ? 1 << me : 0;
    // the snowman
    int sx = ox + g->sx, sy = oy + g->sy - 30;
    if (!seen(sx, sy + 20) && !seen(sx, sy - 20)) {
        int x = clampi(sx, 14, GW - 15), y = clampi(sy, 30, GH - 14), a = iatan(sy - y, sx - x);
        pointer(x + icos(a) * 7 / 256, y + isin(a) * 7 / 256, a, RGB(248, 248, 248));
        disc(x, y, 9, 9, RGB(32, 24, 40)); disc(x, y, 8, 8, RGB(64, 120, 240));
        disc(x, y + 3, 4, 3, RGB(248, 248, 248)); disc(x, y - 3, 3, 3, RGB(248, 248, 248)); rect(x - 3, y - 7, 6, 2, RGB(32, 24, 40));
        bx[n] = x; by[n++] = y;
    }
    // yetis
    for (int i = 0; i < YETIS; i++) {
        const Yeti *t = &g->yeti[i];
        int px = ox + t->x / ONE, py = oy + t->y / ONE - 8, clear = 1;
        if (!t->kind || seen(px, py) || n >= 12) continue;
        int x = clampi(px, 6, GW - 7), y = clampi(py, 21, GH - 6), a = iatan(py - y, px - x);
        for (int k = 0; k < n; k++) if (abs(bx[k] - x) < 9 && abs(by[k] - y) < 9) clear = 0;
        if (!clear) continue;
        bx[n] = x; by[n++] = y;
        if (t->wait) { if (m->tick / 8 & 1) disc(x, y, 3, 3, RGB(232, 48, 48)); continue; }
        pointer(x - icos(a) * 3 / 256, y - isin(a) * 3 / 256, a, RGB(232, 48, 48));
    }
    // friends: the nearest 4
    for (int k = 0; k < 4; k++) {
        int best = -1, near = 1 << 30, clear = 1;
        for (int p = 0; p < MAXP; p++) {
            int px = ox + g->man[p].x / ONE, py = oy + g->man[p].y / ONE, d = (px - 120) * (px - 120) + (py - 97) * (py - 97);
            if (tried >> p & 1 || !m->here[p] || seen(px, py) || d > near) continue;
            best = p; near = d;
        }
        if (best < 0) return;
        tried |= 1 << best;
        int px = ox + g->man[best].x / ONE, py = oy + g->man[best].y / ONE, x = clampi(px, 15, GW - 16), y = clampi(py, 31, GH - 15), a = iatan(py - y, px - x);
        for (int i = 0; i < n; i++) if (abs(bx[i] - x) < 17 && abs(by[i] - y) < 17) clear = 0;
        if (!clear || n >= 12) { k--; continue; }
        bx[n] = x; by[n++] = y;
        pointer(x + icos(a) * 6 / 256, y + isin(a) * 6 / 256, a, color_of(m, best));
        disc(x, y, 9, 9, RGB(32, 24, 40)); disc(x, y, 8, 8, color_of(m, best));
        Sheet head = art_mini[m->who[best]];
        head.h = 11;
        sprite(&head, 0, x, y, 0);
    }
}
static void draw_yard(const Defense *g, int ox, int oy, int tick) {
    const int snow = RGB(224, 232, 248), white = RGB(248, 248, 248), pale = RGB(192, 208, 240), bank = RGB(176, 196, 232);
    static const uint16_t bulbs[4] = { RGB(232, 48, 48), RGB(248, 208, 48), RGB(48, 168, 72), RGB(64, 120, 240) };
    fill(bank);
    for (int cy = (-oy) / 14 - 1; cy <= (GH - oy) / 14 + 1; cy++) for (int cx = (-ox) / 14 - 1; cx <= (GW - ox) / 14 + 1; cx++) { // snow outside, with trees
        unsigned h = hash(cx, cy + 50);
        int x = cx * 14 + h % 13, y = cy * 14 + h / 16 % 13;
        if (x > -30 && y > -30 && x < g->w + 30 && y < g->h + 30) continue;
        rect(ox + x, oy + y, 1, 1, white);
    }
    rect(ox - 4, oy - 4, g->w + 8, g->h + 8, white); rect(ox - 2, oy - 2, g->w + 4, g->h + 4, pale); rect(ox, oy, g->w, g->h, snow);
    for (int cy = (-oy) / 12 - 1; cy <= (GH - oy) / 12; cy++) for (int cx = (-ox) / 12 - 1; cx <= (GW - ox) / 12; cx++) { // specks and drifts
        unsigned h = hash(cx, cy);
        int x = cx * 12 + h % 11, y = cy * 12 + h / 16 % 11;
        if (x < 2 || y < 2 || x > g->w - 10 || y > g->h - 4) continue;
        rect(ox + x, oy + y, 1, 1, h & 4096 ? white : pale);
        if (h >> 20 < 260) { rect(ox + x, oy + y, 7, 1, pale); rect(ox + x + 1, oy + y - 1, 5, 1, white); }
    }
    // a path round the snowman: where the yetis stop
    for (int i = 0; i < 64; i++) {
        int a = i * 4, x = ox + g->sx + icos(a) * 27 / 256, y = oy + g->sy + isin(a) * 19 / 256;
        if (i & 1) rect(x - 1, y, 3, 1, RGB(168, 188, 228));
    }
    // trees around the yard: on its edge, never in the way
    for (int x = -10; x < g->w + 20; x += 30) sprite(&art_obstacles, hash(x, 1) & 1, ox + x, oy - 22 - (int)(hash(x, 2) % 4), 0);
    for (int y = 14; y < g->h; y += 34) { sprite(&art_obstacles, hash(y, 3) & 1, ox - 20, oy + y, 0); sprite(&art_obstacles, hash(y, 4) & 1, ox + g->w + 20, oy + y, 0); }
    for (int x = 4; x < g->w; x += 40) { static const uint8_t low[4] = { 2, 5, 3, 6 }; sprite(&art_obstacles, low[hash(x, 5) & 3], ox + x, oy + g->h + 10, 0); }
    for (int x = 0; x <= g->w; x++) { // fairy lights along the top
        int sag = x % 28, y = oy - 6 + (sag * (28 - sag)) / 56;
        rect(ox + x, y, 1, 1, RGB(40, 56, 88));
        if (x % 14 == 7) { int c = (x / 14 + tick / 30) & 3; rect(ox + x - 1, y + 1, 3, 3, RGB(40, 56, 88)); rect(ox + x - 1, y + 1, 2, 2, bulbs[c]); }
    }
}

static void draw(const void *state, const Match *m, int me) {
    const Defense *g = state;
    char t[48];
    if (me >= 0 && !m->here[me]) me = -1;
    int big = g->w > 224, x = g->sx, y = g->sy - 20, ox = (GW - g->w) / 2, oy = 30;
    if (me >= 0) { x = g->man[me].x / ONE; y = g->man[me].y / ONE; }
    if (big) { ox = clampi(120 - x, GW - g->w - 14, 14); oy = clampi(100 - y, GH - g->h - 10, 34); }
    draw_yard(g, ox, oy, m->tick);
    draw_dropped(g, ox + g->sx, oy + g->sy);
    for (int i = 0; i < POWS; i++) if (g->pow[i].kind) draw_pow(&g->pow[i], ox + g->pow[i].x, oy + g->pow[i].y, m->tick);
    // everything with height, the far ones first: the snowman, yetis, people, snowballs, snow helpers
    struct { int y, what; } list[1 + YETIS + MAXP + BALLS + HELPERS], one;
    int n = 0;
    list[n].y = g->sy; list[n++].what = 0;
    for (int i = 0; i < YETIS; i++) if (g->yeti[i].kind) { list[n].y = g->yeti[i].y / ONE - (g->yeti[i].wait ? 6 : 0); list[n++].what = 100 + i; }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { list[n].y = g->man[p].y / ONE + 7; list[n++].what = 200 + p; }
    for (int i = 0; i < BALLS; i++) if (g->ball[i].left) { list[n].y = g->ball[i].y / ONE; list[n++].what = 300 + i; }
    for (int i = 0; i < HELPERS; i++) if (g->helper[i].t) { list[n].y = g->helper[i].y; list[n++].what = 400 + i; }
    for (int i = 1; i < n; i++) { one = list[i]; int j = i; for (; j && list[j - 1].y > one.y; j--) list[j] = list[j - 1]; list[j] = one; }
    for (int i = 0; i < n; i++) {
        int k = list[i].what;
        if (k >= 400) draw_helper(&g->helper[k - 400], ox + g->helper[k - 400].x, oy + g->helper[k - 400].y, m->tick);
        else if (k >= 300) draw_ball(&g->ball[k - 300], ox, oy);
        else if (k >= 200) draw_man(g, m, k - 200, ox + g->man[k - 200].x / ONE, oy + g->man[k - 200].y / ONE, me);
        else if (k >= 100) draw_yeti(g, m, &g->yeti[k - 100], ox + g->yeti[k - 100].x / ONE, oy + g->yeti[k - 100].y / ONE);
        else draw_snowman(g, m, ox + g->sx, oy + g->sy, g->won);
    }
    // a yeti behind the snowman still shows its "!"
    for (int i = 0; i < YETIS; i++) {
        const Yeti *u = &g->yeti[i];
        if (u->kind && u->bonk && u->y / ONE < g->sy && (u->bonk < (u->kind == KING ? KING_BONK : BONK) - 16 || m->tick / 3 & 1)) {
            int bx = ox + u->x / ONE, by = oy + u->y / ONE - tall(u->kind) - (u->kind == KING ? 16 : 12);
            disc(bx, by, 6, 6, RGB(144, 16, 32)); disc(bx, by, 5, 5, RGB(248, 224, 48)); rect(bx - 1, by - 4, 2, 5, RGB(144, 16, 32)); rect(bx - 1, by + 3, 2, 2, RGB(144, 16, 32));
        }
    }
    if (me >= 0) sprite(&art_arrow, m->tick / 16 & 1, ox + g->man[me].x / ONE, clampi(oy + g->man[me].y / ONE - 14, 20, GH), 0); // yours is never hidden, nor over the bar
    for (int i = 0; i < FXS; i++) {
        const Fx *f = &g->fx[i];
        int fx = ox + f->x, fy = oy + f->y, ago = f->t - 1;
        if (!f->t) continue;
        if (f->kind == FX_PUFF && ago < 15) sprite(&art_puff, ago / 5, fx, fy - 6 - ago / 4, 0);
        else if (f->kind == FX_SPLAT && ago < 12) sprite(&art_splat, ago / 4, fx, fy - 8, 0);
        else if (f->kind == FX_POP && ago < 18) for (int k = 0; k < 6; k++) sprite(&art_puff, ago / 6, fx + icos(k * 43) * (4 + ago) / 256, fy - 8 + isin(k * 43) * (4 + ago) * 2 / 3 / 256 - ago / 4, 0);
        else if (f->kind == FX_GOT && ago < 36 && f->by == me && me >= 0) text(fx, fy - 26 - ago / 4, "Got it!", YELLOW);
        else if (f->kind == FX_LOST && ago < 50) text(fx, fy - ago / 3, f->by == -2 ? "+1 heart" : "-1 heart", f->by == -2 ? GREEN : RED);
        else if (f->kind == FX_POWER && ago < 50 && (f->by == -3 || (f->by == me && me >= 0))) text(clampi(fx, 60, GW - 60), fy - 30 - ago / 4, power_names[f->what], f->what == P_HEART ? GREEN : f->what == P_FREEZE ? BLUE : RED);
        else if (f->kind == FX_SLED && ago < 30) draw_sled(fx + ago / 2, fy - 12 - ago * (20 - ago) / 12, ago * 9, ago & 4); // tumbles away
        else if (f->kind == FX_ROAR && ago < 40) text(fx + (ago / 2 & 1), fy - ago / 6, "ROAR!", RED);
        else if (f->kind == FX_CLONK && ago < 24 && f->by == me && me >= 0) text(fx, fy - 20 - ago / 4, "Clonk! Hit its side", DARK);
    }
    // gentle snowfall
    for (int i = 0; i < 16; i++) {
        int fx = (i * 73 + m->tick / (1 + i % 2) - ox / 2 + 960) % GW, fy = (i * 47 + m->tick / (1 + i % 3) - oy / 2 + 960) % GH;
        rect(fx, fy, 1 + (i % 4 == 0), 1, RGB(248, 248, 248));
    }
    if (big) draw_edges(g, m, me, ox, oy);
    // the bar at the top: the snowman's hearts, the wave, the yetis still to come
    rect(0, 0, GW, 14, RGB(24, 32, 72)); rect(0, 13, GW, 1, RGB(96, 136, 208));
    for (int i = 0; i < HEARTS; i++) { if (i < g->hearts) sprite(&art_heart, 0, 10 + i * 13, 7, 0); else sprite_flat(&art_heart, 0, 10 + i * 13, 7, 0, RGB(64, 72, 112)); }
    if (m->endless) snprintf(t, sizeof t, "Wave %d", (int)g->wave + 1);
    else snprintf(t, sizeof t, "Wave %d of %d", clampi(g->wave + 1, 1, WAVES), WAVES);
    text(124, 7, t, WHITE);
    int left = g->phase == FIGHT ? yetis_left(g) : 0;
    if (left) {
        snprintf(t, sizeof t, "%d", left);
        int r = GW - 4 - text_width(t);
        text_at(r, 7, t, WHITE);
        yeti_art(little_px[0], 7, r - 9, 2, 1, 0, -1);
    }
    const Yeti *king = the_king(g);
    if (king && !king->wait && !g->ending) { // the Yeti King's health bar, under the top bar
        shade(0, 14, GW, 11, RGB(24, 32, 72), 20);
        text_at(4, 20, "Yeti King", YELLOW);
        rect(62, 16, 174, 7, RGB(32, 24, 48)); rect(63, 17, 172, 5, RGB(96, 72, 104));
        rect(63, 17, 172 * clampi(king->hp, 0, g->king_full) / (g->king_full ? g->king_full : 1), 5, king->flash & 2 ? RGB(248, 152, 152) : RGB(232, 48, 48));
    }
    // the news in the middle
    int cy = 66;
    if (g->ending) {
        if (!m->over) text_big(120, cy, g->won ? "Saved!" : "Oh no!", g->won ? YELLOW : RED, 2);
        if (g->ending >= TALLY && !m->over) draw_hits(m, me);
    } else if (g->phase == BREATHER && (g->wave || m->tick >= 20)) {
        cy = oy + g->sy < 125 ? 141 : 33; // away from the snowman (its hat is 68 above its feet), and below the lights at the top
        snprintf(t, sizeof t, "Wave %d", (int)g->wave + 1);
        text_big(120, cy, !m->endless && g->wave == WAVES - 1 ? "Last wave!" : t, YELLOW, 2);
        int w = g->wave, e = m->endless; // what's new in this wave
        const char *say = !w ? "Yetis from every side!" : king_wave(g, m) ? "The Yeti King! Stop him early!" : g->gave_heart ? "+1 heart for the snowman!" :
                          w == (e ? 2 : 1) ? "Purple yetis burst into little ones!" : w == (e ? 4 : 2) ? "Sled yetis: hit them from the side!" :
                          w == 3 ? "Big yetis take 4 hits!" : "Well done!";
        int bw = text_width(say) + 10;
        shade(120 - bw / 2, cy + 9, bw, 13, RGB(24, 32, 72), 18);
        text(120, cy + 15, say, g->gave_heart && !king_wave(g, m) ? GREEN : WHITE);
        if (g->twist || g->shape) {
            if (g->twist && m->endless && twist_tips[g->twist][0]) snprintf(t, sizeof t, "%s", twist_tips[g->twist]);
            else if (g->twist) snprintf(t, sizeof t, "Twist: %s", twist_names[g->twist]);
            else snprintf(t, sizeof t, "%s", shape_tips[g->shape]);
            bw = text_width(t) + 10;
            shade(120 - bw / 2, cy + 23, bw, 13, RGB(144, 16, 32), 22);
            text(120, cy + 29, t, YELLOW);
        }
    } else if (g->phase == FIGHT && (((g->twist || g->shape == S_ESCORT || g->shape == S_PACKS) && g->fight_t < TWIST_SHOW) || g->warn)) { // and again as the wave starts
        const char *say = g->warn && g->spot >= 0 ? spot_names[g->spot] : g->twist ? twist_names[g->twist] : shape_names[g->shape]; // a big push: where it comes from
        cy = oy + g->sy < 125 ? 150 : 33;
        if (g->warn && g->spot >= 0) cy = g->spot >= 3 && g->spot <= 5 ? 33 : 150; // away from the arrow
        int zoom = text_width(say) * 2 + 12 > GW - 8 ? 1 : 2, bw = text_width(say) * zoom + 12; // the long one small
        if ((g->warn ? g->warn : g->fight_t) / 8 % 4) { shade(120 - bw / 2, cy - 2 - 5 * zoom, bw, 4 + 10 * zoom, RGB(144, 16, 32), 22); text_big(120, cy, say, YELLOW, zoom); }
    }
    if (g->warn && g->spot >= 0 && !g->ending && m->tick / 6 % 3) { // the push's arrow: at the edge of the picture, pointing to where it comes from
        int px, py;
        spot_xy(g, g->spot, 0, &px, &py);
        px += ox; py += oy - 8;
        int dx = px - 120, dy = py - 100, d = isqrt(dx * dx + dy * dy) + 1, r = clampi(d - 24, 0, 100);
        big_arrow(clampi(120 + dx * r / d, 22, GW - 23), clampi(100 + dy * r / d, 40, GH - 22), iatan(dy, dx), RGB(232, 48, 48));
    }
}

// ---- for the menus
static void icon(int x, int y, int tick) { // a yeti waddles to the snowman, and a snowball pops it
    int t = tick % 90, k = t < 60 ? t : 60;
    rect(x, y, 48, 32, RGB(224, 232, 248));
    rect(x, y, 48, 9, RGB(64, 112, 208));
    for (int i = 0; i < 7; i++) rect(x + (i * 13 + 3) % 47, y + (i * 5 + tick / 8) % 8, 1, 1, RGB(200, 220, 248));
    // the snowman, on the right
    disc(x + 38, y + 24, 7, 6, RGB(40, 56, 104)); disc(x + 38, y + 24, 6, 5, RGB(248, 248, 248));
    disc(x + 38, y + 15, 5, 4, RGB(40, 56, 104)); disc(x + 38, y + 15, 4, 3, RGB(248, 248, 248));
    rect(x + 33, y + 10, 10, 2, RGB(32, 24, 40)); rect(x + 35, y + 5, 6, 6, RGB(32, 24, 40));
    rect(x + 36, y + 14, 1, 1, RGB(32, 24, 40)); rect(x + 39, y + 14, 1, 1, RGB(32, 24, 40)); rect(x + 40, y + 15, 3, 1, RGB(248, 144, 32));
    // the yeti, from the left, and the snowball from the bottom
    if (t < 66) yeti_art(little_px[t / 8 & 1], 13, x + 6 + k / 5, y + 14, 1, 0, t >= 58 && t / 2 & 1 ? RGB(232, 72, 72) : -1);
    else if (t < 80) sprite(&art_puff, (t - 66) / 5, x + 18, y + 20, 0);
    if (t >= 36 && t < 58) { int b = t - 36; sprite(&art_snowball, 0, x + 30 - b * 12 / 22, y + 31 - b * 17 / 22, 0); }
}

// ---- CPU players and the how-to page
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int go(int dx, int dy) { return (dx > 4 ? BTN_RIGHT : dx < -4 ? BTN_LEFT : 0) | (dy > 3 ? BTN_DOWN : dy < -3 ? BTN_UP : 0); }
static int home_angle(const Match *m, int p) { // everyone looks after their own part of the yard
    int k = 0, n = 0;
    for (int q = 0; q < MAXP; q++) if (m->here[q]) { if (q < p) k++; n++; }
    return 64 + 128 / (n > 1 ? n : 2) + k * 256 / (n ? n : 1);
}
// good: 1 on the how-to page, 0 for a CPU, which is slow to see, often picks a far yeti, misses and dawdles.
// It walks over a power-up that's close by, and walks round a sled yeti to hit its side (a CPU doesn't always think of it)
static int defend(const Defense *g, const Match *m, int p, int good) {
    const Man *u = &g->man[p];
    int x = u->x / ONE, y = u->y / ONE + 7, home = home_angle(m, p), best = -1, low = 1 << 30, now = m->tick / 40;
    int few = m->players <= 4; // with few people a CPU teammate tries a bit harder, so it isn't worse than a first-timer
    int lazy = good ? 0 : clampi(crowd(m) - 4, 0, 6); // in a big crowd a CPU is slower to see and dawdles more, so a room filled with CPUs isn't easier than people
    for (int i = 0; i < YETIS; i++) {
        const Yeti *t = &g->yeti[i];
        if (!t->kind || t->wait) continue;
        if (!good && t->age < (few ? 10 + (int)luck(m, p, 50 + i, t->x / ONE) / 3 : 20 + LAZY_SEE * lazy + (int)luck(m, p, 50 + i, t->x / ONE))) continue; // hasn't seen it yet
        int sx = t->x / ONE - g->sx, sy = t->y / ONE - g->sy, ds = isqrt(sx * sx + sy * sy), dm = abs(t->x / ONE - x) + abs(t->y / ONE - y);
        int side = abs((int8_t)(iatan(sy, sx) - home));
        int v = ds + dm / 2 + side / 2 + (t->bonk ? -60 : 0) + (good ? 0 : (int)luck(m, p, 60 + i, now) * 3 / 2);
        if (v < low) { low = v; best = i; }
    }
    int grab = -1, gl = good ? 100 : 70; // a power-up close by: walk over it, unless a yeti winds up at the snowman (on the how-to only the first person, who shows it)
    for (int i = 0; i < POWS; i++) if (g->pow[i].kind) { int d = abs(g->pow[i].x - x) + abs(g->pow[i].y - y); if (d < gl) { gl = d; grab = i; } }
    if (grab >= 0 && (best < 0 || !g->yeti[best].bonk) && (good ? p == 0 : luck(m, p, 90, now) < 60)) return go(g->pow[grab].x - x, g->pow[grab].y - y);
    if (best < 0) { // back to its part of the yard, and wait there
        int hx = g->sx + icos(home) * 46 / 256 - x, hy = g->sy + isin(home) * 32 / 256 - y;
        if (!good && luck(m, p, 70, now) < 40) return 0;
        return go(hx, hy);
    }
    const Yeti *t = &g->yeti[best];
    int tx = t->x / ONE, ty = t->y / ONE, dx = tx - x, dy = ty - y, d = isqrt(dx * dx + dy * dy);
    if (d < RANGE - (good ? 20 : 40) || (t->bonk && d < RANGE)) { // near enough: turn to it and throw
        if (t->kind == SHIELD && !t->bonk && (good || luck(m, p, 83, now) < 70)) { // in front of its sled: walk round to its side
            int face = iatan(g->sy - ty, g->sx - tx), off = (int8_t)(iatan(y - ty, x - tx) - face);
            if (abs(off) < 44) { int side = face + (off >= 0 ? 72 : -72); return go(tx + icos(side) * 40 / 256 - x, ty + isin(side) * 30 / 256 - y); }
        }
        int to = iatan(dy, dx), want = ((to + 16) & 255) / 32;
        if (!good) want = (want + (luck(m, p, 80, now) < (few ? 8u : 20u) ? luck(m, p, 81, now) & 1 ? 1 : 7 : 0)) & 7; // looks the wrong way
        if (u->dir != want) return keys[want];
        if (!good && luck(m, p, 82, m->tick / 8) < (few ? 15u : 30u + LAZY_DAWDLE * (unsigned)lazy)) return 0; // dawdles
        return BTN_A;
    }
    // walk out to meet it, between it and the snowman
    int sx = tx - g->sx, sy = ty - g->sy, ds = isqrt(sx * sx + sy * sy) + 1, r = clampi(ds - 60, 30, 400);
    return go(g->sx + sx * r / ds - x, g->sy + sy * r / ds - y);
}
static int cpu(const void *state, const Match *m, int p) {
    const Defense *g = state;
    if (g->ending) return 0;
    if ((m->tick + p * 3) % 8) return m->held[p]; // it looks again a few times a second and holds its buttons until then
    if (luck(m, p, 1, m->tick / 8) < 10u + LAZY_LOOK * (unsigned)clampi(crowd(m) - 4, 0, 6)) return 0; // a moment of not looking (more often in a big crowd)
    return defend(g, m, p, 0);
}
#define DEMO_SKIP 0x8000 // room.c fast-forwards the how-to while seat 0's demo returns this
static int demo(const void *state, const Match *m, int p, int line) {
    const Defense *g = state;
    if (g->ending) return 0;
    if (line == 0 && p == 0) { // walks over a power-up: the game hurries on to the first one
        int x = g->man[0].x / ONE, y = g->man[0].y / ONE + 7;
        for (int i = 0; i < POWS; i++) if (g->pow[i].kind) return go(g->pow[i].x - x, g->pow[i].y - y);
        if (!g->man[0].power) return DEMO_SKIP;
    }
    if ((m->tick + p * 3) % 6) return m->held[p];
    return defend(g, m, p, 1);
}

// The results' fun line (0140): who knocked out the Yeti King, or (endless, no King) who hit the most
static int fun(const void *state, const Match *m, char *t, int size) {
    const Defense *g = state;
    int top = -1, tie = 0;
    if (g->kings > 1) { snprintf(t, size, "Yeti Kings knocked out: %d", g->kings); return 1; }
    if (g->kings) { if (g->king_by) snprintf(t, size, "%s knocked out the King!", names[m->who[g->king_by - 1]]); else snprintf(t, size, "The Yeti King is out!"); return 1; }
    if (!m->endless) return 0; // the results page lists everyone's hits already
    for (int p = 0; p < MAXP; p++) if (m->who[p] < 10 && m->own[p] > 0) { if (top < 0 || m->own[p] > m->own[top]) { top = p; tie = 0; } else if (m->own[p] == m->own[top]) tie = 1; }
    if (top < 0 || tie || m->own[top] < 5) return 0;
    snprintf(t, size, "Most hits: %s, %d", names[m->who[top]], (int)m->own[top]);
    return 1;
}

static const Endless forever = { "Stop wave after wave!", { "+: Walk. Walk over power-ups!", "A: Throw. Hold A: keep throwing", "Every 10th wave: the Yeti King!" }, "waves", 1, 0 };
const GameDef game_defense = { "Snowman Defense", "Keep the snowman standing!", { "+: Walk. Walk over power-ups!", "A: Throw. Hold A: keep throwing", "5 waves. Wave 5: the Yeti King!" },
                             10, 1, SONG_CATCH, GAME(Defense), start, step, draw, TEAMS_NO, icon, demo, cpu, &forever, .unused = BTN_B, .own = "hits", .fun = fun };
