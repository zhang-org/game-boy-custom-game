// Snow Brawl: a platform fighter for 2 to 10, played like Super Smash Bros. Knock everyone off the stage.
// Everyone has a damage percent that goes up when they're hit, and the higher it is, the further a hit sends them.
// Fly past the edge of the screen area and you lose a life (3, or 2 with 7 or more people). You come back on a little
// cloud at the top with 2 seconds of blinking safety. No lives left: you float on as a cloud and watch.
// The attacks (version 15, 0134), like Smash:
// - A alone: a jab. Jabs that land chain: A again right away, and the 3rd in a row is a finisher.
// - Already holding a direction, then A: a tilt. Left/Right+A a forward tilt, Up+A an up tilt (over your head),
//   Down+A a down tilt (low and quick). In the air the same buttons give the aerials: A alone a hit all around you,
//   Left/Right+A forward (you turn that way), Up+A up, Down+A a downward swing (it doesn't change how you fall).
//   Air attacks reach farther than ground ones.
// - A direction and A pressed at the same moment (within 3 frames, either one first) on the ground: a smash attack
//   that way (forward, up, or down: both sides at once). Keep holding A to charge it (up to 40% stronger); it swings when
//   you let go or when it's full. Holding A alone never charges. A smash or a strong hit freezes both for a moment.
// X or Y: jump, and once more in the air. Up on the d-pad doesn't jump. Down on a thin platform: drop through it.
// B: throw a snowball the way you face, at once. It only pushes a little, and only one of yours flies at a time: the
// snowball comes back into your hand when you can throw again (a short wait).
// Up+B: a rising hit that lifts you high, once each time you are in the air, also when you start it on the ground (your way back to the stage).
// Landing, being hit or grabbing the edge gives it back.
// When you hit someone, their percent pops up next to them on your screen; when you're hit, your own pops up.
// Hit and knockout sounds are only for the two involved: the one who hit and the one hit (0137).
// Now and then a present drops: touch it for power hits, about 10 seconds where your hits send people much farther, and
// you glow.
// L or R on the ground: a shield all around you. It shrinks while you hold it and when it's hit, and grows back when you
// let go. Held too long or hit too much, it breaks and you're dizzy for a moment. L/R with Left or Right: a roll that
// way, safe for most of it, then a short wait before the next one. You end up facing back the way you came.
// Falling next to the main floor you grab its edge by yourself, safe for half a second: X, Y or B jumps up, A climbs up
// with a hit, Up or toward the stage climbs, Down or away lets go.
// The top of the screen area only knocks you out when a hit sent you there: your own jumps can't.
// 3 minutes, then the most lives (and then the least damage) wins; it's over sooner when one person or team is left.
// Teams (the host may choose them, uneven too; random teams get a CPU so both are the same size): no hitting your own
// team. The results list everyone's KOs under the team's.
// The stage is one of four, random, wider with more people. Every Miyoo's camera follows its own player (or cloud);
// someone near you but off the screen gets a small arrow at the edge.
#include "../park.h"

enum { FXS = 16, BALLS = 10, PLATS = 6, NOBODY = -1, GRACE = 8 };
enum { // speeds in 1/256 pixel a frame, times in frames. Version 14 (0132): everything quicker than before
    GRAV = 52, FALL = 1080, JUMP = 1200, DJUMP = 1040, LIFT = 1450,   // your own jumps; Up+B goes much higher than a jump (0134)
    HURT_GRAV = 38, HURT_FALL = 880,                                    // flying from a hit: as before, so a hit sends you as far
    WALK = 440, AIR = 380, ACC = 84, AACC = 34, FRICT = 64, TUMBLE = 246,
    FULL = 50, SMASH_WIN = 3, SMASH_HOLD = 3, BUFFER = 8, DROP_WAIT = 5, SAFE = 120, RESPAWN = 60, CLOUD = 120, HIT_SAFE = 8,
    FLOOR_Y = 126, BLAST_X = 44, BLAST_TOP = -64, BLAST_BOT = 206, LAUNCHED = 90,
    LENGTH = 3 * 60 * 60, END = 100, CREDIT = 420, GIFT_LIFE = 660, POWER_T = 600, POP = 50,
    THROW_COOL = 20, BALL_LIFE = 34, BALL_V = 1250,
    SHIELD = 240, SHIELD_HIT = 7, DIZZY = 90, ROLL_T = 20, ROLL_SAFE = 16, ROLL_V = 470, ROLL_COOL = 30,
    HANG_SAFE = 30, HANG_MAX = 300, REGRAB = 30, COMBO = 30 };
enum { AT_NONE, AT_JAB, AT_FIN, AT_FTILT, AT_UTILT, AT_DTILT, AT_FSMASH, AT_USMASH, AT_DSMASH, AT_NAIR, AT_FAIR, AT_UAIR, AT_DAIR, AT_THROW, AT_RISE, AT_KINDS };
#define LR (BTN_L | BTN_R)
#define JUMPS (BTN_X | BTN_Y)
#define DIRS (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN)
enum { FX_SPARK, FX_BIG, FX_KO, FX_PUFF, FX_SPLAT };

typedef struct {
    int32_t x, y, vx, vy;   // the feet
    int32_t cx, cy;         // the cloud, for someone who is out
    int32_t out_at, by_at;  // when they went out; when they were hit last
    int16_t dmg, lives, face, ground, jumps, lift, drop, stun, safe;
    int16_t atk, atk_t, charge, cool, want_a, hitmask, boost, kos, by, resp, cloud, idle, walking;
    int16_t shield, guard, dizzy, roll, roll_dir, roll_cool, hang, hang_side, regrab, freeze, chain, chain_t, hold_a;
    int16_t throw_cool, drop_wait;            // the wait until the next throw; Down held on a thin platform: dropping through in a moment
    int16_t age_a, age_up, age_down, age_side; // frames since A, Up, Down, Left/Right went down: a direction and A within SMASH_WIN of each other is a smash
} Man;
typedef struct { int32_t x, y, vx; int16_t by, left; } Ball;
typedef struct { int16_t x, y, kind, who, dir, pad; int32_t at; } Fx;
typedef struct { int16_t x, y, w; } Plat; // middle, top, half the width
typedef struct {
    Man man[MAXP];
    Ball ball[BALLS];
    Fx fx[FXS];
    Plat plat[PLATS];
    int32_t gift_x, gift_y, gift_vy, ko_at, last_out, team_out[2];
    int16_t stage, w, left, right, plats, gift_on, gift_t, gift_in, next_fx, end, ko_who, ko_by, full, pad;
    int16_t run[MAXP], best_run, best_by; // the results page (0140): KOs in a row without losing a life, and the most of them (by whom). Only counted
} Brawl;

// ---- the stages: a main floor, and thin platforms: across in % of half the floor (from the middle), top, half width, only on wide stages
typedef struct { int8_t dx; uint8_t y, w, big; } Spot;
static const Spot stages[4][PLATS] = {
    { { -58, 100, 13, 0 }, { 58, 100, 13, 0 }, { 0, 72, 24, 0 }, { -86, 74, 12, 1 }, { 86, 74, 12, 1 }, { 0, 0, 0, 2 } }, // a snowy rooftop: chimneys and a sleigh
    { { -55, 98, 17, 0 }, { 55, 98, 17, 0 }, { 0, 68, 20, 0 }, { -84, 72, 13, 1 }, { 84, 72, 13, 1 }, { 0, 0, 0, 2 } },   // a frozen lake: floating ice
    { { -48, 96, 20, 0 }, { 48, 96, 20, 0 }, { 0, 66, 16, 0 }, { -86, 70, 12, 1 }, { 86, 70, 12, 1 }, { 0, 0, 0, 2 } },   // a gingerbread house: candy canes
    { { -62, 100, 15, 0 }, { 62, 100, 15, 0 }, { -24, 70, 15, 0 }, { 24, 70, 15, 0 }, { -90, 76, 12, 1 }, { 90, 76, 12, 1 } }, // a pile of presents
};
// the hits: when they start hitting, stop hitting, end; damage, push, push per % of damage, angle (facing right: 0 right, 64 down, 192 up),
// where (from the feet) and how big, and "both": it sends people away from you on either side (the down smash, the air hit all around).
// In the air a hit ends as soon as it stops hitting, so you can go on at once. Smashes wait at SMASH_HOLD while A charges them
typedef struct { int8_t from, to, len, dmg; int16_t base, grow; uint8_t angle; int8_t dx, dy, hw, hh, both; } Hit;
static const Hit hits[AT_KINDS] = {
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    { 2, 4, 9, 3, 240, 2, 240, 11, -8, 9, 7, 0 },      // jab: quick and short, so the next one reaches
    { 2, 6, 15, 5, 440, 9, 230, 13, -8, 11, 8, 0 },    // jab finisher: the 3rd jab in a row
    { 4, 7, 17, 8, 380, 10, 232, 13, -8, 11, 8, 0 },   // forward tilt
    { 3, 9, 16, 6, 380, 9, 194, 2, -18, 13, 10, 0 },   // up tilt: an arc over your head
    { 3, 5, 11, 5, 300, 7, 244, 12, -2, 11, 5, 0 },    // down tilt: low, quick, sends them low
    { 9, 12, 28, 14, 500, 13, 232, 14, -8, 12, 9, 0 }, // forward smash
    { 8, 13, 27, 13, 480, 12, 194, 0, -18, 14, 11, 0 },// up smash
    { 7, 11, 27, 12, 460, 12, 248, 0, -3, 20, 6, 1 },  // down smash: both sides, low
    { 3, 12, 18, 7, 360, 8, 224, 0, -7, 15, 12, 1 },   // air: all around you
    { 4, 10, 18, 9, 400, 10, 232, 13, -8, 14, 11, 0 }, // air forward
    { 3, 9, 15, 7, 380, 9, 196, 0, -19, 15, 11, 0 },   // air up
    { 5, 11, 20, 9, 320, 8, 56, 0, 3, 13, 10, 0 },     // air down: a downward swing
    { 0, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0 },           // throw: the snowball does the hitting
    { 2, 12, 22, 7, 420, 10, 196, 2, -18, 12, 12, 0 }, // Up+B: the rising hit that lifts you
};
static int is_smash(int kind) { return kind >= AT_FSMASH && kind <= AT_DSMASH; }
static int is_air(int kind) { return kind >= AT_NAIR && kind <= AT_DAIR; }
static int is_up(int kind) { return kind == AT_UTILT || kind == AT_USMASH || kind == AT_UAIR || kind == AT_RISE; }
static int charging(const Man *q) { return q->hold_a && is_smash(q->atk) && q->atk_t == SMASH_HOLD; }

static int in_play(const Brawl *g, const Match *m, int p) { const Man *q = &g->man[p]; return m->here[p] && q->lives > 0 && !q->resp; } // on the stage (or flying off it)
static int still_in(const Brawl *g, const Match *m, int p) { return m->here[p] && g->man[p].lives > 0; }
static int mates(const Match *m, int a, int b) { return m->teams && a >= 0 && b >= 0 && m->team[a] == m->team[b]; }
static int team_in(const Brawl *g, const Match *m, int t) { int n = 0; for (int p = 0; p < MAXP; p++) n += still_in(g, m, p) && m->team[p] == t; return n; }
static int count_in(const Brawl *g, const Match *m) { int n = 0; for (int p = 0; p < MAXP; p++) n += still_in(g, m, p); return n; }
static int sides_left(const Brawl *g, const Match *m) { return m->teams ? (team_in(g, m, 0) > 0) + (team_in(g, m, 1) > 0) : count_in(g, m); }
static void effect(Brawl *g, const Match *m, int kind, int x, int y, int who, int dir) {
    g->fx[g->next_fx] = (Fx){ x, y, kind, who, dir, 0, m->tick + 1 };
    g->next_fx = (g->next_fx + 1) % FXS;
}

static void start(void *state, Match *m) {
    Brawl *g = state;
    int n = m->players, seats[MAXP], k = 0;
    g->w = n <= 4 ? 240 : n <= 6 ? 288 : n <= 8 ? 336 : 384;
    int half = g->w * 36 / 100;
    g->left = g->w / 2 - half; g->right = g->w / 2 + half;
    g->stage = rnd(m, 4);
    for (int i = 0; i < PLATS; i++) {
        const Spot *s = &stages[g->stage][i];
        if (s->big == 2 || (s->big && n <= 4)) continue;
        g->plat[g->plats++] = (Plat){ g->w / 2 + s->dx * half / 100, s->y, s->w };
    }
    g->full = n >= 7 ? 2 : 3;
    for (int p = 0; p < MAXP; p++) if (m->here[p]) seats[k++] = p;
    for (int i = k - 1; i > 0; i--) { int j = rnd(m, i + 1), s = seats[i]; seats[i] = seats[j]; seats[j] = s; }
    if (m->teams) for (int i = 0, reds = 0; i < k; i++) if (m->team[seats[i]] == 0) { int s = seats[i]; seats[i] = seats[reds]; seats[reds++] = s; } // red on the left
    for (int i = 0; i < k; i++) {
        Man *q = &g->man[seats[i]];
        q->x = (g->left + 8 + (g->right - g->left - 16) * (2 * i + 1) / (2 * k)) * ONE;
        q->y = FLOOR_Y * ONE;
        q->face = q->x < g->w / 2 * ONE ? 1 : -1;
        q->ground = 1; q->jumps = 1; q->lift = 1; q->shield = SHIELD;
        q->lives = g->full;
        q->by = NOBODY;
        m->score[seats[i]] = 1000000 + g->full * 10000;
    }
    g->gift_in = 420 + rnd(m, 240);
    g->ko_who = NOBODY;
    g->last_out = -100;
}

// ---- standing, landing, the walls of the main floor
static int on_floor(const Brawl *g, int x) { return x >= g->left * ONE && x <= g->right * ONE; }
static int plat_under(const Brawl *g, int x, int y) { // the platform whose top is exactly at y, or -1
    for (int i = 0; i < g->plats; i++) if (y == g->plat[i].y * ONE && abs(x - g->plat[i].x * ONE) <= g->plat[i].w * ONE) return i;
    return -1;
}
static int fall(int vy) { return vy >= FALL ? vy : vy + GRAV > FALL ? FALL : vy + GRAV; }
static int tumble(int vy) { return vy >= HURT_FALL ? vy : vy + HURT_GRAV > HURT_FALL ? HURT_FALL : vy + HURT_GRAV; } // flying from a hit
static void land(Match *m, Man *q, int p, int top) {
    if (q->vy > 500) sfx(m, SFX_LAND, p);
    q->y = top * ONE; q->vy = 0; q->ground = 1; q->jumps = 1; q->lift = 1;
    if (is_air(q->atk) || q->atk == AT_RISE) { q->atk = AT_NONE; q->cool = 3; } // an air attack stops when you land
    if (q->stun > 6) q->stun = 6;
}
static void move(Brawl *g, Match *m, int p) {
    Man *q = &g->man[p];
    int was = q->y, ny = q->y + q->vy, top = FLOOR_Y * ONE;
    // up and down
    if (q->vy >= 0 && on_floor(g, q->x) && was <= top && ny >= top) { land(m, q, p, FLOOR_Y); }
    else {
        int landed = 0;
        if (q->vy >= 0 && !q->drop) for (int i = 0; i < g->plats && !landed; i++) {
            const Plat *k = &g->plat[i];
            if (abs(q->x - k->x * ONE) <= k->w * ONE && was <= k->y * ONE && ny >= k->y * ONE) { land(m, q, p, k->y); landed = 1; }
        }
        if (!landed) q->y = ny;
    }
    // across: the main floor is a block, with walls
    int nx = q->x + q->vx;
    if (q->y > top && nx + 5 * ONE > g->left * ONE && nx - 5 * ONE < g->right * ONE) {
        if (q->y - top < 14 * ONE && q->vy < 300) { q->x = clampi(nx, g->left * ONE, g->right * ONE); land(m, q, p, FLOOR_Y); } // nearly up: climb onto it
        else { q->x = q->x < g->w / 2 * ONE ? (g->left - 5) * ONE : (g->right + 5) * ONE; q->vx = 0; }
    } else q->x = nx;
    if (q->ground && !(q->y == top && on_floor(g, q->x)) && (q->drop || plat_under(g, q->x, q->y) < 0)) q->ground = 0; // walked off
}

// ---- hitting
static int untouchable(const Man *v) { // just back, on the cloud, rolling, or just grabbed the edge
    return v->safe || v->cloud || (v->roll && v->roll > ROLL_T - ROLL_SAFE) || (v->hang && v->hang <= HANG_SAFE);
}
static void block(Brawl *g, Match *m, int p, int by, int dmg, int face) { // a hit on the shield (by: who hit it, -1 none): it shrinks, and you slide back a little
    Man *q = &g->man[p];
    q->shield -= dmg * SHIELD_HIT;
    q->vx = face * 300;
    effect(g, m, FX_SPARK, q->x / ONE + face * 4, q->y / ONE - 8, p, face);
    if (q->shield > 0) { sfx(m, SFX_PADDLE, p); if (by >= 0 && by != p) sfx(m, SFX_PADDLE, by); return; } // only for the two involved (0137): jab spam on a shield doesn't ping on 10 Miyoos
    q->shield = 0; q->guard = 0; q->dizzy = DIZZY; q->vy = -500; q->ground = 0; // broken: dizzy for a moment
    effect(g, m, FX_BIG, q->x / ONE, q->y / ONE - 8, p, face);
    sfx(m, SFX_CRUMBLE, EVERYONE);
}
static void knock(Brawl *g, Match *m, int p, int by, int dmg, int speed_base, int grow, int angle, int face, int freeze, int boost) {
    Man *q = &g->man[p];
    if (q->hang) q->regrab = REGRAB;
    q->guard = q->dizzy = q->roll = q->hang = q->chain = q->chain_t = q->hold_a = q->drop_wait = 0;
    if (freeze > q->freeze) q->freeze = freeze; // a strong hit: frozen a moment, then off you fly
    q->dmg = clampi(q->dmg + dmg, 0, 999);
    int speed = (speed_base + grow * q->dmg) * (boost ? 8 : 5) / 5, a = face < 0 ? (128 - angle) & 255 : angle; // the more damage, the farther. Power hits (the present): much farther
    q->vx = icos(a) * speed / 256; q->vy = isin(a) * speed / 256;
    if (q->ground && q->vy > 0) q->vy = -q->vy / 2; // hit downwards on the ground: bounces up
    q->ground = 0; q->stun = clampi(6 + speed / 64, 8, 50); q->safe = HIT_SAFE;
    q->atk = AT_NONE; q->atk_t = q->charge = q->cool = 0;
    q->jumps = 1; q->lift = 1; // you can always try to come back
    q->by = by; q->by_at = m->tick;
    effect(g, m, speed > 1100 ? FX_BIG : FX_SPARK, q->x / ONE, q->y / ONE - 8, by, face);
    int id = speed > 1100 ? SFX_SMASH : SFX_BUMP; // only for the two involved (0137)
    sfx(m, id, p); if (by >= 0 && by != p) sfx(m, id, by);
}
static int ball_out(const Brawl *g, int p) { for (int i = 0; i < BALLS; i++) if (g->ball[i].left && g->ball[i].by == p) return 1; return 0; } // one of yours is flying
static void throw_ball(Brawl *g, Match *m, int p) { // the way you face, at once
    Man *q = &g->man[p];
    for (int i = 0; i < BALLS; i++) if (!g->ball[i].left) { g->ball[i] = (Ball){ q->x + q->face * 8 * ONE, q->y - 9 * ONE, q->face * BALL_V, p, BALL_LIFE }; break; }
    q->throw_cool = THROW_COOL;
    sfx(m, SFX_WHOOSH, p);
}
static void attack(Brawl *g, Match *m, int p, int kind) {
    Man *q = &g->man[p];
    q->atk = kind; q->atk_t = 0; q->hitmask = 0; q->charge = 0; q->hold_a = 0;
    if (kind != AT_THROW && kind != AT_RISE) q->want_a = 0;
    if (kind == AT_RISE && q->lift) { q->lift = 0; q->vy = -LIFT; q->ground = 0; } // once per time in the air, also when it starts on the ground (Adam, 2026-12-12): landing, a hit or a ledge gives it back
    if (kind != AT_THROW) sfx(m, is_smash(kind) || kind == AT_FIN ? SFX_CAST : SFX_WHOOSH, p);
}
static void step_hits(Brawl *g, Match *m) {
    for (int p = 0; p < MAXP; p++) {
        Man *q = &g->man[p];
        if (!in_play(g, m, p) || !q->atk || q->atk == AT_THROW) continue;
        const Hit *h = &hits[q->atk];
        if (q->atk_t < h->from || q->atk_t >= h->to) continue;
        int hx = q->x / ONE + h->dx * q->face, hy = q->y / ONE + h->dy, grow = h->grow, base = h->base, dmg = h->dmg;
        if (is_smash(q->atk)) { dmg += dmg * q->charge * 2 / (FULL * 5); base += base * q->charge * 2 / (FULL * 5); } // charged: up to 40% more
        int freeze = dmg >= 6 ? 1 + dmg / 3 : 0; // hitlag: the stronger the hit, the longer both stand still
        for (int o = 0; o < MAXP; o++) {
            Man *v = &g->man[o];
            if (o == p || !in_play(g, m, o) || mates(m, o, p) || untouchable(v) || q->hitmask >> o & 1) continue;
            if (abs(v->x / ONE - hx) > h->hw + 5 || v->y / ONE - 14 > hy + h->hh || v->y / ONE < hy - h->hh) continue;
            q->hitmask |= 1 << o;
            int face = h->both ? (v->x > q->x ? 1 : v->x < q->x ? -1 : q->face) : q->face; // "both": away from you
            if (v->guard) { block(g, m, o, p, dmg, face); continue; }
            if (q->atk == AT_JAB) { q->chain = q->chain_t && q->chain < 2 ? q->chain + 1 : 1; q->chain_t = COMBO; } // jabs that land chain
            else if (q->atk == AT_FIN) { q->chain = 3; q->chain_t = 40; } // shows "3 hits!" a moment
            knock(g, m, o, p, dmg, base, grow, h->angle, face, freeze, q->boost);
            if (freeze > q->freeze) q->freeze = freeze;
        }
    }
    for (int i = 0; i < BALLS; i++) {
        Ball *b = &g->ball[i];
        if (!b->left) continue;
        b->x += b->vx; b->left--;
        int x = b->x / ONE, y = b->y / ONE, hit = 0;
        for (int o = 0; o < MAXP && !hit; o++) {
            Man *v = &g->man[o];
            if (o == b->by || !in_play(g, m, o) || mates(m, o, b->by) || untouchable(v) || abs(v->x / ONE - x) > 7 || y < v->y / ONE - 15 || y > v->y / ONE + 1) continue;
            hit = 1;
            if (v->guard) { block(g, m, o, b->by, 4, b->vx > 0 ? 1 : -1); continue; }
            knock(g, m, o, b->by, 4, 240, 2, 236, b->vx > 0 ? 1 : -1, 0, 0); // only a little push: snowballs are no way to win
        }
        if (!hit && y > FLOOR_Y && x > g->left && x < g->right) hit = 1;
        if (hit || !b->left) { effect(g, m, FX_SPLAT, x, y, b->by, 0); b->left = 0; }
    }
}

// ---- out, and back on a cloud
static int slot_x(const Brawl *g, int p) { return g->w / 2 + (p % 5 - 2) * (g->w > 240 ? 34 : 28) + (p >= 5 ? 14 : 0); }
static void ko(Brawl *g, Match *m, int p) {
    Man *q = &g->man[p];
    int x = clampi(q->x / ONE, 0, g->w), y = clampi(q->y / ONE, 18, 150), dir = q->x < 0 ? 0 : q->x > g->w * ONE ? 128 : q->y < 0 ? 192 : 64;
    effect(g, m, FX_KO, x, y, p, dir);
    if (q->by >= 0 && m->tick - q->by_at < CREDIT && q->by != p) { g->man[q->by].kos++; m->own[q->by] = g->man[q->by].kos; g->ko_by = q->by; } else g->ko_by = NOBODY;
    if (g->ko_by >= 0 && ++g->run[g->ko_by] > g->best_run) { g->best_run = g->run[g->ko_by]; g->best_by = g->ko_by; }
    g->run[p] = 0;
    g->ko_who = p; g->ko_at = m->tick + 1;
    q->lives--;
    q->atk = q->charge = q->boost = q->stun = q->hold_a = q->drop_wait = 0;
    q->guard = q->dizzy = q->roll = q->hang = q->freeze = q->chain = q->chain_t = 0;
    q->vx = q->vy = 0;
    sfx(m, SFX_CRASH, p); if (g->ko_by >= 0) sfx(m, SFX_CRASH, g->ko_by); // only the one out and who knocked them out hear it (0137)
    if (q->lives > 0) { q->resp = RESPAWN; return; }
    if (m->tick - g->last_out > GRACE) g->last_out = m->tick;
    q->out_at = m->tick;
    q->cx = clampi(q->x, 20 * ONE, (g->w - 20) * ONE); q->cy = 40 * ONE;
    q->idle = 100;
    sfx(m, SFX_AWW, p);
}
static void respawn(Brawl *g, Match *m, int p) {
    Man *q = &g->man[p];
    q->x = slot_x(g, p) * ONE; q->y = 46 * ONE; q->vx = q->vy = 0;
    q->dmg = 0; q->cloud = CLOUD; q->safe = SAFE; q->ground = 1; q->jumps = 1; q->lift = 1; q->by = NOBODY; q->shield = SHIELD;
    q->face = q->x < g->w / 2 * ONE ? 1 : -1;
    sfx(m, SFX_GLINT, p);
}
static int followed(const Brawl *g, const Match *m, int p) { // a cloud drifts after who got them, or the one with the most lives
    int best = NOBODY, by = p < 0 ? NOBODY : g->man[p].by;
    if (by >= 0 && in_play(g, m, by)) return by;
    for (int o = 0; o < MAXP; o++) if (in_play(g, m, o) && (best < 0 || g->man[o].lives > g->man[best].lives)) best = o;
    return best;
}
static void step_cloud(Brawl *g, Match *m, int p) { // who is out: a cloud that floats and watches. It does nothing to anyone
    Man *q = &g->man[p];
    int b = m->held[p], dx = (b & BTN_RIGHT ? 1 : 0) - (b & BTN_LEFT ? 1 : 0), dy = (b & BTN_DOWN ? 1 : 0) - (b & BTN_UP ? 1 : 0);
    if (m->tick - q->out_at < 60) return;
    if (dx || dy) { q->idle = 0; q->cx += dx * 2 * ONE; q->cy += dy * 2 * ONE; }
    else if (q->idle < 100) q->idle++;
    else {
        int o = followed(g, m, p);
        if (o >= 0) {
            q->cx += clampi(g->man[o].x + ((p * 37) % 60 - 30) * ONE - q->cx, -8 * ONE, 8 * ONE) / 8;
            q->cy += clampi(g->man[o].y - 40 * ONE - q->cy, -8 * ONE, 8 * ONE) / 8;
        }
    }
    q->cx = clampi(q->cx, 8 * ONE, (g->w - 8) * ONE); q->cy = clampi(q->cy, 24 * ONE, 140 * ONE);
}

// ---- one person
static void grab_check(Brawl *g, Match *m, int p, int held) { // falling next to the main floor: grab its edge
    Man *q = &g->man[p];
    int x = q->x / ONE, y = q->y / ONE, side = x >= g->left - 16 && x <= g->left + 1 ? -1 : x >= g->right - 1 && x <= g->right + 16 ? 1 : 0;
    if (!side || q->ground || q->regrab || q->vy < -100 || held & BTN_DOWN || y <= FLOOR_Y || y > FLOOR_Y + 30) return;
    q->hang = 1; q->hang_side = side; q->face = -side;
    q->x = (side < 0 ? g->left - 4 : g->right + 4) * ONE; q->y = (FLOOR_Y + 13) * ONE; q->vx = q->vy = 0;
    q->jumps = 1; q->lift = 1; q->atk = AT_NONE; q->atk_t = q->charge = q->want_a = q->hold_a = q->drop_wait = 0;
    sfx(m, SFX_CATCH, p);
}
static void step_hang(Brawl *g, Match *m, int p, int press, int dx) { // on the edge: X, Y or B jumps, A climbs with a hit, Up/toward climbs, Down/away lets go
    Man *q = &g->man[p];
    int in = -q->hang_side;
    q->hang++;
    if (press & (JUMPS | BTN_B)) {
        q->hang = 0; q->regrab = REGRAB; q->y = FLOOR_Y * ONE; q->vy = -JUMP; q->vx = in * 200; q->ground = 0;
        sfx(m, SFX_JUMP, p);
    } else if (press & (BTN_A | BTN_UP) || (dx == in && press & (BTN_LEFT | BTN_RIGHT))) {
        q->hang = 0; q->x = (in > 0 ? g->left + 7 : g->right - 7) * ONE; q->y = FLOOR_Y * ONE; q->vx = q->vy = 0;
        q->ground = 1; q->face = in; q->safe = HIT_SAFE;
        effect(g, m, FX_PUFF, q->x / ONE, FLOOR_Y, p, 0);
        if (press & BTN_A) { attack(g, m, p, AT_FTILT); q->atk_t = 1; } else sfx(m, SFX_HOP, p);
    } else if (press & BTN_DOWN || (dx == -in && press & (BTN_LEFT | BTN_RIGHT)) || q->hang > HANG_MAX) {
        q->hang = 0; q->regrab = REGRAB; q->vy = 0;
    }
}
static void jump(Brawl *g, Match *m, int p) { // from the ground, or once more in the air
    Man *q = &g->man[p];
    if (q->ground) { q->vy = -JUMP; q->ground = 0; sfx(m, SFX_JUMP, p); }
    else if (q->jumps) { q->vy = -DJUMP; q->jumps = 0; sfx(m, SFX_HOP, p); effect(g, m, FX_PUFF, q->x / ONE, q->y / ONE, p, 0); }
}
static int older(int age) { return age < 99 ? age + 1 : 99; }
static void step_man(Brawl *g, Match *m, int p) {
    Man *q = &g->man[p];
    int held = m->held[p], press = m->pressed[p], dx = (held & BTN_RIGHT ? 1 : 0) - (held & BTN_LEFT ? 1 : 0), over = g->end > 0;
    if (q->resp) { if (--q->resp == 0) respawn(g, m, p); return; }
    if (over) held = press = dx = 0;
    // when A and each direction went down: also while frozen, so a press made then still counts
    q->age_a = press & BTN_A ? 0 : older(q->age_a);
    q->age_up = press & BTN_UP ? 0 : older(q->age_up);
    q->age_down = press & BTN_DOWN ? 0 : older(q->age_down);
    q->age_side = press & (BTN_LEFT | BTN_RIGHT) ? 0 : older(q->age_side);
    q->want_a = press & BTN_A ? BUFFER : q->want_a ? q->want_a - 1 : 0;
    if (q->freeze) { q->freeze--; return; } // the moment a strong hit lands: both stand still
    if (q->safe) q->safe--;
    if (q->drop) q->drop--;
    if (q->cool) q->cool--;
    if (q->regrab) q->regrab--;
    if (q->roll_cool) q->roll_cool--;
    if (q->throw_cool) q->throw_cool--;
    if (q->boost) q->boost--;
    if (q->chain_t && !--q->chain_t) q->chain = 0;
    q->walking = 0;
    if (over) q->want_a = q->hold_a = 0;
    int was_guard = q->guard;
    q->guard = 0;
    if (!was_guard && q->shield < SHIELD && m->tick & 1) q->shield++; // the shield grows back while you don't hold it
    if (q->cloud) { // on the cloud: it waits for you, 2 seconds at most
        q->cloud--;
        if (dx || press & (BTN_A | BTN_B | BTN_DOWN | JUMPS)) q->cloud = 0;
        if (q->cloud) { q->want_a = 0; return; }
        q->ground = 0;
    }
    if (q->hang) { step_hang(g, m, p, press, dx); return; }
    if (q->dizzy) { // the shield broke: no control for a moment
        q->dizzy--;
        if (q->ground) q->vx = q->vx > FRICT ? q->vx - FRICT : q->vx < -FRICT ? q->vx + FRICT : 0;
        else q->vy = fall(q->vy);
        move(g, m, p);
        if (!q->dizzy && q->shield < SHIELD / 2) q->shield = SHIELD / 2;
        return;
    }
    if (q->stun) { // flying: no control
        q->stun--;
        q->vx = q->vx * TUMBLE / 256;
        q->vy = tumble(q->vy);
        move(g, m, p);
        return;
    }
    if (q->roll) { // rolling: no control until it ends, and it stops at the edge
        int nx = q->x + q->roll_dir * ROLL_V, k = plat_under(g, q->x, q->y);
        if (q->y == FLOOR_Y * ONE && on_floor(g, q->x)) nx = clampi(nx, (g->left + 2) * ONE, (g->right - 2) * ONE);
        else if (k >= 0) nx = clampi(nx, (g->plat[k].x - g->plat[k].w) * ONE, (g->plat[k].x + g->plat[k].w) * ONE);
        q->vx = nx - q->x;
        if (!q->ground) q->vy = fall(q->vy);
        move(g, m, p);
        if (!--q->roll) { q->face = -q->roll_dir; q->vx = 0; q->roll_cool = ROLL_COOL; }
        return;
    }
    // L/R on the ground: the shield, and with Left or Right a roll
    if (q->ground && (!q->atk || q->atk == AT_THROW) && held & LR) {
        q->drop_wait = 0;
        if (dx && !q->roll_cool && press & (LR | BTN_LEFT | BTN_RIGHT)) {
            q->roll = ROLL_T; q->roll_dir = dx; q->want_a = 0; q->atk = AT_NONE;
            sfx(m, SFX_WHOOSH, p);
            effect(g, m, FX_PUFF, q->x / ONE, q->y / ONE, p, 0);
            return;
        }
        if (q->shield > 0) {
            q->guard = 1; q->want_a = 0; q->atk = AT_NONE;
            if (--q->shield <= 0) block(g, m, p, -1, 0, 0); // held too long: it breaks
            q->vx = q->vx > FRICT ? q->vx - FRICT : q->vx < -FRICT ? q->vx + FRICT : 0;
            if (q->y == FLOOR_Y * ONE && on_floor(g, q->x)) q->vx = clampi(q->x + q->vx, g->left * ONE, g->right * ONE) - q->x; // a hit on the shield never slides you off the floor
            move(g, m, p);
            return;
        }
    }
    // an attack goes on to its end; in the air it ends as soon as it stops hitting. A jab that landed can go straight into the next one.
    // A smash waits at SMASH_HOLD while A is held: the charge, until you let go or it's full
    if (q->atk) {
        const Hit *h = &hits[q->atk];
        int hold = 0;
        if (charging(q)) {
            if (held & BTN_A && q->charge < FULL) { hold = 1; if (++q->charge == FULL) { q->hold_a = 0; sfx(m, SFX_PP_CHARGED, p); } }
            else q->hold_a = 0;
        }
        if (!hold && (++q->atk_t >= h->len || (!q->ground && q->atk != AT_THROW && q->atk_t >= h->to) || (q->atk == AT_JAB && q->hitmask && q->want_a && q->atk_t >= h->to))) {
            q->cool = (q->hitmask && q->chain_t) || !q->ground || q->atk == AT_THROW ? 0 : 2;
            q->atk = AT_NONE;
        }
    }
    // A: on the ground a jab, a tilt (a direction held before A) or a smash (a direction and A at the same moment); in the air an aerial
    if ((!q->atk || q->atk == AT_THROW) && !q->cool && q->want_a) {
        int dir = held & BTN_UP ? 1 : held & BTN_DOWN ? 2 : dx ? 3 : 0, age = dir == 1 ? q->age_up : dir == 2 ? q->age_down : q->age_side;
        int smash = q->ground && dir && abs(age - q->age_a) <= SMASH_WIN, kind;
        if (dx) q->face = dx;
        if (!q->ground) kind = dir == 1 ? AT_UAIR : dir == 2 ? AT_DAIR : dir == 3 ? AT_FAIR : AT_NAIR;
        else if (smash) kind = dir == 1 ? AT_USMASH : dir == 2 ? AT_DSMASH : AT_FSMASH;
        else kind = dir == 1 ? AT_UTILT : dir == 2 ? AT_DTILT : dir == 3 ? AT_FTILT : q->chain == 2 && q->chain_t ? AT_FIN : AT_JAB;
        if ((kind == AT_JAB || kind == AT_FIN) && q->chain && q->chain < 3 && q->chain_t) q->vx = q->face * 420; // the next jab in a chain steps after them
        attack(g, m, p, kind);
        if (smash) q->hold_a = held & BTN_A ? 1 : 0;
        q->drop_wait = 0;
    } else if (q->atk == AT_JAB && q->ground && !q->hitmask && held & BTN_A && q->age_a <= SMASH_WIN && press & DIRS) {
        // A first, the direction a moment later: still a smash
        int kind = press & BTN_UP ? AT_USMASH : press & BTN_DOWN ? AT_DSMASH : AT_FSMASH;
        if (dx) q->face = dx;
        attack(g, m, p, kind);
        q->hold_a = 1; q->drop_wait = 0;
    }
    // B: a snowball at once. Up+B: the rising hit that lifts you
    if (press & BTN_B && (!q->atk || q->atk == AT_THROW)) {
        if (held & BTN_UP) attack(g, m, p, AT_RISE);
        else if (!q->throw_cool && !ball_out(g, p)) { if (dx) q->face = dx; throw_ball(g, m, p); attack(g, m, p, AT_THROW); }
    }
    // X or Y: jump, and once more in the air. Up only aims
    if (press & JUMPS && !charging(q)) jump(g, m, p);
    // Down on a thin platform: through it in a moment, unless A comes (then it's a down tilt or smash)
    if (press & BTN_DOWN && q->ground && q->y != FLOOR_Y * ONE && !q->atk) q->drop_wait = DROP_WAIT;
    else if (q->drop_wait) {
        if (!(held & BTN_DOWN) || !q->ground || (q->atk && q->atk != AT_THROW)) q->drop_wait = 0;
        else if (!--q->drop_wait) { q->drop = 12; q->ground = 0; }
    }
    // walking: not during a hit on the ground; in the air you can steer
    int busy = q->atk && q->atk != AT_THROW && q->ground;
    int want = dx * (busy ? 0 : q->ground ? WALK : AIR), acc = q->ground ? (dx && !busy ? ACC : FRICT) : AACC;
    if (q->vx < want) q->vx = q->vx + acc > want ? want : q->vx + acc;
    else if (q->vx > want) q->vx = q->vx - acc < want ? want : q->vx - acc;
    if (dx && !q->atk) q->face = dx;
    if (dx && q->ground && !busy) q->walking = 1;
    if (!q->ground) q->vy = fall(q->vy);
    move(g, m, p);
    if (!q->stun) grab_check(g, m, p, held);
}

static void scores(Brawl *g, Match *m) { // most lives, then least damage. Out: later is better
    for (int p = 0; p < MAXP; p++) {
        const Man *q = &g->man[p];
        if (q->lives > 0) m->score[p] = 1000000 + q->lives * 10000 - q->dmg;
    }
    if (m->teams) for (int k = 0; k < 2; k++) {
        int lives = 0, dmg = 0;
        for (int p = 0; p < MAXP; p++) if (still_in(g, m, p) && m->team[p] == k) { lives += g->man[p].lives; dmg += g->man[p].dmg; }
        if (!g->team_out[k] && !lives) g->team_out[k] = g->team_out[!k] && m->tick + 1 - g->team_out[!k] <= GRACE ? g->team_out[!k] : m->tick + 1;
        for (int p = 0; p < MAXP; p++) if (m->team[p] == k && m->score[p]) m->score[p] = g->team_out[k] ? g->team_out[k] : 1000000 + lives * 10000 - clampi(dmg, 0, 9999);
    }
}

static void step(void *state, Match *m) {
    Brawl *g = state;
    int t = m->tick;
    for (int p = 0; p < MAXP; p++) { // someone who left is out right now
        Man *q = &g->man[p];
        if (m->here[p] || !q->lives || m->over) continue;
        if (t - g->last_out > GRACE) g->last_out = t;
        q->lives = 0; q->out_at = t;
        m->score[p] = g->last_out + 1;
    }
    for (int p = 0; p < MAXP; p++) {
        if (still_in(g, m, p)) step_man(g, m, p);
        else if (m->here[p]) step_cloud(g, m, p);
    }
    // people on the ground don't stand right inside each other
    for (int p = 0; p < MAXP; p++) for (int o = p + 1; o < MAXP; o++) {
        Man *a = &g->man[p], *b = &g->man[o];
        if (!in_play(g, m, p) || !in_play(g, m, o) || !a->ground || !b->ground || a->y != b->y || a->cloud || b->cloud || abs(a->x - b->x) >= 8 * ONE) continue;
        int s = a->x < b->x || (a->x == b->x && p < o) ? -1 : 1;
        a->x += s * 48; b->x -= s * 48;
    }
    if (!g->end) step_hits(g, m);
    for (int p = 0; p < MAXP && !g->end; p++) { // off the screen area: a life gone
        Man *q = &g->man[p];
        if (!in_play(g, m, p)) continue;
        if (q->y < BLAST_TOP * ONE && !q->stun && (q->by < 0 || m->tick - q->by_at > LAUNCHED)) { q->y = BLAST_TOP * ONE; if (q->vy < 0) q->vy = 0; } // your own jumps never take you out the top
        if (q->x < -BLAST_X * ONE || q->x > (g->w + BLAST_X) * ONE || q->y < BLAST_TOP * ONE || q->y > BLAST_BOT * ONE) {
            ko(g, m, p);
            if (!q->lives) m->score[p] = g->last_out + 1;
        }
    }
    // the present: falls, waits a while, and gives power hits to the first one who touches it
    if (g->gift_on) {
        if (g->gift_vy >= 0) {
            int ny = g->gift_y + g->gift_vy, top = -1;
            if (on_floor(g, g->gift_x) && g->gift_y <= FLOOR_Y * ONE && ny >= FLOOR_Y * ONE) top = FLOOR_Y;
            for (int i = 0; i < g->plats; i++) if (abs(g->gift_x - g->plat[i].x * ONE) <= g->plat[i].w * ONE && g->gift_y <= g->plat[i].y * ONE && ny >= g->plat[i].y * ONE) top = g->plat[i].y;
            if (top >= 0) { g->gift_y = top * ONE; g->gift_vy = -1; sfx(m, SFX_LAND, EVERYONE); }
            else { g->gift_y = ny; g->gift_vy = g->gift_vy + 20 > 600 ? 600 : g->gift_vy + 20; }
        }
        int gone = ++g->gift_t > GIFT_LIFE || g->gift_y > BLAST_BOT * ONE;
        for (int p = 0; p < MAXP && !gone; p++) {
            const Man *q = &g->man[p];
            if (!in_play(g, m, p) || q->boost || q->cloud || q->stun || abs(q->x - g->gift_x) > 11 * ONE || abs(q->y - g->gift_y) > 14 * ONE) continue;
            g->man[p].boost = POWER_T; gone = 1;
            effect(g, m, FX_BIG, g->gift_x / ONE, g->gift_y / ONE - 6, p, 0);
            sfx(m, SFX_CATCH, p); sfx(m, SFX_GLINT, EVERYONE);
        }
        if (gone) { g->gift_on = 0; g->gift_in = 540 + rnd(m, 360); }
    } else if (!g->end && --g->gift_in <= 0) {
        g->gift_on = 1; g->gift_t = 0; g->gift_vy = 0;
        g->gift_x = (g->left + 14 + rnd(m, g->right - g->left - 28)) * ONE; g->gift_y = 10 * ONE;
        sfx(m, SFX_GLINT, EVERYONE);
    }
    scores(g, m);
    if (t >= LENGTH - 300 && t < LENGTH && t % 60 == 0 && !g->end) sfx(m, SFX_COUNTDOWN, EVERYONE);
    if (!g->end && (sides_left(g, m) <= 1 || t >= LENGTH)) {
        g->end = 1;
        for (int p = 0; p < MAXP; p++) { g->man[p].atk = g->man[p].charge = g->man[p].hold_a = 0; if (still_in(g, m, p)) sfx(m, SFX_RECORD, p); }
        sfx(m, SFX_WHISTLE, EVERYONE); // queued last so the survivors' fanfares can't push it out
        for (int i = 0; i < BALLS; i++) g->ball[i].left = 0;
    } else if (g->end && ++g->end > END) m->over = 1;
}

// ---- the picture
static unsigned hash(int x, int y) { unsigned h = x * 374761393u + y * 668265263u; h = (h ^ h >> 13) * 1274126177u; return h ^ h >> 16; }
static int hud_top(const Match *m) { return count_here(m) > 5 ? 150 : 158; }
static void bands(const uint16_t *c, int n, int top, int bottom) { for (int i = 0; i < n; i++) rect(0, top + (bottom - top) * i / n, GW, (bottom - top) / n + 1, c[i]); }

static void draw_back(const Brawl *g, int ox, int tick) {
    if (g->stage == 0) { // night over the town
        static const uint16_t sky[5] = { RGB(16, 20, 56), RGB(20, 28, 68), RGB(28, 36, 84), RGB(36, 48, 100), RGB(48, 60, 116) };
        bands(sky, 5, 0, 150);
        for (int i = 0; i < 40; i++) { unsigned h = hash(i, 1); int x = (int)(h % 400) + ox / 6, y = 16 + (int)(h / 400 % 90); if (x >= 0 && x < GW) rect(x, y, 1, 1, (h >> 20) % 5 == (unsigned)(tick / 20 % 5) ? RGB(248, 248, 200) : RGB(176, 184, 224)); }
        disc(196 + ox / 8, 38, 11, 11, RGB(248, 240, 200)); disc(201 + ox / 8, 35, 9, 9, sky[0]);
        for (int k = -1; k < 12; k++) { // houses far away
            int x = k * 40 + ox / 3 % 40, h = 26 + (int)(hash(k - (ox / 3) / 40, 2) % 30), y = 140 - h;
            rect(x, y, 34, h + 20, RGB(32, 40, 84)); rect(x - 2, y - 3, 38, 4, RGB(200, 212, 240));
            for (int w = 0; w < 2; w++) if (hash(k - (ox / 3) / 40, 3 + w) & 1) rect(x + 7 + w * 14, y + 8, 5, 6, RGB(248, 208, 96));
        }
    } else if (g->stage == 1) { // a winter day by the lake
        static const uint16_t sky[5] = { RGB(120, 168, 232), RGB(140, 184, 240), RGB(160, 200, 244), RGB(184, 216, 248), RGB(208, 228, 248) };
        bands(sky, 5, 0, 120);
        for (int x = 0; x < GW; x++) { int wx = x - ox / 4, h = 30 + (isin(wx * 2) * 14 + isin(wx * 5 + 40) * 8) / 256; rect(x, 118 - h, 1, h + 2, RGB(176, 196, 232)); rect(x, 118 - h, 1, 2, RGB(224, 232, 248)); }
        for (int k = -1; k < 14; k++) { int x = k * 22 + ox / 2 % 22; sprite(&art_obstacles, hash(k - (ox / 2) / 22, 5) & 1, x, 108, 0); }
        rect(0, 118, GW, 62, RGB(40, 88, 152));
        for (int i = 0; i < 14; i++) { unsigned h = hash(i, 7); int x = (int)((h % 300) + tick / 4 + ox / 2) % 300 - 30; rect(x, 132 + (int)(h / 300 % 30), 12, 1, RGB(96, 144, 208)); }
    } else if (g->stage == 2) { // candy land at sunset
        static const uint16_t sky[5] = { RGB(184, 96, 168), RGB(216, 120, 168), RGB(240, 152, 168), RGB(248, 184, 168), RGB(248, 208, 176) };
        bands(sky, 5, 0, 150);
        for (int k = -1; k < 8; k++) { // lollipops and gumdrop hills
            int x = k * 48 + ox / 3 % 48, s = k - (ox / 3) / 48, c = hash(s, 9) % 3;
            static const uint16_t pop[3] = { RGB(232, 64, 96), RGB(96, 168, 232), RGB(120, 200, 104) };
            rect(x + 1, 80, 2, 60, RGB(248, 240, 232));
            disc(x + 2, 76, 10, 10, pop[c]); ellipse(x + 2, 76, 6, 6, RGB(248, 240, 232)); ellipse(x + 2, 76, 3, 3, RGB(248, 240, 232));
            disc(x + 26, 140, 18, 16, c ? RGB(176, 80, 144) : RGB(208, 112, 88));
        }
    } else { // a living room at night, the tree behind
        rect(0, 0, GW, 150, RGB(112, 40, 52));
        for (int x = (ox / 3) % 16 - 16; x < GW; x += 16) rect(x, 0, 6, 150, RGB(124, 48, 60));
        int tx = 120 + ox / 3 + (g->w - GW) / 6;
        rect(tx - 4, 118, 9, 24, RGB(88, 56, 32));
        for (int i = 0; i < 4; i++) { int w = 16 + i * 12, y = 34 + i * 22; for (int r = 0; r < 26; r++) rect(tx - w * r / 26, y + r, 2 * w * r / 26 + 1, 1, RGB(32, 112, 64)); }
        for (int i = 0; i < 16; i++) { unsigned h = hash(i, 11); int y = 44 + (int)(h % 80), w = 6 + (y - 34) / 2; static const uint16_t bulbs[4] = { RGB(248, 64, 64), RGB(248, 208, 48), RGB(96, 176, 248), RGB(248, 248, 248) }; rect(tx - w + (int)(h / 80 % (2 * w)), y, 2, 2, bulbs[(i + tick / 30) & 3]); }
        sprite(&art_ornaments, 21, tx, 28, 0);
        rect(0, 142, GW, 38, RGB(120, 72, 40));
        for (int x = (ox / 2) % 30 - 30; x < GW; x += 30) rect(x, 142, 1, 38, RGB(96, 56, 32));
    }
}
static void draw_stage(const Brawl *g, int ox, int tick) {
    int l = ox + g->left, r = ox + g->right, w = r - l, y = FLOOR_Y;
    if (g->stage == 0) { // a brick house top: chimneys under the side platforms, a sleigh up in the middle
        for (int i = 0; i < g->plats; i++) { const Plat *k = &g->plat[i]; if (k->y >= 96) { int x = ox + k->x; rect(x - k->w + 2, k->y, 2 * k->w - 4, y - k->y, RGB(152, 56, 48)); for (int b = k->y + 4; b < y; b += 5) rect(x - k->w + 2, b, 2 * k->w - 4, 1, RGB(112, 40, 40)); } }
        rect(l, y, w, GH - y, RGB(160, 64, 52));
        for (int b = y + 6, row = 0; b < GH; b += 6, row++) { rect(l, b, w, 1, RGB(112, 44, 40)); for (int x = l + (row & 1) * 6; x < r; x += 12) rect(x, b - 5, 1, 5, RGB(112, 44, 40)); }
        for (int x = l + 18; x < r - 20; x += 46) { rect(x, y + 12, 16, 14, RGB(64, 40, 40)); rect(x + 1, y + 13, 14, 12, RGB(248, 200, 96)); rect(x + 7, y + 13, 2, 12, RGB(120, 72, 48)); rect(x + 1, y + 18, 14, 2, RGB(120, 72, 48)); }
        rect(l - 3, y - 3, w + 6, 6, RGB(248, 248, 248)); rect(l - 3, y + 3, w + 6, 1, RGB(184, 204, 240));
        for (int x = l; x < r; x += 9) disc(x + 4, y - 3, 4, 2, RGB(248, 248, 248));
    } else if (g->stage == 1) { // a thick slab of ice
        rect(l, y, w, GH - y, RGB(152, 208, 232)); rect(l, y, w, 3, RGB(232, 248, 252)); rect(l, y + 3, w, 2, RGB(200, 232, 244));
        for (int i = 0; i < 9; i++) { int x = l + (int)(hash(i, 13) % (unsigned)(w - 20)) + 10, d = (int)(hash(i, 14) % 14); line(x, y + 6 + d, x + 7, y + 12 + d, RGB(112, 176, 208)); line(x + 7, y + 12 + d, x + 4, y + 18 + d, RGB(112, 176, 208)); }
        rect(l, y, 1, GH - y, RGB(232, 248, 252)); rect(r - 1, y, 1, GH - y, RGB(96, 160, 200));
    } else if (g->stage == 2) { // a gingerbread wall with icing
        rect(l, y, w, GH - y, RGB(176, 104, 48));
        for (int x = l + 10; x < r - 10; x += 22) { disc(x + 6, y + 18, 4, 4, (x / 22) % 2 ? RGB(232, 56, 72) : RGB(80, 192, 96)); }
        rect(l, y, w, 4, RGB(248, 248, 248));
        for (int x = l; x < r; x += 6) rect(x + 1, y + 4, 4, 2 + (x / 6) % 3 * 2, RGB(248, 248, 248));
        rect(l, y + 34, w, 2, RGB(248, 248, 248));
    } else { // one long present
        rect(l, y, w, GH - y, RGB(200, 40, 56)); rect(l, y, w, 4, RGB(232, 72, 88));
        for (int x = l + 4; x < r; x += 10) rect(x, y + 6, 1, GH - y, RGB(176, 32, 48));
        int mid = l + w / 2; rect(mid - 4, y, 9, GH - y, RGB(248, 200, 48)); rect(l, y + 14, w, 6, RGB(248, 200, 48));
        disc(mid - 7, y - 2, 6, 4, RGB(248, 200, 48)); disc(mid + 7, y - 2, 6, 4, RGB(248, 200, 48)); disc(mid, y, 3, 3, RGB(208, 152, 32));
    }
    for (int i = 0; i < g->plats; i++) {
        const Plat *k = &g->plat[i];
        int x = ox + k->x - k->w, pw = 2 * k->w, py = k->y;
        if (g->stage == 0) {
            if (py >= 96) { rect(x - 1, py, pw + 2, 4, RGB(120, 120, 136)); rect(x - 2, py - 2, pw + 4, 3, RGB(248, 248, 248)); }
            else { // the sleigh
                rect(x, py, pw, 7, RGB(200, 40, 48)); rect(x, py, pw, 2, RGB(248, 200, 48)); rect(x - 2, py - 2, pw + 4, 3, RGB(248, 248, 248));
                line(x + 2, py + 9, x + pw - 2, py + 9, RGB(248, 200, 48)); line(x + pw - 2, py + 9, x + pw + 2, py + 5, RGB(248, 200, 48));
            }
        } else if (g->stage == 1) {
            int bob = (tick / 40 + i) & 1;
            disc(x + k->w, py + 4 + bob, k->w + 2, 5, RGB(40, 88, 152)); disc(x + k->w, py + 3 + bob, k->w + 1, 4, RGB(152, 208, 232)); rect(x, py + bob, pw, 3, RGB(248, 252, 252));
        } else if (g->stage == 2) {
            rect(x, py, pw, 5, RGB(248, 248, 248));
            for (int s = 0; s < pw; s += 6) rect(x + s, py, 3, 5, RGB(224, 40, 56));
            rect(x, py + 5, pw, 1, RGB(144, 32, 48));
        } else {
            static const uint16_t box[4] = { RGB(64, 136, 232), RGB(64, 176, 88), RGB(176, 88, 208), RGB(248, 160, 40) };
            rect(x, py, pw, 9, box[i & 3]); rect(x - 1, py, pw + 2, 3, RGB(248, 248, 248)); rect(x + k->w - 2, py, 4, 9, RGB(248, 248, 248));
        }
    }
}

static void pointer(int x, int y, int angle, int color) { // a small arrow
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 8; i++) { int r = (7 - i) / 2 + !pass; disc(x + icos(angle) * i / 256, y + isin(angle) * i / 256, r, r, pass ? color : RGB(32, 24, 40)); }
}
static void head(const Match *m, int p, int x, int y) { Sheet s = art_mini[m->who[p]]; s.h = 11; sprite(&s, 0, x, y, 0); }
static int cheering(const Brawl *g, const Match *m, int p) { return g->end > 20 && still_in(g, m, p); }
static void draw_man(const Brawl *g, const Match *m, int p, int ox, int me) {
    const Man *q = &g->man[p];
    const Sheet *s = &art_mini[m->who[p]];
    int x = ox + q->x / ONE, feet = q->y / ONE, y = feet - 6, flip = q->face < 0, f = MINI_SIDE;
    if (x < -10 || x > GW + 10 || feet < -4) return;
    if (q->cloud) { // the little cloud you come back on
        for (int k = 0; k < 2; k++) { int e = !k, c = k ? RGB(248, 248, 248) : RGB(136, 160, 208); disc(x, feet + 3, 12 + e, 3 + e, c); disc(x - 7, feet + 1, 5 + e, 4 + e, c); disc(x + 7, feet + 1, 5 + e, 4 + e, c); }
    }
    if (q->freeze && q->stun) { f = MINI_HIT; x += m->tick & 1 ? 1 : -1; } // frozen by a heavy hit: shaking
    else if (q->stun) f = q->stun > 14 && abs(q->vx) + abs(q->vy) > 900 ? MINI_ROLL + (m->tick / 3 & 3) : MINI_HIT;
    else if (q->dizzy) f = MINI_HIT;
    else if (q->roll) { f = MINI_ROLL + ((ROLL_T - q->roll) / 3 & 3); flip = q->roll_dir < 0; }
    else if (q->hang) { f = MINI_THROW + 1; y += 2; }
    else if (charging(q)) f = MINI_WINDUP + (q->atk == AT_USMASH ? 1 : q->atk == AT_DSMASH ? 0 : 2);
    else if (is_up(q->atk)) f = MINI_THROW + 1;
    else if (q->atk == AT_DAIR || q->atk == AT_DSMASH) f = MINI_THROW;
    else if (q->atk == AT_THROW) f = q->atk_t < 6 ? MINI_THROW + 2 : MINI_SIDE;
    else if (q->atk) f = q->atk_t < hits[q->atk].from ? MINI_WINDUP + 2 : q->atk_t < hits[q->atk].to + 2 ? MINI_THROW + 2 : MINI_SIDE;
    else if (q->cloud) f = MINI_DOWN;
    else if (!q->ground) f = MINI_SIDE + 1;
    else if (q->walking) f = MINI_SIDE + walk_frame(m->tick);
    if (cheering(g, m, p)) { f = MINI_CHEER; flip = 0; y -= m->tick / 8 % 2 * 3; }
    if (q->stun && f >= MINI_ROLL) flip = q->vx < 0;
    // the ring in their color, flat at the feet
    if (!q->hang) { ellipse(x, feet + 1, 7, 2, shade_of(m, p)); ellipse(x, feet, 7, 2, color_of(m, p)); }
    int glow = q->boost && (q->boost > 120 || m->tick / 4 & 1); // power hits from the present: a golden glow (it blinks when it's nearly over)
    if (glow) { int r = 10 + (m->tick / 6 & 1); ellipse(x, y - 1, r + 1, r + 2, RGB(200, 120, 24)); ellipse(x, y - 1, r, r + 1, RGB(248, 216, 64)); }
    sprite(s, f, x, y, flip);
    if (q->guard) { // the shield: a bubble in their color, smaller as it wears down
        int r = 5 + 9 * q->shield / SHIELD;
        ellipse(x, y - 1, r + 1, r + 1, shade_of(m, p)); ellipse(x, y - 1, r, r, color_of(m, p)); ellipse(x, y - 1, r - 1, r - 1, RGB(248, 248, 248));
    }
    if (q->dizzy) for (int k = 0; k < 3; k++) { int a = m->tick * 6 + k * 85; disc(x + icos(a) * 7 / 256, y - 11 + isin(a) * 2 / 256, 1, 1, RGB(248, 232, 80)); } // stars
    if (q->safe > HIT_SAFE && q->safe / 4 & 1) sprite_flat(s, f, x, y, flip, RGB(248, 248, 248));
    else if (q->stun && q->stun > 20 && m->tick / 2 & 1) sprite_flat(s, f, x, y, flip, color_of(m, p));
    else if (glow && m->tick / 3 % 4 == 0) sprite_flat(s, f, x, y, flip, RGB(248, 224, 96));
    if (glow) for (int k = 0; k < 2; k++) { int a = m->tick * 5 + k * 128; rect(x + icos(a) * 11 / 256, y - 1 + isin(a) * 12 / 256, 2, 2, RGB(255, 248, 168)); }
    // the snowball in your hand when you can throw again
    if (!q->throw_cool && !ball_out(g, p) && !q->stun && !q->roll && !q->hang && !q->cloud && !q->atk) { disc(x + q->face * 6, y + 3, 2, 2, RGB(32, 24, 40)); disc(x + q->face * 6, y + 3, 1, 1, RGB(248, 248, 248)); }
    if (charging(q)) { // a smash charging: where it will go, and how full it is
        if (q->atk == AT_DSMASH) for (int k = 0; k < 2; k++) pointer(x + (k ? 9 : -9), y + 3, k ? 8 : 120, color_of(m, p));
        else { int a = q->atk == AT_USMASH ? 192 : q->face > 0 ? 0 : 128; pointer(x + icos(a) * 9 / 256, y - 1 + isin(a) * 9 / 256, a, color_of(m, p)); }
        sprite(&art_charge, q->charge >= FULL - 4 ? (m->tick / 4 & 1 ? 4 : 3) : q->charge * 4 / FULL, x, y - 13, 0);
    } else if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 15 < 22 ? 22 : y - 15, 0);
    if (p == me && q->chain >= 2 && q->chain_t) text(clampi(x, 26, GW - 26), clampi(y - 26, 24, 140), q->chain == 3 ? "3 hits!" : "2 hits!", YELLOW); // your combo
    // a quick white swoosh where the hit is, as big as it reaches
    if (q->atk && q->atk != AT_THROW && q->atk_t >= hits[q->atk].from && q->atk_t < hits[q->atk].to) {
        const Hit *h = &hits[q->atk];
        int hx = x + h->dx * q->face, hy = feet + h->dy, white = q->boost ? RGB(248, 216, 64) : RGB(248, 248, 248), big = is_smash(q->atk) || q->atk == AT_FIN;
        if (is_up(q->atk)) { ellipse(hx, hy, h->hw - 2, 5 + big, white); ellipse(hx, hy + 1, h->hw - 4, 4, color_of(m, p)); }
        else if (q->atk == AT_DAIR) { ellipse(hx, hy, h->hw - 3, 4, white); ellipse(hx, hy - 1, h->hw - 5, 3, color_of(m, p)); }
        else if (q->atk == AT_NAIR) { ellipse(x, hy, h->hw - 2, h->hh - 2, white); ellipse(x, hy, h->hw - 4, h->hh - 4, color_of(m, p)); }
        else if (q->atk == AT_DSMASH) for (int k = -1; k <= 1; k += 2) for (int i = 0; i < 2; i++) line(x + k * 4, hy - i * 4, x + k * (h->hw + 2), hy + 1 - i * 2, i ? color_of(m, p) : white);
        else if (q->atk == AT_DTILT) { line(hx - q->face * 6, hy, hx + q->face * 7, hy, white); line(hx - q->face * 4, hy - 3, hx + q->face * 6, hy - 1, color_of(m, p)); }
        else { int reach = 4 + big * 3 + (q->atk == AT_FAIR) * 2; for (int k = 0; k < 3; k++) line(hx - q->face * 4, hy - 5 + k * 5, hx + q->face * reach, hy - 3 + k * 3, k == 1 ? color_of(m, p) : white); }
    }
}
static void draw_fx(const Brawl *g, const Match *m, int ox, int me) {
    for (int i = 0; i < FXS; i++) {
        const Fx *f = &g->fx[i];
        int ago = m->tick + 1 - f->at, x = ox + f->x, y = f->y;
        if (!f->at || ago < 0) continue;
        if (f->kind == FX_SPARK && ago < 8) { int r = 3 + ago; for (int k = 0; k < 4; k++) line(x + icos(k * 64 + 32) * r / 512, y + isin(k * 64 + 32) * r / 512, x + icos(k * 64 + 32) * r / 256, y + isin(k * 64 + 32) * r / 256, RGB(248, 248, 200)); disc(x, y, 2, 2, RGB(248, 248, 248)); }
        else if (f->kind == FX_BIG && ago < 12) { int r = 5 + ago * 2; for (int k = 0; k < 8; k++) line(x + icos(k * 32) * r / 512, y + isin(k * 32) * r / 512, x + icos(k * 32) * r / 256, y + isin(k * 32) * r / 256, k & 1 ? RGB(248, 200, 48) : RGB(248, 248, 248)); if (ago < 4) disc(x, y, 5, 5, RGB(248, 248, 248)); }
        else if (f->kind == FX_PUFF && ago < 15) sprite(&art_puff, ago / 5, x, y - 2 - ago / 5, 0);
        else if (f->kind == FX_SPLAT && ago < 15) sprite(&art_splat, ago / 5, x, y, 0);
        else if (f->kind == FX_KO && ago < 36) { // a burst at the edge, in their color, pointing back in
            int ex = clampi(x, 2, GW - 3), ey = clampi(y, 18, hud_top(m) - 4), a = (f->dir + 128) & 255, len = 50 - ago;
            for (int k = -2; k <= 2; k++) { int b = a + k * 12; line(ex, ey, ex + icos(b) * len / 256, ey + isin(b) * len / 256, k ? color_of(m, f->who) : RGB(248, 248, 248)); }
            if (ago < 24) { int tx = clampi(ex + icos(a) * 24 / 256, 14, GW - 14), ty = clampi(ey + isin(a) * 18 / 256, 24, hud_top(m) - 10); text(tx, ty, "KO!", f->who == me ? RED : YELLOW); }
        }
    }
}
static void draw_cloud(const Brawl *g, const Match *m, int p, int ox, int me) { // someone who is out
    const Man *q = &g->man[p];
    int x = ox + q->cx / ONE, y = q->cy / ONE + (m->tick + p * 9) / 24 % 2, white = RGB(248, 248, 248), dark = shade_of(m, p);
    if (m->tick - q->out_at < 60 || x < -12 || x > GW + 12) return;
    if (p != me) { disc(x, y, 7, 3, dark); disc(x - 1, y - 2, 4, 3, dark); disc(x, y, 6, 2, white); disc(x - 1, y - 2, 3, 2, white); rect(x - 1, y - 1, 3, 2, color_of(m, p)); return; }
    sprite(&art_mini[m->who[p]], MINI_DOWN, x, y - 7, 0);
    for (int k = 0; k < 2; k++) { int e = !k, c = k ? white : dark; disc(x, y + 3, 13 + e, 4 + e, c); disc(x - 8, y + 1, 5 + e, 4 + e, c); disc(x + 8, y + 1, 5 + e, 4 + e, c); }
}
static void draw_badges(const Brawl *g, const Match *m, int ox, int me) { // people outside the picture: you (and anyone above or below) get a face at the edge, others nearby a small arrow
    int top = 22, bottom = hud_top(m) - 10;
    for (int p = 0; p < MAXP; p++) {
        const Man *q = &g->man[p];
        if (!in_play(g, m, p)) continue;
        int px = ox + q->x / ONE, py = q->y / ONE - 7;
        if (px > -3 && px < GW + 3 && py > 14 && py < hud_top(m)) continue;
        int x = clampi(px, 11, GW - 12), y = clampi(py, top, bottom), a = iatan(py - y, px - x);
        if (px == x && py == y) continue;
        if (p == me || (px > -3 && px < GW + 3)) {
            pointer(x + icos(a) * 7 / 256, y + isin(a) * 7 / 256, a, color_of(m, p));
            disc(x, y, 8, 8, RGB(32, 24, 40)); disc(x, y, 7, 7, color_of(m, p));
            head(m, p, x, y);
        } else if (abs(px - x) < 150) pointer(px < 0 ? 4 : GW - 5, y, px < 0 ? 128 : 0, color_of(m, p)); // off to the side, not too far: an arrow in their color
    }
}
static void draw_hud(const Brawl *g, const Match *m, int me) { // everyone's percent and lives, in their color
    char t[16];
    int n = count_here(m), top = hud_top(m), two = n > 5, per = two ? 5 : n, sw = GW / (per ? per : 1), k = 0;
    if (sw > 60) sw = 60;
    int x0 = (GW - sw * per) / 2;
    rect(0, top, GW, GH - top, RGB(24, 28, 56)); rect(0, top, GW, 1, RGB(96, 120, 192));
    for (int p = 0; p < MAXP; p++) {
        if (!m->here[p]) continue;
        const Man *q = &g->man[p];
        int row = two && k >= (n + 1) / 2, col = row ? k - (n + 1) / 2 : k, x = x0 + col * sw, y = top + 1 + row * 15, h = two ? 14 : GH - top - 1;
        if (two && !row && (n + 1) / 2 < 5) x += sw * (5 - (n + 1) / 2) / 2;
        if (two && row && n / 2 < 5) x += sw * (5 - n / 2) / 2;
        k++;
        rect(x + 1, y + 1, sw - 2, h - 1, p == me ? RGB(56, 64, 112) : RGB(36, 40, 80));
        rect(x + 1, y + 1, 2, h - 1, color_of(m, p));
        if (!q->lives) { head(m, p, x + 11, y + (two ? 7 : 10)); text_at(x + 20, y + (two ? 8 : 11), "Out", RED); continue; }
        head(m, p, x + 11, y + (two ? 7 : 8));
        snprintf(t, sizeof t, "%d%%", q->dmg);
        int ink = q->dmg >= 100 ? RED : q->dmg >= 50 ? YELLOW : WHITE, shake = q->stun > 30 ? (m->tick & 1) : 0;
        text_at(x + 20 + shake, y + (two ? 8 : 8), t, ink);
        for (int i = 0; i < g->full; i++) { // lives: dots in their color
            int dx = two ? x + sw - 5 : x + 7 + i * 6, dy = two ? y + 2 + i * 4 : y + 17;
            rect(dx - 1, dy - 1, 4, 4, RGB(16, 16, 32));
            rect(dx, dy, 2, 2, i < q->lives ? color_of(m, p) : RGB(72, 80, 112));
        }
    }
}
static void draw_top(const Brawl *g, const Match *m, int me) {
    static const Match both = { .teams = 1, .team = { 0, 1 } };
    char t[40];
    int left = LENGTH - m->tick, sec = (left > 0 ? left : 0) / 60 + (left > 0 && left % 60 ? 1 : 0);
    rect(0, 0, GW, 15, RGB(24, 28, 56));
    if (m->teams) { // like Ice Hockey: each team, its lives, the clock in the middle
        for (int i = 0; i < 2; i++) {
            int bx = i ? GW - 88 : 0, mine = me >= 0 && m->team[me] == i, lives = 0;
            for (int p = 0; p < MAXP; p++) if (still_in(g, m, p) && m->team[p] == i) lives += g->man[p].lives;
            rect(bx, 0, 88, 14, shade_of(&both, i)); rect(bx, 0, 88, 2, color_of(&both, i));
            snprintf(t, sizeof t, "%d", lives); text(i ? GW - 78 : 78, 7, t, WHITE);
            strcpy(t, i ? "Blue" : "Red"); if (mine) strcat(t, " (you)");
            text(i ? GW - 34 : 34, 7, t, mine ? YELLOW : WHITE);
        }
    } else {
        snprintf(t, sizeof t, "%d left", count_in(g, m)); text_at(GW - 5 - text_width(t), 7, t, WHITE);
        if (me >= 0 && m->here[me] && g->man[me].lives) { snprintf(t, sizeof t, "Lives %d", g->man[me].lives); text_at(5, 7, t, WHITE); }
    }
    snprintf(t, sizeof t, "%d:%02d", sec / 60, sec % 60);
    text(120, 7, t, sec <= 10 && m->tick / 15 & 1 ? RED : WHITE);
}
static void draw_pops(const Brawl *g, const Match *m, int ox, int me) { // like Smash: the percent of someone you just hit pops up next to them, and yours when you're hit
    char t[12];
    if (me < 0) return;
    for (int o = 0; o < MAXP; o++) {
        const Man *v = &g->man[o];
        int ago = m->tick - v->by_at;
        if (!in_play(g, m, o) || v->by < 0 || ago < 0 || ago >= POP || (o != me && v->by != me)) continue;
        snprintf(t, sizeof t, "%d%%", v->dmg);
        int big = ago < 10, w = text_width(t) * (big ? 2 : 1) + 6, h = big ? 22 : 13;
        int x = clampi(ox + v->x / ONE, w / 2 + 2, GW - w / 2 - 2), y = clampi(v->y / ONE - 30 - (big ? 4 : 0) - ago / 10, 18 + h / 2, hud_top(m) - h / 2 - 2);
        int ink = v->dmg >= 100 ? RED : v->dmg >= 50 ? YELLOW : WHITE;
        if (big) text_big(x, y, t, ink, 2); else text(x, y, t, ink);
    }
}
static void news(int y, const char *t, int ink) { int w = text_width(t) + 12; shade(120 - w / 2, y - 6, w, 13, RGB(24, 32, 72), 18); text(120, y, t, ink); }

static int camera(const Brawl *g, const Match *m, int me) { // drawing only: where the picture's left edge is. It follows you, your cloud, or where you'll come back
    int x, sum = 0, n = 0;
    if (me >= 0) { const Man *q = &g->man[me]; x = !q->lives ? q->cx / ONE : q->resp ? slot_x(g, me) : q->x / ONE; }
    else { // only watching: the middle of everyone still on the stage
        for (int p = 0; p < MAXP; p++) if (in_play(g, m, p)) { sum += clampi(g->man[p].x / ONE, 0, g->w); n++; }
        x = n ? sum / n : g->w / 2;
    }
    return clampi(x - GW / 2, -BLAST_X / 2, g->w - GW + BLAST_X / 2); // a little past the stage's edge, never far into the blast zone
}
static void draw(const void *state, const Match *m, int me) {
    const Brawl *g = state;
    char t[60];
    if (me >= 0 && !m->here[me]) me = -1;
    const Man *my = me >= 0 ? &g->man[me] : 0;
    int ox = -camera(g, m, me);
    if (my && my->stun > 40) ox += my->stun & 2 ? 1 : -1;
    draw_back(g, ox, m->tick);
    draw_stage(g, ox, m->tick);
    if (g->gift_on && (g->gift_t < GIFT_LIFE - 120 || m->tick / 4 & 1)) sprite(&art_present, 0, ox + g->gift_x / ONE, g->gift_y / ONE - 7, 0);
    for (int p = 0; p < MAXP; p++) if (in_play(g, m, p) && p != me) draw_man(g, m, p, ox, me);
    if (my && in_play(g, m, me)) draw_man(g, m, me, ox, me); // yours on top
    for (int i = 0; i < BALLS; i++) if (g->ball[i].left) sprite(&art_snowball, 0, ox + g->ball[i].x / ONE, g->ball[i].y / ONE, 0);
    draw_fx(g, m, ox, me);
    draw_pops(g, m, ox, me);
    for (int p = 0; p < MAXP; p++) if (m->here[p] && !g->man[p].lives) draw_cloud(g, m, p, ox, me);
    draw_badges(g, m, ox, me);
    draw_top(g, m, me);
    draw_hud(g, m, me);
    // the news: who knocked out whom, or what you can do
    int y = 24;
    if (my && !my->lives && !g->end) { if (m->tick - my->out_at < 70) text_big(120, 60, "Out!", RED, 2); else if (m->tick - my->out_at < 400) news(y, "+: Fly your cloud", YELLOW); }
    else if (my && my->cloud) news(y, "Move to jump in!", YELLOW);
    else if (my && my->hang) news(y, "X/Y: Jump up  A: Climb", YELLOW);
    else if (my && my->boost > POWER_T - 100 && !g->end) news(y, "Power hits!", YELLOW);
    else if (my && my->dizzy) news(y, "Shield broke!", RED);
    else if (g->end) news(y, m->tick >= LENGTH ? "Time!" : "Last one standing!", YELLOW);
    else if (g->ko_who >= 0 && m->tick + 1 - g->ko_at < 120) {
        if (g->ko_by >= 0) snprintf(t, sizeof t, "%s got %s!", names[m->who[g->ko_by]], names[m->who[g->ko_who]]);
        else snprintf(t, sizeof t, "%s fell off!", names[m->who[g->ko_who]]);
        news(y, t, me >= 0 && (g->ko_who == me || g->ko_by == me) ? YELLOW : WHITE);
    } else if (m->tick < 120) news(hud_top(m) - 9, "Knock them off!", WHITE); // low, under the stage: everyone drops in at the top
}

static void icon(int x, int y, int tick) { // one pushes the other off a little snowy platform; he flies, and it starts again
    int t = tick % 90, fly = t > 30 ? t - 30 : 0;
    rect(x, y, 48, 32, RGB(40, 56, 128));
    for (int i = 0; i < 7; i++) rect(x + (i * 19 + 5) % 47, y + (i * 11 + tick / 8) % 20, 1, 1, RGB(200, 220, 248));
    rect(x + 6, y + 24, 36, 8, RGB(160, 64, 52)); rect(x + 5, y + 22, 38, 3, RGB(248, 248, 248));
    sprite(&art_mini[ADAM], t > 22 && t < 40 ? MINI_THROW + 2 : t > 8 && t <= 22 ? MINI_WINDUP + 2 : MINI_SIDE, x + 16, y + 15, 0);
    if (fly > 26 && fly < 44) { int ex = x + 44; for (int k = -1; k <= 1; k++) line(ex, y + 8, ex - 8, y + 8 + k * 5, RGB(248, 200, 48)); } // KO!
    int bx = x + 30 + fly * 2 / 3, by = y + 15 - fly * (40 - fly) / 40;
    if (fly < 30) sprite(&art_mini[CHERRY], fly ? MINI_ROLL + (tick / 3 & 3) : MINI_SIDE, bx > x + 40 ? x + 40 : bx, by < y + 6 ? y + 6 : by, !fly);
    if (t > 30 && t < 36) { disc(x + 28, y + 12, 4, 4, RGB(248, 248, 200)); }

}

// ---- the game playing itself on the how-to page: 4 people, seat 0 shows the line
static int demo(const void *state, const Match *m, int p, int line) {
    const Brawl *g = state;
    const Man *q = &g->man[p];
    int k = m->tick % 120;
    if (!still_in(g, m, p) || q->resp) return 0;
    if (q->cloud) return BTN_DOWN; // jumps off the cloud at once
    if (q->hang) return k & 16 ? BTN_X : 0;
    int home = (g->left + 30 + p * (g->right - g->left - 60) / 3) * ONE, go = q->x < home - 6 * ONE ? BTN_RIGHT : q->x > home + 6 * ONE ? BTN_LEFT : 0;
    if (line < 0 || p) return k < 40 ? go : 0; // the others stand at their place
    int to = g->man[1].x + (g->man[1].x > q->x ? -13 : 13) * ONE, toward = g->man[1].x > q->x ? BTN_RIGHT : BTN_LEFT;
    int walk = q->x < to - 3 * ONE ? BTN_RIGHT : q->x > to + 3 * ONE ? BTN_LEFT : 0;
    if (line == 0) { // walk up to seat 1: three jabs in a row, a snowball; then hold toward, A: a forward tilt; hold Up, A: an up tilt
        if (k < 22) return walk;
        if ((k >= 24 && k < 26) || (k >= 33 && k < 35) || (k >= 42 && k < 44)) return BTN_A;
        if (k >= 50 && k < 53) return toward | BTN_B;
        if (k >= 60 && k < 66) return k < 64 ? walk : 0;
        if (k >= 72 && k < 82) return k >= 80 ? toward | BTN_A : toward;
        if (k >= 96 && k < 106) return k >= 104 ? BTN_UP | BTN_A : BTN_UP;
        return 0;
    }
    if (line == 1) { // walk up to seat 1, toward and A at the same moment, held: a charged forward smash; later an up smash
        if (k < 26) return walk;
        if (k >= 32 && k < 60) return toward | BTN_A;
        if (k >= 76 && k < 88) return walk;
        if (k >= 96 && k < 99) return BTN_UP | BTN_A;
        return 0;
    }
    // line 2: Up+B flies high (once a jump: a second Up+B in the air does nothing); back down, then a jump with X
    if (k < 3) return BTN_UP | BTN_B;
    if (k >= 3 && k < 56) return go;
    if (k >= 80 && k < 83) return BTN_X;
    return 0;
}

// ---- a CPU player: weak on purpose, and each one plays its own way (0139). It looks again every 2 or 3 frames and holds its
// buttons until then, like a person. Nothing is kept between frames: the same game, seat and moment always give the same buttons
static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
// The four ways to play. They go round the seats from a random start every game, so a crowd of CPUs is always a mix:
// - RUSHER: runs at whoever is nearest and swings a lot.
// - THROWER: keeps its distance and throws snowballs; it only swings when someone comes close.
// - HUNTER: goes after whoever has the most damage (the easiest to knock off), even a bit farther away.
// - WANDERER: strolls around the stage and hops on the platforms, and fights whoever comes near. Now and then it joins in for a while.
// Every CPU changes target now and then (each at its own pace), doesn't like to pile onto someone who already has others
// around them, stops for a moment now and then, and sometimes swings from too far away and misses
enum { RUSHER, THROWER, HUNTER, WANDERER, STYLES };
static int style(const Match *m, int p) { return (int)(luck(m, MAXP, 30, 0) + p) % STYLES; }
enum { CPU_JAB = 48, CPU_TILT = 62, CPU_SMASH = 45 }; // close by, every 10 frames: luck below CPU_JAB a jab, below CPU_TILT a tilt or smash; CPU_SMASH % of those are smashes
// How good it is this game (0144): cpu_form() (sk, -2 to 2) makes each step about 1/8 fewer (or more) mistakes off the stage,
// moments standing still and swings from too far away, and shields or rolls a bit more (or less). The style and form above stay
static int cpu(const void *state, const Match *m, int p) {
    const Brawl *g = state;
    const Man *q = &g->man[p];
    int now = m->tick + (int)luck(m, p, 1, 0), held = m->held[p], form = luck(m, p, 2, 0), pace = 2 + (luck(m, p, 31, 0) < 30), sk = cpu_form(m, p);
    int off = q->x < (g->left - 2) * ONE || q->x > (g->right + 2) * ONE || (q->y > FLOOR_Y * ONE && !q->ground);
    if (now % pace && !off) return held; // thinks every 2 frames (some every 3); off the stage, every frame
    if (!still_in(g, m, p) || q->resp || g->end) return 0;
    if (q->cloud) return luck(m, p, 3, now / 30) < 30 ? (q->x < g->w / 2 * ONE ? BTN_RIGHT : BTN_LEFT) : 0;
    if (q->hang) { // on the edge: waits a moment, then jumps up (mostly) or climbs
        if (q->hang < 16 + (int)luck(m, p, 20, q->kos + q->lives * 7) % 40) return 0;
        unsigned r = luck(m, p, 21, q->lives * 7 + q->dmg);
        return r < 60 ? BTN_X : r < 85 ? BTN_A : (q->hang_side < 0 ? BTN_RIGHT : BTN_LEFT);
    }
    if (q->stun || q->dizzy || q->roll) return 0;
    int x = q->x / ONE, y = q->y / ONE, a = 0;
    // off the stage: back to the middle. Now and then it gets it wrong, or waits too long
    if (off) {
        int way = x < g->w / 2 ? BTN_RIGHT : BTN_LEFT;
        int lost = 12 + form / 10;
        if ((int)luck(m, p, 4, now / 40) < lost - sk * lost / 8) return luck(m, p, 5, now / 40) < 50 ? 0 : way ^ (BTN_LEFT | BTN_RIGHT);
        if (q->vy > 0 && y > FLOOR_Y - 24) {
            if (q->jumps && !(held & BTN_X)) return way | BTN_X;
            if (!q->jumps && q->lift && !(held & BTN_B) && y > FLOOR_Y - 14) return way | BTN_UP | BTN_B;
        }
        return way;
    }
    // a smash: it keeps holding A a while, then lets go. m->tick - q->charge stays the same during one charge
    if (charging(q)) return q->charge < 4 + (int)luck(m, p, 6, m->tick - q->charge) / 3 ? held : held & ~BTN_A;
    // the present, if it's near
    if (g->gift_on && !q->boost && abs(g->gift_x / ONE - x) < 70 && luck(m, p, 7, now / 120) < 60) {
        int dx = g->gift_x / ONE - x, dy = g->gift_y / ONE - y;
        return (dx > 4 ? BTN_RIGHT : dx < -4 ? BTN_LEFT : 0) | (dy < -20 && q->ground && luck(m, p, 8, now / 20) < 40 ? BTN_X : 0);
    }
    int way = style(m, p), span = 150 + luck(m, p, 32, 0) % 150, turn = (m->tick + (int)luck(m, p, 33, 0) * 3) / span;
    if ((way == WANDERER && (int)luck(m, p, 34, now / 300) < (count_in(g, m) <= 3 ? 70 : 30)) || (way == THROWER && count_in(g, m) <= 2 && luck(m, p, 34, now / 300) < 50))
        way = RUSHER; // joins in for a while (more often with few left; a thrower too, one against one)
    // who to go after, the same one for a few seconds: near (or hurt, for a hunter), a little luck, and not where others already are
    int best = NOBODY, low = 1 << 30;
    for (int o = 0; o < MAXP; o++) if (o != p && in_play(g, m, o) && !mates(m, o, p) && !g->man[o].cloud) {
        const Man *v = &g->man[o];
        int d = abs(v->x / ONE - x) + abs(v->y / ONE - y) * 2, crowd = 0;
        if (way == HUNTER) d = d / 3 - v->dmg;
        for (int k = 0; k < MAXP; k++) crowd += k != p && k != o && in_play(g, m, k) && abs(g->man[k].x - v->x) < 30 * ONE && abs(g->man[k].y - v->y) < 20 * ONE;
        d += crowd * (way == RUSHER ? 25 : 40) + (int)luck(m, p, 10 + o, turn);
        if (d < low) { low = d; best = o; }
    }
    if (best < 0) return 0;
    const Man *v = &g->man[best];
    int dx = v->x / ONE - x, dy = v->y / ONE - y, toward = dx > 0 ? BTN_RIGHT : BTN_LEFT, facing = (dx > 0) == (q->face > 0);
    if (held & BTN_A) return held & ~(BTN_A | BTN_UP | BTN_DOWN); // let go
    // shield or roll when the nearest one is about to hit it, now and then. A shield is let go before it breaks
    int danger = abs(dx) < 32 && abs(dy) < 16 && (charging(v) || (v->atk && v->atk != AT_THROW && v->atk_t < hits[v->atk].from));
    if (held & LR) return danger && q->shield > SHIELD / 3 && luck(m, p, 16, now / 20) < 60 ? held & LR : 0;
    if (danger && q->ground) {
        unsigned r = luck(m, p, 17, now / 20);
        int shield = 8 + form / 12, roll = 13 + form / 12;
        if ((int)r < shield + sk * shield / 8) return BTN_L;
        if ((int)r < roll + sk * roll / 8 && !q->roll_cool) return BTN_R | toward; // rolls past them
    }
    int idle = 8 + (int)luck(m, p, 35, 0) % 8;
    if ((int)luck(m, p, 9, now / 50) < idle - sk * idle / 8) return 0; // stands still for a moment
    if (!q->throw_cool && !ball_out(g, p) && abs(dy) < 12 && abs(dx) > 30 && abs(dx) < 150 && (int)luck(m, p, 11, now) < (way == THROWER ? (count_in(g, m) > 4 ? 2 : 3) : 1)) return toward | BTN_B;
        // a snowball: a thrower about every 1.5 s (2 s in a crowd), the others now and then. 0139 round 2: every 20 frames knocked people out
    int reach = 19 + (int)luck(m, p, 36, now / 90) % (7 - sk), calm = (way == THROWER || way == WANDERER) && count_in(g, m) > 3 ? 8 : 0; // from more than about 20 away it misses
    if (abs(dx) < reach && abs(dy) < 14 && !q->atk) { // close: a jab, a tilt, now and then a smash (the direction pressed with A), or up when they're above
        unsigned r = luck(m, p, 12, now / 10);
        if (!facing) return toward;
        if (r + calm < CPU_JAB + (unsigned)form / 8) a = BTN_A;
        else if (r + calm < CPU_TILT + (unsigned)form / 8) { // a smash (let go of the d-pad first, then the direction and A together) or a tilt
            if (luck(m, p, 19, now / 10) < CPU_SMASH && held & DIRS) return 0;
            a = BTN_A | (dy < -6 ? BTN_UP : toward);
        }
        if (a) return a;
        if (way != THROWER) return luck(m, p, 13, now / 30) < 50 ? toward : 0;
    }
    if (!q->ground && abs(dx) < 24 && abs(dy) < 22 && !q->atk && luck(m, p, 18, now / 10) < 10) return BTN_A | (dy < -8 ? BTN_UP : dy > 8 ? BTN_DOWN : 0); // an air attack
    int go = abs(dx) > 10 ? toward : 0, away = toward ^ (BTN_LEFT | BTN_RIGHT);
    if (way == THROWER) { // keeps 45 to 85 pixels away, and turns to face them
        int keep = 45 + (int)luck(m, p, 37, 0) % 40;
        go = abs(dx) < keep - 15 ? away : abs(dx) > keep + 30 ? toward : facing ? 0 : toward;
    } else if (way == WANDERER) { // a stroll to another spot every few seconds, and a hop now and then
        int spot = g->left + 10 + (int)luck(m, p, 38, now / 200) * (g->right - g->left - 20) / 100;
        go = spot > x + 6 ? BTN_RIGHT : spot < x - 6 ? BTN_LEFT : 0;
        if (q->ground && luck(m, p, 39, now / 20) < 8) return go | BTN_X;
    } else {
        if (dy < -20 && abs(dx) < 50 && q->ground && luck(m, p, 14, now / 10) < 25) return toward | BTN_X;
        if (dy > 20 && q->ground && q->y != FLOOR_Y * ONE && luck(m, p, 15, now / 20) < 30) return BTN_DOWN;
    }
    if (q->ground && ((x < g->left + 8 && go == BTN_LEFT) || (x > g->right - 8 && go == BTN_RIGHT))) return 0; // not off the edge
    return go;
}

static int result(const void *state, const Match *m, int p, char *t, int size) {
    const Brawl *g = state;
    const Man *q = &g->man[p];
    if (m->teams) { // the team's KOs, the same for everyone on it (the results list each person's own under it)
        int kos = 0;
        for (int o = 0; o < MAXP; o++) if (m->team[o] == m->team[p]) kos += g->man[o].kos; // who left keeps their KOs in the team's (seats never used have none)
        snprintf(t, size, "%d KO", kos);
        return 1;
    }
    // under the row with 6 or more (room for both); in one column Party Mode leaves only about 40 pixels
    if (q->lives > 0 && count_here(m) > 5) snprintf(t, size, "%d KO, %d left", q->kos, q->lives);
    else snprintf(t, size, "%d KO", q->kos);
    return 1;
}

static int ko_count(const void *state, const Match *m, int p) { (void)m; return ((const Brawl *)state)->man[p].kos; } // the personal bests (0140)
static int fun(const void *state, const Match *m, char *t, int size) { // the most KOs in a row without losing a life
    const Brawl *g = state;
    if (g->best_run < 2) return 0;
    snprintf(t, size, "%s: %d KOs in a row!", names[m->who[g->best_by]], g->best_run);
    return 1;
}

const GameDef game_brawl = { "Snow Brawl", "Knock them off the stage!", { "A: Jab. B: Throw. Hold +, A: Tilt", "+ and A at once: Smash (hold A)", "X/Y: Jump. Up+B: Fly (once)" },
                             10, 0, SONG_PARTY, GAME(Brawl), start, step, draw, TEAMS_CAN, icon, demo, cpu, .charge = 1, .result = result, .balance = 1, .own = "KO",
                             .best_of = ko_count, .best_unit = "KO", .fun = fun };
