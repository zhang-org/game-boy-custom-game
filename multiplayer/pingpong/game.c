#include "game.h"
#include <string.h>

#define GRAVITY PX(0.08)
#define X_LIMIT PX(62)
#define Z_MIN PX(44)
#define Z_START PX(46)
#define Z_MAX PX(54)
#define REACH_X PX(22)
#define REACH_BACK PX(6)
#define HIT_MIN_H PX(-7)
#define POINTS 5
// Not in Christmas Park: its rules are for playing the computer, and two people would rally forever.
#ifndef FAST_REACH
#define FAST_REACH PX(16) // the automatic swing reaches less far for a charged shot or a perfect serve ...
#define FLOAT_FRAMES 64 // ... and floats it back high, ready to be smashed
#define HEAT 6 // and the longer the rally, the faster the charged shots (up to this many frames)
#endif

const int8_t pick_order[10] = { 1, 0, 4, 2, 5, 3, 6, 7, 8, 9 };
enum { TOUCH_NONE, TOUCH_NET, TOUCH_TABLE, TOUCH_FLOOR };

static int32_t clamp(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int32_t iabs(int32_t v) { return v < 0 ? -v : v; }
static int32_t mul(int32_t a, int32_t b) { return (int32_t)((int64_t)a * b / ONE); }
static int side(int p) { return p ? -1 : 1; } // turns the table's x and z into what player p sees, and back
static int range(Game *g, int lo, int hi) {
    g->seed ^= g->seed << 13; g->seed ^= g->seed >> 17; g->seed ^= g->seed << 5;
    return lo + (int)(g->seed % (uint32_t)(hi - lo + 1));
}
static void noise(Game *g, int id, int who) {
    g->noise[g->next_noise] = (Noise){ id, g->tick, who };
    g->next_noise = (g->next_noise + 1) % 4;
}
static void say(Game *g, int p, int msg, int frames) { g->p[p].msg = msg; g->p[p].msg_timer = frames; g->p[p].msg_red = 0; }
static void hint(Game *g, int p, int h) { g->p[p].hint = h; g->p[p].hint_timer = 45; }
static Spot ball_spot(const Game *g) { return (Spot){ g->ball.x, g->ball.z, g->ball.h }; }

void game_start(Game *g) {
    memset(g, 0, sizeof *g);
    g->seed = 2463534242u;
    g->p[1].cursor = 1;
    for (int p = 0; p < 2; p++) { g->held[p] = ~0; g->p[p].z = Z_START; g->p[p].serve_dir = g->p[p].paddle_side = 1; }
}

// ---- the ball
static int over_table(const Ball *b) { return iabs(b->x) <= TABLE_W && iabs(b->z) <= TABLE_L; }

static int step_ball(Ball *b) {
    int32_t old = b->z;
    b->vx += b->spin;
    b->x += b->vx;
    b->z += b->vz;
    b->vh -= GRAVITY + b->dip;
    b->h += b->vh;
    if (((old < 0 && b->z >= 0) || (old > 0 && b->z <= 0)) && b->h < PX(7) && b->h > PX(-2) && iabs(b->x) <= TABLE_W + PX(3)) {
        b->z = old < 0 ? -ONE : ONE;
        b->vz = -b->vz / 5;
        b->vx /= 2;
        b->spin = 0;
        if (b->vh > 0) b->vh = 0;
        return TOUCH_NET;
    }
    if (b->vh >= 0) return TOUCH_NONE;
    if (over_table(b) && b->h <= 0 && b->h - b->vh > PX(-3)) {
        b->h = b->dip = 0;
        b->vh = -mul(b->vh, PX(0.8));
        b->vx += b->spin * 14; // spin makes it jump sideways
        b->spin /= 2;
        if (b->vh < PX(0.3)) { b->vh = 0; b->vx = mul(b->vx, PX(0.7)); b->vz = mul(b->vz, PX(0.7)); }
        return TOUCH_TABLE;
    }
    if (b->h <= FLOOR) {
        b->h = FLOOR;
        b->dip = b->spin = 0;
        b->vh = b->vh / -2;
        b->vx = mul(b->vx, PX(0.7));
        b->vz = mul(b->vz, PX(0.7));
        if (b->vh < PX(0.3)) b->vh = 0;
        return TOUCH_FLOOR;
    }
    return TOUCH_NONE;
}

// Lands the ball on (tx, tz) after n frames, or more if the net is in the way.
static void plan(Ball *b, int32_t tx, int32_t tz, int n, int least) {
    int32_t gravity = GRAVITY + b->dip;
    if (n < least) n = least;
    for (int i = 0; i < 30; i++, n += 2) {
        int t = n * (n + 1) / 2;
        b->vx = (tx - b->x - b->spin * t) / n;
        b->vz = (tz - b->z) / n;
        b->vh = (gravity * t - b->h) / n;
        if (!b->vz || (b->z > 0) == (b->vz > 0)) return;
        int at = (iabs(b->z) + iabs(b->vz) - 1) / iabs(b->vz); // the frame it crosses the net
        if (at >= n || b->h + b->vh * at - gravity * (at * (at + 1) / 2) >= PX(11)) return;
    }
}

// ---- points
static int deuce(const Game *g) { return g->score[0] >= POINTS - 1 && g->score[1] >= POINTS - 1; }
static int match_over(const Game *g) {
    return (g->score[0] >= POINTS || g->score[1] >= POINTS) && iabs(g->score[0] - g->score[1]) >= 2;
}

static void hold_ball(Game *g) {
    const Player *s = &g->p[g->server];
    int d = side(g->server);
    g->ball = (Ball){ d * (s->x + PX(9) * s->serve_dir), d * (s->z - PX(2)), PX(2 + g->timer / 8 % 2), 0, 0, 0, 0, 0 };
}

static void start_serve(Game *g) {
    int played = g->score[0] + g->score[1];
    g->phase = SERVE;
    g->timer = 0;
    g->server = (g->first + (deuce(g) ? played : played / 2)) % 2;
    g->hits = g->bounces = g->whiffed = g->hold = g->serve_pending = g->aiming = g->trail = 0;
    g->wait_release = 1;
    for (int p = 0; p < 2; p++) { g->p[p].charging = g->p[p].charge = 0; g->p[p].z = Z_START; }
    g->p[g->server].serve_dir = g->p[g->server].x > 0 ? -1 : 1;
    say(g, g->server, deuce(g) && g->score[0] == g->score[1] ? MSG_DEUCE : MSG_YOUR_SERVE, 70);
    say(g, !g->server, MSG_THEY_SERVE, 70);
    hold_ball(g);
}

static void start_match(Game *g) {
    g->seed ^= (uint32_t)g->tick * 2654435761u;
    if (!g->seed) g->seed = 1;
    g->score[0] = g->score[1] = 0;
    g->first = range(g, 0, 1);
    for (int p = 0; p < 2; p++) g->p[p].x = 0;
    start_serve(g);
}

static void award(Game *g, int winner, int good, int bad) {
    g->winner = winner;
    g->score[winner]++;
    g->phase = POINT;
    g->timer = g->serve_pending = g->aiming = 0;
    g->cheer = CHEER;
    for (int p = 0; p < 2; p++) g->p[p].charging = g->p[p].charge = 0;
    say(g, winner, good, POINT_PAUSE);
    say(g, !winner, bad, POINT_PAUSE);
    g->p[!winner].msg_red = 1;
    noise(g, SFX_POINT, 1 << winner);
    noise(g, SFX_MISS, 1 << !winner);
}
static void fault(Game *g, int msg) { award(g, !g->hitter, msg, msg); }
static void receiver_failed(Game *g) {
    award(g, g->hitter, g->shot == SHOT_SMASH ? MSG_SMASH_WIN : g->shot == SHOT_SERVE ? MSG_ACE : MSG_NICE, MSG_MISSED);
}

// ---- shots
static void start_trail(Game *g, int frames) {
    g->trail = frames;
    for (int i = 0; i < TRAIL; i++) g->history[i] = ball_spot(g);
}
static void big_hit(Game *g, int trail) { // PERFECT: everything stops for a moment
    start_trail(g, trail);
    g->freeze = 7;
    g->shake = 14;
    g->flash = 12;
    g->burst = 14;
    g->burst_at = ball_spot(g);
    noise(g, SFX_WHOOSH, 3);
    noise(g, SFX_PP_PERFECT, 3);
}
static void after_hit(Game *g, int p, int shot) {
    g->hitter = p;
    g->shot = shot;
    g->bounces = g->whiffed = g->trail = 0;
    g->hits++;
    g->phase = RALLY;
}
static void swing(Game *g, int p, Spot at) {
    Player *me = &g->p[p];
    me->swing = SWING;
    me->smash = me->serve_swing = 0;
    me->paddle_side = side(p) * at.x >= me->x ? 1 : -1;
    me->aim = at;
}

static void push(Game *g, int p, int n, int32_t depth) { // no button, or held too long
    int32_t tx = clamp(g->ball.x / 2, PX(-16), PX(16));
    swing(g, p, ball_spot(g));
    g->ball.spin = g->ball.dip = 0;
    plan(&g->ball, tx, -side(p) * depth, n, 16);
    g->p[p].charging = g->p[p].charge = 0;
    after_hit(g, p, SHOT_PLAIN);
    noise(g, SFX_PADDLE, 3);
}

static int32_t reach_dz(const Game *g, int p) { return side(p) * g->ball.z - g->p[p].z; }
static int charged_reach(const Game *g, int p) {
    int32_t dx = (side(p) * g->ball.x - g->p[p].x) * g->p[p].charging, dz = reach_dz(g, p); // dx > 0: the strong side
    return g->ball.h >= HIT_MIN_H && dz >= PX(-16) && dz <= REACH_BACK && dx <= REACH_X + PX(6) && dx >= -(REACH_X - PX(8));
}

static void release(Game *g, int p, int b) {
    Player *me = &g->p[p];
    if (g->hitter == p || g->bounces != 1 || !charged_reach(g, p)) { // swung at nothing
        if (g->hitter != p && reach_dz(g, p) < 0) hint(g, p, HINT_TOO_EARLY);
        swing(g, p, (Spot){ side(p) * (me->x + me->charging * PX(12)), side(p) * me->z, PX(8) });
        me->charging = me->charge = 0;
        noise(g, SFX_WHOOSH, 3);
        return;
    }
    int32_t dz = reach_dz(g, p);
    int pct = me->charge * 100 / CHARGE_FULL, sweet = dz >= PX(-6) && dz <= PX(1), perfect = pct >= 75 && sweet, high = g->ball.h >= PX(16);
    int to = -me->charging, aim = b & BTN_LEFT ? -1 : b & BTN_RIGHT ? 1 : 0; // forehand goes left, backhand right
    int width = (aim == to ? 38 : aim == -to ? 12 : 26) - range(g, 0, perfect ? 2 : 8);
    int slow = high ? 34 : 40, fast = high ? 20 : 27;
    if (width > 36) width = 36;
    me->smash = SMASH;
    me->swing = me->serve_swing = 0;
    me->paddle_side = me->charging;
    me->aim = ball_spot(g);
    g->ball.spin = g->ball.dip = 0;
    plan(&g->ball, side(p) * to * width * ONE, -side(p) * PX(24), slow - (slow - fast) * pct / 100 - (perfect ? 4 : 0) - clamp(g->hits / 2, 0, HEAT), 14);
    me->charging = me->charge = 0;
    after_hit(g, p, high ? SHOT_SMASH : SHOT_POWER);
    g->hold = SMASH_CONTACT; // the ball waits for the paddle
    g->perfect = perfect;
    say(g, p, perfect ? (high ? MSG_PERFECT_SMASH : MSG_PERFECT_SHOT) : high ? MSG_SMASH : MSG_POWER, perfect ? 50 : 36);
    if (!perfect) hint(g, p, dz < PX(-6) ? HINT_EARLY : dz > PX(1) ? HINT_LATE : HINT_POWER);
}

static void charge(Game *g, int p, int b) {
    Player *me = &g->p[p];
    me->a_hold = b & BTN_A ? me->a_hold + 1 : 0;
    me->b_hold = b & BTN_B ? me->b_hold + 1 : 0;
    if (g->phase != RALLY) { me->charging = me->charge = 0; return; }
    if (!me->charging) {
        int hold = me->a_hold >= 8 ? me->a_hold : me->b_hold;
        if (hold < 8) return;
        me->charging = me->a_hold >= 8 ? 1 : -1;
        me->charge = clamp(hold - 8, 0, CHARGE_FULL);
    } else if (b & (me->charging > 0 ? BTN_A : BTN_B)) {
        if (me->charge == CHARGE_FULL - 1) noise(g, SFX_PP_CHARGED, 1 << p);
        if (me->charge < CHARGE_FULL) me->charge++;
    } else release(g, p, b);
}

static void move(Game *g, int p, int b) {
    Player *me = &g->p[p];
    int32_t x = me->x, z = me->z, part = me->charging ? PX(0.4) : ONE;
    int serving = g->phase == SERVE && g->server == p;
    if (g->phase != DONE && !(serving && g->aiming)) {
        if (b & BTN_LEFT) me->x -= mul(PX(1.6), part);
        else if (b & BTN_RIGHT) me->x += mul(PX(1.6), part);
    }
    if (g->phase != DONE && !serving) {
        if (b & BTN_UP) me->z -= mul(PX(0.8), part);
        else if (b & BTN_DOWN) me->z += mul(PX(0.8), part);
    }
    me->x = clamp(me->x, -X_LIMIT, X_LIMIT);
    me->z = clamp(me->z, Z_MIN, Z_MAX);
    me->moving = me->x != x || me->z != z;
    me->walk = me->moving ? me->walk + 1 : 0;
}

// ---- the serve: hold, and let go when the marker is in the red box
static void serve(Game *g, int b, int quality) { // 0 weak, 1 ok, 2 strong, 3 perfect
    static const int8_t fast_frames[4] = { 46, 40, 34, 21 }, spin_frames[4] = { 58, 55, 50, 46 };
    static const int32_t spins[4] = { PX(0.008), PX(0.015), PX(0.022), PX(0.03) };
    int p = g->server, s = side(p), top = g->aiming == 1, aim = b & BTN_LEFT ? -1 : b & BTN_RIGHT ? 1 : 0;
    Player *me = &g->p[p];
    me->serve_swing = SERVE_SWING;
    me->swing = me->smash = 0;
    g->serve_tx = s * (aim ? aim * 30 : range(g, -18, 18)) * ONE;
    g->serve_tz = -s * PX(top ? 26 : 18);
    g->serve_frames = top ? fast_frames[quality] : spin_frames[quality];
    g->serve_spin = top ? 0 : s * (aim ? aim : range(g, 0, 1) ? 1 : -1) * spins[quality];
    g->serve_dip = top && quality == 3 ? PX(0.2) : 0;
    int32_t first = clamp(g->ball.x + (g->serve_tx - g->ball.x) / 4, PX(-40), PX(40));
    g->ball.spin = g->ball.dip = 0;
    plan(&g->ball, first, s * PX(20), g->serve_dip ? 11 : 12, g->serve_dip ? 1 : 16);
    g->aiming = 0;
    after_hit(g, p, SHOT_SERVE);
    g->serve_pending = 1;
    g->perfect = quality == 3;
    if (quality == 3) big_hit(g, 30);
    else noise(g, SFX_PADDLE, 3);
    if (quality != 1) say(g, p, quality == 3 ? (top ? MSG_PERFECT_SERVE : MSG_PERFECT_SPIN) : quality ? MSG_STRONG : MSG_WEAK, quality == 3 ? 40 : 30);
}

static void serve_bar(Game *g, int b, int pressed) {
    Player *me = &g->p[g->server];
    int s = side(g->server);
    if (g->wait_release) {
        if (!(b & (BTN_A | BTN_B))) g->wait_release = 0;
        return;
    }
    if (!g->aiming) {
        me->serve_dir = me->x > 0 ? -1 : 1;
        if (!(pressed & (BTN_A | BTN_B))) return;
        g->aiming = pressed & BTN_A ? 1 : 2;
        g->mark = 0;
        g->target = range(g, 26, 50);
    }
    g->mark += PX(0.8);
    if (g->mark >= SERVE_TRACK * ONE) {
        g->aiming = 0;
        g->wait_release = 1;
        noise(g, SFX_BUMP, 1 << g->server);
        say(g, g->server, MSG_TOO_SLOW, 50);
        return;
    }
    int32_t f = g->mark / g->target, h = PX(4) + mul(f, ONE - f) * 120; // falls back to the paddle at the red box
    g->ball.x = s * (me->x + PX(6) * me->serve_dir);
    g->ball.z = s * (me->z - PX(3));
    g->ball.h = h > 0 ? h : 0;
    if (b & (g->aiming == 1 ? BTN_A : BTN_B)) return;
    int miss = (iabs(g->mark - g->target * ONE) + ONE / 2) / ONE, quality = miss <= 1 ? 3 : miss <= 7 ? 2 : miss <= 12 ? 1 : 0;
    if (quality != 3) hint(g, g->server, g->mark < g->target * ONE ? HINT_EARLY : HINT_LATE);
    serve(g, b, quality);
}

// Can the receiver get to this serve?
static int serve_reachable(const Game *g) {
    Ball b = g->ball;
    for (int f = 0, landed = 0; f < 200; f++) {
        int c = step_ball(&b);
        if (c == TOUCH_NET || (c == TOUCH_FLOOR && !landed)) return 1; // a fault anyway
        if (c == TOUCH_TABLE) landed = 1;
        if (landed && (c == TOUCH_FLOOR || -side(g->hitter) * b.z >= Z_START)) return iabs(b.x) <= X_LIMIT - PX(4);
    }
    return 1;
}

static void serve_bounce(Game *g) {
    Ball from = g->ball;
    for (int i = 0; i < 7; i++) {
        g->ball = from;
        g->ball.spin = g->serve_spin;
        g->ball.dip = g->serve_dip;
        plan(&g->ball, g->serve_tx, g->serve_tz, g->serve_frames, 16);
        if (serve_reachable(g)) break;
        if (i < 2 && g->serve_spin) g->serve_spin /= 2;
        else g->serve_tx = g->serve_tx / 5 * 4;
    }
    if (g->perfect) start_trail(g, 40);
}

static void update_ball(Game *g) {
    if (g->phase == POINT && (iabs(g->ball.x) > PX(160) || iabs(g->ball.z) > PX(110))) return;
    int c = step_ball(&g->ball);
    if (g->phase == POINT) {
        if (c > TOUCH_NET && g->ball.vh > PX(0.6)) noise(g, SFX_BOUNCE, 3);
        return;
    }
    if (c) noise(g, c == TOUCH_NET ? SFX_BUMP : SFX_BOUNCE, 3);
    if (c == TOUCH_NET) fault(g, MSG_NET);
    else if (c == TOUCH_TABLE) {
        int own = (g->ball.z > 0 ? 0 : 1) == g->hitter;
        g->trail = 0;
        if (g->serve_pending) {
            g->serve_pending = 0;
            if (own) serve_bounce(g);
            else fault(g, MSG_BAD_SERVE);
        } else if (own) fault(g, MSG_NET);
        else if (++g->bounces >= 2) receiver_failed(g);
    } else if (c == TOUCH_FLOOR) {
        if (g->bounces) receiver_failed(g);
        else fault(g, MSG_OUT);
    }
}

static void check_hit(Game *g) {
    int p = !g->hitter;
    const Player *me = &g->p[p];
    if (g->phase != RALLY || g->bounces != 1) return;
    int32_t dx = iabs(side(p) * g->ball.x - me->x), dz = reach_dz(g, p), next = dz + side(p) * g->ball.vz;
    int hard = g->shot == SHOT_POWER || g->shot == SHOT_SMASH || (g->shot == SHOT_SERVE && g->perfect);
    if (me->charging) { // held too long: just a soft block (a fast ball may be gone by the next frame)
        if (charged_reach(g, p) && (dz >= PX(4) || next > REACH_BACK)) {
            push(g, p, 70, PX(18));
            say(g, p, MSG_BLOCK, 40);
        }
    } else if (g->ball.h >= HIT_MIN_H && dz >= PX(-4) && dz <= REACH_BACK && dx <= (hard ? FAST_REACH : REACH_X)) {
        if (hard) push(g, p, FLOAT_FRAMES, PX(18));
        else push(g, p, 50 - clamp(g->hits / 2, 0, 8), PX(22));
    } else if (!g->whiffed && dz > REACH_BACK && dx <= REACH_X + PX(14)) {
        g->whiffed = 1;
        swing(g, p, ball_spot(g));
        noise(g, SFX_WHOOSH, 3);
    }
}

// ---- choosing characters: both at once, A locks in, B changes your mind
static void pick(Game *g, const int pressed[2]) {
    if (g->p[0].ready && g->p[1].ready) {
        if (++g->timer >= 50) start_match(g);
        return;
    }
    g->timer = 0;
    for (int p = 0; p < 2; p++) {
        Player *me = &g->p[p];
        int b = pressed[p], c = me->cursor;
        if (me->ready) {
            if (b & BTN_B) { me->ready = 0; noise(g, SFX_BACK, 1 << p); }
            continue;
        }
        if (b & BTN_LEFT) c = c % 5 ? c - 1 : c + 4;
        else if (b & BTN_RIGHT) c = c % 5 == 4 ? c - 4 : c + 1;
        else if (b & (BTN_UP | BTN_DOWN)) c = (c + 5) % 10;
        if (c != me->cursor) { me->cursor = c; noise(g, SFX_SELECT, 1 << p); }
        if (b & BTN_A) { me->ready = 1; noise(g, SFX_CONFIRM, 3); }
    }
}

static void count_down(int32_t *v) { if (*v > 0) --*v; }

void game_step(Game *g, const int buttons[2]) {
    int pressed[2] = { buttons[0] & ~g->held[0], buttons[1] & ~g->held[1] };
    g->tick++;
    g->quit = (buttons[0] | buttons[1]) & BTN_QUIT ? g->quit + 1 : 0;
    count_down(&g->shake); count_down(&g->flash); count_down(&g->burst); count_down(&g->cheer);
    if (g->freeze > 0) { g->freeze--; return; } // held[] stays, so a press now still counts after
    g->held[0] = buttons[0]; g->held[1] = buttons[1];
    if (g->phase == PICK) { pick(g, pressed); return; }

    for (int p = 0; p < 2; p++) {
        Player *me = &g->p[p];
        count_down(&me->msg_timer); count_down(&me->hint_timer);
        count_down(&me->swing); count_down(&me->smash); count_down(&me->serve_swing);
    }
    for (int p = 0; p < 2; p++) { charge(g, p, buttons[p]); move(g, p, buttons[p]); }
    g->timer++;
    if (g->phase == SERVE) {
        hold_ball(g);
        serve_bar(g, buttons[g->server], pressed[g->server]);
    } else if (g->phase == RALLY) {
        if (g->hold > 0) {
            if (--g->hold == 0) {
                if (g->perfect) big_hit(g, 40);
                else { start_trail(g, 40); noise(g, SFX_SMASH, 3); }
            }
        } else { update_ball(g); check_hit(g); }
    } else if (g->phase == POINT) {
        update_ball(g);
        if (g->timer >= POINT_PAUSE) {
            if (match_over(g)) {
                g->phase = DONE;
                g->timer = 0;
                say(g, g->winner, MSG_YOU_WIN, 150);
                say(g, !g->winner, MSG_THEY_WIN, 150);
                g->cheer = 150;
                noise(g, SFX_RECORD, 1 << g->winner);
            } else start_serve(g);
        }
    } else if (g->timer >= 150) {
        g->phase = PICK;
        g->timer = g->p[0].ready = g->p[1].ready = 0;
    }
    count_down(&g->trail);
    memmove(g->history + 1, g->history, sizeof g->history - sizeof g->history[0]);
    g->history[0] = ball_spot(g);
}
