// Snow Volleyball: two teams (1 vs 1 up to 3 vs 3; random teams get a CPU to even them out, chosen teams may be uneven, 1 vs 5) on a snowy court seen from the side and a little above, like
// Ice Hockey's rink: you run in all directions, left, right, up and down. Rally points: first to 5, 2 ahead.
// Played like Beach Volley Folly (Mario Party 4, again in Superstars) and Mario Party 5's Beach Volleyball (0134): A hits the ball when it's at you, B then A is a spike,
// at most 3 touches a side, first to 5. What we took from them: passes are quick, round arcs that come down where a marker on the sand says, a pass goes to your
// friend by itself, the set hangs high by the net, a jump keeps your running speed (you jump into the ball), a spike is a fast straight shot that goes where the
// stick points when you press A (Superstars, 0136), and the server tosses the ball up and hits it with A (hit at the top: a fast, flat serve).
// The snowball has a shadow, and a pink ring on the snow shows where it will land: run under the ring.
// A hits it when it's at you (from your feet to a bit over your head), for SWING frames after the press (forgiving, like Mario Party). On the snow the touch waits until the ball
// is down by your head and meets it at your hands (0140: met high and far, a set looked far too early). A press that hits nothing leaves you WHIFF frames before
// the next one, so mashing works worse than a press on time. A press is judged by the frame it was made (m->lag): with a button delay it still hits what was at you then.
// The 1st touch of a team is a bump (to a friend at the back, or up in front of you alone), the 2nd a set (high, by the net, in front of the friend nearest it),
// the 3rd goes over. Running starts and stops in a few frames. B jumps with the speed you were running at; in the air the d-pad steers only a little (0136).
// The jump is a bit higher than it was and hangs a moment at the top (0140): time to aim a spike.
// In the air by the net, with the ball high, A is a spike, on any touch: down to one of 9 spots in their court, picked by the d-pad held when A was
// pressed (with a button delay: the d-pad that came with the press). None: the middle of their court. Toward their back line: deep; back toward the net: short; up and
// down: the far and the near side; diagonals combine. A small pink marker shows that spot live while you're in the air by the net, for everyone to see.
// A spike's speed comes from when A was pressed (0141, judged by the frame it was made, m->lag): right at the top of the jump (it hardly moves up or down) a "Smash!",
// as fast as spikes were before; earlier (still going up) or later (coming down), or A pressed on the snow before the jump, a slower "Spike!", up to 1.6 times the flight.
// Out: the ball lands outside the lines (spikes, serves and overs aim inside, but a ball off the net or a bump can land out). The team that touched it last gives the point away.
// Nobody touches twice in a row (a team of one may): the friend a pass goes to has a blinking ring; who just touched it has a grey ring and can't hit it ("Not twice!").
// Results: the team's points, and each person's own: a point goes to who on the scoring team touched it last.
// Ice Hockey's team bar on top: each team's points and the clock.
// Serve: A tosses the ball up, A again hits it while it's high (at the very top: a fast, flat serve; lower: a high, slow lob). The d-pad moves the pink ring in their
// court, where it goes. Not hit: it falls back into your hands, toss again. Nothing serves by itself. A plain serve is easy to take (EASY more reach), so serves
// don't decide the points: with 10 people a point should be a rally.
// A net ball falls back. Who scored serves (the next one of the team when the serve changes).
// The clock (2:00) stops while a point is cheered. When it runs out the rally still going is played out; a tie then: 30 seconds where the next point wins, then a tie.
// Long rallies end by themselves: after 6 times over, the lobs get flatter and faster, into the gap.
// The ball glows yellow at the top of the serve's toss. CPUs (0136): a normal ball (a bump, set, plain over or plain serve, until a long rally speeds up) they reach and pass 97 times in 100.
// Against a spike or a power serve they're weak: they run late and often stand a step off, more so on a bigger team, which passes well to itself. A good set
// (by the net, and a jump meets it high) they spike about 1 in 4 times (0140), easy to read: to the middle of your court or right at one of you; else a plain over.
// They time their spikes only so-so (0141): most press A a bit before or after the top of the jump (a slower spike, 1.1 to 1.4 times), 1 in 5 wait for the top (a Smash!), by luck.
// They let balls that will land out go. A CPU not playing the ball slides a step toward where it comes down (a third of the way, at most 14 pixels, so never
// onto a friend), and back to its spot when it goes over: it looks ready, but it doesn't reach more (0141).
// Scale (0136): the court is 200 x 88 pixels, the people 1.25 times the mini size (20 pixels), the ball 5 pixels in radius. Heights (the net, the arms, the jump)
// stay as they were, so the ball flies the same, just over a roomier court.
#include "../park.h"

enum { W = 200, D = 88, NET = 100, NETH = 30, TOP = 76, LEFT = 20, BR = 5 }; // the court in pixels: W wide, D deep (far line at the top), the net's height
enum { G = 12, PG = 36, JUMP = 600, RUN = 450, RUND = 330, REACH = 22, ARMS = 36, SWING = 16, WHIFF = 8, COOL = 20, LOCK = 8 }; // fixed point per frame; REACH, ARMS: pixels
enum { ACC = RUN / 3, ACCD = RUND / 3, STEER = 8, STEERD = 6 };   // running speeds up and slows down in 3 frames; in the air the d-pad steers this little a frame
enum { HANG = 130, HANGG = PG / 3, TOPJ = 15, HEAD = 22, HANDS = 7 };         // near the top of a jump (slower than HANG) it falls 3 times slower: time to aim (0140); TOPJ: high in a jump. A touch on the ground waits
                                                                  // for the ball to come down to HEAD pixels over the feet, and meets it at most HANDS pixels to the side
enum { AIMX = 3, AIMD = 2 };                                       // how fast the d-pad moves the serve's aim ring, pixels a frame
enum { TZ = 26, TG = 12, TV = 470, HITZ = 48, TOPZ = 57 };         // the serve's toss: from TZ pixels up, hit from HITZ, the top (a fast serve) from TOPZ
enum { SERVET = 72, SERVEZ = 80, EASY = 9 }; // frames a fast serve flies, how high a plain one goes (pixels), how much more reach a plain serve gives (pixels)
enum { SLOW = 18, MISS = 32, SLOWER = 4, MISSER = 6, CPUSPIKE = 25 }; // the CPU against a spike or power serve: frames before it runs, how far off it can stand (pixels), and how much more of each for every friend; how often (of 100) it tries a spike
enum { WIN = 5, AHEAD = 2, TIME = 120 * 60, EXTRA = 30 * 60, CHEER = 110, LATE = 6 };
enum { SERVE, RALLY, POINT };
enum { W_NONE, W_BUMP, W_SET, W_OVER, W_SPIKE, W_SERVE, W_NET, W_TWICE, W_OUT, W_ACE, W_SMASH };
enum { PERFECT = 36, BADLY = 336, SLOWS = 154, CPUTIMED = 20, SHIFT = 14, SHIFTD = 8 }; // a spike pressed with the jump's |vz| at most PERFECT: as fast as before; from BADLY on (or on the snow):
                                    // 256 + SLOWS = 1.6 times the frames. CPUTIMED: how often (of 100) a CPU waits for the top. SHIFT, SHIFTD: how far (pixels) a CPU off the ball slides
typedef struct {
    int32_t x, d, z, vx, vd, vz; // the feet: x across, d from the far line toward you, z up
    uint8_t swing, cool, flip, moving, aim; // aim: the d-pad held when A was pressed (where a spike goes)
    int32_t tvz;                 // how fast the jump went up or down when A was pressed (|vz|), 999: on the snow then. How fast a spike goes
} Player;
typedef struct { int32_t x, d, z, vx, vd, vz; } Ball;
typedef struct {
    int32_t phase, t, time, extra;      // time: frames left. The clock stops while a point is cheered
    int32_t pts[2], serving, server, turn[2], rallies, hits, overs, toss, lock, since; // toss: frames since the server tossed it (0: in the hands); since: the tick of the last touch
    Ball b;
    int32_t on, touches, fast, served;   // the team that touches it now, how often it did, 1 while a fast serve flies, 2 a spike; served: a plain serve nobody touched yet
    int32_t winner, lx, ld;              // the last point and where it landed
    int32_t word, wx, wy, wt, wp;        // "Bump!" over someone's head; wp: who said it (-1: the net or the ball)
    int32_t last, to, credit[2];         // who touched it last (-1: nobody yet), the friend it's passed to, and each team's last toucher (for the results)
    int32_t ax[MAXP], ad[MAXP];          // the server's aim ring, on the other side
    int32_t seen[MAXP];                  // the last tick the ball was at p, ready to hit (for a press made before the button delay)
    uint8_t side[MAXP];                  // 0 left (red), 1 right (blue)
    Player s[MAXP];
    int32_t rally, longest;              // touches in this rally (the serve too), and the most in one, for the results page (0140): only counted
} Volley;

static int dir(int t) { return t ? -1 : 1; } // toward the net
static int members(const Volley *g, const Match *m, int t) { int n = 0; for (int p = 0; p < MAXP; p++) n += m->here[p] && g->side[p] == t; return n; }
static int rank(const Volley *g, const Match *m, int p) { int r = 0; for (int q = 0; q < p; q++) r += m->here[q] && g->side[q] == g->side[p]; return r; }
static int nth(const Volley *g, const Match *m, int t, int k) { // the k-th person of a team, round and round
    int n = members(g, m, t);
    if (!n) return -1;
    k %= n;
    for (int p = 0; p < MAXP; p++) if (m->here[p] && g->side[p] == t && !k--) return p;
    return -1;
}
static int at(int t, int far) { return (NET - dir(t) * far) * ONE; } // far pixels from the net, on side t
static int ours(int t, int x) { return (x < NET * ONE) == !t; }        // is x on side t?
static int64_t dist2(int dx, int dd) { dd = dd * 4 / 3; return (int64_t)dx * dx + (int64_t)dd * dd; } // depth looks shorter than it is
static int outside(const Ball *b, int by) { return b->x < -by * ONE || b->x > (W + by) * ONE || b->d < -by * ONE || b->d > (D + by) * ONE; } // past the lines
// where p waits: spots by how many are on the team. skip: the server stands at the back instead
static void spot(const Volley *g, const Match *m, int p, int skip, int *x, int *d) {
    static const uint8_t spots[6][5][2] = { { { 0 } }, { { 59, 44 } }, { { 34, 24 }, { 75, 64 } }, { { 32, 15 }, { 32, 73 }, { 80, 44 } },
                                            { { 27, 20 }, { 27, 68 }, { 77, 20 }, { 77, 68 } }, { { 25, 13 }, { 25, 75 }, { 52, 44 }, { 82, 15 }, { 82, 73 } } };
    int t = g->side[p], n = clampi(members(g, m, t) - (skip >= 0), 1, 5), r = clampi(rank(g, m, p) - (skip >= 0 && skip < p), 0, n - 1);
    *x = at(t, spots[n][r][0]); *d = spots[n][r][1] * ONE;
}

// ---- the snowball: one frame of flight. Returns 1 at the net, 3 on the snow
static int fly(Ball *b) {
    int was = b->x, r = 0;
    b->vz -= G; b->x += b->vx; b->d += b->vd; b->z += b->vz;
    if (b->x < -16 * ONE) { b->x = -16 * ONE; b->vx = abs(b->vx) / 3; } // the snow walls around the court
    if (b->x > (W + 16) * ONE) { b->x = (W + 16) * ONE; b->vx = -abs(b->vx) / 3; }
    if (b->d < -12 * ONE) { b->d = -12 * ONE; b->vd = abs(b->vd) / 3; }
    if (b->d > (D + 12) * ONE) { b->d = (D + 12) * ONE; b->vd = -abs(b->vd) / 3; }
    if ((was < NET * ONE) != (b->x < NET * ONE) && b->z < NETH * ONE) { // into the net: it falls back
        int s = was < NET * ONE ? -1 : 1;
        b->x = NET * ONE + s * (BR + 1) * ONE; b->vx = s * (abs(b->vx) / 3 + 30); b->vd /= 2;
        if (b->vz > 0) b->vz = 0;
        r = 1;
    }
    if (b->z <= 0) { b->z = 0; r = 3; }
    return r;
}
static int crosses(const Ball *from) { // does it get over the net?
    Ball b = *from;
    int side = b.x < NET * ONE;
    for (int i = 0; i < 400; i++) {
        int r = fly(&b);
        if (r) return 0;
        if (side ? b.x > (NET + BR) * ONE : b.x < (NET - BR) * ONE) return 1;
    }
    return 0;
}
static Ball land(const Ball *from, int *when) { // where it comes down on the snow
    Ball b = *from;
    int i = 0;
    while (i < 400 && fly(&b) != 3) i++;
    if (when) *when = i + 1;
    return b;
}
static void toss(Ball *b, int tx, int td, int apex) { // up through height apex (pixels), down on the snow at tx, td
    int h = apex * ONE - b->z;
    if (h < 8 * ONE) h = 8 * ONE;
    int vz = isqrt((int64_t)2 * G * h), T = vz / G + isqrt((int64_t)2 * (b->z + h) / G);
    b->vz = vz;
    b->vx = (tx - b->x) / (T > 1 ? T : 1);
    b->vd = (td - b->d) / (T > 1 ? T : 1);
}
static void straight(Ball *b, int tx, int td, int T) { // in T frames, down on the snow at tx, td
    b->vx = (tx - b->x) / T; b->vd = (td - b->d) / T;
    b->vz = (G * T * T / 2 - b->z) / T;
}
// Over the net to tx, td: T frames if it clears the net that way, else a little slower and higher, so it still lands right there
static void fire(Ball *b, int tx, int td, int T) { for (int k = 0; k < 60; k++, T += 2) { straight(b, tx, td, T); if (crosses(b)) return; } }
static void lob(Ball *b, int tx, int td, int apex) { for (int k = 0; k < 20; k++, apex += 4) { toss(b, tx, td, apex); if (crosses(b)) return; } }
static int toss_z(int k) { return TZ * ONE + TV * k - TG * k * (k + 1) / 2; } // the serve's toss: the ball's height k frames after it left the hands
// Somewhere on side t; gap: where nobody of them stands
static void target(Volley *g, Match *m, int t, int gap, int *x, int *d) {
    *x = at(t, 25 + rnd(m, NET - 38)); *d = (9 + rnd(m, D - 18)) * ONE;
    if (!gap) return;
    int far = -1;
    for (int i = 0; i < 5; i++) for (int k = 0; k < 4; k++) {
        int sx = at(t, 25 + i * (NET - 38) / 4), sd = (9 + k * (D - 18) / 3) * ONE, near = 1 << 30;
        for (int q = 0; q < MAXP; q++) if (m->here[q] && g->side[q] == t) { int e = (int)(dist2(g->s[q].x - sx, g->s[q].d - sd) / ONE / ONE); if (e < near) near = e; }
        if (near > far) { far = near; *x = sx; *d = sd; }
    }
}
// The server's aim ring: the d-pad moves it at half speed (so the others can follow it), inside their court
static void steer_aim(Volley *g, const Match *m, int p) {
    int btn = m->held[p], a = at(!g->side[p], 27), b = at(!g->side[p], NET - 9);
    g->ax[p] = clampi(g->ax[p] + (!!(btn & BTN_RIGHT) - !!(btn & BTN_LEFT)) * AIMX * ONE / 2, a < b ? a : b, a < b ? b : a);
    g->ad[p] = clampi(g->ad[p] + (!!(btn & BTN_DOWN) - !!(btn & BTN_UP)) * AIMD * ONE / 2, 9 * ONE, (D - 9) * ONE);
}
// Where p's spike goes on their side: one of 9 spots, by the d-pad pad. Toward their back line deep, back toward the net short, up and down the far and near side
static void spike_spot(const Volley *g, int p, int pad, int *x, int *d) {
    int t = g->side[p], back = t ? BTN_LEFT : BTN_RIGHT, front = t ? BTN_RIGHT : BTN_LEFT;
    *x = at(!t, pad & back ? 86 : pad & front ? 28 : 60);
    *d = (pad & BTN_UP ? 14 : pad & BTN_DOWN ? D - 14 : D / 2) * ONE;
}
static void say(Volley *g, const Match *m, int word, int p) { g->word = word; g->wx = g->s[p].x; g->wy = g->s[p].d; g->wt = m->tick; g->wp = p; }

static void place(Volley *g, Match *m) { // ready to serve
    int t = g->serving;
    if (!members(g, m, t)) t = g->serving = !t;
    g->server = nth(g, m, t, g->turn[t]);
    for (int p = 0; p < MAXP; p++) {
        Player *s = &g->s[p];
        *s = (Player){ .flip = g->side[p] };
        g->seen[p] = -1000;
        if (!m->here[p]) continue;
        if (p == g->server) { s->x = at(t, NET + 2); s->d = (D / 2 + (g->rallies * 17 % 3 - 1) * 18) * ONE; }
        else spot(g, m, p, g->side[p] == t ? g->server : -1, &s->x, &s->d);
    }
    g->phase = SERVE; g->t = 0; g->on = t; g->touches = 0; g->toss = 0; g->lock = 0; g->fast = 0; g->served = 0;
    g->last = g->to = g->credit[0] = g->credit[1] = -1;
}
static void start(void *state, Match *m) {
    Volley *g = state;
    int k = 0;
    for (int p = 0; p < MAXP; p++) g->side[p] = m->teams ? m->team[p] : m->here[p] ? k++ & 1 : 0;
    g->wt = -999; g->time = TIME;
    g->serving = rnd(m, 2);
    place(g, m);
}

// Could p hit the ball b, where p stands now (or at s)?
static int near_at(const Volley *g, const Match *m, int p, const Player *s, const Ball *b) {
    if (g->phase != RALLY || !m->here[p] || !ours(g->side[p], b->x)) return 0;
    int more = g->served ? EASY : 0; // a plain serve is easy to take: it mustn't win the point by itself
    return dist2((b->x - s->x) / ONE, (b->d - s->d) / ONE) <= (REACH + more) * (REACH + more) && b->z <= s->z + (ARMS + more) * ONE && b->z + 4 * ONE >= s->z;
}
static int near(const Volley *g, const Match *m, int p, const Ball *b) { return near_at(g, m, p, &g->s[p], b); }
// p touched it last and has friends: p can't touch it again until someone else does
static int twice(const Volley *g, const Match *m, int p) { return g->phase == RALLY && g->last == p && g->on == g->side[p] && members(g, m, g->side[p]) > 1; }
static int reach(const Volley *g, const Match *m, int p) { return !g->lock && !g->s[p].cool && !twice(g, m, p) && near(g, m, p, &g->b); } // can p hit it now?
static int spikes(const Volley *g, int p) { // in the air by the net, the ball high: a spike
    const Player *s = &g->s[p];
    return s->z > 5 * ONE && abs(s->x - NET * ONE) < 50 * ONE && g->b.z >= (NETH - 4) * ONE;
}
// p can hit it now and it's time: a spike at once, anything else when the ball is down by the head (0140: a set met far over the head looked far too early),
// or now if it would get away by the next frame (out of reach, into the net, on the snow)
static int ready(const Volley *g, const Match *m, int p) {
    if (!reach(g, m, p)) return 0;
    if (spikes(g, p) || g->b.z <= g->s[p].z + HEAD * ONE) return 1;
    Ball b = g->b;
    return fly(&b) || !near(g, m, p, &b);
}
static int aiming(const Volley *g, const Match *m, int p) { // in the air by the net, the ball on our side: p's spike marker shows
    const Player *s = &g->s[p];
    return g->phase == RALLY && m->here[p] && s->z > 0 && abs(s->x - NET * ONE) < 50 * ONE && ours(g->side[p], g->b.x) && !twice(g, m, p);
}
static int friend_of(const Volley *g, const Match *m, int p, int nearnet) { // a friend of p: the one nearest the net, or the one farthest back
    int best = -1, bd = 0;
    for (int q = 0; q < MAXP; q++) {
        if (q == p || !m->here[q] || g->side[q] != g->side[p]) continue;
        int e = abs(g->s[q].x - NET * ONE);
        if (best < 0 || (nearnet ? e < bd : e > bd)) { best = q; bd = e; }
    }
    return best;
}
static void hit(Volley *g, Match *m, int p) {
    Player *s = &g->s[p];
    Ball *b = &g->b;
    int t = g->side[p], x, d;
    if (g->on != t) { g->on = t; g->touches = 0; }
    g->touches++; g->hits++; g->rally++;
    g->last = p; g->credit[t] = p; g->to = -1; g->fast = 0; g->served = 0;
    s->cool = COOL; s->swing = 0; g->lock = LOCK; g->since = m->tick;
    for (int q = 0; q < MAXP; q++) g->seen[q] = -1000;
    if (b->z < 4 * ONE) b->z = 4 * ONE;
    if (!spikes(g, p)) { // a touch on the ground: the ball meets the hands, by the body
        int dx = b->x - s->x, dd = b->d - s->d, e = (int)isqrt(dist2(dx, dd));
        if (e > HANDS * ONE) { b->x = s->x + (int)((int64_t)dx * HANDS * ONE / e); b->d = s->d + (int)((int64_t)dd * HANDS * ONE / e); }
    }
    int late = g->overs - LATE + (g->time ? 0 : 6); // after the clock ran out, the rally ends soon
    if (spikes(g, p)) { // fast and down, to the spot the d-pad picked when A was pressed (give or take a few pixels)
        spike_spot(g, p, s->aim, &x, &d);
        x += (rnd(m, 9) - 4) * ONE; d += (rnd(m, 7) - 3) * ONE;
        int T = clampi((int)(isqrt(dist2(x - b->x, d - b->d)) * 2 / (9 * ONE)), 12, 20), slow = SLOWS * (clampi(s->tvz, PERFECT, BADLY) - PERFECT) / (BADLY - PERFECT); // 0141: by the timing
        fire(b, x, d, T * (256 + slow) / 256 - clampi(late, 0, 6) / 2);
        say(g, m, s->tvz <= PERFECT ? W_SMASH : W_SPIKE, p); sfx(m, SFX_SMASH, EVERYONE);
        g->touches = 3; g->overs++; g->fast = 2;
    } else if (g->touches >= 3) { // over: a lob somewhere on their side
        target(g, m, !t, late > 0, &x, &d);
        if (late > 0) fire(b, x, d, clampi(60 - late * 6, 20, 60)); // a long rally: flatter and faster, into the gap, so it ends
        else lob(b, x, d, 50 + rnd(m, 10));
        g->overs++;
        say(g, m, W_OVER, p); sfx(m, SFX_BUMP, EVERYONE);
    } else if (g->touches == 1) { // a bump: to a friend at the back, or alone up in front of you
        int q = friend_of(g, m, p, 0);
        g->to = q;
        if (q >= 0) { x = g->s[q].x; d = g->s[q].d; } else { x = s->x + dir(t) * 30 * ONE; d = s->d + (D / 2 * ONE - s->d) / 3; }
        x = ours(t, x) && abs(x - NET * ONE) > 27 * ONE ? x : at(t, 27);
        toss(b, clampi(x, 4 * ONE, (W - 4) * ONE), clampi(d, 6 * ONE, (D - 6) * ONE), 44 + rnd(m, 6));
        say(g, m, W_BUMP, p); sfx(m, SFX_BUMP, EVERYONE);
    } else { // a set: high, by the net, in front of the friend nearest it. It hangs there for a spike
        int q = friend_of(g, m, p, 1);
        g->to = q;
        d = q >= 0 ? g->s[q].d : s->d;
        toss(b, at(t, 20), clampi(d, 11 * ONE, (D - 11) * ONE), 58 + rnd(m, 5));
        say(g, m, W_SET, p); sfx(m, SFX_BUMP, EVERYONE);
    }
}

// The jump's |vz| lag frames ago, when A was pressed (going back along the jump: move() the other way round). 999: on the snow then
static int press_vz(const Player *s, int lag) {
    int z = s->z, vz = s->vz;
    for (int k = 0; k < lag && z > 0; k++) { z -= vz; vz += abs(vz + HANGG) < HANG ? HANGG : PG; }
    return z > 0 ? abs(vz) : 999;
}
static void move(Volley *g, Match *m, int p) {
    Player *s = &g->s[p];
    int t = g->side[p], btn = m->held[p], serving = g->phase == SERVE && p == g->server;
    if (s->cool) s->cool--;
    if (s->swing && !--s->swing) s->cool = WHIFF; // A hit nothing: a moment before the next swing
    s->moving = 0;
    if (g->phase != POINT) {
        int dx = !!(btn & BTN_RIGHT) - !!(btn & BTN_LEFT), dd = !!(btn & BTN_DOWN) - !!(btn & BTN_UP), run = dx && dd ? 181 : 256;
        if (serving) dx = 0;
        if (s->z || s->vz) { // in the air: the speed of the run goes on, the d-pad steers only a little
            s->vx = clampi(s->vx + dx * STEER, -RUN, RUN); s->vd = clampi(s->vd + dd * STEERD, -RUND, RUND);
        } else if (serving && g->toss) s->vx = s->vd = 0;
        else { // running: up to speed, and to a stop, in a few frames
            s->vx += clampi(dx * RUN * run / 256 - s->vx, -ACC, ACC); s->vd += clampi(dd * RUND * run / 256 - s->vd, -ACCD, ACCD);
            s->moving = dx || dd;
            if (dx) s->flip = dx < 0;
        }
        if (!serving && m->pressed[p] & BTN_B && !s->z && !s->vz) { s->vz = JUMP; sfx(m, SFX_JUMP, p); } // a jump, with the speed you were running at
        if (!serving && m->pressed[p] & BTN_A && !s->swing && !s->cool) { // the press was made lag frames ago, with the d-pad that came with it: where a spike goes
            s->swing = SWING - m->lag[p];
            s->aim = btn & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN);
            s->tvz = press_vz(s, m->lag[p]);
        }
    } else s->vx = s->vd = 0;
    s->x += s->vx; s->d += s->vd;
    int lo = t ? (NET + 8) * ONE : 4 * ONE, hi = t ? (W - 4) * ONE : (NET - 8) * ONE; // 4 in from the side lines: the far and near corners stay on the screen
    if (s->x < lo || s->x > hi) { s->x = clampi(s->x, lo, hi); s->vx = 0; } // your own side only
    if (s->d < -6 * ONE || s->d > (D + 6) * ONE) { s->d = clampi(s->d, -6 * ONE, (D + 6) * ONE); s->vd = 0; }
    if (s->z || s->vz) {
        s->vz -= abs(s->vz) < HANG ? HANGG : PG; s->z += s->vz; // slow near the top: it hangs there a moment
        if (s->z <= 0) { s->z = 0; s->vz = 0; }
    }
    if (!s->moving && g->phase == RALLY) s->flip = g->b.x < s->x; // watch the snowball
}

static void point(Volley *g, Match *m, int team) {
    g->pts[team]++;
    if (g->rally > g->longest) g->longest = g->rally;
    int c = g->credit[team];
    if (c >= 0 && m->here[c] && g->side[c] == team) m->own[c]++; // who of them touched it last
    g->winner = team; g->lx = g->b.x; g->ld = g->b.d;
    g->phase = POINT; g->t = 0; g->rallies++; g->fast = 0; g->served = 0;
    if (g->serving != team) g->turn[team]++; // the serve comes back: the next one of the team serves
    g->serving = team;
    sfx(m, SFX_SPLASH, EVERYONE);
    for (int p = 0; p < MAXP; p++) if (m->here[p]) sfx(m, g->side[p] == team ? SFX_CHEER : SFX_AWW, p);
}
static int won(const Volley *g) { int a = g->pts[0], b = g->pts[1]; return (a >= WIN || b >= WIN) && abs(a - b) >= AHEAD; }

static void serve(Volley *g, Match *m, int sv, int top) { // the server hits the tossed ball to its aim ring: at the top fast and flat, lower a round lob like a pass over
    Ball *b = &g->b;
    int x = g->ax[sv], d = g->ad[sv];
    if (top) fire(b, x, d, SERVET); else lob(b, x, d, SERVEZ);
    g->phase = RALLY; g->t = 0; g->on = g->serving; g->touches = 3; g->overs = 0; g->toss = 0; g->fast = top; g->served = !top;
    g->s[sv].cool = COOL; g->since = m->tick;
    g->last = g->credit[g->serving] = sv; g->to = -1; g->rally = 1;
    say(g, m, top ? W_ACE : W_SERVE, sv); sfx(m, top ? SFX_SMASH : SFX_WHOOSH, EVERYONE);
}

static void step(void *state, Match *m) {
    Volley *g = state;
    for (int p = 0; p < MAXP; p++) m->score[p] = g->pts[g->side[p]];
    if (!members(g, m, 0) || !members(g, m, 1)) { // a whole team left: the team that stays wins
        int rest = members(g, m, 1) > 0, top = g->pts[0] > g->pts[1] ? g->pts[0] : g->pts[1];
        if (g->pts[rest] <= g->pts[!rest]) g->pts[rest] = top + 1;
        for (int p = 0; p < MAXP; p++) m->score[p] = g->pts[g->side[p]];
        m->over = 1;
        return;
    }
    g->t++;
    if (g->lock) g->lock--;
    if (g->phase != POINT && g->time > 0) {
        g->time--;
        if (g->time && g->time <= 5 * 60 && g->time % 60 == 0) sfx(m, SFX_COUNTDOWN, EVERYONE);
        if (!g->time) sfx(m, SFX_WHISTLE, EVERYONE);
    }
    for (int p = 0; p < MAXP; p++) if (m->here[p]) move(g, m, p);

    if (g->phase == SERVE) {
        if (!g->time) { // time is up between points
            if (g->extra || g->pts[0] != g->pts[1]) { m->over = 1; return; }
            g->extra = 1; g->time = EXTRA; g->t = 0;
        }
        if (g->server < 0 || !m->here[g->server] || g->side[g->server] != g->serving) { place(g, m); return; } // the server left
        Player *s = &g->s[g->server];
        Ball *b = &g->b;
        int sv = g->server;
        *b = (Ball){ s->x + dir(g->serving) * 6 * ONE, s->d, g->toss ? toss_z(g->toss) : TZ * ONE + abs(isin(g->t * 4)) * 4, 0, 0, 0 };
        if (!g->toss) {
            if (g->t > 30 && m->pressed[sv] & BTN_A) { // A: up it goes, and the aim ring shows in the middle of their court
                g->toss = 1; g->ax[sv] = at(!g->serving, 52); g->ad[sv] = D / 2 * ONE;
                sfx(m, SFX_JUMP, sv);
            }
        } else {
            g->toss++;
            steer_aim(g, m, sv);
            b->z = toss_z(g->toss);
            int k = g->toss - m->lag[sv], z = toss_z(k > 1 ? k : 1); // where it was when A was pressed
            if (m->pressed[sv] & BTN_A && z >= HITZ * ONE) serve(g, m, sv, z >= TOPZ * ONE);
            else if (b->z < TZ * ONE) g->toss = 0; // not hit: back in the hands
        }
    } else if (g->phase == RALLY) {
        int r = fly(&g->b);
        if (r == 1) { sfx(m, SFX_BOUNCE, EVERYONE); g->word = W_NET; g->wx = NET * ONE; g->wy = g->b.d; g->wt = m->tick; g->wp = -1; }
        if (r == 3) {
            if (outside(&g->b, 1)) { g->word = W_OUT; g->wx = g->b.x; g->wy = g->b.d; g->wt = m->tick; g->wp = -1; point(g, m, !g->on); } // out: who touched it last gives the point away
            else point(g, m, ours(0, g->b.x));
        } else {
            int done = 0;
            for (int p = 0; p < MAXP && !done; p++) {
                Player *s = &g->s[p];
                if (!m->here[p]) continue;
                int now = s->swing && (ready(g, m, p) || (s->swing == 1 && reach(g, m, p))); // A a moment ago, and the ball is at you (by the head, or the press runs out)
                int then = m->pressed[p] & BTN_A && m->lag[p] && g->seen[p] >= m->tick - m->lag[p] && !g->lock && s->swing && !twice(g, m, p); // it was at you when A was pressed
                if (now || then) { hit(g, m, p); done = 1; }
            }
            for (int p = 0; p < MAXP && !done; p++) if (m->pressed[p] & BTN_A && twice(g, m, p) && near(g, m, p, &g->b)) { say(g, m, W_TWICE, p); g->s[p].swing = 0; } // a friend must take it
            for (int p = 0; p < MAXP; p++) if (m->here[p] && ready(g, m, p)) g->seen[p] = m->tick;
        }
    } else { // POINT: everyone cheers or sighs for a moment
        if (g->t < CHEER) return;
        if (won(g) || g->extra || (!g->time && g->pts[0] != g->pts[1])) { m->over = 1; return; } // in the extra time the next point wins
        place(g, m);
    }
    for (int p = 0; p < MAXP; p++) m->score[p] = g->pts[g->side[p]];
}

// ---- the picture
static const Match both = { .teams = 1, .team = { 0, 1 } }; // the colors of the teams themselves
#define OUTLINE RGB(40, 40, 72)
#define PINK RGB(248, 112, 184)
static const uint16_t party[5] = { RGB(248, 224, 48), RGB(232, 48, 48), RGB(64, 120, 240), RGB(48, 168, 72), RGB(248, 128, 192) };
// The court is seen from the side and a little above: the far rows are a bit to the right
static int sx(int x, int d) { return LEFT + x / ONE + (D / 2 - d / ONE) / 4; }
static int sy(int d, int z) { return TOP + d / ONE - z / ONE; }
static void draw_tree(int x, int y) {
    static const char *const tree[] = {
        "....Y....", "...gGg...", "..gGRGg..", "..gGGGg..", ".gGYGGBg.", ".gGGGGGg.", "gGBGGGRGg", "gGGGGGGGg", ".gRGGYGg.", "gGGGGGGGg", "gGGGBGGGg", "ggggggggg", "....n....", "....n....",
    };
    art(tree, 14, x, y, 0);
}
static void draw_ball(int x, int y) {
    disc(x, y, BR + 1, BR + 1, OUTLINE);
    disc(x, y, BR, BR, RGB(176, 204, 240));
    disc(x - 1, y - 1, BR - 1, BR - 1, RGB(248, 248, 252));
    rect(x - 3, y - 3, 2, 2, RGB(255, 255, 255));
    rect(x + 1, y + 2, 2, 1, RGB(200, 216, 240));
}
static void court_line(int x0, int d0, int x1, int d1, int c) { line(sx(x0 * ONE, d0 * ONE), sy(d0 * ONE, 0), sx(x1 * ONE, d1 * ONE), sy(d1 * ONE, 0), c); }
static void draw_court(const Match *m) {
    for (int y = 15; y < 58; y += 5) { int k = (y - 15) * 32 / 43; rect(0, y, GW, 5, RGB(80 + k * 3, 132 + k * 2, 208 + k)); }
    for (int i = 0; i < 14; i++) { // snow falling in the sky
        int fx = (i * 53 + m->tick / (2 + i % 3) + isin(m->tick + i * 30) / 64) % GW, fy = 16 + (i * 37 + m->tick / (1 + i % 3)) % 42;
        rect(fx, fy, 1 + i % 2, 1 + i % 2, RGB(248, 248, 255));
    }
    disc(50, 66, 90, 16, RGB(208, 224, 246)); disc(196, 68, 96, 18, RGB(196, 214, 240));
    draw_tree(20, 50); draw_tree(66, 54); draw_tree(176, 52); draw_tree(224, 48);
    rect(0, 62, GW, GH - 62, RGB(236, 242, 250));
    for (int i = 0; i < 30; i++) rect((i * 67) % GW, 64 + (i * 41) % (GH - 66), 3, 1, RGB(208, 222, 244)); // marks in the snow
    for (int d = -4; d <= D + 4; d++) { // the court: packed snow, a little bluer, with a soft edge
        int c = d < 0 || d > D ? RGB(214, 228, 246) : RGB(198, 220, 246);
        rect(sx(-4 * ONE, d * ONE), TOP + d, W + 8, 1, c);
    }
    for (int i = 0; i < 2; i++) { int c = i ? RGB(255, 255, 255) : RGB(150, 176, 220), o = i ? 0 : 1; // the lines, with a shadow
        court_line(0, o, W, o, c); court_line(0, D + o, W, D + o, c); court_line(0, o, 0, D + o, c); court_line(W, o, W, D + o, c);
        court_line(NET - 34, o, NET - 34, D + o, c); court_line(NET + 34, o, NET + 34, D + o, c);
    }
}
static void draw_net(const Match *m, int front) { // front 0: the far post and the mesh; 1: the near post and the tape
    int mesh = RGB(112, 136, 188), d0 = -7, d1 = D + 7;
    if (!front) {
        for (int d = d0; d <= d1; d++) { // the mesh: a see-through band with holes
            int x = sx(NET * ONE, d * ONE), y = sy(d * ONE, NETH * ONE);
            shade(x, y, 1, NETH - 10, RGB(64, 84, 140), 9);
            if (d % 3 == 0) for (int k = 3; k < NETH - 10; k += 4) rect(x, y + k, 1, 1, RGB(236, 242, 252));
        }
        line(sx(NET * ONE, d0 * ONE), sy(d0 * ONE, 10 * ONE), sx(NET * ONE, d1 * ONE), sy(d1 * ONE, 10 * ONE), mesh);
        court_line(NET, 0, NET, D, RGB(150, 176, 220));
    }
    int pd = front ? d1 : d0, px = sx(NET * ONE, pd * ONE), py = sy(pd * ONE, 0); // a candy cane post
    rect(px - 2, py - NETH - 4, 5, NETH + 5, OUTLINE);
    for (int y = py - NETH - 3; y < py; y += 4) rect(px - 1, y, 3, 4 < py - y ? 4 : py - y, (y - py) / 4 & 1 ? RGB(248, 248, 248) : RGB(216, 40, 48));
    disc(px, py - NETH - 5, 2, 2, RGB(248, 208, 48));
    if (front) { // the tape, with a string of lights
        for (int k = 0; k < 2; k++) line(sx(NET * ONE, d0 * ONE), sy(d0 * ONE, (NETH - k) * ONE), sx(NET * ONE, d1 * ONE), sy(d1 * ONE, (NETH - k) * ONE), k ? RGB(248, 248, 252) : OUTLINE);
        line(sx(NET * ONE, d0 * ONE), sy(d0 * ONE, (NETH - 9) * ONE), sx(NET * ONE, d1 * ONE), sy(d1 * ONE, (NETH - 9) * ONE), OUTLINE);
        for (int i = 0; i < 9; i++) { int d = d0 + 4 + i * (d1 - d0 - 8) / 8, on = (m->tick / 20 + i) % 5; rect(sx(NET * ONE, d * ONE) - 1, sy(d * ONE, (NETH + 1) * ONE), 2, 2, party[on]); }
    }
}
static int pose(const Volley *g, const Match *m, int p) {
    const Player *s = &g->s[p];
    if (g->phase == POINT && g->t > 8) return g->side[p] == g->winner ? MINI_CHEER : MINI_DOWN;
    if (g->phase == SERVE && p == g->server) return g->toss && g->b.z >= HITZ * ONE ? MINI_WINDUP + 2 : g->toss ? MINI_THROW + 2 : MINI_SIDE;
    if (s->cool > COOL - 10 || s->swing) return MINI_THROW + 2;
    if (s->z) return MINI_WINDUP + 2;
    return MINI_SIDE + (s->moving ? walk_frame(m->tick) : 0);
}
static void banner(int y, const char *t, int color, int ink) {
    int w = text_width(t) + 14;
    rect(120 - w / 2, y, w, 16, color);
    text(120, y + 8, t, ink);
}
static void mini_bigger(const Sheet *sh, int f, int cx, int bottom, int flip) { // a mini person 5/4 as big (20 pixels), feet at bottom
    const uint16_t *px = sh->px + f * sh->w * sh->h;
    int left = cx - sh->w * 5 / 8, top = bottom - sh->h * 5 / 4;
    for (int y = 0; y < sh->h; y++)
        for (int x = 0; x < sh->w; x++, px++) {
            if (*px == CLEAR) continue;
            int u = flip ? sh->w - 1 - x : x;
            rect(left + u * 5 / 4, top + y * 5 / 4, (u + 1) * 5 / 4 - u * 5 / 4, (y + 1) * 5 / 4 - y * 5 / 4, *px);
        }
}
static void draw_person(const Volley *g, const Match *m, int p, int me) {
    const Player *s = &g->s[p];
    int f = pose(g, m, p), hop = f == MINI_CHEER ? abs(isin(g->t * 6)) / 64 : 0;
    int x = sx(s->x, s->d), y = sy(s->d, s->z) - hop;
    mini_bigger(&art_mini[m->who[p]], f, x, y + 1, f == MINI_CHEER || f == MINI_DOWN ? 0 : s->flip);
    if (p == me) sprite(&art_arrow, m->tick / 16 & 1, x, y - 28 < 20 ? 20 : y - 28, 0);
}
static void ring(int x, int d, int k) { // the pink ring on the snow: where it lands, or where an aim sends it
    int lx = sx(x, d), ly = sy(d, 0);
    ellipse(lx, ly + 1, 9 + k, 4 + k / 2, OUTLINE); ellipse(lx, ly, 9 + k, 4 + k / 2, PINK); ellipse(lx, ly, 8 + k, 3 + k / 2, PINK); ellipse(lx, ly, 7 + k, 2 + k / 2, RGB(252, 196, 224));
    disc(lx, ly, 2, 1, PINK);
}
static void draw(const void *state, const Match *m, int me) {
    const Volley *g = state;
    const Ball *b = &g->b;
    char t[40];
    draw_court(m);
    // on the snow: everyone's ring in the team color, then the pink ring where it lands (over the rings), and the ball's shadow
    for (int p = 0; p < MAXP; p++) if (m->here[p]) {
        const Player *s = &g->s[p];
        int x = sx(s->x, s->d), y = sy(s->d, 0), c = color_of(&both, g->side[p]), lit = p == me && reach(g, m, p);
        if (twice(g, m, p) && ours(g->side[p], g->b.x)) c = RGB(150, 156, 172); // just touched it: a friend must take the next one
        else if (p == g->to && g->phase == RALLY && g->on == g->side[p] && m->tick / 6 & 1) c = PINK; // it's coming to you
        disc(x, y + 1, 9, 4, shade_of(&both, g->side[p])); disc(x, y, 9, 4, lit ? RGB(248, 224, 48) : c); disc(x, y, 6, 2, RGB(176, 196, 228));
        if (!g->side[p]) for (int i = 0; i < 6; i++) { int a = i * 43 + 10; rect(x + icos(a) * 8 / 256 - 1, y + isin(a) * 3 / 256, 3, 1, RGB(248, 248, 248)); } // red has white stripes
    }
    if (g->phase == RALLY) {
        Ball l = land(b, NULL);
        ring(l.x, l.d, m->tick / 6 % 3);
        for (int p = 0; p < MAXP; p++) if (aiming(g, m, p)) { // a spike's spot, live: the d-pad held now (after A: the one held then)
            int x, d, pad = g->s[p].swing ? g->s[p].aim : m->held[p];
            spike_spot(g, p, pad, &x, &d);
            int mx = sx(x, d), my = sy(d, 0);
            disc(mx, my + 1, 6, 3, OUTLINE); disc(mx, my, 6, 3, PINK); disc(mx, my, 3, 1, m->tick / 4 & 1 ? PINK : RGB(248, 248, 252));
        }
    }
    if (g->phase == SERVE && g->toss && g->server >= 0) ring(g->ax[g->server], g->ad[g->server], 1); // where the serve goes
    if (g->phase != POINT) disc(sx(b->x, b->d), sy(b->d, 0), clampi(6 - b->z / ONE / 16, 3, 6), 2, RGB(120, 140, 184)); // the ball's shadow
    draw_net(m, 0);
    // everyone and the ball, from the back to the front
    int who[MAXP + 1], key[MAXP + 1], n = 0;
    for (int i = 0; i <= MAXP; i++) {
        if (i < MAXP && !m->here[i]) continue;
        int v = i < MAXP ? g->s[i].d * 2 + (i == me) : b->d * 2 + 1, k = n++;
        for (; k > 0 && key[k - 1] > v; k--) { key[k] = key[k - 1]; who[k] = who[k - 1]; }
        key[k] = v; who[k] = i;
    }
    int bx = sx(b->x, b->d), by = sy(b->d, b->z) - BR;
    for (int i = 0; i < n; i++) {
        int p = who[i];
        if (p < MAXP) { draw_person(g, m, p, me); continue; }
        if (g->phase == POINT) {
            int age = g->t, lx = sx(g->lx, g->ld), ly = sy(g->ld, 0);
            if (age < 18) sprite(&art_splat, age / 6, lx, ly - 4, 0);
            if (age < 30) for (int a = 0; a < 256; a += 32) rect(lx + icos(a) * (4 + age) / 256, ly - 4 + isin(a) * (2 + age / 2) / 256 - age / 3, 2, 2, RGB(248, 248, 255));
            if (age >= 12) draw_ball(lx, ly - BR + 2);
        } else if (by >= 20) {
            if (g->phase == RALLY && g->fast) for (int k = 3; k > 0; k--) disc(bx - b->vx * k * 2 / ONE, by + b->vz * k * 2 / ONE, BR - k, BR - k, RGB(200, 220, 248)); // a spike's trail
            if (g->phase == SERVE && g->toss && b->z >= TOPZ * ONE) disc(bx, by, BR + 3, BR + 3, RGB(248, 224, 48)); // at the top: hit it now
            draw_ball(bx, by);
        }
    }
    draw_net(m, 1);
    if (g->phase != POINT && by < 20) { // above the picture: an arrow
        int k = m->tick / 8 % 2;
        disc(bx, 22 + k, 5, 4, OUTLINE); rect(bx - 3, 18 + k, 7, 3, OUTLINE);
        disc(bx, 22 + k, 4, 3, RGB(248, 248, 252));
    }
    if (g->word && m->tick - g->wt < 36) { // what that touch was
        static const char *const words[] = { "", "Bump!", "Set!", "Over!", "Spike!", "Serve!", "Net!", "Not twice!", "Out!", "Power serve!", "Smash!" };
        int age = m->tick - g->wt;
        int half = text_width(words[g->word]) / 2 + 3, wx = sx(g->wx, g->wy), wy = sy(g->wy, 0) - 38;
        if (g->wp >= 0) { const Player *s = &g->s[g->wp]; wx = sx(s->x, s->d); wy = sy(s->d, s->z) - 42; } // over the head and the arrow, even in a jump
        text(clampi(wx, half, GW - half), clampi(wy - age / 3, 26, GH), words[g->word], g->word == W_SMASH || g->word == W_ACE ? YELLOW : g->word == W_NET || g->word == W_TWICE || g->word == W_OUT ? RED : WHITE);
    }

    if (g->phase == POINT) {
        int side = g->winner, up = g->t < 8 ? (8 - g->t) * 5 : 0, end = won(g) || g->extra || (!g->time && g->pts[0] != g->pts[1]);
        for (int i = 0; i < 36; i++) { // confetti over the side that scored
            int cx = (side ? 124 : 4) + (i * 59 + isin(g->t * 3 + i * 40) / 40 + 400) % 112, cy = 16 + g->t * (3 + i % 3) / 2 - i * 37 % 90;
            if (cy > 15 && cy < GH) rect(cx, cy, 2 + i % 2, 2 + (g->t / 6 + i) % 2, party[i % 5]);
        }
        text_big(120, 38 - up, end ? (side ? "Blue wins!" : "Red wins!") : "Point!", side ? BLUE : RED, end ? 2 : 3);
        if (!end) { snprintf(t, sizeof t, "%s %d - %d %s", "Red", g->pts[0], g->pts[1], "Blue"); banner(163, t, OUTLINE, WHITE); }
    } else if (g->phase == SERVE) {
        int close = g->pts[0] >= WIN - 1 && g->pts[1] >= WIN - 1;
        if (g->extra) banner(18, "Next point wins!", OUTLINE, YELLOW);
        else if (me >= 0 && me == g->server) banner(18, g->toss ? "A at the top! +: Aim" : "A: Toss it up to serve", shade_of(&both, g->side[me]), WHITE);
        else if (g->rallies == 0 && me >= 0) banner(18, g->side[me] ? "You are blue, on the right" : "You are red, on the left", shade_of(&both, g->side[me]), WHITE);
        else if (g->rallies == 0) banner(18, "First to 5 points!", OUTLINE, WHITE);
        else if (close) banner(18, "2 points ahead to win!", OUTLINE, YELLOW);
        else if (g->server >= 0) { snprintf(t, sizeof t, "%s serves", names[m->who[g->server]]); banner(18, t, OUTLINE, WHITE); }
    }
    // the top bar, like Ice Hockey's
    rect(0, 0, GW, 15, OUTLINE);
    for (int i = 0; i < 2; i++) {
        int x = i ? GW - 88 : 0, mine = me >= 0 && g->side[me] == i;
        rect(x, 0, 88, 14, shade_of(&both, i));
        rect(x, 0, 88, 2, color_of(&both, i));
        snprintf(t, sizeof t, "%d", g->pts[i]);
        text(i ? GW - 78 : 78, 7, t, g->phase == POINT && g->winner == i && g->t / 8 % 2 ? YELLOW : WHITE);
        strcpy(t, i ? "Blue" : "Red");
        if (mine) strcat(t, " (you)");
        text(i ? GW - 34 : 34, 7, t, mine ? YELLOW : WHITE);
    }
    int sec = (g->time + 59) / 60;
    snprintf(t, sizeof t, "%d:%02d", sec / 60, sec % 60);
    text(120, 7, t, g->extra || sec <= 10 ? RED : WHITE);
}

// ---- the game picker and the how-to
static void icon(int x, int y, int tick) { // Adam jumps at the net and spikes; the ball shoots down past the tape onto the pink ring by Charly
    int k = tick % 64, up = k < 24 ? isin(k * 64 / 24 * 2) * 5 / 256 : k < 34 ? 5 - (k - 24) / 2 : 0; // up: Adam's jump, in pixels
    int f = k < 24 ? 0 : k < 40 ? k - 24 : 16, bx = k < 24 ? x + 18 : f < 6 ? x + 19 + f * 10 / 6 : x + 29 + (f - 6) * 11 / 10, by = k < 24 ? y + 9 - up : f < 6 ? y + 4 + f / 3 : y + 6 + (f - 6) * 2; // over the tape, then down // the ball: in Adam's hand, then down to the ring
    rect(x, y, 48, 22, RGB(132, 180, 236));
    rect(x, y, 48, 7, RGB(112, 160, 224));
    rect(x, y + 22, 48, 10, RGB(236, 242, 250));
    rect(x, y + 22, 48, 1, RGB(198, 220, 246));
    disc(x + 40, y + 27, 6, 2, PINK); disc(x + 40, y + 27, 4, 1, RGB(236, 242, 250)); // the aim ring
    rect(x + 23, y + 12, 2, 16, RGB(64, 64, 96)); // the post
    for (int j = 0; j < 7; j++) for (int i = 0; i < 6; i++) if ((i + j) % 2) rect(x + 21 + i, y + 14 + j, 1, 1, RGB(40, 40, 72)); // the mesh
    rect(x + 20, y + 12, 8, 2, RGB(248, 248, 252)); rect(x + 20, y + 21, 8, 1, RGB(248, 248, 252)); // the white tape at the top, the cord below
    sprite(&art_mini[ADAM], k < 34 ? MINI_THROW : MINI_SIDE, x + 11, y + 18 - up, 0);
    sprite(&art_mini[CHARLY], k < 40 ? MINI_WINDUP : MINI_CHEER, x + 39, y + 18, 1);
    if (k >= 40 && k < 48) disc(x + 40, y + 26, 5 - (k - 40) / 2, 1, RGB(248, 248, 252)); // a puff of snow where it lands
    disc(bx, by, 4, 4, RGB(40, 40, 72)); disc(bx, by, 3, 3, RGB(248, 248, 252)); // the ball, with its seams
    rect(bx - 2, by - 1, 5, 1, RGB(88, 136, 216)); rect(bx, by - 3, 1, 3, RGB(232, 72, 72));
}

static unsigned luck(const Match *m, int p, unsigned what, unsigned when) { // 0 to 99. The same numbers give the same luck, all game long
    unsigned game = m->luck, h = what * 0x9E3779B1u ^ (when + 1) * 0x85EBCA6Bu ^ (game * 10 + p + 1) * 0xC2B2AE35u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
    return (h ^ h >> 15) % 100;
}
static int go(int dx, int dd) { return (dx > 3 * ONE ? BTN_RIGHT : dx < -3 * ONE ? BTN_LEFT : 0) | (dd > 3 * ONE ? BTN_DOWN : dd < -3 * ONE ? BTN_UP : 0); }
static int nudge(int dx, int dd) { return (dx > ONE ? BTN_RIGHT : dx < -ONE ? BTN_LEFT : 0) | (dd > ONE ? BTN_DOWN : dd < -ONE ? BTN_UP : 0); } // an aim ring, closer
// Who of my team goes for it: the nearest to where it comes down (seat order when equal), never who just touched it
static int mine(const Volley *g, const Match *m, int p, int x, int d) {
    if (twice(g, m, p)) return 0;
    int64_t e = dist2(g->s[p].x - x, g->s[p].d - d);
    for (int q = 0; q < MAXP; q++) if (q != p && m->here[q] && g->side[q] == g->side[p] && !twice(g, m, q)) { int64_t f = dist2(g->s[q].x - x, g->s[q].d - d); if (f < e || (f == e && q < p)) return 0; }
    return 1;
}
// Will the ball come near p (who stays where they are) lead to lead + SWING / 2 frames from now?
static int soon(const Volley *g, const Match *m, int p, int lead) {
    Ball b = g->b;
    if (g->s[p].cool > lead || twice(g, m, p)) return 0;
    for (int k = 0; k < lead + SWING / 2; k++) {
        if (k >= lead && near(g, m, p, &b)) return 1;
        if (fly(&b)) return 0;
    }
    return 0;
}
// Where a CPU aims its serve on the other side: 1 a deep corner, 2 somewhere by luck (inside the lines)
static void pick_aim(const Volley *g, const Match *m, int p, int aim, int *x, int *d) {
    int t = g->side[p];
    if (aim == 1) { *x = at(!t, NET - 14); *d = (g->hits + g->rallies) & 1 ? 11 * ONE : (D - 11) * ONE; return; }
    *x = at(!t, 30 + (int)luck(m, p, 8, g->hits + g->rallies) * (NET - 46) / 100); *d = (11 + (int)luck(m, p, 9, g->hits + g->rallies) * (D - 22) / 100) * ONE;
}
// Would a jump now meet the ball high in the jump (TOPJ pixels up or more), by the net, high enough for a spike? With the ball seen lead frames late
static int jump_meets(const Volley *g, const Match *m, int p, int lead) {
    Player s = g->s[p];
    Ball b = g->b;
    int t = g->side[p], lo = t ? (NET + 8) * ONE : 4 * ONE, hi = t ? (W - 4) * ONE : (NET - 8) * ONE;
    for (int k = 0; k < lead; k++) if (fly(&b)) return 0;
    s.vz = JUMP;
    for (int k = 0; k < 60; k++) { // the run goes on in the air (move())
        s.x = clampi(s.x + s.vx, lo, hi); s.d += s.vd;
        s.vz -= abs(s.vz) < HANG ? HANGG : PG; s.z += s.vz;
        if (s.z <= 0 || fly(&b)) return 0;
        if (s.z >= TOPJ * ONE && b.z >= (NETH - 4) * ONE && abs(s.x - NET * ONE) < 50 * ONE && near_at(g, m, p, &s, &b)) return 1;
    }
    return 0;
}
// In how many frames (from from on, before max) p in the air meets the ball for a spike, with the jump going on as it is; -1: not by then
static int spike_in(const Volley *g, const Match *m, int p, int from, int max) {
    Player s = g->s[p];
    Ball b = g->b;
    int t = g->side[p], lo = t ? (NET + 8) * ONE : 4 * ONE, hi = t ? (W - 4) * ONE : (NET - 8) * ONE;
    for (int k = 0; k < max; k++) {
        if (k >= from && s.z > 5 * ONE && b.z >= (NETH - 4) * ONE && abs(s.x - NET * ONE) < 50 * ONE && near_at(g, m, p, &s, &b)) return k;
        s.x = clampi(s.x + s.vx, lo, hi); s.d += s.vd;
        s.vz -= abs(s.vz) < HANG ? HANGG : PG; s.z += s.vz;
        if (s.z <= 0 || fly(&b)) return -1;
    }
    return -1;
}
// The d-pad a CPU holds with A for its spike: 0 none (the middle of their court), 1 a deep corner, 2 one of the 9 spots by luck,
// 3 easy to read (0140): half the time the middle of their court, else right at one of them
static int spike_pad(const Volley *g, const Match *m, int p, int aim) {
    int back = g->side[p] ? BTN_LEFT : BTN_RIGHT;
    unsigned u = luck(m, p, 8, g->hits + g->rallies);
    if (aim == 1) return back | ((g->hits + g->rallies) & 1 ? BTN_UP : BTN_DOWN);
    if (aim == 3) { // half the time none (the middle), else the one of the 9 spots nearest to one of them
        int best = 0;
        int64_t be = -1;
        for (int i = 0; i < 9; i++) {
            int pad = (i % 3 == 0 ? back : i % 3 == 1 ? back ^ (BTN_LEFT | BTN_RIGHT) : 0) | (i / 3 == 0 ? BTN_UP : i / 3 == 1 ? BTN_DOWN : 0), x, d;
            spike_spot(g, p, pad, &x, &d);
            for (int q = 0; q < MAXP; q++) if (m->here[q] && g->side[q] != g->side[p]) { int64_t e = dist2(g->s[q].x - x, g->s[q].d - d); if (be < 0 || e < be) { be = e; best = pad; } }
        }
        return u % 10 < 5 ? 0 : best;
    }
    if (aim == 2) return (u % 3 == 0 ? back : u % 3 == 1 ? back ^ (BTN_LEFT | BTN_RIGHT) : 0) | (u / 3 % 3 == 0 ? BTN_UP : u / 3 % 3 == 1 ? BTN_DOWN : 0);
    return 0;
}
// Buttons that play: ex, ed is how many pixels off it stands, lead how much earlier it presses A, spike how often (of 100) it tries a spike, wait how long before a serve,
// hit_at at which frame of the toss it serves, aim where its spikes and serves go (0: a spike with no direction, the middle of their court; 1 also shows the spike's d-pad all jump long),
// follow: walk under the serve's ring while it's aimed (people do; a CPU waits for the serve), timed: how often (of 100) it waits for the top of the jump to spike
// (else a bit before or after it, a slower spike), shift: off the ball, slide a step toward where it comes down
static int play(const Volley *g, const Match *m, int p, int ex, int ed, int spike, int wait, int hit_at, int lead, int aim, int follow, int timed, int shift) {
    const Player *s = &g->s[p];
    int t = g->side[p], x, d;
    if (g->phase == SERVE) {
        if (p == g->server) {
            if (!g->toss) return g->t > wait && g->t / 8 & 1 ? BTN_A : 0;
            pick_aim(g, m, p, aim ? aim : 2, &x, &d);
            return nudge(x - g->ax[p], d - g->ad[p]) | (g->toss >= hit_at && g->toss < hit_at + 4 ? BTN_A : 0);
        }
        spot(g, m, p, t == g->serving ? g->server : -1, &x, &d);
        if (follow && g->toss && t != g->serving && g->server >= 0 && mine(g, m, p, g->ax[g->server], g->ad[g->server])) { x = g->ax[g->server] + ex * ONE; d = g->ad[g->server] + ed * ONE; } // under the serve's ring
        return go(x - s->x, d - s->d);
    }
    if (g->phase != RALLY) return 0;
    int when;
    Ball l = land(&g->b, &when);
    int out = g->on != t && outside(&l, 3); // it will land out: let it
    if (s->z && aiming(g, m, p)) { // in the air by the net: steer a little toward the ball, and spike when it's there, holding where it goes
        int pad = spike_pad(g, m, p, aim);
        int k = s->swing || s->cool || g->lock ? -1 : spike_in(g, m, p, 0, SWING - 2), u = luck(m, p, 15, g->hits);
        if (k >= 0) { // the ball is there for a spike now or in k frames: press A by the timing (0141). It always still hits: A lasts SWING frames
            int good = (int)(u % 100) < timed, off = 70 + (int)(u / 7 % 10) * 15; // so-so: A with the jump's |vz| about off (70 to 205), going up, or (missed that) coming down
            int top = abs(s->vz) <= PERFECT || s->vz < -PERFECT;                  // at the top, or past it: waiting longer only gets worse
            int last = k == 0 && spike_in(g, m, p, 1, 2) != 1;                    // it's there now and gone next frame
            if (last || (good ? top : s->vz > PERFECT ? s->vz <= off : s->vz < -off)) return BTN_A | pad;
        }
        return aim == 1 ? pad : go(g->b.x - s->x, g->b.d - s->d);
    }
    if (out || !ours(t, l.x) || !mine(g, m, p, l.x, l.d)) { // not mine: back to my spot, but if it comes right by me I bump or set it
        spot(g, m, p, -1, &x, &d);
        if (shift && !out) { // 0141: a step toward where it comes down (only up or down when it goes over), a third of the way at most, so never onto a friend
            int dx = ours(t, l.x) ? l.x - x : 0, dd = l.d - d, cap = (ours(t, l.x) ? SHIFT : SHIFTD) * ONE, e = isqrt((int64_t)dx * dx + (int64_t)dd * dd);
            if (e > 0) { int k = e / 3 < cap ? e / 3 : cap; x += (int)((int64_t)dx * k / e); d += (int)((int64_t)dd * k / e); }
        }
        return go(x - s->x, d - s->d) | (!out && !s->swing && !s->z && soon(g, m, p, lead) ? BTN_A : 0);
    }
    int third = g->on == t && g->touches == 2, b = go(l.x + ex * ONE - s->x, l.d + ed * ONE - s->d);
    int want = spike && third && abs(l.x - NET * ONE) < 38 * ONE && luck(m, p, 5, g->hits) < (unsigned)spike; // a spike this time
    if (want && !s->z && !s->vz && jump_meets(g, m, p, lead)) return b | BTN_B; // the first moment a jump meets it high: up
    if (!s->swing && !s->z && (!want || when < 12 + lead) && soon(g, m, p, lead)) b |= BTN_A;
    return b;
}
// The frames of the toss when the serve can be hit: from lo (the earliest) to hi; top: only the very top
static void toss_window(int top, int *lo, int *hi) {
    int z = top ? TOPZ * ONE : HITZ * ONE;
    *lo = 1; while (toss_z(*lo) < z) ++*lo;
    *hi = *lo; while (toss_z(*hi + 1) >= z) ++*hi;
}
static int demo(const void *state, const Match *m, int p, int line) {
    const Volley *g = state;
    int lo, hi;
    toss_window(1, &lo, &hi);
    if (line == 1 && g->phase == SERVE) return play(g, m, p, 0, 0, 0, 30, (lo + hi) / 2, 0, 1, 1, 100, 1); // a serve: up, then A at the top, aimed into a corner
    return play(g, m, p, 0, 0, line == 2 ? 100 : line == 1 ? 0 : 40, 50, (lo + hi) / 2, 0, line == 1 ? 0 : 1, 1, 100, 1); // spikes at the top of the jump
}
// A normal ball (a bump, a set, a plain over or serve, before a long rally gets fast) a CPU almost always reaches and passes (0136).
// Against a spike or a power serve it starts to run a moment late and sees where it comes down a bit wrong (another guess for every touch), so it often stands a step off.
// Its form (0144, cpu_form -2 to 2): each step starts to run about 1/8 sooner or later and stands about 1/8 nearer or further off against a spike,
// and waits for the top of the jump 3 in 100 more or less often (play()'s timed)
static int cpu_late(const Volley *g, const Match *m, int p, int late) { // late: it sees the game that many frames late (for bots)
    int form = cpu_form(m, p);
    int ahead = clampi(g->pts[g->side[p]] - g->pts[!g->side[p]], 0, 3), more = clampi(members(g, m, g->side[p]) - 1, 0, 4); // more: friends (a team passes well to itself, so each CPU of a bigger team is weaker)
    int now = g->hits * 64 + g->rallies; // a new guess for every touch and every serve
    int normal = g->phase == RALLY && !g->fast && g->overs <= LATE && luck(m, p, 10, now) < 97; // 3 in 100 it slips up
    if (g->phase == RALLY && !normal && m->tick - g->since < (SLOW + more * SLOWER) * (8 - form) / 8 - late) return 0;
    int size = (MISS + more * MISSER + ahead * 4) * (8 - form) / 8, ex = ((int)luck(m, p, 1, now) - 50) * size / 50, ed = ((int)luck(m, p, 2, now) - 50) * size / 70;
    if (normal || luck(m, p, 3, now) < 30) ex = ed = 0;
    int lo, hi, top, end, u = luck(m, p, 6, g->rallies);
    toss_window(0, &lo, &hi); // its serve: 1 in 7 at the top, the others a bit early (a slow lob)
    toss_window(1, &top, &end);
    int hit_at = (u < 15 ? (top + end) / 2 : lo + u * (top - lo) / 100) - late;
    // its spike: on the 3rd touch by the net about 1 in 4 times, if a jump meets the ball high (else a plain over); easy to read (spike_pad 3), timed so-so (CPUTIMED).
    // Off the ball it slides a step toward where it comes down
    return play(g, m, p, ex, ed, CPUSPIKE, 50 + (int)luck(m, p, 4, g->rallies) * 3 / 4, hit_at, late, 3, 1, CPUTIMED + form * 3, 1);
}
static int cpu(const void *state, const Match *m, int p) { return cpu_late(state, m, p, 0); }

// The results page (0140): the longest rally, when it was longer than a serve and one bump, set and over
static int fun(const void *state, const Match *m, char *t, int size) {
    const Volley *g = state;
    (void)m;
    if (g->longest < 7) return 0;
    snprintf(t, size, "Longest rally: %d hits", (int)g->longest);
    return 1;
}

const GameDef game_volley = { "Snow Volleyball", "Pass it on and spike it over!", { "+: Run, aim spikes and serves", "A: Bump, set, over. A, A: Serve", "B: Jump. A at the top: Spike!" },
                             6, 0, SONG_PARTY, GAME(Volley), start, step, draw, TEAMS_ALWAYS, icon, demo, cpu, .shows = SHOWS_SCORE, .unit = "points", .own = "points", .balance = 1, .fun = fun };
