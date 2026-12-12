#include "room.h"

#define DEF(x) extern const GameDef x;
#include "games/list.h"
#undef DEF
#define DEF(x) &x,
const GameDef *games[] = {
#include "games/list.h"
};
const int game_count = sizeof games / sizeof *games;
const int8_t pick_order[10] = { CHARLY, ADAM, CHERRY, BILLY, LILLIAN, BO, CHENG, ELLA, AIDEN, ALYSSA };
static const int8_t lengths[3] = { 3, 5, 10 };

#define PLAIN(c) ((c) & (ENDLESS - 1))
int choice(const Room *r) { return r->party_at >= 0 ? PARTY : r->game | (r->endless ? ENDLESS : 0); }
int lobby_size(int c) { return PLAIN(c) == PARTY ? PARTY_MAX : games[PLAIN(c)]->max; }
int least(int c) { return c & ENDLESS ? games[PLAIN(c)]->endless->min : 2; }
const char *game_name(int c) { return PLAIN(c) == PARTY ? "Party Mode" : games[PLAIN(c)]->name; }
const char *game_goal(int c) { return c == PARTY ? "Random games, one winner" : c & ENDLESS ? games[PLAIN(c)]->endless->goal : games[c]->goal; }
static const char *const *how_lines(const Room *r) { const GameDef *d = games[r->game]; return r->m.endless && d->endless->how[0] ? d->endless->how : r->m.teams && d->team_how[0] ? d->team_how : d->how; }
static const char *goal_in(int c, int teams) { return teams && c != PARTY && !(c & ENDLESS) && games[c]->team_goal ? games[c]->team_goal : game_goal(c); } // played in teams: GameDef.team_goal
static void party_label(const Room *r, char *t, int size) { snprintf(t, size, r->party_at >= lengths[r->party] ? "Decider!" : "%d of %d", r->party_at + 1, lengths[r->party]); } // "2 of 5", top left
static int together(const Room *r) { return r->m.endless || games[r->game]->together; }
static void choose(Room *r, int c) { r->game = PLAIN(c); r->endless = c != PARTY && c & ENDLESS && games[r->game]->endless; }
int color_of(const Match *m, int p) { return m->teams ? m->team[p] ? RGB(56, 112, 232) : RGB(224, 56, 56) : seat_color[p]; }
int shade_of(const Match *m, int p) { return m->teams ? m->team[p] ? RGB(24, 56, 144) : RGB(136, 24, 32) : seat_shade[p]; }
int team_count(const Match *m, int team) { int n = 0; for (int p = 0; p < MAXP; p++) n += m->here[p] && m->team[p] == team; return n; }
void team_sum(Match *m) { // park.h, ADDING UP. Seats that never played have own 0
    int32_t total[2] = { 0, 0 };
    if (!m->teams) return;
    for (int p = 0; p < MAXP; p++) if (m->own[p] != OWN_NONE) total[m->team[p] & 1] += m->own[p];
    for (int p = 0; p < MAXP; p++) m->score[p] = total[m->team[p] & 1];
}
int place_points(const Match *m, int place) { return place < 1 ? 0 : m->players - place + 1 > 1 ? m->players - place + 1 : 1; }
int team_party(const Room *r) { return r->party_at >= 0 && r->party_teams; }
static int in_round(const Room *r, int p) { return r->seat[p].on && !r->seat[p].late; } // in the game that starts now: not someone who joined during "starts in 3..." or the teams screen (0145)
int people(const Room *r) { int n = 0; for (int p = 0; p < MAXP; p++) n += in_round(r, p); return n; } // who plays the next game: late joiners wait for the one after
static void not_late(Room *r) { for (int p = 0; p < MAXP; p++) r->seat[p].late = 0; } // the start is over (or called off): everyone plays the next one
int humans(const Room *r) { int n = 0; for (int p = 0; p < MAXP; p++) n += r->seat[p].on && !r->seat[p].cpu; return n; }
static int choosing(const Room *r) { for (int p = 0; p < MAXP; p++) if (in_round(r, p) && !r->seat[p].locked && r->seat[p].wait < 600) return p; return -1; } // the picker waits for them, at most 10 seconds
int in_game(const Room *r) { return r->phase == COUNT || r->phase == PLAY || r->phase == FINISH; }
static int can_again(const Room *r) { return r->phase == RESULT && r->party_at < 0; } // a single game's results: the boss may play it again (0134)
static int fine(const Room *r, int p);
int waits(const Room *r) {
    int mask = 0, all = r->phase == TEAMS, start = r->phase == TEAMS || r->phase == HOWTO; // a game never starts without someone who was ready but is gone now
    if (in_game(r) || r->phase == LOBBY) return in_game(r) ? r->wait : 0;
    if (r->phase == RESULT || r->phase == PODIUM) return !(r->seat[r->boss].ready && fine(r, r->boss)) << r->boss; // only the boss goes on (0145): a single game's results, and Party Mode's pages between games and its podium too.
                                                                                                                   // Nobody else presses anything. Everyone on a break: the room waits here, CPUs never start games by themselves (0148)
    for (int p = 0; p < MAXP; p++) { const Seat *s = &r->seat[p]; if (s->on && !s->cpu && !s->stand && (all ? !s->late : r->m.here[p]) && (!s->ready || (start && r->gone >> p & 1))) mask |= 1 << p; }
    return mask;
}
const char *who_are(const Room *r, int mask) {
    static char t[40];
    int n = 0, a = -1, b = -1;
    for (int p = 0; p < MAXP; p++) if (mask >> p & 1) { n++; b = a; a = p; }
    if (n == 1) return names[pick_order[r->seat[a].cursor]];
    if (n == 2) snprintf(t, sizeof t, "%s and %s", names[pick_order[r->seat[b].cursor]], names[pick_order[r->seat[a].cursor]]); else snprintf(t, sizeof t, "%d people", n);
    return t;
}
int hold_on(const Room *r, int me, int time, int held, int press) { // only a press after the one that made the boss ready
    if (me != r->boss || !r->seat[me].ready || !(waits(r) & ~(1 << me)) || in_game(r) || !(held & BTN_A)) return 0;
    return press & BTN_A ? 1 : time + (time > 0 && time < HOLD_GO);
}
int room_song(const Room *r) { return r->phase == LOBBY || r->phase == PODIUM || r->phase == TEAMS || r->game == PARTY ? SONG_MAP : games[r->game]->song; } // the teams screen: the park's song, the game's starts with the how-to (0148)

void room_start(Room *r, uint32_t seed, int game) {
    memset(r, 0, sizeof *r);
    r->m.seed = seed;
    choose(r, game);
    r->tab = r->endless ? TAB_ENDLESS : TAB_ALL;
    r->party_at = -1; // not in a party
    r->party = 1; // which of lengths[]: 5 games
    r->again = 1; // "Play again" first (0145)
}

static void phase(Room *r, int to) { r->phase = to; r->timer = r->sure = r->idle = 0; if (!in_game(r)) r->wait = r->pause = r->thaw = 0; for (int p = 0; p < MAXP; p++) { r->seat[p].ready = r->seat[p].cpu || r->seat[p].stand; r->seat[p].page = 0; } }
static bool taken(const Room *r, int cursor, int but) {
    for (int p = 0; p < MAXP; p++) if (p != but && r->seat[p].on && r->seat[p].locked && r->seat[p].cursor == cursor) return true;
    return false;
}
static int cpu_as(const Room *r, int cursor) { for (int p = 0; p < MAXP; p++) if (r->seat[p].on && r->seat[p].cpu && r->seat[p].cursor == cursor) return p; return -1; }
static int add_cpu(Room *r, int cursor) { // in the first free seat, as this character or the next free one
    int p = 0;
    while (p < MAXP && r->seat[p].on) p++;
    if (p == MAXP) return 0;
    for (int i = 0; i < 10 && taken(r, cursor, p); i++) cursor = (cursor + 1) % 10;
    int blue = 0;
    for (int q = 0; q < MAXP; q++) blue += r->seat[q].on ? r->seat[q].side ? -1 : 1 : 0;
    r->seat[p] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = cursor, .side = blue > 0 };
    r->last[p] = 0;
    return 1;
}
static void drop_extras(Room *r, int party) { for (int p = 0; p < MAXP; p++) if (r->seat[p].extra == EXTRA_GAME || (party && r->seat[p].extra)) memset(&r->seat[p], 0, sizeof r->seat[p]); } // the CPUs that only evened out the teams. party: also a Team Party's
static void vanish(Room *r, int p);
static void give_way(Room *r, int cursor, int p) { // a person takes a CPU's character: that CPU goes
    int c = cpu_as(r, cursor);
    if (c >= 0 && c != p) { vanish(r, c); memset(&r->seat[c], 0, sizeof r->seat[c]); }
}
static void settle(Room *r, int p) { // gives them the character they point at, or the next free one
    Seat *s = &r->seat[p];
    while (taken(r, s->cursor, p)) s->cursor = (s->cursor + 1) % 10;
    s->locked = 1;
}

// ---- the park map (0145): everyone walks on the single-player map, cell by cell like there
#define CELL10 160 // a cell, in tenths of a pixel
#define WALK 15    // tenths of a pixel a frame, like single player (decision 0085). B held: RUN
#define RUN 28
static const int8_t dir_x[4] = { 0, 0, -1, 1 }, dir_y[4] = { 1, -1, 0, 0 }; // by FACE_
static const int8_t ring[MAXP][2] = { { 15, 18 }, { 14, 18 }, { 16, 18 }, { 14, 17 }, { 16, 17 }, { 13, 17 }, { 17, 17 }, { 13, 18 }, { 17, 18 }, { 15, 19 } }; // round the cabinet, the first right in front of it
static int wall(int cx, int cy) { // trees, houses, rocks, fences, the edge, and the cabinet
    if (cx < 0 || cy < 0 || cx > 31 || cy > 31 || (cx == CAB_X && cy == CAB_Y)) return 1;
    char c = park_layout[cy][cx];
    return c == 'T' || c == '#' || c == 'o' || c == 'B' || c == 'H';
}
int on_map(const Room *r, int p) { // in the lobby, or not in the game that is on. The teams screen is for everyone
    if (p < 0 || p >= MAXP) return 0;
    const Seat *s = &r->seat[p];
    return s->on && s->locked && (r->phase == LOBBY || (r->phase == TEAMS ? s->late : !r->m.here[p]));
}
int at_cabinet(const Room *r, int p) { if (!on_map(r, p)) return 0; const Walker *w = &r->walk[p]; return !w->left && w->cx + dir_x[w->face] == CAB_X && w->cy + dir_y[w->face] == CAB_Y; }
int room_fits(const Room *r, int c) { return people(r) <= lobby_size(c); }
static void place(Room *r, int p, int k) { // on ring spot k, facing the cabinet (or the tree)
    int x = ring[k][0], y = ring[k][1];
    r->walk[p] = (Walker){ .cx = x, .cy = y, .face = y == CAB_Y ? x < CAB_X ? FACE_RIGHT : FACE_LEFT : FACE_UP };
}
static void appear(Room *r, int p) { // next to the tree with a puff of snow, on the first spot round the cabinet nobody stands on
    int k = 0;
    for (; k < MAXP; k++) {
        int used = 0;
        for (int q = 0; q < MAXP; q++) used |= q != p && r->seat[q].on && r->seat[q].shown == 1 && r->walk[q].cx == ring[k][0] && r->walk[q].cy == ring[k][1];
        if (!used) break;
    }
    place(r, p, k < MAXP ? k : p);
    r->walk[p].face = FACE_DOWN; // everyone, also the room starter when the room opens (0148): a first curious A (or the joiner's A for "That's me!") never makes them the picker
    r->walk[p].puff = 30;
    r->seat[p].shown = 1;
}
static void ring_up(Room *r) { int k = 0; for (int p = 0; p < MAXP; p++) if (r->seat[p].on) { place(r, p, k++); r->seat[p].shown = r->seat[p].locked ? 1 : 2; } } // "Back": everyone round the cabinet
static void walk(Room *r, int p, int held) { // one frame: a step to the next cell starts only on a cell, like single player
    Walker *w = &r->walk[p];
    if (w->puff > 0) w->puff--;
    w->run = (held & BTN_B) != 0;
    if (!w->left) {
        int d = held & BTN_UP ? FACE_UP : held & BTN_DOWN ? FACE_DOWN : held & BTN_LEFT ? FACE_LEFT : held & BTN_RIGHT ? FACE_RIGHT : -1;
        if (d < 0) { w->step = 0; return; }
        w->face = d;
        if (wall(w->cx + dir_x[d], w->cy + dir_y[d])) { w->step = 0; return; } // turns to face it
        w->cx += dir_x[d]; w->cy += dir_y[d]; w->left = CELL10;
    }
    w->left -= w->left < (w->run ? RUN : WALK) ? w->left : w->run ? RUN : WALK;
    w->step++;
}
static uint32_t mix(uint32_t a, uint32_t b) { uint32_t h = (a ^ b * 2654435761u) * 2246822519u; h ^= h >> 15; return h * 3266489917u ^ (h >> 13); }
static void wander(Room *r, int p) { // a CPU strolls near the tree: a step now and then, the same on every Miyoo
    Walker *w = &r->walk[p];
    static const int bits[4] = { BTN_DOWN, BTN_UP, BTN_LEFT, BTN_RIGHT };
    if (w->left) { walk(r, p, bits[w->face]); return; }
    if (w->puff > 0) w->puff--;
    if (w->rest > 0) { w->rest--; return; }
    uint32_t h = mix(r->m.seed + (uint32_t)r->frame, p);
    int d = h % 4, x = w->cx + dir_x[d], y = w->cy + dir_y[d];
    w->rest = 40 + h / 4 % 160;
    if (x < 11 || x > 19 || y < 16 || y > 21) return; // stays near the tree
    if (abs(x - CAB_X) <= 1 && y >= CAB_Y && y <= CAB_Y + 2 && abs(x - CAB_X) + y - CAB_Y <= abs(w->cx - CAB_X) + abs(w->cy - CAB_Y)) return; // and clear of the cabinet: never closer to it, so people can find it
    walk(r, p, bits[d]);
}
// The map's extras (0145), only for fun: nothing counts. A on a bench sits down, at the reindeer pets one, at nothing throws a snowball
#define THROW 5  // cells a snowball flies at most
#define SPLAT 60 // frames a splat stays on someone
static void vanish(Room *r, int p) { if (on_map(r, p)) r->walk[p].puff = -30; } // they leave the map: a puff of snow where they stood
static int bench_at(int x, int y) { for (int i = 0; i < 3; i++) if (park_benches[2 * i] == x && park_benches[2 * i + 1] == y) return i; return -1; }
static int yard(int x, int y) { // the reindeer's yard, but not the hay shelter
    if (x < park_reindeer_yard[0] || x > park_reindeer_yard[2] || y < park_reindeer_yard[1] || y > park_reindeer_yard[3]) return 0;
    return !((x == park_hay_cells[0] && y == park_hay_cells[1]) || (x == park_hay_cells[2] && y == park_hay_cells[3]));
}
static int flight(const Walker *w) { return w->blen / 4 > 6 ? w->blen / 4 : 6; } // frames a snowball flies
static void throw_ball(Room *r, int p) { // straight ahead until a wall, someone on the map, or THROW cells. Who it hits is known now; it follows them if they walk
    Walker *w = &r->walk[p];
    int dx = dir_x[w->face], dy = dir_y[w->face], k = 0, hit = 0;
    while (k < THROW && !hit && !wall(w->cx + dx * (k + 1), w->cy + dy * (k + 1))) {
        k++;
        for (int q = 0; q < MAXP && !hit; q++) if (q != p && on_map(r, q) && r->walk[q].cx == w->cx + dx * k && r->walk[q].cy == w->cy + dy * k) hit = q + 1;
    }
    w->hit = hit; w->bface = w->face;
    w->bx = w->cx * 16 + 8 + dx * 6; w->by = w->cy * 16 + 2 + dy * 4; // the hand
    w->blen = k * 16 + (hit || k == THROW ? 0 : 6); // against a wall: up to it
    w->ball = 1;
    sfx(&r->m, SFX_WHOOSH, p);
}
static void fly(Room *r, int p) { // every frame: the snowball, its splat, the snow on them
    Walker *w = &r->walk[p];
    if (w->splat) w->splat--;
    if (w->ball < 0) w->ball++;
    if (w->ball <= 0 || ++w->ball <= flight(w)) return;
    int q = w->hit - 1;
    if (q >= 0 && on_map(r, q)) { r->walk[q].splat = SPLAT; w->ball = 0; sfx(&r->m, SFX_THUD, p); sfx(&r->m, SFX_THUD, q); return; } // a splat on them, nothing else (0129), with its own thud (0148)
    w->bx += dir_x[w->bface] * w->blen; w->by += dir_y[w->bface] * w->blen + 12; // on the snow
    w->ball = -40; sfx(&r->m, SFX_LAND, p);
}
static void act(Room *r, int p) { // A, standing on a cell
    Walker *w = &r->walk[p];
    int x = w->cx + dir_x[w->face], y = w->cy + dir_y[w->face], b = bench_at(x, y), used = 0;
    if (x == CAB_X && y == CAB_Y) { // the first one there picks; on the same frame the lower seat. Someone else picking: core.c lets them watch
        if (r->phase != LOBBY || r->picker) return;
        r->picker = p + 1; r->boss = p; r->picking = r->focus = 0;
        sfx(&r->m, SFX_BUTTON, p);
    } else if (b >= 0) {
        for (int q = 0; q < MAXP; q++) used |= on_map(r, q) && r->walk[q].sit == b + 1;
        if (used) { sfx(&r->m, SFX_MISS, p); return; } // someone sits there
        w->sit = b + 1; sfx(&r->m, SFX_SELECT, p);
    } else if (yard(x, y)) { // the nearest reindeer looks up, hops, and its nose glows red
        int a = abs(x * 16 + 8 - park_reindeer[0]) + abs(y * 16 + 8 - park_reindeer[1]), c = abs(x * 16 + 8 - park_reindeer[2]) + abs(y * 16 + 8 - park_reindeer[3]);
        r->deer = a <= c ? 1 : 2; r->glow = 240;
        sfx(&r->m, SFX_JUMP, p);
    } else if (!wall(x, y) && w->ball <= 0) throw_ball(r, p);
}

static int sides(const Room *r, int side) { int n = 0; for (int p = 0; p < MAXP; p++) n += in_round(r, p) && r->seat[p].side == side; return n; }
static int party_fits(const Room *r, int g) { // a game Party Mode may pick now. Team Party (0142): only games that can be played in teams, Curling only 1 v 1 or 2 v 2 (.even, max 4), Volleyball at most 3 v 3 (max 6)
    const GameDef *d = games[g];
    if (d->together || d->max < 4 || d->max < people(r)) return 0; // Ping Pong (.duel) too since it fits 10 (0146): 2 people play it 1 v 1
    return !r->party_teams || (d->teams != TEAMS_NO && (!d->even || sides(r, 0) == sides(r, 1)));
}
static void next_game(Room *r) { // Party Mode: a versus or team game (never a together one, Adam 0132) that fits and wasn't played yet
    int can[32], n = 0, last = r->used ? r->game : -1;
    for (int again = 0; again < 2 && !n; again++) {
        for (int g = 0; g < game_count; g++) if (party_fits(r, g) && !(r->used >> g & 1) && (!again || g != last)) can[n++] = g;
        if (!n) r->used = 0;
    }
    if (!n && r->party_teams) for (int g = 0; g < game_count; g++) if (!games[g]->together && games[g]->teams != TEAMS_NO && games[g]->max >= people(r)) { can[n++] = g; break; } // never a game without teams
    r->game = n ? can[rnd(&r->m, n)] : 0;
    r->used |= 1 << r->game;
}
static void spread_people(Room *r) { // 0148: random teams in Ping Pong (.duel) put the people (not the CPUs) on both sides, at most one apart: 2 people and a CPU play each other
    if (r->game >= game_count || !games[r->game]->duel) return;
    for (int b = 0; b < 2; b++) for (;;) {
        int mine = 0, theirs = 0, cpus = 0;
        for (int p = 0; p < MAXP; p++) if (in_round(r, p)) { int person = !r->seat[p].cpu; mine += person && r->seat[p].side == b; theirs += person && r->seat[p].side != b; cpus += !person && r->seat[p].side != b; }
        if (mine <= theirs + 1 || !cpus) break;
        int a = rnd(&r->m, mine), c = rnd(&r->m, cpus), p = 0, q = 0; // a person from this side and a CPU from the other change places: the sizes stay
        while (!in_round(r, p) || r->seat[p].cpu || r->seat[p].side != b || a--) p++;
        while (!in_round(r, q) || !r->seat[q].cpu || r->seat[q].side == b || c--) q++;
        r->seat[p].side = !b; r->seat[q].side = b;
    }
}
static void even_out(Room *r) { // at most one person apart: random teams
    for (int b = 0; b < 2; b++) while (sides(r, b) > sides(r, !b) + 1) {
        int skip = rnd(&r->m, sides(r, b)), p = 0;
        while (!in_round(r, p) || r->seat[p].side != b || skip--) p++;
        r->seat[p].side = !b;
    }
}
static void balance(Room *r) { // GameDef.balance: a CPU joins the smaller team, if one fits
    int a = sides(r, 0), b = sides(r, 1), p = 0;
    if (!games[r->game]->balance || a == b || people(r) >= games[r->game]->max) return;
    while (p < MAXP && r->seat[p].on) p++;
    if (!add_cpu(r, rnd(&r->m, 10))) return;
    r->seat[p].side = a > b; r->seat[p].extra = 1;
}
static void even_up(Room *r, int extra, int max) { // CPUs join the smaller team until both are the same size, as long as they fit in max (.add_up, Team Party)
    while (sides(r, 0) != sides(r, 1) && people(r) < max) {
        int small = sides(r, 0) > sides(r, 1), p = 0;
        while (p < MAXP && r->seat[p].on) p++;
        if (!add_cpu(r, rnd(&r->m, 10))) return;
        r->seat[p].side = small; r->seat[p].extra = extra;
    }
}
static void limit_teams(Room *r, int cap) { // a last resort (.add_up, Team Party): nobody more than cap on a team, or no CPU fits. The teams screen never starts with too many on a team (0143),
                                             // so this only moves someone at random when people joined or left after it (a Team Party's later games, "Play again")
    for (int b = 0; b < 2; b++) while (sides(r, b) > cap && sides(r, !b) < cap) {
        int skip = rnd(&r->m, sides(r, b)), p = 0;
        while (!in_round(r, p) || r->seat[p].side != b || skip--) p++;
        r->seat[p].side = !b;
    }
}
static int team_cap(const Room *r) { // the most on one team chosen by hand: half of who fits, when CPUs even the teams (0142); MAXP: uneven is fine (0132)
    return r->game == PARTY ? r->party_teams ? PARTY_MAX / 2 : MAXP : games[r->game]->add_up ? (games[r->game]->max + 1) / 2 : MAXP;
}
static int teams_fit(const Room *r) { return sides(r, 0) <= team_cap(r) && sides(r, 1) <= team_cap(r); } // the teams screen can start (0143): nobody is moved at random
static void random_teams(Room *r) {
    int n = people(r), old = r->split;
    for (int tries = 0; tries < 12; tries++) { // other partners than last time, if possible
        int left = n, blue = n / 2 + (n % 2 ? rnd(&r->m, 2) : 0), mask = 0, all = 0;
        for (int p = 0; p < MAXP; p++) if (in_round(r, p)) {
            r->seat[p].side = rnd(&r->m, left--) < blue;
            blue -= r->seat[p].side;
            mask |= r->seat[p].side << p; all |= 1 << p;
        }
        r->split = mask;
        if (mask != (old & all) && (mask ^ all) != (old & all)) break;
    }
}
#define SIT_SNOW 4 // Walker.sit: on the snow where they are, when every bench is taken
static void sit_down(Room *r, int p) { // someone on a break (0148) sits on a free bench, next to it on the map, with a puff of snow; all taken: on the snow where they are
    Walker *w = &r->walk[p];
    for (int b = 0; b < 3; b++) {
        int used = 0, bx = park_benches[2 * b], by = park_benches[2 * b + 1];
        for (int q = 0; q < MAXP; q++) used |= q != p && on_map(r, q) && r->walk[q].sit == b + 1;
        if (used) continue;
        for (int d = 0; d < 4; d++) if (!wall(bx - dir_x[d], by - dir_y[d])) { // the cell in front of it, facing it
            *w = (Walker){ .cx = bx - dir_x[d], .cy = by - dir_y[d], .face = d, .sit = b + 1, .puff = 30 };
            r->seat[p].rest = 1;
            return;
        }
    }
    w->left = w->step = 0; w->sit = SIT_SNOW; r->seat[p].rest = 1;
}

// How the chosen game is played: 0 everyone for themselves, 1 random teams, 2 choose
static int team_mode(const Room *r) {
    int can = r->game == PARTY || r->endless ? TEAMS_NO : games[r->game]->teams;
    if (can == TEAMS_ALWAYS && games[r->game]->duel && people(r) <= 2) return 0; // Ping Pong (0146): 2 people play plain 1 v 1
    return can == TEAMS_ALWAYS ? r->team_mode == 2 && !games[r->game]->even ? 2 : 1 : can == TEAMS_CAN && people(r) > 2 ? r->team_mode : 0;
}
static void open_game(Room *r, int teams) { // teams: 0 none, 1 random, 2 chosen by hand, 3 the same teams as last time ("Play again", 0134, and a Team Party's games)
    Match *m = &r->m;
    if (teams != 3) drop_extras(r, 0); // playing again keeps the CPU that evened out the teams
    if (teams == 1) random_teams(r);
    if (teams == 1) { even_out(r); spread_people(r); balance(r); } // chosen by hand (2): uneven teams are fine (0132), and no extra CPU (but see .add_up below)
    for (int b = 0; teams >= 2 && b < 2; b++) if (!sides(r, b) && people(r) > 1) { // the host went on without waiting: still at least one on each team
        int skip = rnd(&r->m, people(r)), p = 0;
        while (!in_round(r, p) || skip--) p++;
        r->seat[p].side = b;
    }
    if (teams && games[r->game]->add_up && r->party_at < 0) { limit_teams(r, team_cap(r)); even_up(r, EXTRA_GAME, games[r->game]->max); } // a game that adds up (0142): CPUs even out also teams chosen by hand
                                                                                                                                        // (limit_teams: only when people joined since the teams screen, 0143)
    m->teams = teams != 0;
    m->endless = r->endless && r->party_at < 0;
    m->boss = r->boss; // the host's powers, for a game screen that one person moves on (park.h)
    m->points = 0;
    r->run = (int32_t)(m->seed ^ (uint32_t)r->frame * 2654435761u); r->crew = r->bots = 0;
    m->luck = r->run;
    phase(r, HOWTO);
    m->tick = m->players = m->stars = m->over = 0;
    memset(r->state, 0, sizeof r->state);
    for (int p = 0; p < MAXP; p++) {
        if (in_round(r, p) && !r->seat[p].locked) settle(r, p); // joined during Party Mode
        m->here[p] = in_round(r, p); // not who joined during "starts in 3..." or the teams screen: they play the next one (0145)
        if (m->here[p] && r->party_at >= 0 && !r->seat[p].cpu) r->seat[p].played = 1; // a Team Party's win counts for them
        m->who[p] = pick_order[r->seat[p].cursor]; m->score[p] = m->shown[p] = m->own[p] = 0; m->held[p] = m->pressed[p] = 0; m->lag[p] = 0;
        m->players += m->here[p];
        if (m->here[p]) { r->crew |= 1 << m->who[p]; if (r->seat[p].cpu) r->bots |= 1 << m->who[p]; }
        m->team[p] = m->teams && m->here[p] ? r->seat[p].side : 0;
        r->seat[p].drops = r->seat[p].keep = r->seat[p].mute = 0; r->seat[p].helped = r->seat[p].cpu;
    }
    r->size = m->players;
    not_late(r);
    games[r->game]->start(r->state, m);
}
static void party_teams_again(Room *r) { // Team Party (0142), before each game: the same teams. When people left or came, a CPU still evens them out
    for (int big = 0; big < 2; big++) for (int p = MAXP - 1; p >= 0 && sides(r, big) > sides(r, !big); p--) // a CPU on the bigger team isn't needed any more
        if (r->seat[p].on && r->seat[p].extra == EXTRA_PARTY && r->seat[p].side == big) memset(&r->seat[p], 0, sizeof r->seat[p]);
    if (!sides(r, 0) || !sides(r, 1)) even_out(r); // a whole team left: new teams from those still here
    limit_teams(r, PARTY_MAX / 2); // last resort: more than 5 on a team after people came during the party, no CPU could even them out
    even_up(r, EXTRA_PARTY, PARTY_MAX);
}
static void open_party_game(Room *r) { // games that can be played either way are everyone for themselves (Adam 0132); team-only games in teams. Team Party: every game in the party's teams
    drop_extras(r, 0);
    if (r->party_teams) { party_teams_again(r); next_game(r); open_game(r, 3); return; }
    next_game(r);
    open_game(r, games[r->game]->teams == TEAMS_ALWAYS && !(games[r->game]->duel && people(r) <= 2)); // .duel: 1 v 1 for 2 (0146)
}
static void finish(Room *r) { // places, and Party Mode's points
    static const int8_t prize[4] = { 5, 3, 2, 1 };
    const Match *m = &r->m;
    for (int p = 0; p < MAXP; p++) {
        Seat *s = &r->seat[p];
        s->place = s->gain = 0;
        if (!m->here[p]) continue;
        for (int q = 0; q < MAXP; q++) s->place += m->here[q] && m->score[q] > m->score[p];
        s->gain = together(r) ? clampi(m->stars, 0, 3) : prize[s->place > 3 ? 3 : s->place];
        if (r->party_at >= 0 && !r->party_teams) s->points += s->gain;
    }
    if (team_party(r)) { // the team that won gets 1 point, in a tie both (0142)
        int won[2] = { 0, 0 };
        for (int p = 0; p < MAXP; p++) if (m->here[p] && !r->seat[p].place) won[m->team[p] & 1] = 1;
        for (int b = 0; b < 2; b++) r->tally[b] += won[b];
        for (int p = 0; p < MAXP; p++) { Seat *s = &r->seat[p]; s->gain = m->here[p] && won[m->team[p] & 1]; s->points += s->gain; }
    }
    phase(r, RESULT);
}
static int decide(const Room *r) { return team_party(r) && r->party_at + 1 >= lengths[r->party] && r->tally[0] == r->tally[1] && r->decider < DECIDERS; } // on a Team Party's results: a Decider comes next (0142)
enum { LEFT_US = 1, REMOVED, CPU_PLAYS, IS_BACK, WITHOUT, NOT_ENOUGH, UNEVEN, JOINED, TOO_MANY, NO_FIT, ON_BREAK, GOES_ON }; // Room.news, see news_what
static void to_lobby(Room *r) { // back to the park: everyone in a ring round the cabinet, and nobody has it open (0145)
    r->again = 1; // the choice on the results starts at "Play again" again
    if (r->party_at >= 0) { r->game = PARTY; r->endless = 0; }
    r->party_at = -1;
    r->focus = 0; // Start!: once more
    r->picking = r->picker = r->starting = r->sure = 0;
    not_late(r);
    drop_extras(r, 1); // also the CPU that evened out a Team Party
    phase(r, LOBBY);
    ring_up(r);
}
int again_fits(const Room *r) { // else "Play again" is gray (0145). Not counting the CPUs that only evened out this game's teams: play_again() makes room with them
    int n = 0;
    for (int p = 0; p < MAXP; p++) n += r->seat[p].on && r->seat[p].extra != EXTRA_GAME;
    return people(r) >= least(choice(r)) && n <= lobby_size(r->game);
}
static void play_again(Room *r) { // "Play again" (0134): the same game with the same people, CPUs, teams and settings. Someone who left is missing, someone new joins in
    int moved = people(r) != r->size, shuffle; // someone left or joined on the way: random teams are made even again (0132), as at the start
    for (int p = 0; p < MAXP; p++) moved |= r->seat[p].on && !r->m.here[p];
    shuffle = moved && r->m.teams && team_mode(r) != 2;
    if (shuffle) drop_extras(r, 0); // the CPU that evened out the old teams makes room
    if (people(r) < least(choice(r)) || people(r) > lobby_size(r->game)) { r->news = people(r) < least(choice(r)) ? NOT_ENOUGH : TOO_MANY; r->news_at = r->frame; to_lobby(r); return; } // the news says why they are back in the park
    if (shuffle) { even_out(r); spread_people(r); balance(r); }
    if (r->m.teams && games[r->game]->even && sides(r, 0) != sides(r, 1)) { r->news = NO_FIT; r->news_at = r->frame; to_lobby(r); return; } // Curling: never uneven
    if (games[r->game]->duel) { // Ping Pong (0146): 2 people play 1 v 1, more in teams. When that changed on the way: random teams, or 1 v 1 without the CPU that evened them out
        int real = people(r);
        for (int p = 0; p < MAXP; p++) real -= r->seat[p].on && r->seat[p].extra == EXTRA_GAME;
        if ((real > 2) != !!r->m.teams) { open_game(r, real > 2); return; }
    }
    open_game(r, r->m.teams ? 3 : 0);
}

static int on_tab(int c, int tab) {
    if (c == PARTY || tab == TAB_ALL) return tab == TAB_ALL;
    if (c & ENDLESS) return tab == TAB_ENDLESS;
    const GameDef *d = games[c];
    return tab == TAB_VERSUS ? !d->together && (d->teams != TEAMS_ALWAYS || d->duel) : tab == TAB_TEAMS ? d->teams != TEAMS_NO : tab == TAB_TOGETHER && d->together;
}
int grid_list(int tab, int here, int *out) {
    int n = 0;
    for (int i = -1; i < 2 * game_count; i++) { // Party Mode, the games, the endless ones
        int c = i < 0 ? PARTY : i < game_count ? i : (i - game_count) | ENDLESS;
        const Endless *e = i < 0 ? NULL : games[PLAIN(c)]->endless;
        if (c & ENDLESS ? !e : e && e->only) continue;
        if (n < 48 && on_tab(c, tab) && lobby_size(c) >= here && (here != 1 || least(c) == 1)) out[n++] = c;
    }
    return n;
}
static int grid_find(const int *list, int n, int c) { int at = 0; while (at < n && list[at] != c) at++; return at < n ? at : 0; }
int grid_move(int tab, int here, int c, int press) { // 4 in a row
    int list[48], n = grid_list(tab, here, list), at = grid_find(list, n, c), end = (n - 1) / 4 * 4;
    if (!n) return c;
    if (press & BTN_LEFT) at = (at + n - 1) % n;
    else if (press & BTN_RIGHT) at = (at + 1) % n;
    else if (press & BTN_UP) at = at < 4 ? end + at : at - 4;
    else if (press & BTN_DOWN) at = at >= end ? at % 4 : at + 4;
    return list[at < n ? at : n - 1];
}
int fit(const Room *r) { int n = humans(r); return n > 1 ? n : 0; } // alone in the room: the others may still come, or CPUs
static int wishes(const Room *r, int c) { int mask = 0; for (int p = 0; p < MAXP; p++) mask |= (r->seat[p].on && !r->seat[p].cpu && r->seat[p].wish == c + 1) << p; return mask; }
int top_wish(const Room *r) { // the choice most people want, of those that fit. -1: none
    int list[48], n = grid_list(TAB_ALL, fit(r), list), best = -1, most = 0;
    for (int i = 0; i < n; i++) { int k = __builtin_popcount(wishes(r, list[i])); if (k > most) { most = k; best = list[i]; } }
    return best;
}
static void wish(Room *r, int p, int b) {
    int list[48], n = grid_list(TAB_ALL, 0, list), c = (b & 31) | (b & 32 ? ENDLESS : 0);
    if (b == NO_WISH) r->seat[p].wish = 0;
    for (int i = 0; i < n; i++) if (list[i] == c) r->seat[p].wish = c + 1;
}
static void played(Room *r, int c) { for (int p = 0; p < MAXP; p++) if (r->seat[p].wish == c + 1) r->seat[p].wish = 0; }
static int fill_to(const Room *r) { return lobby_size(r->game); } // R among the CPUs: as many as fit
// The picker's buttons at the cabinet: start, pick a game, CPUs, and sometimes how long (Party Mode) or which teams
static int buttons(const Room *r) {
    int can = r->game == PARTY || r->endless ? TEAMS_NO : games[r->game]->teams;
    if (can == TEAMS_ALWAYS && games[r->game]->even) return 3; // always random, even teams: nothing to change
    return r->game == PARTY || (can == TEAMS_ALWAYS && team_mode(r)) || (can == TEAMS_CAN && people(r) > 2) ? 4 : 3; // team_mode: .duel with 2 people has no teams (0146)
}
static int can_start(const Room *r) { return people(r) >= least(choice(r)) && people(r) <= lobby_size(r->game) && choosing(r) < 0; }
static void start_game(Room *r, int p) { // Start! at the cabinet: "GAME starts in 3..." on every map first (0145)
    if (r->timer < 30) return; // a second tap of the button that opened the lobby
    if (!can_start(r)) { sfx(&r->m, SFX_MISS, p); return; }
    sfx(&r->m, SFX_CONFIRM, EVERYONE);
    r->starting = 180;
}
static void launch(Room *r) { // after the 3 seconds: everyone in the room plays, the picker has the host's powers for this game
    if (r->picker) r->boss = r->picker - 1; // a picker who left during the 3 seconds: the boss already passed on (keep_boss, 0148)
    r->picker = 0;
    for (int p = 0; p < MAXP; p++) if (in_round(r, p) && !r->seat[p].locked) settle(r, p);
    if (r->game == PARTY) {
        r->party_at = r->used = r->decider = r->tally[0] = r->tally[1] = 0;
        for (int p = 0; p < MAXP; p++) r->seat[p].points = r->seat[p].played = 0;
        if (r->party_teams) random_teams(r); // Team Party (0142): the teams are made once, here. Choose teams: a fair start, then everyone moves
        if (r->party_teams == 2) { phase(r, TEAMS); r->pick = r->boss; } else open_party_game(r);
    } else if (team_mode(r) == 2) { random_teams(r); phase(r, TEAMS); r->pick = r->boss; } // a fair start, then everyone moves. pick: the boss's cursor there, a seat
    else open_game(r, team_mode(r));
}
static void cabinet(Room *r, int me, int press) { // the picker's buttons: the old host's menu (0145)
    Match *m = &r->m;
    if (r->starting) { if (press & BTN_B) { r->starting = 0; not_late(r); sfx(m, SFX_BACK, EVERYONE); } return; } // only B: they changed their mind
    if (r->picking == 3) { // Party Mode's settings (0142): Up/Down a row, Left/Right its value: how many games, and the teams. A or B: done
        int step = press & BTN_LEFT ? 2 : press & BTN_RIGHT ? 1 : 0;
        if (press & (BTN_UP | BTN_DOWN)) { r->pick = !r->pick; sfx(m, SFX_SELECT, me); }
        else if (step && !r->pick) { r->party = (r->party + step) % 3; sfx(m, SFX_SELECT, EVERYONE); }
        else if (step) { r->party_teams = (r->party_teams + step) % 3; sfx(m, SFX_SELECT, EVERYONE); }
        else if (press & (BTN_A | BTN_B)) { r->picking = 0; sfx(m, press & BTN_A ? SFX_CONFIRM : SFX_BACK, me); }
        return;
    }
    if (r->picking == 2) { // up among the characters, to switch CPUs on and off
        if (r->last[me] & BTN_TAB) { // R: as many CPUs as fit, L: none
            int done = 0;
            if (!(press & BTN_TAB)) return;
            if (r->last[me] & BTN_RIGHT) while (people(r) < fill_to(r) && add_cpu(r, r->pick)) done = 1;
            else for (int p = 0; p < MAXP; p++) if (r->seat[p].on && r->seat[p].cpu) { vanish(r, p); memset(&r->seat[p], 0, sizeof r->seat[p]); done = 1; }
            sfx(m, !done ? SFX_MISS : r->last[me] & BTN_RIGHT ? SFX_DOOR : SFX_BACK, done ? EVERYONE : me);
            return;
        }
        int at = grid_who(r->pick, press), c = cpu_as(r, r->pick);
        if (press & BTN_B || (press & BTN_DOWN && r->pick > 4)) { r->picking = 0; r->focus = people(r) >= least(choice(r)) ? 0 : 2; sfx(m, SFX_BACK, me); }
        else if (press & BTN_UP && r->pick < 5) return;
        else if (at != r->pick) { r->pick = at; sfx(m, SFX_SELECT, me); }
        else if (!(press & BTN_A)) return;
        else if (c >= 0) { vanish(r, c); memset(&r->seat[c], 0, sizeof r->seat[c]); sfx(m, SFX_BACK, EVERYONE); }
        else if (taken(r, r->pick, -1) || people(r) >= lobby_size(r->game) || !add_cpu(r, r->pick)) sfx(m, SFX_MISS, me);
        else sfx(m, SFX_DOOR, EVERYONE);
        return;
    }
    if (r->picking) {
        if (r->last[me] & BTN_TAB) { // L and R
            if (press & BTN_TAB) { r->tab = (r->tab + (r->last[me] & BTN_LEFT ? TABS - 1 : 1)) % TABS; r->pick = PARTY; sfx(m, SFX_SELECT, me); } // PARTY: the first game of any tab
            press = 0;
        }
        int now = grid_move(r->tab, 0, r->pick, 0), at = grid_move(r->tab, 0, now, press); // every game: the ones that don't fit are gray (0145)
        r->pick = at;
        if (at != now) sfx(m, SFX_SELECT, me);
        else if (press & BTN_B) { r->picking = 0; sfx(m, SFX_BACK, me); }
        else if (press & BTN_A && !room_fits(r, at)) sfx(m, SFX_MISS, me); // too many people for it
        else if (press & BTN_A) {
            choose(r, at);
            if (r->tab == TAB_TEAMS && !r->team_mode) r->team_mode = 1; else if (r->tab == TAB_VERSUS) r->team_mode = 0;
            r->picking = r->focus = 0; sfx(m, SFX_CONFIRM, EVERYONE);
        }
        return;
    }
    int n = buttons(r), step = press & BTN_LEFT ? n - 1 : press & BTN_RIGHT ? 1 : 0;
    if (r->focus >= n) r->focus = 0;
    if (press & BTN_B) { r->picker = 0; sfx(m, SFX_BACK, me); } // closed: the next one to come may pick
    else if (press & BTN_UP || (press & BTN_A && r->focus == 2)) { r->picking = 2; r->pick = 5; while (r->pick < 9 && taken(r, r->pick, -1)) r->pick++; sfx(m, SFX_SELECT, me); }
    else if (step) { r->focus = (r->focus + step) % n; sfx(m, SFX_SELECT, me); }
    else if (!(press & BTN_A)) return;
    else if (!r->focus) start_game(r, me);
    else if (r->focus == 1) { r->picking = 1; r->pick = choice(r); int list[48], n = grid_list(r->tab, 0, list); if (!n || list[grid_find(list, n, r->pick)] != r->pick) r->tab = TAB_ALL; sfx(m, SFX_CONFIRM, me); }
    else {
        if (r->game == PARTY) { r->picking = 3; r->pick = 0; sfx(m, SFX_CONFIRM, me); return; } // its settings (0142)
        else r->team_mode = games[r->game]->teams == TEAMS_ALWAYS ? 3 - team_mode(r) : (team_mode(r) + 1) % 3;
        sfx(m, SFX_SELECT, EVERYONE);
    }
}
int grid_who(int at, int press) { // 5 in a row
    if (press & BTN_LEFT) at = at % 5 ? at - 1 : at + 4;
    if (press & BTN_RIGHT) at = at % 5 < 4 ? at + 1 : at - 4;
    return press & (BTN_UP | BTN_DOWN) ? (at + 5) % 10 : at;
}
static void tell(Room *r, int what, int p) { r->news = what; r->news_who = pick_order[r->seat[p].cursor]; r->news_at = r->frame; }
// Everyone on the park map (0145), in every phase: choosing a character, walking, at the cabinet. Who plays the game that is on isn't here
static void map_step(Room *r, const uint16_t *press, const uint16_t *held) {
    if (r->glow && !--r->glow) r->deer = 0;
    if (r->poof) r->poof--;
    if (r->phase == LOBBY && !r->starting) not_late(r); // the start was called off: who joined meanwhile plays the next one
    int quiet = r->phase != LOBBY && r->phase != RESULT && r->phase != PODIUM; // a game is on: who joins hears their own sounds, the others hear their game
    for (int p = 0; p < MAXP; p++) {
        Seat *s = &r->seat[p];
        Walker *w = &r->walk[p];
        if (w->puff < 0) w->puff++; // the puff someone left in
        if (on_map(r, p)) fly(r, p);
        else { if (w->splat) w->splat--; if (w->ball < 0) w->ball++; else w->ball = 0; } // off the map: a snowball in the air is gone, one on the snow melts as usual
        if (!s->on || (r->phase != LOBBY && (r->phase == TEAMS ? !s->late : r->m.here[p]))) continue; // who plays, or is on the teams screen
        if (!s->locked) { // "Who are you?": only free characters, or a CPU's (it goes)
            if (s->cpu) continue;
            int c = grid_who(s->cursor, press[p]);
            s->wait += s->wait < 600;
            if (c != s->cursor) { s->cursor = c; sfx(&r->m, SFX_SELECT, p); }
            if (press[p] & BTN_A && r->phase == LOBBY) give_way(r, c, p);
            if (press[p] & BTN_A && taken(r, c, p)) sfx(&r->m, SFX_MISS, p);
            else if (press[p] & BTN_A) { s->locked = 1; sfx(&r->m, SFX_CONFIRM, p); } // only theirs: everyone hears the door when they appear
            continue;
        }
        if (s->shown != 1) { if (!s->shown && !s->cpu && p) tell(r, JOINED, p); appear(r, p); sfx(&r->m, SFX_DOOR, quiet ? p : EVERYONE); } // one sound for everyone per join, never over a game
        if (s->cpu) { if (r->phase == LOBBY) wander(r, p); continue; }
        if (s->stand) { if (!w->sit) sit_down(r, p); continue; } // on a break, or a CPU plays for them: they sit on a bench until they are back (0148)
        if (r->picker == p + 1) cabinet(r, p, press[p]);
        else if (w->sit) { if (press[p] & (BTN_A | BTN_B | 15)) { w->sit = 0; sfx(&r->m, SFX_LAND, p); } } // any button stands them up
        else if (press[p] & BTN_A && !w->left) act(r, p);
        else walk(r, p, held[p]);
    }
    if (r->phase != LOBBY || !r->starting) return;
    if (!can_start(r)) { r->starting = 0; not_late(r); sfx(&r->m, SFX_MISS, EVERYONE); } // too few are left for the game (who joins now waits: they never call it off, 0145; the picker who leaves doesn't either, 0148)
    else if (!--r->starting) launch(r);
}
static void howto(Room *r, const uint16_t *press) {
    for (int p = 0; p < MAXP; p++) {
        Seat *s = &r->seat[p];
        int b = r->timer > 20 ? press[p] : 0, was = s->page, ok = s->ready;
        if (!s->on || s->cpu || s->stand || !r->m.here[p]) continue; // who joined now is on the map: their A throws snowballs
        if (b & BTN_A) { s->ready |= s->page; s->page = 1; }
        else if (b & BTN_B) { if (ok) s->ready = 0; else s->page = 0; }
        else if (b & (BTN_LEFT | BTN_RIGHT)) s->page = b & BTN_RIGHT ? 1 : 0;
        if (s->ready > ok) sfx(&r->m, SFX_CONFIRM, p); else if (s->ready < ok) sfx(&r->m, SFX_BACK, p); else if (s->page != was) sfx(&r->m, SFX_SELECT, p);
    }
    if (!waits(r) && r->timer > 40) phase(r, COUNT);
}

static int movable(const Room *r, int p) { return p >= 0 && p < MAXP && in_round(r, p) && (p == r->boss || r->seat[p].cpu || r->seat[p].stand); } // by the boss on the teams screen: themselves and the CPUs
static int team_row(const Room *r, int p) { int k = r->seat[p].side * MAXP; for (int q = 0; q < p; q++) k += in_round(r, q) && r->seat[q].side == r->seat[p].side; return k; } // red's people, then blue's, as on the screen
static int next_movable(const Room *r, int at, int step) { // the one above (-1) or below (1) on the screen, round and round
    int best = -1, far = -1, here = team_row(r, at);
    for (int p = 0; p < MAXP; p++) if (movable(r, p) && p != at) {
        int d = (team_row(r, p) - here) * step;
        if (d > 0 && (best < 0 || d < (team_row(r, best) - here) * step)) best = p;
        if (d < 0 && (far < 0 || d < (team_row(r, far) - here) * step)) far = p;
    }
    return best >= 0 ? best : far >= 0 ? far : at;
}
static int cpu_buttons(const Room *r, int p) { const GameDef *d = games[r->game]; return (d->cpu ? d->cpu(r->state, &r->m, p) : d->demo(r->state, &r->m, p, -1)) & GAME_KEYS; }

// The first frame that A counts on a result or the podium: everything on it has been shown, and games played by tapping A are over
static int readable(const Room *r) { return r->phase == PODIUM ? 180 : 30 + (together(r) ? 60 : 8 * count_here(&r->m)); }

#define MUTED (BTN_A | BTN_B | BTN_L | BTN_R | BTN_X | BTN_Y)
static void stand_in(Room *r, int p) { Seat *s = &r->seat[p]; if (!s->on || s->cpu || s->stand) return; s->stand = s->ready = 1; s->keep = s->mute = 0; tell(r, CPU_PLAYS, p); sfx(&r->m, SFX_DOOR, EVERYONE); }
static void take_break(Room *r, int p) { // 0148: "Take a break", or the picker puts them on one: a CPU plays for them, on the map they sit on a bench. Also when a CPU already plays for them
    Seat *s = &r->seat[p];                // (a lost connection, "Don't wait"): from now on only their button brings them back (Seat.brk)
    if (!s->on || !s->locked || s->cpu || s->brk) return;
    stand_in(r, p); s->brk = 1; tell(r, ON_BREAK, p);
}
static void back(Room *r, int p) { // any button after a break or a CPU that played for them (0127, 0148): they are back
    Seat *s = &r->seat[p];
    s->stand = s->ready = s->page = s->brk = 0; s->mute = MUTED;
    if (s->rest) { s->rest = 0; r->walk[p].sit = 0; } // they stand up next to the bench they were put on
    tell(r, IS_BACK, p); sfx(&r->m, SFX_DOOR, EVERYONE);
}
static void thaw(Room *r, const uint16_t *held) { // after a pause A, B, L, R, X and Y never do anything by surprise: one that went down during it doesn't count until it's let go, and a shot that was charging waits until its button is pressed again
    for (int p = 0; p < MAXP; p++) { Seat *s = &r->seat[p]; int was = s->cpu || s->stand ? 0 : r->m.held[p] & MUTED; s->mute = held[p] & MUTED & ~was; s->keep = games[r->game]->charge ? was & (BTN_A | BTN_B) : 0; }
}
static int few(const Room *r) { return count_here(&r->m) < (r->m.endless ? games[r->game]->endless->min : 2); } // too few people left to play
static int lopsided(const Room *r) { return r->m.teams && (!team_count(&r->m, 0) || !team_count(&r->m, 1)); } // a whole team left before GO: the game can't start
static int frozen(Room *r, const uint16_t *press, const uint16_t *held) { // the pause, for everyone the same
    int before = r->wait;
    r->wait = 0;
    for (int p = 0; p < MAXP; p++) {
        Seat *s = &r->seat[p];
        if (!s->on || s->cpu) continue;
        if (r->m.here[p] && !s->stand && r->gone >> p & 1 && r->phase != FINISH) {
            if (!(before >> p & 1) && !r->excuse && s->drops < 3) s->drops++;
            if (s->drops > 2) stand_in(r, p); else r->wait |= 1 << p;
        }
        if (press[p] & BTN_PAUSE && !r->pause && r->m.here[p]) { r->pause = p + 1; sfx(&r->m, SFX_SELECT, EVERYONE); }
        else if (press[p] & BTN_GO && (p == r->boss || r->pause == p + 1)) r->pause = 0;
    }
    if (r->pause && (!r->m.here[r->pause - 1] || r->seat[r->pause - 1].stand)) r->pause = 0;
    if (r->wait | r->pause) { r->thaw = 136; return 1; }
    if (!r->thaw) return 0;
    if (r->phase != PLAY || few(r)) { if (r->phase == COUNT) r->timer = 1; r->thaw = 0; return 0; } // 3-2-1 starts again
    if (--r->thaw % 45 == 0) sfx(&r->m, r->thaw ? SFX_COUNTDOWN : SFX_GO, EVERYONE);
    if (!r->thaw) thaw(r, held);
    return r->thaw;
}

static int fine(const Room *r, int p) { const Seat *s = &r->seat[p]; return s->on && !s->cpu && !s->stand && (!(r->gone >> p & 1) || r->excuse); } // can decide things: here, and no CPU plays for them. Everyone silent because the room starter's Wi-Fi dropped (excuse): nobody loses anything
static int playing(const Room *r, int p) { return r->phase == LOBBY || (r->phase == TEAMS ? !r->seat[p].late : r->m.here[p]); } // in the game that is on, if one is
static void keep_boss(Room *r) { // the host's powers pass to the next person by seat when the boss drops or leaves (0145): one who plays this game. The room starter is never gone
    int was = r->boss;
    if (fine(r, was) && playing(r, was)) return;
    for (int k = 1; k <= 2 * MAXP; k++) { int p = (was + k) % MAXP; if (fine(r, p) && (k > MAXP || playing(r, p))) { r->boss = p; break; } }
    if (!fine(r, r->boss)) r->boss = 0;
    if (r->boss != was) { r->sure = 0; if (again_fits(r)) r->again = 1; } // the new one chooses for themselves, from "Play again" (0145)
    if (r->picker && (!fine(r, r->picker - 1) || !on_map(r, r->picker - 1))) r->picker = 0; // the picker left, dropped, took a break or chose another character: the cabinet is free.
                                                                                          // During "starts in 3..." the game starts anyway (0148): everyone agreed, and the boss passed on above
}
static void command(Room *r, int p, int cmd) { // BTN_CMD from someone's Miyoo
    if (cmd == CMD_WHO && on_map(r, p) && (!r->starting || r->seat[p].late)) { // never during "starts in 3...": only the picker's B calls it off (0145)
        vanish(r, p); r->seat[p].locked = r->seat[p].wait = 0; r->seat[p].shown = 2; if (r->picker == p + 1) r->picker = r->starting = 0; sfx(&r->m, SFX_BACK, p); }
    if (cmd == CMD_TREE && on_map(r, p) && r->picker != p + 1) { appear(r, p); sfx(&r->m, SFX_DOOR, p); }
    if (cmd == CMD_BREAK) take_break(r, p); // START > Take a break (0148), on the map and in games
}
int parked(const Room *r, int p) { const Seat *s = &r->seat[p]; return s->on && !s->cpu && (r->phase == LOBBY ? !r->starting || s->late : r->phase == TEAMS ? s->late : !r->m.here[p]); } // not in the game that is on, or starts now
// 0148: a picker who is using the cabinet is never interrupted, but after IDLE_CABINET frames without a button from them anyone else at the cabinet may hold A to go on for them.
// The same for the boss on every screen that waits for them, after IDLE_BOSS frames: the how-to and the teams screen (when someone isn't ready), a pause, the results and Party Mode's pages
int can_take(const Room *r, int p) {
    if (p < 0 || p >= MAXP || !fine(r, p) || r->idle_of != (r->phase == LOBBY ? r->picker : r->boss + 1)) return 0;
    if (r->phase == LOBBY) return r->picker && r->picker != p + 1 && !r->starting && r->idle >= IDLE_CABINET && at_cabinet(r, p);
    if (p == r->boss || !playing(r, p) || r->idle < ((r->phase == HOWTO || r->phase == TEAMS) && r->seat[r->boss].ready ? IDLE_READY : IDLE_BOSS)) return 0; // a ready boss waits like everyone else: longer
    if (in_game(r)) return (r->wait | r->pause) != 0;
    if (r->phase == HOWTO || r->phase == TEAMS) return waits(r) && r->seat[p].ready && (r->phase == HOWTO || teams_fit(r));
    return (r->phase == RESULT || r->phase == PODIUM) && r->timer >= readable(r) && !r->sure;
}
static int take_over(Room *r, int p) { // CMD_TAKE: p goes on for them ("Adam goes on for Charly"). Returns an order to carry out now
    int was = r->phase == LOBBY ? r->picker - 1 : r->boss, go = 0;
    r->boss = p; r->idle = 0;
    if (r->phase == LOBBY) { r->picker = p + 1; r->picking = r->focus = 0; } // the cabinet's first page
    else if (in_game(r)) { for (int q = 0; q < MAXP; q++) if (r->wait >> q & 1) stand_in(r, q); r->pause = 0; } // a CPU plays for whom it waited for, like the boss's "A CPU plays for"
    else if (r->phase == HOWTO || r->phase == TEAMS) { for (int q = 0, slow = waits(r); q < MAXP; q++) if (slow >> q & 1 && q != p) stand_in(r, q); go = ORDER_GO; } // like the boss's held A: a CPU plays for who isn't ready (0148)
    else r->seat[p].ready = 1; // the results and Party Mode's pages: on, with the choice that shows ("Play again" first)
    tell(r, GOES_ON, p); r->news_by = pick_order[r->seat[was].cursor];
    sfx(&r->m, SFX_CONFIRM, EVERYONE);
    return go;
}

void room_step(Room *r, const Row *row) {
    Match *m = &r->m;
    uint16_t press[MAXP], held[MAXP], next[MAXP], cmd[MAXP];
    int order = row->order & 0xF0, who = row->order & 15;
    m->clock = r->frame++;
    r->timer++;
    for (int p = 0; p < MAXP; p++) {
        Seat *s = &r->seat[p];
        int on = row->present >> p & 1;
        held[p] = on ? row->in[p] : 0;
        if (on && (!s->on || s->cpu)) {
            int like = held[p] % 10, move = s->cpu && r->phase == LOBBY && !r->starting, was = s->cursor;
            if (s->cpu) { // a person takes a CPU's seat (0145: a room is only full with 10 people): the CPU leaves with a puff of snow, also from the game that is on
                const Walker *w = &r->walk[p];
                if (on_map(r, p)) { r->poof = 30; r->poof_x = w->cx * 16 + 8 - dir_x[w->face] * w->left / 10; r->poof_y = w->cy * 16 + 16 - dir_y[w->face] * w->left / 10; }
                m->here[p] = 0; // the person plays the next game
            }
            memset(s, 0, sizeof *s);
            s->late = (r->phase == LOBBY && r->starting) || r->phase == TEAMS; // the start goes on without them (0145)
            s->side = sides(r, 0) > sides(r, 1);
            s->on = 1;
            for (int c = 0; c < 10; c++) if (pick_order[c] == like) s->cursor = c;
            if (r->phase == LOBBY) give_way(r, s->cursor, p);
            s->locked = !taken(r, s->cursor, p);
            if (move && !(s->cursor == was && s->locked)) add_cpu(r, was); // the CPU that sat here moves over to a free seat if there is one, unless they are that character
            held[p] = r->last[p] = 0xFFFF; // nothing counts as pressed until they let go. No sound yet: the door when they appear on the map (map_step)
        } else if (!on && s->on && !s->cpu) {
            if (s->locked) tell(r, order == ORDER_REMOVE ? REMOVED : LEFT_US, p);
            vanish(r, p);
            s->on = s->locked = s->stand = s->brk = s->shown = m->here[p] = 0; sfx(m, SFX_BACK, EVERYONE);
            if (r->kick == p + 1) r->kick = 0;
        }
        cmd[p] = 0;
        if (IS_CMD(held[p])) { // a command, never buttons. From someone a CPU plays for (but "Take a break" and going on for someone): they are back first
            cmd[p] = held[p] != r->last[p] ? held[p] : 0; r->last[p] = held[p]; held[p] = press[p] = 0;
            if (cmd[p] && s->on && s->stand && cmd[p] != CMD_BREAK && cmd[p] != CMD_TAKE && cmd[p] != CMD_ALIVE) back(r, p);
            continue;
        }
        press[p] = held[p] & ~(IS_CMD(r->last[p]) ? 0 : r->last[p]);
        r->last[p] = held[p];
        if (held[p] == 0xFFFF) held[p] = 0;
        if (s->stand && !(row->away >> p & 1) && (press[p] || (r->gone >> p & 1 && !s->brk))) { back(r, p); press[p] = 0; } // they picked it up (any button, 0148), or connected again: not after a break (Seat.brk)
        if (held[p] >= BTN_WISH) { if (s->on && (r->phase == LOBBY || on_map(r, p))) wish(r, p, held[p]); held[p] = press[p] = r->last[p] = 0; } // never a button, also when the game has just started
    }
    r->gone = row->away & row->present;
    r->excuse = row->order & ORDER_MINE ? 180 : r->excuse - (r->excuse > 0); // before keep_boss(): the room starter's own drop never moves the powers
    keep_boss(r);
    int from = 0; // who gave the order: the room starter's Miyoo (Row.order), or the boss's command
    for (int p = 0; p < MAXP; p++) { // the boss's orders come as commands when the boss isn't the room starter
        if (cmd[p] == CMD_TAKE) { if (can_take(r, p)) { int go = take_over(r, p); if (go && !order) { order = go; from = p; } } } // 0148: held A, after a long time without a button from them
        else if (cmd[p] & 0xF00) command(r, p, cmd[p]);
        else if (cmd[p] && p == r->boss && !order && r->phase != LOBBY) { order = cmd[p] & 0xF0; who = cmd[p] & 15; from = p; if (r->pause == p + 1) r->pause = 0; } // on the park map nobody has special powers (0145). The order comes instead of the boss's Continue (core.c, close_menu)
        else if (cmd[p] && r->phase == LOBBY && r->picker == p + 1 && !order && (cmd[p] & 0xF0) == ORDER_CPU) { order = ORDER_CPU; who = cmd[p] & 15; from = p; } // ... but the picker may put someone on a break (0148)
    }
    { // 0148: how long whoever moves things on now (the picker at the cabinet, else the boss) has pressed nothing. In a game only a pause counts
        int d = r->phase == LOBBY ? r->picker - 1 : r->boss;
        if (d + 1 != r->idle_of || (d >= 0 && (press[d] || cmd[d])) || (in_game(r) && !(r->wait | r->pause))) r->idle = 0;
        else r->idle += r->idle < 1 << 20;
        r->idle_of = d + 1;
    }
    if (order == ORDER_REMOVE && (who || r->server) && who < MAXP && r->seat[who].on && !r->seat[who].cpu && !(row->order & 0xF0)) r->kick = who + 1; // the room starter's Miyoo takes them out (core.c), on a Park server the server (net.c). Never a Miyoo host itself
    if (order == ORDER_LOBBY && r->phase == PLAY && m->endless) { m->over = 1; r->pause = r->thaw = 0; phase(r, FINISH); return; } // the score so far counts
    if (order == ORDER_LOBBY && r->phase != LOBBY) { to_lobby(r); return; }
    if (order == ORDER_CPU && who < MAXP && r->phase == LOBBY) { if (r->picker == from + 1 && on_map(r, who)) take_break(r, who); } // the picker puts someone on the map on a break (0148), never anything more
    else if (order == ORDER_CPU && who < MAXP) stand_in(r, who); // also for the room starter (seat 0): they walked off, the room stays open. Their next button ends it
    if (order == ORDER_WITHOUT && who < MAXP && m->here[who] && (r->phase == HOWTO || in_game(r))) { m->here[who] = r->seat[who].stand = r->seat[who].brk = 0; tell(r, WITHOUT, who); }
    if (order == ORDER_GO && r->phase != LOBBY && !in_game(r) && (r->phase != TEAMS || teams_fit(r))) for (int p = 0, slow = waits(r); p < MAXP; p++) if (slow >> p & 1 && p != r->boss) { r->seat[p].ready = 1; if (r->phase == HOWTO || r->phase == TEAMS) stand_in(r, p); } // a CPU plays for whom it skips (0148), until their next button
    map_step(r, press, held); // also while a game is paused
    if (in_game(r) && frozen(r, press, held)) { r->timer--; return; }
    int last = r->phase == RESULT || r->phase == PODIUM, early = r->phase == HOWTO || r->timer < (last ? readable(r) : 21), choose = can_again(r), boss = r->boss, b = press[boss];
    for (int p = 0; p < MAXP; p++) if (press[p] & (last ? BTN_A | BTN_B : BTN_A) && !early && !choose && !on_map(r, p)) r->seat[p].ready = 1;
    if (choose && !early) { // only the boss chooses "Play again" or "Back to the park" with Left/Right, then A asks again, because it is for everyone (0145). B: choose again
        if (b & BTN_B && r->sure) { r->sure = 0; sfx(m, SFX_BACK, boss); }
        else if (b & BTN_A && r->sure) r->seat[boss].ready = 1;
        else if (b & BTN_A) { r->sure = 1; sfx(m, SFX_CONFIRM, boss); }
        else if (b & (BTN_LEFT | BTN_RIGHT) && !r->sure && again_fits(r)) { r->again = !r->again; sfx(m, SFX_SELECT, EVERYONE); }
    }
    int go = !waits(r) && !early;
    switch (r->phase) {
    case LOBBY: break; // map_step()
    case TEAMS: { // everyone chooses a side; the boss also moves the CPUs (Up/Down picks one). Uneven is fine, but nobody alone on no team (0132)
        if (!movable(r, r->pick)) r->pick = boss;
        if (!teams_fit(r)) { // too many on a team for the CPUs to even out (.add_up, Team Party): the boss can't be ready or go on until someone moves (0143)
            if ((b & BTN_A && !early) || order == ORDER_GO) { tell(r, UNEVEN, boss); sfx(m, SFX_MISS, boss); }
            r->seat[boss].ready = 0; // so no hold-to-go bar either
        }
        if (b & (BTN_UP | BTN_DOWN)) { int was = r->pick; r->pick = next_movable(r, r->pick, b & BTN_UP ? -1 : 1); if (r->pick != was) sfx(m, SFX_SELECT, boss); }
        for (int p = 0; p < MAXP; p++) {
            Seat *s = &r->seat[p];
            if (!in_round(r, p) || s->cpu || s->stand) continue; // who joined now is on the map (0145)
            Seat *t = p != boss ? s : &r->seat[r->pick]; // the boss moves whoever the cursor is on
            int to = press[p] & BTN_LEFT ? 0 : press[p] & BTN_RIGHT ? 1 : t->side;
            if (to != t->side) { t->side = to; s->ready = 0; sfx(m, SFX_SELECT, p); } // only who pressed: with 10 people the ticks never stop
            if (press[p] & BTN_B) s->ready = 0;
        }
        if (people(r) < 2) to_lobby(r);
        else if (r->party_at < 0 && people(r) > lobby_size(r->game)) { r->news = TOO_MANY; r->news_at = r->frame; to_lobby(r); } // someone joined: the room doesn't fit the game any more (0145)
        else if (teams_fit(r) && (order == ORDER_GO || (!waits(r) && !early && sides(r, 0) && sides(r, 1)))) { if (r->party_at >= 0) open_party_game(r); else open_game(r, 2); } // a Team Party's teams, for all its games
        break;
    }
    case HOWTO: if (few(r) || lopsided(r)) { r->news = NOT_ENOUGH; r->news_at = r->frame; to_lobby(r); } else howto(r, press); break; // everyone else left: no how-to, 3-2-1 and results for one
    case COUNT:
        if (few(r) || lopsided(r)) { r->news = NOT_ENOUGH; r->news_at = r->frame; to_lobby(r); break; }
        if (r->timer % 45 == 1 && r->timer < 135) sfx(m, SFX_COUNTDOWN, EVERYONE);
        if (r->timer >= 135) { sfx(m, SFX_GO, EVERYONE); played(r, choice(r)); played(r, r->game | (m->endless ? ENDLESS : 0)); phase(r, PLAY); } // also the games of Party Mode
        break;
    case PLAY:
        for (int p = 0; p < MAXP; p++) {
            Seat *s = &r->seat[p];
            int bot = m->here[p] && (s->cpu || s->stand), now = !m->here[p] ? 0 : bot ? cpu_buttons(r, p) : held[p] & GAME_KEYS;
            if (bot && s->cpu) r->last[p] = now;
            if (bot && s->stand) { s->helped = 1; r->bots |= 1 << m->who[p]; }
            s->mute &= now; s->keep &= ~now;
            now = (now & ~s->mute) | s->keep;
            next[p] = now; press[p] = now & ~m->held[p] & (bot ? GAME_KEYS : press[p]);
            m->lag[p] = bot || !m->here[p] ? 0 : clampi(row->lag, 0, LAG_MAX); // how late these buttons are (park.h, LAG)
        }
        for (int p = 0; p < MAXP; p++) { m->held[p] = next[p]; m->pressed[p] = press[p]; }
        m->boss = r->boss; // after keep_boss(): who has the host's powers now
        games[r->game]->step(r->state, m);
        m->tick++;
        if (few(r)) m->over = 1;
        if (m->over) phase(r, FINISH);
        break;
    case FINISH: // the fanfare only where it fits: a together game that got a star, and in versus and teams whoever came first (the others hear nothing more).
                 // An endless run: only a Miyoo that put it in its top 5 plays it (core.c, from scores_add), as the top 5 is kept on each Miyoo
        if (r->timer > 100) {
            finish(r);
            if (together(r)) { if (!m->endless && m->stars >= 1) sfx(m, SFX_RECORD, EVERYONE); }
            else for (int p = 0; p < MAXP; p++) if (m->here[p] && !r->seat[p].cpu && !r->seat[p].place) sfx(m, SFX_RECORD, p);
        }
        break;
    case RESULT:
        if (r->party_at >= 0) {
            if (people(r) < 2) to_lobby(r);
            else if (go) {
                int more = decide(r); // a Team Party tied after its last game: one more, the Decider (0142)
                if (++r->party_at < lengths[r->party] || more) { r->decider += more; open_party_game(r); }
                else { drop_extras(r, 0); phase(r, PODIUM); sfx(m, SFX_BELLS, EVERYONE); }
            }
        } else if (go && r->again && again_fits(r)) play_again(r);
        else if (go) to_lobby(r);
        break;
    case PODIUM: if (go) to_lobby(r); break;
    }
}

// ---- drawing
void snow(int tick) {
    for (int i = 0; i < 40; i++) {
        int x = (i * 53 + (tick / 24 + i) / 4) % GW, y = (i * 37 + tick / (2 + i % 3)) % GH;
        if (i % 3) rect(x, y, 1, 1, 0xFFFF);
        else rect(x, y, 2, 2, 0xFFFF);
    }
}
static void pill(const Match *m, int p, int me, int x, int y, int w) { // a row in someone's color, or their team's
    rect(x + 1, y, w - 2, 14, shade_of(m, p)); rect(x, y + 1, w, 12, shade_of(m, p)); rect(x + 1, y + 1, w - 2, 12, color_of(m, p));
    shade(x + 1, y + 1, w - 2, 12, shade_of(m, p), 12);
    if (p == me) frame(x - 1, y - 1, w + 2, 16, 0xFFFF);
}
static const uint16_t team_colors[2] = { RGB(224, 56, 56), RGB(56, 112, 232) };
#define GREEN_TAG RGB(24, 144, 64)
#define GREY_TAG RGB(112, 120, 136)
#define NIGHT_BLUE RGB(16, 24, 72) // the bottom line's color

static void party_icon(int x, int y, int tick) { // a podium, a star and confetti
    static const uint16_t c[4] = { RGB(248, 96, 96), RGB(96, 224, 128), RGB(104, 184, 248), RGB(248, 160, 216) };
    rect(x, y, 48, 32, RGB(72, 40, 128));
    for (int i = 0; i < 12; i++) rect(x + (i * 17 + 5) % 46, y + (i * 11 + tick / 4) % 30, 2, 2, c[i & 3]);
    rect(x + 3, y + 23, 14, 9, RGB(192, 200, 216)); rect(x + 31, y + 26, 14, 6, RGB(208, 136, 72)); rect(x + 17, y + 18, 14, 14, RGB(248, 200, 48));
    sprite(&art_ornaments, tick / 24 % 2 ? 22 : 21, x + 24, y + 10, 0);
}
static void letter_icon(const GameDef *d, int g, int x, int y) { // a present with the game's first letters
    static const uint16_t c[8] = { RGB(200, 40, 56), RGB(32, 128, 64), RGB(48, 88, 200), RGB(136, 56, 168), RGB(208, 104, 24), RGB(16, 128, 144), RGB(200, 64, 136), RGB(104, 72, 48) };
    char t[8] = "";
    int n = 0;
    for (const char *s = d->name; *s && n < 3; s++) if (s == d->name || s[-1] == ' ') t[n++] = *s & ~32;
    rect(x, y, 48, 32, c[g & 7]);
    rect(x + 6, y, 5, 32, RGB(248, 216, 88)); rect(x, y + 23, 48, 5, RGB(248, 216, 88));
    disc(x + 4, y + 23, 4, 3, RGB(248, 240, 160)); disc(x + 13, y + 23, 4, 3, RGB(248, 240, 160)); disc(x + 8, y + 25, 2, 2, RGB(216, 160, 32));
    text(x + 30, y + 12, t, WHITE);
}
static void forever(int cx, int cy) { // a golden sign, 15x9: the endless version
    static const char *const sign[] = { "kkkkkkkkkkkkkkk", "kkYYYkkkkkYYYkk", "kYYkYYkkkYYkYYk", "kYkkkYYkYYkkkYk", "kYkkkkYYYkkkkYk", "kYkkkYYkYYkkkYk", "kYYkYYkkkYYkYYk", "kkYYYkkkkkYYYkk", "kkkkkkkkkkkkkkk" };
    art(sign, 9, cx, cy, 0);
}
void ui_picture(int choice, int x, int y, int zoom, int tick) {
    int g = PLAIN(choice);
    uint16_t px[32][48];
    if (g == PARTY) party_icon(x, y, tick); else if (games[g]->icon) games[g]->icon(x, y, tick); else letter_icon(games[g], g, x, y);
    if (zoom > 1) {
        for (int i = 0; i < 32; i++) memcpy(px[i], small + (y + i) * GW + x, sizeof px[i]);
        for (int i = 0; i < 32 * 48; i++) rect(x + i % 48 * zoom, y + i / 48 * zoom, zoom, zoom, px[i / 48][i % 48]);
    }
    frame(x - 1, y - 1, 48 * zoom + 2, 32 * zoom + 2, RGB(40, 48, 88));
    if (choice & ENDLESS) forever(x + 48 * zoom - 8, y + 32 * zoom - 5);
}
void ui_park_picture(int x, int y) { // the room card (0145): the park round the tree, half size
    int sx = CAB_X * 16 + 8 - 48, sy = CAB_Y * 16 - 56;
    for (int i = 0; i < 32; i++) for (int j = 0; j < 48; j++) {
        uint16_t c = art_world_top.px[(sy + i * 2) * 512 + sx + j * 2];
        rect(x + j, y + i, 1, 1, c != CLEAR ? c : art_world.px[(sy + i * 2) * 512 + sx + j * 2]);
    }
    frame(x - 1, y - 1, 50, 34, RGB(40, 48, 88));
}
static int kind(int c, int teams) { return c == PARTY ? 4 : c & ENDLESS ? 3 : teams ? 1 : games[c]->together ? 2 : games[c]->teams == TEAMS_ALWAYS && !games[c]->duel; } // teams: it is played in teams now
static const char *const kinds[5] = { "Versus", "Teams", "Together", "Endless", "Party" };
static int kind_tag(int g, int teams, int left, int cy) { // returns its width
    static const uint16_t c[5] = { RGB(208, 48, 56), RGB(48, 88, 200), GREEN_TAG, RGB(200, 112, 0), RGB(96, 72, 160) }; // like the tabs
    return ui_tag(left, cy, kinds[kind(g, teams)], c[kind(g, teams)]);
}

// ---- high scores of the endless games: a top 5 for 1, 2, 3, 4 and more people, and for 2, 3, 4 and more with CPUs.
// And (0140) the personal bests of the other games (GameDef.best) in the same lists, each character's own best endless run, wins and Party Mode wins
static void time_text(char *t, int size, const char *before, int frames, int brief);
static void count_text(char *t, int size, int v, const char *unit, int brief);
static void score_text(char *t, int size, const char *before, int points, int g) { // "12 rows", "1 row"
    const char *u = games[g]->endless->unit;
    int n = strlen(u);
    snprintf(t, size, "%s%d %.*s", before, points, points == 1 && n > 1 && u[n - 1] == 's' ? n - 1 : n, u);
}
static int has_best(const GameDef *d) { return d->best || d->best_of; }
static int best_is_time(const GameDef *d) { return d->best_time || (!d->best_of && ((d->best == BEST_SHOWN && d->shows == SHOWS_TIME) || (d->best == BEST_OWN && d->own_time))); }
static int best_is_low(const GameDef *d) { return d->best_low || best_is_time(d); }
static void best_text(char *t, int size, const char *before, int v, int g) { // "42.17 s", "3 goals", "45%"
    const GameDef *d = games[g];
    int n = strlen(before);
    if (best_is_time(d)) { time_text(t, size, before, v, 0); return; }
    snprintf(t, size, "%s", before);
    count_text(t + n, size - n, v, d->best_unit ? d->best_unit : d->best == BEST_OWN ? d->own : d->unit, 0);
}
static int best_value(const Room *r, int p) { // person p's number for the bests, 0: none
    const GameDef *d = games[r->game];
    const Match *m = &r->m;
    int v = d->best_of ? d->best_of(r->state, m, p) : d->best == BEST_SCORE ? m->score[p] : d->best == BEST_SHOWN ? m->shown[p] : d->best == BEST_OWN ? m->own[p] : 0;
    return v == OWN_NONE || v <= 0 ? 0 : v;
}
static struct Score { int points, crew, bots, me; } scores[32][SCORE_LISTS][5], bests[32][SCORE_LISTS][5]; // crew, bots: characters (bits). me: who this Miyoo's player was, -1: not known
static int won[32][10], party_won[10]; // how often each character won, in games this Miyoo was in, and Party Mode
static int run_best[32][SCORE_LISTS][10];  // endless: each character's own best run in each list, also when it isn't in the top 5 (0140)
static char scores_path[300];
static char kept[4096]; // lines of games that aren't in the list any more (decision 0129): written back unchanged, in case they return
static int32_t scored, crowned; // the last game that was added, and the last Party Mode whose winner was counted
static int fresh = -1, fresh_best = -1, scored_me = -1, win_now, party_now, party_chr; // the endless run's place in its list, this Miyoo's person's place in the bests, their seat, the win they just got (how many now), the Party win
// party_chr: whose Party win party_now is
int score_list(int size, int cpus) { return size < 1 ? -1 : cpus ? 3 + clampi(size, 2, 5) : clampi(size, 1, 5) - 1; }
static const char *list_name(int list) { static const char *const t[SCORE_LISTS] = { "Alone", "2 people", "3 people", "4 people", "5 or more", "2 with CPUs", "3 with CPUs", "4 with CPUs", "5 or more, with CPUs" }; return t[list]; }
static int place_in(struct Score *top, struct Score s, int low) { // low: smaller is better. An equal one goes after the older ones
    int at = 0;
    if (s.points <= 0) return -1;
    while (at < 5 && top[at].points && (low ? top[at].points <= s.points : top[at].points >= s.points)) at++;
    if (at == 5) return -1;
    memmove(top + at + 1, top + at, sizeof *top * (4 - at));
    top[at] = s;
    return at;
}
static int place_score(int g, int list, struct Score s) { return place_in(scores[g][list], s, 0); }
static int game_by(const char *name) { int g = 0; while (g < game_count && strcmp(games[g]->name, name)) g++; return g < 32 ? g : game_count; }
// The file: lines of "list points crew bots me name of the game" (endless; before version 9 without me) and "win character times name of the game".
// Since 0140 also "best list points crew bots me name" (personal bests), "mine list character points name" (an endless best) and "party character times".
// Older versions skip the new lines
void scores_load(const char *path) {
    char line[100], name[40];
    int list, n, c, kind;
    struct Score s;
    snprintf(scores_path, sizeof scores_path, "%s", path);
    memset(scores, 0, sizeof scores); memset(bests, 0, sizeof bests); memset(won, 0, sizeof won); memset(party_won, 0, sizeof party_won); memset(run_best, 0, sizeof run_best); kept[0] = 0;
    FILE *f = fopen(path, "r");
    while (f && fgets(line, sizeof line, f)) {
        s.me = -1;
        if (sscanf(line, "party %d %d", &c, &n) == 2) { if (c >= 0 && c < 10 && n > 0) party_won[c] = n; continue; }
        if (sscanf(line, "win %d %d %39[^\r\n]", &list, &n, name) == 3) kind = 1;
        else if (sscanf(line, "best %d %d %d %d %d %39[^\r\n]", &list, &s.points, &s.crew, &s.bots, &s.me, name) == 6) kind = 2;
        else if (sscanf(line, "mine %d %d %d %39[^\r\n]", &list, &c, &n, name) == 4) kind = 3;
        else if (sscanf(line, "%d %d %d %d %d %39[^\r\n]", &list, &s.points, &s.crew, &s.bots, &s.me, name) == 6 || sscanf(line, "%d %d %d %d %39[^\r\n]", &list, &s.points, &s.crew, &s.bots, name) == 5) kind = 0;
        else continue;
        int g = game_by(name);
        if (g >= game_count) { if (strlen(kept) + strlen(line) + 2 < sizeof kept) { strcat(kept, line); if (kept[strlen(kept) - 1] != '\n') strcat(kept, "\n"); } continue; }
        if (kind == 1) { if (list >= 0 && list < 10 && n > 0) won[g][list] = n; continue; }
        if (list < 0 || list >= SCORE_LISTS) continue;
        if (kind == 2) place_in(bests[g][list], s, best_is_low(games[g]));
        else if (kind == 3) { if (c >= 0 && c < 10 && n > run_best[g][list][c]) run_best[g][list][c] = n; }
        else { place_score(g, list, s); if (s.me >= 0 && s.me < 10 && s.points > run_best[g][list][s.me]) run_best[g][list][s.me] = s.points; }
    }
    if (f) fclose(f);
}
static void scores_save(void) { // to a new file, then renamed, so a power cut never leaves half a file
    char part[310];
    if (!*scores_path) return;
    snprintf(part, sizeof part, "%s.new", scores_path);
    FILE *f = fopen(part, "w");
    if (!f) return;
    for (int g = 0; g < game_count && g < 32; g++) {
        for (int l = 0; l < SCORE_LISTS; l++) for (int i = 0; i < 5; i++) {
            const struct Score *s = &scores[g][l][i];
            if (s->points) fprintf(f, "%d %d %d %d %d %s\n", l, s->points, s->crew, s->bots, s->me, games[g]->name);
        }
        for (int c = 0; c < 10; c++) if (won[g][c]) fprintf(f, "win %d %d %s\n", c, won[g][c], games[g]->name);
        for (int l = 0; l < SCORE_LISTS; l++) for (int i = 0; i < 5; i++) {
            const struct Score *s = &bests[g][l][i];
            if (s->points) fprintf(f, "best %d %d %d %d %d %s\n", l, s->points, s->crew, s->bots, s->me, games[g]->name);
        }
        for (int l = 0; l < SCORE_LISTS; l++) for (int c = 0; c < 10; c++) if (run_best[g][l][c]) fprintf(f, "mine %d %d %d %s\n", l, c, run_best[g][l][c], games[g]->name);
    }
    for (int c = 0; c < 10; c++) if (party_won[c]) fprintf(f, "party %d %d\n", c, party_won[c]);
    fputs(kept, f);
    int ok = !fflush(f) && !ferror(f);
    if (!fclose(f) && ok) rename(part, scores_path);
}
int scores_add(const Room *r, int me) { // after a game, once: an endless run, this Miyoo's person's best (0140) and the wins. Returns an endless run's new place in this Miyoo's top 5, or -1
    const GameDef *d = games[r->game];
    const Match *m = &r->m;
    int first = 0, last = 0, list = score_list(r->size, r->bots), chr = m->who[me], changed = 0;
    int own = m->here[me] && !r->seat[me].helped; // their own game: no CPU played for them
    if (r->run == scored) return -1;
    scored = r->run; scored_me = me; fresh = fresh_best = -1; win_now = 0;
    if (m->endless) {
        fresh = place_score(r->game, list, (struct Score){ m->points, r->crew, r->bots, chr });
        if (list >= 0 && m->points > run_best[r->game][list][chr]) { run_best[r->game][list][chr] = m->points; changed = 1; }
        if (fresh >= 0 || changed) scores_save();
        return fresh;
    }
    int v = has_best(d) && own && list >= 0 && count_here(m) >= 2 ? best_value(r, me) : 0; // a game played to the end, not one everyone else left
    if (v) { fresh_best = place_in(bests[r->game][list], (struct Score){ v, r->crew, r->bots, chr }, best_is_low(d)); changed |= fresh_best >= 0; }
    if (!d->together) {
        for (int p = 0; p < MAXP; p++) if (m->here[p]) { if (r->seat[p].place) last = 1; else first |= !r->seat[p].helped; }
        if (first && last) { // not a tie of everyone, and somebody else was left
            for (int p = 0; p < MAXP; p++) won[r->game][m->who[p]] += m->here[p] && !r->seat[p].place && !r->seat[p].helped;
            if (own && !r->seat[me].place) win_now = won[r->game][chr];
            changed = 1;
        }
    }
    if (changed) scores_save();
    return -1;
}
static int party_winner(const Room *r) { // the seat with the most Party Mode points, -1: a tie
    int best = -1, tie = 0;
    for (int p = 0; p < MAXP; p++) if (r->seat[p].on) {
        if (best < 0 || r->seat[p].points > r->seat[best].points) { best = p; tie = 0; } else if (r->seat[p].points == r->seat[best].points) tie = 1;
    }
    return tie ? -1 : best;
}
int scores_party(const Room *r, int me) {
    if (r->phase != PODIUM || r->run == crowned || me < 0 || !r->seat[me].on) return 0;
    int w = party_winner(r);
    crowned = r->run; party_now = 0;
    if (r->party_teams) { // Team Party (0142): everyone on the winning team who played at least one of its games (0145), never a CPU. The line shows this Miyoo's person if they won, otherwise the team's first
        int team = r->tally[0] > r->tally[1] ? 0 : r->tally[1] > r->tally[0] ? 1 : -1;
        for (int p = 0; p < MAXP && team >= 0; p++) if (r->seat[p].on && !r->seat[p].cpu && r->seat[p].played && r->seat[p].side == team) {
            int chr = pick_order[r->seat[p].cursor], n = ++party_won[chr];
            if (!party_now || p == me) { party_now = n; party_chr = chr; }
        }
        if (party_now) scores_save();
        return party_now;
    }
    if (w < 0 || r->seat[w].cpu) return 0;
    party_chr = pick_order[r->seat[w].cursor];
    party_now = ++party_won[party_chr];
    scores_save();
    return party_now;
}
int scores_best(int game, int list, int *where) {
    int g = PLAIN(game), low = game & BESTS && best_is_low(games[g]), best = 0;
    struct Score (*top)[5] = game & BESTS ? bests[g] : scores[g];
    for (int l = 0; l < SCORE_LISTS; l++) {
        int v = top[l][0].points;
        if ((list < 0 || l == list) && v > 0 && (!best || (low ? v < best : v > best))) { best = v; if (where) *where = l; }
    }
    return best;
}
static void draw_crew(const struct Score *s, int x, int cy, int right) { // who played. CPUs are dark, you are yellow: with your name, or a frame when it's crowded
    int n = 0, wide = 0, long_ = 0;
    for (int c = 0; c < 10; c++) if (s->crew >> c & 1) { n++; long_ += 24 + text_width(names[c]); }
    int full = x + long_ <= right + 6;
    if (n > 1) wide = clampi((right - 18 - x) / (n - 1), 8, 18);
    for (int c = 0; c < 10; c++) if (s->crew >> c & 1) {
        int bot = s->bots >> c & 1;
        if (c == s->me && !full) rect(x, cy - 8, 17, 16, RGB(248, 200, 32));
        sprite(&art_mini[c], MINI_DOWN, x + 8, cy - 1, 0);
        if (bot) sprite_flat(&art_mini[c], MINI_DOWN, x + 8, cy - 1, 0, RGB(80, 96, 144));
        if (full) { text_at(x + 18, cy, bot ? "CPU" : names[c], c == s->me ? YELLOW : WHITE); x += 24 + text_width(bot ? "CPU" : names[c]); } else x += wide;
    }
}
static struct Score setter(const struct Score *s) { struct Score one = *s; if (s->me >= 0 && s->me < 10) { one.crew = 1 << s->me; one.bots = 0; } return one; } // a best: only whose it is
static void draw_top(int game, int list, int y, int mark) { // 5 rows of 17. game | BESTS: the personal bests
    char t[24];
    int g = PLAIN(game);
    for (int i = 0; i < 5; i++, y += 17) {
        const struct Score *s = game & BESTS ? &bests[g][list][i] : &scores[g][list][i];
        rect(8, y, 224, 16, i == mark ? RGB(168, 96, 0) : RGB(24, 40, 96));
        if (i == mark) frame(8, y, 224, 16, RGB(248, 200, 32));
        if (i < 3) sprite(&art_medals, i, 18, y + 7, 0); else { snprintf(t, sizeof t, "%d", i + 1); text(18, y + 8, t, WHITE); }
        if (!s->points) { text_at(32, y + 8, "-", WHITE); continue; }
        if (game & BESTS) best_text(t, sizeof t, "", s->points, g); else score_text(t, sizeof t, "", s->points, g);
        text_at(32, y + 8, t, i == mark ? YELLOW : WHITE);
        struct Score who = game & BESTS ? setter(s) : *s;
        draw_crew(&who, 32 + text_width(t) + 6 > 84 ? 38 + text_width(t) : 84, y + 8, 230);
    }
}
void ui_scores(int game, int list, int tick) {
    int g = PLAIN(game);
    ui_page(game & BESTS ? "Bests" : "Top 5", tick);
    box(4, 18, 232, 48);
    ui_picture(game & ~BESTS, 10, 25, 1, tick);
    text_at(68, 33, games[g]->name, RED);
    text_at(68, 50, "L", RED); text_at(82, 50, list_name(list), DARK); text_at(90 + text_width(list_name(list)), 50, "R", RED);
    draw_top(game, list, 72, -1);
    ui_hint("B: Back  L/R: How many people");
}
static int on_records(int tab, int g) { return tab == REC_WINS ? !games[g]->together : tab == REC_BESTS ? has_best(games[g]) : games[g]->endless != NULL; }
int record_count(int tab) { int n = tab == REC_WINS; for (int g = 0; g < game_count; g++) n += on_records(tab, g); return n; } // Wins: Party Mode too
int record_game(int tab, int at) {
    if (tab == REC_WINS && !at--) return PARTY; // the first row
    int g = 0;
    while (g < game_count && (!on_records(tab, g) || at--)) g++;
    return g >= game_count ? PARTY : tab == REC_ENDLESS ? g | ENDLESS : tab == REC_BESTS ? g | BESTS : g;
}
static void draw_wins(const int *won, int me_chr, int y) { // "Adam 7, Charly 5", the most first. Too many for their names: 7 faces, always with you
    char t[24];
    int x = 10, wide = 0, n = 0, order[10];
    for (int c = 0; c < 10; c++) if (won[c]) { int at = n++; while (at && won[order[at - 1]] < won[c]) { order[at] = order[at - 1]; at--; } order[at] = c; }
    for (int i = 0; i < n; i++) { snprintf(t, sizeof t, "%s %d, ", names[order[i]], won[order[i]]); wide += text_width(t); }
    if (!n) text_at(x, y, "-", WHITE);
    for (int i = 0; i < n; i++) {
        int c = order[i];
        if (wide > 220) {
            if (i > 6) break;
            for (int k = i; i == 6 && k < n; k++) if (order[k] == me_chr) c = me_chr;
            sprite(&art_mini[c], MINI_DOWN, x + 8 + i * 30, y, 0); snprintf(t, sizeof t, "%d", won[c]); text_at(x + 17 + i * 30, y + 1, t, c == me_chr ? YELLOW : WHITE);
            continue;
        }
        snprintf(t, sizeof t, "%s %d%s", names[c], won[c], i < n - 1 ? "," : ""); text_at(x, y, t, c == me_chr ? YELLOW : WHITE);
        x += text_width(t) + 5;
    }
}
void ui_tabs(const char *const *tabs, const uint16_t *color, int n, int at) { // L and R
    int x = 13, gap = 214, wide;
    for (int i = 0; i < n; i++) gap -= text_width(tabs[i]);
    wide = gap / n < 3; // too tight (Join's four tabs, 0147): the whole width, without the L and R. The hint says "L/R: Tabs"
    if (wide) x = 1, gap += 24;
    gap /= n;
    rect(0, 0, GW, 17, RGB(16, 24, 72));
    if (!wide) { text(7, 9, "L", YELLOW); text(234, 9, "R", YELLOW); }
    for (int i = 0; i < n; i++) {
        int w = text_width(tabs[i]) + gap;
        if (i == at) { rect(x, 0, w, 17, 0xFFFF); rect(x + 1, 1, w - 2, 15, color[i]); }
        text(x + w / 2, 9, tabs[i], WHITE);
        x += w;
    }
}
void ui_records(int tab, int at, int me_chr, int tick) {
    static const char *const tabs[REC_TABS] = { "Endless", "Wins", "Bests" };
    static const uint16_t color[REC_TABS] = { RGB(200, 112, 0), RGB(208, 48, 56), RGB(48, 88, 200) };
    char t[48];
    int n = record_count(tab), top = clampi(at - 2, 0, n > 5 ? n - 5 : 0);
    ui_page("", tick);
    ui_tabs(tabs, color, REC_TABS, tab);
    if (!n) text(120, 90, "No games with bests yet", WHITE);
    for (int i = top; i < n && i < top + 5; i++) {
        int y = 20 + (i - top) * 29, c = record_game(tab, i), g = PLAIN(c), list = 0, best = tab == REC_WINS ? 0 : scores_best(c, -1, &list);
        rect(4, y, 224, 28, i == at ? RGB(48, 80, 176) : RGB(24, 40, 96)); if (i == at) frame(4, y, 224, 28, RGB(248, 200, 32));
        text_at(10, y + 7, game_name(c), i == at ? YELLOW : WHITE);
        if (tab == REC_WINS) { draw_wins(c == PARTY ? party_won : won[g], me_chr, y + 19); continue; }
        if (!best) strcpy(t, "-");
        else if (tab == REC_ENDLESS) { score_text(t, sizeof t, "", best, g); draw_crew(&scores[g][list][0], 10, y + 20, 222); }
        else { // whose best, and for how many people
            const struct Score *s = &bests[g][list][0];
            char who[48];
            int k = s->me >= 0 && s->me < 10;
            snprintf(who, sizeof who, "%s%s%s", k ? names[s->me] : "", k ? ", " : "", list_name(list));
            if (k) sprite(&art_mini[s->me], MINI_DOWN, 18, y + 19, 0);
            text_at(k ? 28 : 10, y + 20, who, k && s->me == me_chr ? YELLOW : WHITE);
            best_text(t, sizeof t, "", best, g);
        }
        text_at(222 - text_width(t), y + 7, t, WHITE);
    }
    if (top) ui_arrow(234, 24, 1, 0xFFFF);
    if (top + 5 < n) ui_arrow(234, 158, 0, 0xFFFF);
    ui_hint(tab == REC_WINS || !n ? "B: Back  L/R: Tabs" : "A: Top 5  B: Back  L/R: Tabs");
}

static const uint16_t tab_color[TABS] = { RGB(96, 72, 160), RGB(208, 48, 56), RGB(48, 88, 200), GREEN_TAG, RGB(200, 112, 0) };
static void draw_wishes(const Room *r, int me, int c, int x, int y, int w) { // the faces of who wants it, you first. 12 high, and never wider than w: then "+3"
    char t[8];
    int mask = wishes(r, c), n = __builtin_popcount(mask), all = n * 12 <= w, k = all ? n : (w - 15) / 11;
    for (int i = 0, at = 0; i <= MAXP && at < k; i++) {
        int p = i ? i - 1 : me;
        if (p < 0 || (i && p == me) || !(mask >> p & 1)) continue;
        const uint16_t *px = art_mini[pick_order[r->seat[p].cursor]].px + 2; // only the head
        rect(x, y, 12, 12, RGB(56, 48, 64)); rect(x, y, 11, 11, p == me ? RGB(248, 200, 32) : RGB(255, 240, 208));
        for (int d = 0; d < 11 * 11; d++) if (px[d / 11 * 16 + d % 11] != CLEAR) rect(x + d % 11, y + d / 11, 1, 1, px[d / 11 * 16 + d % 11]);
        x += all ? 12 : 11; at++;
    }
    if (all) return;
    snprintf(t, sizeof t, k ? "+%d" : "%d", n - k); rect(x, y, 15, 12, RGB(208, 32, 48)); text_at(x + 1, y + 6, t, WHITE);
}
void ui_pick(const Room *r, int me, int at, int tab, int here, int filter, int group, int tick) {
    static const char *const tabs[TABS] = { "All", "Versus", "Teams", "Together", "Endless" };
    char t[48];
    int list[48], n = grid_list(tab, here, list), pos = grid_find(list, n, at), g = n ? list[pos] : PARTY, best = g != PARTY && g & ENDLESS ? scores_best(g, group, NULL) : 0;
    int rows = (n + 3) / 4, top = clampi(pos / 4 - 1, 0, rows > 3 ? rows - 3 : 0), max = lobby_size(g);
    ui_page("", tick);
    ui_tabs(tabs, tab_color, TABS, tab);
    for (int i = top * 4; i < n && i < top * 4 + 12; i++) {
        int px = 13 + i % 4 * 55, y = 20 + (i / 4 - top) * 36;
        ui_picture(list[i], px, y, 1, i == pos ? tick : 0);
        if (r && !room_fits(r, list[i])) { // too many people for it (0145): gray, with how many it is for
            snprintf(t, sizeof t, lobby_size(list[i]) > 2 ? "%d-%d" : "2", least(list[i]), lobby_size(list[i]));
            shade(px, y, 48, 32, RGB(112, 120, 136), 24); ui_tag(px + 46 - text_width(t) - 6, y + 24, t, GREY_TAG);
        }
        if (i == pos) for (int k = 1; k < 4; k++) frame(px - k, y - k, 46 + 2 * k + 2, 30 + 2 * k + 2, tick / 16 & 1 ? RGB(248, 200, 32) : RGB(255, 240, 160));
        if (r) draw_wishes(r, me, list[i], px, y, 48);
    }
    if (top) ui_arrow(231, 24, 1, 0xFFFF);
    if (top + 3 < rows) ui_arrow(231, 122, 0, 0xFFFF);
    box(4, 126, 232, 40);
    if (n) {
        text_at(12, 137, game_name(g), RED);
        int teams = r && g < PARTY && games[g]->duel ? people(r) > 2 : tab == TAB_TEAMS; // Ping Pong: 1 v 1 for 2, teams for 3 or more (0146), like the cabinet says
        kind_tag(g, teams, 18 + text_width(game_name(g)), 137);
        snprintf(t, sizeof t, max > 2 ? "%d-%d" : "2", least(g), max); // how many people
        text_at(228 - text_width(t), 137, t, DARK); sprite(&art_mini[pick_order[0]], MINI_DOWN, 218 - text_width(t), 137, 0);
        int watch = r && r->picker && r->picker != me + 1, turn = tick / 180 % (1 + !!best + watch); // the goal, the best, who picks: in turns
        if (best && turn == 1) { score_text(t, sizeof t, "Best: ", best, PLAIN(g)); text(120, 153, t, RED); }
        else if (watch && turn == 1 + !!best) { snprintf(t, sizeof t, "%s is picking", names[pick_order[r->seat[r->picker - 1].cursor]]); text(120, 153, t, RED); } // not over the pictures (it hid the bottom row)
        else text(120, 153, goal_in(g, teams), DARK);
    } else { snprintf(t, sizeof t, here == 1 ? "No games here for 1 person" : "No games here for %d people", here); text(120, 146, t, DARK); }
    // the order of every hint: A, B, X, Y, L/R, START, SELECT. L/R is left out when it doesn't fit: the tabs show L and R
    int top5 = g != PARTY && g & ENDLESS;
    char people_[16];
    snprintf(people_, sizeof people_, here == 1 ? "1 person" : here ? "%d people" : "People", here);
    if (filter) snprintf(t, sizeof t, top5 ? "A: Pick  B: Back  X: %s  Y: Top 5" : "A: Pick  B: Back  X: %s  L/R: Tabs", people_);
    else snprintf(t, sizeof t, top5 ? "A: Pick  B: Back  Y: Top 5  L/R: Tabs" : "A: Pick  B: Back  L/R: Tabs");
    if (r && me >= 0 && r->picker != me + 1) snprintf(t, sizeof t, top5 ? "A: %s  B: Back  Y: Top 5" : "A: %s  B: Back", r->seat[me].wish == g + 1 ? "Take it back" : "I want to play this"); // a wish (0145: everyone)
    if (r && n && !room_fits(r, g)) snprintf(t, sizeof t, "Too many people for this one  B: Back");
    ui_hint(n ? t : filter ? "B: Back  X: People" : "B: Back");
}
void ui_who(int at, int taken, int tick) {
    ui_page("Who are you?", tick);
    for (int i = 0; i < 10; i++) {
        int x = 4 + i % 5 * 47, y = 22 + i / 5 * 71, chr = pick_order[i], gone = taken >> i & 1;
        rect(x, y, 44, 64, i == at ? RGB(255, 236, 168) : RGB(224, 232, 248));
        ui_face(chr, x + 6, y + 5 - (i == at && !gone && tick / 16 & 1));
        text(x + 22, y + 55, names[chr], i == at ? RED : DARK);
        if (gone) { shade(x, y, 44, 64, RGB(16, 24, 72), 20); text(x + 22, y + 30, "Taken", WHITE); }
        if (i == at) for (int k = 0; k < 3; k++) frame(x - k, y - k, 44 + 2 * k, 64 + 2 * k, RGB(248, 200, 32));
    }
    ui_hint(taken >> at & 1 ? "Taken! Choose someone else" : "A: That's me!");
}

const char *ui_code; // a far away room's code, or NULL
const char *ui_wifi; // the Wi-Fi this Miyoo is on, in a home Wi-Fi or far away room (0138), or NULL
int ui_browse = -1, ui_browse_tab, ui_hold;
uint32_t ui_bars = ~0u; // everyone's connection, see net.h
void ui_signal(int x, int y, int level) { // 11x9. 3 good, 2 fair, 1 bad, 0 nothing
    static const uint16_t c[4] = { RGB(248, 64, 64), RGB(248, 64, 64), RGB(248, 200, 32), RGB(96, 232, 96) };
    rect(x, y, 11, 9, RGB(16, 24, 72));
    for (int i = 0; i < 3; i++) rect(x + 1 + i * 3, y + 6 - i * 2, 2, 2 + i * 2, i < level || (!i && !level) ? c[level] : RGB(80, 96, 144));
}
static void wait_text(char *t, int size, const Room *r, int mask, const char *more) { // for the bottom line: two long names must fit too
    const char *who = who_are(r, mask), *and = strstr(who, " and ");
    if (and) snprintf(t, size, "Waiting: %.*s, %s  %s", (int)(and - who), who, and + 5, more); else snprintf(t, size, "Waiting for %s...  %s", who, more);
}
static const char *const how[3] = { "No teams", "Random teams", "Choose teams" }; // Adam's words (0130)
static void party_settings(const Room *r) { // the host's box over the lobby (0142): how many games, and the teams, made once for the whole party
    static const char *const about[3] = { "Everyone for themselves", "Random teams, kept all party", "Choose teams, kept all party" };
    char t[24];
    box(16, 56, 208, 88);
    text(120, 67, "Party Mode", RED);
    for (int i = 0; i < 2; i++) {
        int y = 88 + i * 22, on = r->pick == i;
        if (i) snprintf(t, sizeof t, "%s", how[r->party_teams]); else snprintf(t, sizeof t, "%d games", lengths[r->party]);
        if (on) rect(22, y - 9, 196, 19, RGB(255, 228, 136));
        text_at(30, y, i ? "Teams" : "Games", DARK);
        text(152, y, t, on ? RED : DARK);
        if (on) { text(152 - text_width(t) / 2 - 10, y, "<", RED); text(152 + text_width(t) / 2 + 10, y, ">", RED); }
    }
    text(120, 132, about[r->party_teams], DARK);
    ui_hint("+: Change  A: Done");
}
// The game cabinet's menu (0145): the old host's lobby. Everyone in the room is on the character grid; the picker has the row of buttons. Anyone else
// who looks sees the picker's cursor, "NAME is picking", and wishes with A
static void hold_bar(void) { for (int i = 0, night = small[165 * GW], w = ui_hold * GW / HOLD_GO; i < 15 * GW; i++) if (i % GW < w && small[165 * GW + i] == night) small[165 * GW + i] = GREEN_TAG; } // held A: a bar behind the hint's words
static int news_y; // drawing only: where the news line goes on this screen, 0: the usual place, NEWS_HINT: over the hint line
#define NEWS_HINT 165 // the game cabinet's menu and the game list (0148): "NAME joined!" in the hint line, never over the menu's top row
static void draw_cabinet(const Room *r, int me) {
    char t[64], len[16];
    const char *picker = names[pick_order[r->seat[r->picker - 1].cursor]];
    int n = people(r), real = humans(r), max = lobby_size(r->game), late = choosing(r), host = r->picker == me + 1, cpus = r->picking == 2;
    news_y = NEWS_HINT;
    if (r->picking == 1) { ui_pick(r, me, r->pick, r->tab, 0, 0, score_list(n, n > real), r->frame); return; }
    ui_page("", r->frame);
    box(4, 0, 232, 41); // the game
    ui_picture(choice(r), 8, 4, 1, r->frame);
    text_at(64, 9, game_name(r->game), RED);
    int w = kind_tag(choice(r), team_mode(r), 65, 20), best = r->endless ? scores_best(r->game, score_list(n, n > real), NULL) : 0, few = least(choice(r));
    snprintf(t, sizeof t, "%d of %d", n, max); text_at(65 + w + 6, 20, t, n > max ? RED : DARK);
    int free_at = 65 + w + 6 + text_width(t) + 6; // the rest of this line, for the wishes when the wish's line is full
    int want = top_wish(r), turn = r->frame / 180 % (1 + !!best + (want >= 0)), beat = best && turn == 1; // the goal, the score to beat, the top wish
    if (want >= 0 && turn == 1 + !!best) {
        snprintf(t, sizeof t, "Wish: %s", game_name(want)); text_at(64, 32, t, RED);
        int at = 68 + text_width(t);
        if (want != PARTY && want & ENDLESS) { forever(at + 7, 32); at += 18; }
        if (232 - at >= 26 || 232 - at >= 12 * __builtin_popcount(wishes(r, want))) draw_wishes(r, me, want, at, 25, 232 - at);
        else { draw_wishes(r, me, want, free_at, 14, 232 - free_at); free_at = 232; } // under the code's tag // no room for a face and "+3": on the line above
        t[0] = 0;
    } else if (beat) score_text(t, sizeof t, "To beat: ", best, r->game);
    else if (real < 2 && few > 1) snprintf(t, sizeof t, ui_code ? "Tell the others the code" : "Others press \"Join a room\"");
    else if (r->game == PARTY) snprintf(t, sizeof t, r->party_teams ? "%d random games in teams" : "%d random games", lengths[r->party]);
    else snprintf(t, sizeof t, "%s", goal_in(choice(r), team_mode(r) != 0));
    if (text_width(t) < 168) text_at(64, 32, t, beat ? RED : DARK);
    if (ui_code) { snprintf(t, sizeof t, "Code %s", ui_code); ui_tag(222 - text_width(t), 8, t, GREEN_TAG); }
    if (ui_wifi && 230 - free_at >= 30) { // the Wi-Fi's name, right of "3 of 10", shortened with "..." to fit (0138)
        int room = 230 - free_at - 11, n = snprintf(t, sizeof t, "%s", ui_wifi);
        while (n > 0 && text_width(t) > room) snprintf(t, sizeof t, "%.*s...", --n, ui_wifi);
        int x = 230 - text_width(t);
        for (int i = 0; i < 3; i++) rect(x - 10 + i * 3, 23 - i * 2, 2, 2 + i * 2, RGB(48, 88, 200)); // little Wi-Fi bars
        text_at(x, 20, t, DARK);
    }
    for (int c = 0; c < 10; c++) {
        int x = 4 + c % 5 * 47, y = 42 + c / 5 * 52, p = 0, chr = pick_order[c];
        while (p < MAXP && !(r->seat[p].on && r->seat[p].locked && r->seat[p].cursor == c)) p++;
        int on = p < MAXP, cpu = on && (r->seat[p].cpu || r->seat[p].stand), gone = on && r->gone >> p & 1;
        rect(x, y, 44, 51, on ? seat_shade[p] : RGB(72, 88, 136)); rect(x + 1, y + 1, 42, 38, on ? seat_color[p] : RGB(104, 120, 168));
        if (on) shade(x + 1, y + 1, 42, 38, RGB(16, 24, 72), 10);
        ui_face(chr, x + 6, y + 1 - (on && !cpu && r->frame / 16 % 10 == c));
        if (!on) shade(x + 1, y + 1, 42, 38, RGB(40, 56, 112), 18); // free
        rect(x + 1, y + 39, 42, 11, on ? seat_shade[p] : RGB(72, 88, 136));
        if (cpu) rect(x + 1, y + 39, 42, 11, RGB(24, 32, 64));
        if (gone) shade(x + 1, y + 1, 42, 38, RGB(16, 24, 72), 20); // their connection is lost
        text(x + 22, y + 45, cpu ? "CPU" : gone && r->frame / 40 & 1 ? "Gone" : names[chr], p == me ? YELLOW : WHITE);
        if (!on) shade(x + 1, y + 39, 42, 11, RGB(72, 88, 136), 14);
        if (on && (p || r->server) && !r->seat[p].cpu) ui_signal(x + 32, y + 2, ui_bars >> p * 2 & 3); // the room starter is the one the others connect to (a Park server has no seat)
        if (on && p == me) frame(x, y, 44, 51, 0xFFFF);
    }
    if (cpus) { // the picker's cursor among the characters
        int c = r->pick, x = 4 + c % 5 * 47, y = 42 + c / 5 * 52;
        for (int k = 0; k < 3; k++) frame(x + 1 - k, y + 1 - k, 42 + 2 * k, 49 + 2 * k, r->frame / 16 & 1 ? RGB(248, 200, 32) : RGB(255, 240, 160));
    }
    int gone = 0;
    for (int p = 0; p < MAXP; p++) gone |= (r->gone >> p & 1 && !r->seat[p].stand) << p;
    if (late >= 0) snprintf(t, sizeof t, "Someone is still choosing...");
    else if (n > max) snprintf(t, sizeof t, "Too many people. Pick another game");
    else if (gone) snprintf(t, sizeof t, "Waiting for %s...", who_are(r, gone));
    else t[0] = 0;
    const char *label[4] = { "Start!", "Games", "CPUs", how[team_mode(r)] };
    if (r->game == PARTY) { snprintf(len, sizeof len, r->party_teams ? "%d in teams" : "%d games", lengths[r->party]); label[3] = len; } // how many, and teams (0142)
    int all = buttons(r), pad = 12, gap = 6, sum = 0, x;
    for (int i = 0; i < all; i++) sum += text_width(label[i]);
    if (sum + all * pad + (all - 1) * gap > 228) pad = 10, gap = 4; // "Random teams" and "Choose teams": a little tighter, so all four fit
    x = 120 - (sum + all * pad + (all - 1) * gap) / 2;
    for (int i = 0; i < all; i++) {
        int wide = text_width(label[i]) + pad, on = i == (cpus ? 2 : r->focus), no = !i && (n < few || n > max || late >= 0);
        rect(x, 148, wide, 15, on ? RGB(248, 200, 32) : RGB(24, 40, 88)); rect(x + 2, 150, wide - 4, 11, no ? GREY_TAG : i ? RGB(48, 88, 200) : GREEN_TAG);
        text(x + wide / 2, 156, label[i], on ? YELLOW : WHITE);
        x += wide + gap;
    }
    if (!host) { // watching: what the picker does. After a minute without a button from them: hold A to go on for them (0148)
        snprintf(t, sizeof t, can_take(r, me) ? "Hold A: go on for %s  B: Back" : "%s is picking  B: Back", picker); // in the hint line: over the tiles it hid the bottom row's names
        if (r->picking == 3) party_settings(r);
        ui_hint(t);
        if (can_take(r, me)) hold_bar();
        return;
    }
    if (cpus) {
        int none = n > real, more = n < fill_to(r), both = none && more; // both: short words, or it doesn't fit
        snprintf(t, sizeof t, "%s  B: Done", cpu_as(r, r->pick) >= 0 ? "A: Remove" : taken(r, r->pick, -1) ? "Taken" : n >= max ? "Full" : both ? "A: CPU" : "A: Make this a CPU");
        if (none) strcat(t, both ? "  L: None" : "  L: No CPUs");
        if (more) snprintf(t + strlen(t), 20, "  R: Fill to %d", fill_to(r));
        ui_hint(t);
    }
    else if (r->picking == 3) party_settings(r);
    else ui_hint(r->focus == 1 ? "A: See all games  B: Close" : r->focus == 2 ? "A: Let the Miyoo play some characters" : r->focus == 3 && all > 3 ? r->game == PARTY ? "A: How many games, and teams" : team_mode(r) == 2 ? "Everyone chooses a team  A: Change" : team_mode(r) ? "Random teams  A: Change" : "Everyone for themselves  A: Change" :
            t[0] ? t : n < few ? "Alone? Press Up to add CPUs" : r->endless ? "A: Start  B: Close  Y: Top 5" : "A: Start  B: Close  START: Menu");
}
static const char *const cabinet_rows[37] = { // the game cabinet (0145), our own: a marquee, the screen, the buttons and the coin door. 26x37, its feet on the cell's bottom
    "..kkkkkkkkkkkkkkkkkkkkkk..", "..kYYYYYYYYYYYYYYYYYYYYk..", "..kYRRRRRRRRRRRRRRRRRRYk..", "..kYRRRRRRRRRRRRRRRRRRYk..", "..kYRRRRRRRRRRRRRRRRRRYk..",
    "..kYRRRRRRRRRRRRRRRRRRYk..", "..kYRRRRRRRRRRRRRRRRRRYk..", "..kYYYYYYYYYYYYYYYYYYYYk..", ".kkkkkkkkkkkkkkkkkkkkkkkk.", ".kRRkkkkkkkkkkkkkkkkkkRRk.",
    ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.",
    ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.",
    ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkbbbbbbbbbbbbbbbbkrRk.", ".kRrkkkkkkkkkkkkkkkkkkrRk.",
    "kkkkkkkkkkkkkkkkkkkkkkkkkk", "kEEEEEkEEEEEEEEEEEEEEEEEEk", "keEEERRREEEEEEEEBBEEYYEEek", "keeeeRReeeeeeeeeeeeeeeeeek", "kkkkkkkkkkkkkkkkkkkkkkkkkk",
    ".kRrRRRRRRRRRRRRRRRRRRrRk.", ".kRrRRRRRkkkkkkkkRRRRRrRk.", ".kRrRRRRRkyEkkyEkRRRRRrRk.", ".kRrRRRRRkEekkEekRRRRRrRk.", ".kRrRRRRRkkkkkkkkRRRRRrRk.",
    ".krrrrrrrrrrrrrrrrrrrrrrk.", ".kkkkkkkkkkkkkkkkkkkkkkkk." };
static const char *const play_rows[2][5] = { // "PLAY" on the marquee, 3x5 letters, in two colors that take turns
    { "YY..Y....Y..Y.Y", "Y.Y.Y...Y.Y.Y.Y", "YY..Y...YYY..Y.", "Y...Y...Y.Y..Y.", "Y...YYY.Y.Y..Y." },
    { "ww..w....w..w.w", "w.w.w...w.w.w.w", "ww..w...www..w.", "w...w...w.w..w.", "w...www.w.w..w." } };
static const char *const cpu_rows[5] = { ".ww.ww..w.w", "w...w.w.w.w", "w...ww..w.w", "w...w...w.w", ".ww.w...www" }; // a small "CPU" tag
static const char *const break_rows[5] = { "ww..ww..www..w..w.w", "w.w.w.w.w...w.w.w.w", "ww..ww..ww..www.ww.", "w.w.w.w.w...w.w.w.w", "ww..w.w.www.w.w.w.w" }; // ... and "BREAK" (0148)
static void draw_cabinet_art(const Room *r, int cx, int feet) { // cx: its middle on the screen, feet: the row under it
    int left = cx - 13, top = feet - 37, sx = left + 5, sy = top + 10, t = r->frame;
    shade(cx - 16, feet - 3, 32, 7, RGB(96, 224, 240), 5 + (t / 8 % 8 < 4 ? t / 8 % 4 : 3 - t / 8 % 4)); // the screen's glow on the snow
    art(cabinet_rows, 37, cx, top + 18, 0);
    art(play_rows[t / 30 & 1], 5, cx, top + 4, 0);
    rect(sx, sy, 16, 14, RGB(16, 32, 96));
    if (r->picker) { // the picker's face on the screen: rows 5 to 18 of their picture
        const Sheet *s = &art_people[pick_order[r->seat[r->picker - 1].cursor]];
        rect(sx, sy, 16, 14, t / 20 & 1 ? RGB(40, 88, 184) : RGB(48, 104, 208));
        for (int j = 0; j < 14; j++) for (int i = 0; i < 16; i++) if (s->px[(5 + j) * 16 + i] != CLEAR) rect(sx + i, sy + j, 1, 1, s->px[(5 + j) * 16 + i]);
    } else { // nobody picks: a little game of ping pong plays itself
        int bx = t % 24, by = t % 20;
        bx = bx < 12 ? bx : 24 - bx; by = by < 10 ? by : 20 - by;
        rect(sx + 1, sy + clampi(by - 1, 0, 10), 1, 4, RGB(96, 224, 240)); rect(sx + 14, sy + clampi(by - 1, 0, 10), 1, 4, RGB(248, 128, 192));
        rect(sx + 2 + bx, sy + 1 + by, 2, 2, 0xFFFF);
        for (int k = 0; k < 14; k += 4) rect(sx + 7, sy + k, 1, 2, RGB(72, 96, 160)); // the net
    }
    for (int j = 0; j < 14; j += 2) shade(sx, sy + j, 16, 1, RGB(8, 16, 48), 6); // scan lines
    shade(sx, sy, 16, 1, 0xFFFF, 10);
}
// ---- the park map (0145). Each Miyoo's camera follows its own person; everyone else walks there too
static void walker_at(const Room *r, int p, int *x, int *feet) { // map pixels: the middle, and the row under the feet. On a bench: on its planks
    const Walker *w = &r->walk[p];
    if (w->sit && w->sit != SIT_SNOW) { *x = park_benches[2 * w->sit - 2] * 16 + 8; *feet = park_benches[2 * w->sit - 1] * 16 + 13; return; }
    *x = w->cx * 16 + 8 - dir_x[w->face] * w->left / 10;
    *feet = w->cy * 16 + 16 - dir_y[w->face] * w->left / 10;
}
static int behind(int x, int feet) { // like single player's boxes: feet inside an object's box are behind the top layer; in front of one that overlaps them wins
    int on = 0;
    for (int i = 0; i < park_object_count; i++) {
        const int16_t *o = park_objects[i];
        if (x - 5 < o[1] && x + 5 > o[0] && feet > o[2] && feet < o[3]) on = 1;
        else if (feet >= o[3] && feet - 30 < o[3] && x - 7 < o[1] && x + 7 > o[0]) return 0;
    }
    return on;
}
static void draw_person(const Room *r, int p, int cam_x, int cam_y) {
    static const int8_t frames[4] = { MAN_DOWN, MAN_UP, MAN_SIDE, MAN_SIDE };
    const Walker *w = &r->walk[p];
    int x, feet, chr = pick_order[r->seat[p].cursor], moving = w->left || w->step;
    walker_at(r, p, &x, &feet);
    x -= cam_x; feet -= cam_y;
    if (x < -16 || x > GW + 16 || feet < 0 || feet > GH + 40) return;
    if (w->sit == SIT_SNOW) { disc(x, feet - 1, 7, 2, RGB(176, 184, 208)); sprite(&art_people[chr], MAN_SIT, x, feet - 12, 0); } // every bench taken (0148): sitting on the snow, lower, on a shadow
    else if (w->sit) sprite(&art_people[chr], MAN_SIT, x, feet - 16, 0);
    else {
        disc(x, feet - 1, 6, 2, RGB(176, 184, 208)); // a shadow on the snow
        sprite(&art_people[chr], frames[w->face] + (moving ? walk_frame(w->step * (w->run ? 2 : 1)) : 0), x, feet - 16, w->face == FACE_LEFT);
    }
    if (w->splat) sprite(&art_fx, 4, x, feet - 20 + (SPLAT - w->splat) / 12, 0); // a snowball hit them: it slides down a little
}
static void puff_at(int x, int feet, int puff) { for (int i = 0; i < 5; i++) disc(x - 10 + i * 5, feet - 4 - (30 - puff) / 3 - i % 2 * 4, 3 + puff / 10, 2 + puff / 12, 0xFFFF); } // a puff of snow: 30 down to 1
static const char *const tag_digits[10][5] = { // 3x5 digits for "CPU x3", a crowd of CPUs under one tag
    { "www", "w.w", "w.w", "w.w", "www" }, { ".w.", "ww.", ".w.", ".w.", "www" }, { "ww.", "..w", ".w.", "w..", "www" }, { "ww.", "..w", ".w.", "..w", "ww." }, { "w.w", "w.w", "www", "..w", "..w" },
    { "www", "w..", "ww.", "..w", "ww." }, { ".ww", "w..", "www", "w.w", "www" }, { "www", "..w", ".w.", ".w.", ".w." }, { "www", "w.w", "www", "w.w", "www" }, { "www", "w.w", "www", "..w", "ww." } };
static const char *const tag_x[5] = { "...", "w.w", ".w.", "w.w", "..." };
static struct Tag { int x, y, cpus, sum; } tag_at[MAXP + 1]; // drawing only: the tags over heads (the middle, the top; cpus 0: your arrow)
static int tags;
static void draw_tag(const Room *r, int p, int me, int cam_x, int cam_y) { // yours: an arrow. CPUs: a small "CPU" (0145: no names over heads), drawn later by draw_cpu_tags
    int x, feet;
    walker_at(r, p, &x, &feet);
    x -= cam_x; feet -= cam_y;
    if (r->walk[p].puff > 0) puff_at(x, feet, r->walk[p].puff); // the puff of snow they came in with
    if (p == me) ui_arrow(x, feet - 38, 0, RGB(248, 200, 32));
    else if (r->seat[p].stand && tags <= MAXP) tag_at[tags++] = (struct Tag){ x, feet - 42, -1, 0 }; // on a break (0148): a small "Break"
    else if (r->seat[p].cpu) { // CPUs standing close share one tag, "CPU x2", so a crowd never makes a pile over the cabinet
        int y = feet - 42, k;
        for (k = 0; k < tags; k++) if (tag_at[k].cpus && abs(tag_at[k].x - x) < 15 && abs(tag_at[k].y - y) < 9) break;
        if (k < tags) { tag_at[k].cpus++; tag_at[k].sum += x; }
        else if (tags <= MAXP) tag_at[tags++] = (struct Tag){ x, y, 1, x };
    }
}
static int tag_fits(int x, int y, int half, int at[][3], int placed, int cab_x, int cab_feet) { // clear of the cabinet with its PLAY sign and of the tags already placed, with a gap
    if (abs(x - cab_x) < 15 + half && y + 9 > cab_feet - 39 && y < cab_feet) return 0;
    for (int i = 0; i < placed; i++) if (abs(at[i][0] - x) < at[i][2] + half + 2 && abs(at[i][1] - y) < 11) return 0;
    return 1;
}
static void draw_cpu_tags(int cab_x, int cab_feet) { // then each tag moves clear of your arrow, the cabinet and the tags already placed (they never overlap, 0145):
    int placed = 0, at[MAXP + 1][3]; // the middle, the top, half the width                // beside the cabinet first, then up
    for (int k = 0; k < tags; k++) {
        int n = tag_at[k].cpus, x = n > 0 ? tag_at[k].sum / n : tag_at[k].x, y = tag_at[k].y, half = n > 1 || n < 0 ? 12 : n ? 8 : 7;
        if (n) for (int d = 0; d < 16; d++) {
            int side = x < cab_x ? cab_x - 16 - half : cab_x + 16 + half, ty = y - 11 * d; // its own side of the cabinet
            if (tag_fits(x, ty, half, at, placed, cab_x, cab_feet)) { y = ty; break; }
            if (abs(x - cab_x) < 15 + half && tag_fits(side, ty, half, at, placed, cab_x, cab_feet)) { x = side; y = ty; break; }
        }
        at[placed][0] = x; at[placed][1] = y; at[placed++][2] = half;
        if (!n) continue;
        if (n < 0) { rect(x - 11, y, 23, 9, RGB(120, 56, 136)); art(break_rows, 5, x + 1, y + 5, 0); continue; }
        if (n == 1) { rect(x - 7, y, 15, 9, RGB(56, 64, 88)); art(cpu_rows, 5, x + 1, y + 5, 0); continue; }
        rect(x - 11, y, 23, 9, RGB(56, 64, 88)); art(cpu_rows, 5, x - 3, y + 5, 0); art(tag_x, 5, x + 5, y + 5, 0); art(tag_digits[n < 10 ? n : 9], 5, x + 9, y + 5, 0);
    }
}
static void draw_deer(const Room *r, int i, int cam_x, int cam_y) { // the reindeer outside the Roost: they look round; a petted one hops, its nose glows, a heart rises
    static const int8_t look[12] = { 0, 0, 0, 1, 1, 1, 1, 0, 0, 2, 2, 0 };
    int x = park_reindeer[2 * i] - cam_x, y = park_reindeer[2 * i + 1] - cam_y, pet = r->deer == i + 1, since = 240 - r->glow, k = since % 14;
    if (pet && since < 28) y -= 24 * k * (14 - k) / 196; // two little hops
    sprite(&art_reindeer, pet ? 0 : look[(r->frame / 24 + i * 5) % 12], x, y, 0);
    if (pet && r->glow / 6 % 4) sprite(&art_fx, 10, x + 14, y - 6, 0);
    if (pet && since >= 28 && since < 73) sprite(&art_heart, 0, x + 4, y - 22 - (since - 28) / 3, 0);
}
static void draw_tree(const Room *r, int cam_x, int cam_y) { // everything on the tree (0145): every ornament gold, the star, twinkling lights
    for (int g = 0; g < 7; g++) sprite(&art_ornaments, g * 3 + 2, park_tree_hooks[2 * g] - cam_x, park_tree_hooks[2 * g + 1] - cam_y, 0);
    sprite(&art_ornaments, 22, park_tree_star[0] - cam_x, park_tree_star[1] - cam_y, 0);
    for (int i = 0; i < park_light_count; i++) {
        int x = park_lights[i][0] - cam_x, y = park_lights[i][1] - cam_y, beat = (r->frame / 12 + i * 7) % 10;
        if (beat < 3) rect(x, y, 1, 2, RGB(40, 64, 48)); // off for a moment
        else if (beat < 6) { shade(x - 1, y - 1, 3, 4, park_lights[i][2], 14); rect(x, y, 1, 2, park_lights[i][2]); shade(x, y, 1, 2, 0xFFFF, 14); } // bright, with a glow
    }
    int which = r->frame / 70 % 8, at = r->frame % 70; // a sparkle on one ornament now and then, the star too
    if (at < 9) sprite(&art_ornaments, 23, (which < 7 ? park_tree_hooks[2 * which] : park_tree_star[0]) + 4 - cam_x, (which < 7 ? park_tree_hooks[2 * which + 1] : park_tree_star[1]) - 4 - cam_y, 0);
}
enum { DEER_A = MAXP, DEER_B, CABINET }; // things on the map besides people, for the draw order
static void thing_at(const Room *r, int k, int *x, int *feet) {
    if (k < MAXP) walker_at(r, k, x, feet);
    else if (k == CABINET) { *x = CAB_X * 16 + 8; *feet = CAB_Y * 16 + 16; }
    else { *x = park_reindeer[2 * (k - DEER_A)]; *feet = park_reindeer[2 * (k - DEER_A) + 1] + 16; }
}
static void draw_thing(const Room *r, int k, int cam_x, int cam_y) {
    if (k < MAXP) draw_person(r, k, cam_x, cam_y);
    else if (k == CABINET) draw_cabinet_art(r, CAB_X * 16 + 8 - cam_x, CAB_Y * 16 + 16 - cam_y);
    else draw_deer(r, k - DEER_A, cam_x, cam_y);
}
static void draw_map(const Room *r, int me) {
    int x = CAB_X * 16 + 8, feet = CAB_Y * 16 + 32, order[MAXP + 3], n = 0;
    if (on_map(r, me)) walker_at(r, me, &x, &feet);
    int cam_x = clampi(x - GW / 2, 0, 512 - GW), cam_y = clampi(feet - 20 - GH / 2, 0, 512 - GH); // a little more above them: the tree over the cabinet
    for (int y = 0; y < GH; y++) memcpy(small + y * GW, art_world.px + (cam_y + y) * 512 + cam_x, GW * sizeof *small);
    for (int i = 0; i < 10; i++) sprite(&art_fx, 37 + i, park_tree_present_slots[2 * i] - cam_x, park_tree_present_slots[2 * i + 1] - cam_y, 0); // the pile of presents (world_map.cpp's PILE_FRAME), behind everyone
    for (int p = 0; p < MAXP; p++) if (r->walk[p].ball < 0) sprite(&art_fx, 4, r->walk[p].bx - cam_x, r->walk[p].by - cam_y, 0); // snowballs that landed on the snow
    for (int k = 0; k < MAXP + 3; k++) if (k >= MAXP || on_map(r, k)) { // nearest last
        int i = n++, f, fx, g;
        thing_at(r, k, &fx, &f);
        while (i > 0 && (thing_at(r, order[i - 1], &fx, &g), g > f)) { order[i] = order[i - 1]; i--; }
        order[i] = k;
    }
    for (int i = 0; i < n; i++) { int px, f; thing_at(r, order[i], &px, &f); if (order[i] != CABINET && behind(px, f)) draw_thing(r, order[i], cam_x, cam_y); }
    for (int y = 0; y < GH; y++) { // the top layer: roofs and treetops over the people behind them
        const uint16_t *s = art_world_top.px + (cam_y + y) * 512 + cam_x;
        for (int k = 0; k < GW; k++) if (s[k] != CLEAR) small[y * GW + k] = s[k];
    }
    draw_tree(r, cam_x, cam_y);
    for (int i = 0; i < n; i++) { int px, f; thing_at(r, order[i], &px, &f); if (order[i] == CABINET || !behind(px, f)) draw_thing(r, order[i], cam_x, cam_y); }
    for (int p = 0; p < MAXP; p++) { // snowballs in the air, over everything
        const Walker *w = &r->walk[p];
        if (!on_map(r, p) && w->puff < 0) { walker_at(r, p, &x, &feet); puff_at(x - cam_x, feet - cam_y, -w->puff); } // the puff someone left in
        if (w->ball <= 0 || !on_map(r, p)) continue;
        int T = flight(w), k = w->ball, to_x = w->bx + dir_x[w->bface] * w->blen, to_y = w->by + dir_y[w->bface] * w->blen, q = w->hit - 1;
        if (q >= 0 && on_map(r, q)) { walker_at(r, q, &to_x, &to_y); to_y -= 20; } // it follows who it hits
        sprite(&art_fx, 3, w->bx + (to_x - w->bx) * k / T - cam_x, w->by + (to_y - w->by) * k / T - 40 * k * (T - k) / (T * T) - cam_y, 0);
    }
    if (r->poof) puff_at(r->poof_x - cam_x, r->poof_y - cam_y, r->poof); // a CPU that made room for someone who joined
    tags = 0;
    if (on_map(r, me)) { walker_at(r, me, &x, &feet); tag_at[tags].x = x - cam_x; tag_at[tags].y = feet - cam_y - 42; tag_at[tags++].cpus = 0; } // your arrow first: CPU tags keep clear of it
    for (int i = 0; i < n; i++) if (order[i] < MAXP) draw_tag(r, order[i], me, cam_x, cam_y);
    draw_cpu_tags(CAB_X * 16 + 8 - cam_x, CAB_Y * 16 + 16 - cam_y);
}
static void banner(int bottom, const char *t) { // too wide: two lines, cut after the ": "
    char a[64], *b = strstr(strcpy(a, t), ": ");
    int y = bottom - 15;
    if (text_width(t) <= 220 || !b) { int w = text_width(t) + 16; rect(120 - w / 2, y, w, 15, RGB(248, 200, 32)); rect(121 - w / 2, y + 1, w - 2, 13, RGB(208, 32, 48)); text(120, y + 8, t, WHITE); return; }
    b[1] = 0; b += 2; y -= 13;
    int w = (text_width(a) > text_width(b) ? text_width(a) : text_width(b)) + 16;
    rect(120 - w / 2, y, w, 28, RGB(248, 200, 32)); rect(121 - w / 2, y + 1, w - 2, 26, RGB(208, 32, 48)); text(120, y + 8, a, WHITE); text(120, y + 20, b, WHITE);
}
static void draw_park(const Room *r, int me) {
    char t[64];
    int mine = me >= 0 && r->picker == me + 1, look = me >= 0 && ui_browse >= 0 && !mine;
    if (mine && !r->starting) { draw_cabinet(r, me); return; }
    if (look && r->picker && !r->starting) { draw_cabinet(r, me); return; } // watching the picker. Not in the 3 seconds: everyone sees the banner (0145)
    if (look) { int n = people(r), real = humans(r); news_y = NEWS_HINT; ui_pick(r, me, ui_browse, ui_browse_tab, 0, 0, score_list(n, n > real), r->frame); return; } // browsing: nobody is picking
    draw_map(r, me);
    if (r->starting && me >= 0 && r->seat[me].late) { snprintf(t, sizeof t, "%s starts: you play the next game", game_name(choice(r))); banner(161, t); } // joined during the 3 seconds (0145)
    else if (r->starting) { snprintf(t, sizeof t, "%s starts in %d...", game_name(choice(r)), (r->starting + 59) / 60); banner(161, t); } // over the hint line: clear of the cabinet and the news at the top
    else if (r->phase == RESULT || r->phase == PODIUM) banner(161, "Results are on: you play the next game"); // the game is over
    else if (r->phase != LOBBY) { snprintf(t, sizeof t, "%s is on: you play the next game", game_name(choice(r))); banner(161, t); }
    else if (r->picker) { snprintf(t, sizeof t, "%s is picking a game", names[pick_order[r->seat[r->picker - 1].cursor]]); banner(161, t); }
    if (me < 0) { ui_hint("START: Menu"); return; }
    const Walker *w = &r->walk[me];
    int x = w->cx + dir_x[w->face], y = w->cy + dir_y[w->face]; // what A does: what they face
    if (can_take(r, me)) { snprintf(t, sizeof t, "Hold A: go on for %s  B: Run", names[pick_order[r->seat[r->picker - 1].cursor]]); ui_hint(t); hold_bar(); return; } // the picker pressed nothing for a minute (0148)
    ui_hint(mine ? "B: Cancel" : r->seat[me].stand ? "On a break  A: I'm back!  START: Menu" : w->sit ? "A: Stand up  START: Menu" : at_cabinet(r, me) && r->phase == LOBBY ? r->picker ? "A: Watch  B: Run  START: Menu" : "A: Games  B: Run  START: Menu" :
            bench_at(x, y) >= 0 ? "A: Sit  B: Run  START: Menu" : yard(x, y) ? "A: Pet  B: Run  START: Menu" : !wall(x, y) ? "A: Snowball  B: Run  START: Menu" : "B: Run  START: Menu");
}
// "Who are you?" in the room: only free characters (or a CPU's: it goes). For someone who just joined, or chose "Change character"
static void draw_who(const Room *r, int me) {
    int taken_ = 0, c = r->seat[me].cursor, gone;
    for (int i = 0; i < 10; i++) taken_ |= (taken(r, i, me) && (cpu_as(r, i) < 0 || r->phase != LOBBY)) << i; // a CPU's goes only in the park: in a game it plays
    gone = taken_ >> c & 1;
    ui_who(c, taken_, r->frame);
    ui_hint(gone ? "Taken! Choose someone else  B: Menu" : cpu_as(r, c) >= 0 ? "A: That's me! (not the CPU)  B: Menu" : "A: That's me!  B: Menu");
}
static const char *boss_name(const Room *r) { return names[pick_order[r->seat[r->boss].cursor]]; }
static void wait_hint(const Room *r, int me, const char *more) { // I'm ready, the others aren't. more: added when it fits
    char t[120], go[40] = "", both[90];
    int take = can_take(r, me);
    if (me >= 0 && r->seat[me].stand) { ui_hint("A CPU plays for you  A: I'm back!"); return; } // on a break (0148): on the how-to and the teams screen too, so they know
    if (me != r->boss) { // everyone sees who can move things on (0148), and after a long time without a button from them: "Hold A to go on"
        if (take) strcpy(go, "Hold A to go on");
        else if (waits(r) != 1 << r->boss) snprintf(go, sizeof go, "%s can go on", boss_name(r));
        snprintf(both, sizeof both, "%s%s%s", go, *go && *more ? "  " : "", more);
        wait_text(t, sizeof t, r, waits(r), both);
        if (text_width(t) > 222) wait_text(t, sizeof t, r, waits(r), go);
        if (text_width(t) > 222) wait_text(t, sizeof t, r, waits(r), "");
    } else {
        snprintf(t, sizeof t, "Hold A: a CPU plays for %s", who_are(r, waits(r))); // 0148: "Don't wait" gives a CPU to whom it skips
        if (text_width(t) > 226) strcpy(t, "Hold A: a CPU plays for 2 people"); // two long names
        if (*more && text_width(t) + 10 + text_width(more) <= 222) snprintf(t + strlen(t), sizeof t - strlen(t), "  %s", more);
    }
    ui_hint(waits(r) ? t : "");
    if (waits(r) && (me == r->boss || take)) hold_bar();
}
static void mini_in(int chr, int f, int cx, int top, int h) { // a mini cut to the rows top .. top + h - 1, head first: a crowded team's rows don't cover each other
    uint16_t keep[16][16];
    int left = cx - 8, y0 = top - 1; // the mini's first row is empty
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if ((unsigned)(left + x) < GW && (unsigned)(y0 + y) < GH) keep[y][x] = small[(y0 + y) * GW + left + x];
    sprite(&art_mini[chr], f, cx, y0 + 8, 0);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if ((y0 + y < top || y0 + y >= top + h) && (unsigned)(left + x) < GW && (unsigned)(y0 + y) < GH) small[(y0 + y) * GW + left + x] = keep[y][x];
}
static void draw_teams(const Room *r, int me) {
    int row[2] = { 0, 0 }, ready = 0, cpus = 0, real = 0;
    char t[48];
    ui_page(r->game == PARTY ? "Teams for the party" : "Choose your team", r->frame); // PARTY: a Team Party's, kept for all its games (0142)
    for (int b = 0; b < 2; b++) {
        rect(4 + b * 118, 20, 114, 126, team_colors[b]); rect(6 + b * 118, 36, 110, 108, b ? RGB(208, 224, 255) : RGB(255, 216, 216));
        snprintf(t, sizeof t, b ? "Blue: %d" : "Red: %d", sides(r, b)); text(61 + b * 118, 28, t, WHITE);
    }
    for (int p = 0; p < MAXP; p++) if (in_round(r, p)) { // one column; with more than 5 on a team the rows get closer. Not who joined meanwhile: they are on the map
        const Seat *s = &r->seat[p];
        int b = s->side, k = row[b]++, n = sides(r, b), pitch = n > 5 ? 104 / n : 21, h = pitch < 20 ? pitch : 20, chr = pick_order[s->cursor], x = 8 + b * 118, y = (n > 5 ? 39 + pitch / 2 : 47) + k * pitch, ok = s->ready, bot = s->cpu || s->stand;
        if (p == me) rect(x - 1, y - h / 2, 107, h, RGB(255, 236, 128));
        if (bot) rect(x - 1, y - h / 2, 107, h, b ? RGB(176, 184, 208) : RGB(208, 176, 184)); // CPUs: a grey row
        if (me == r->boss && p == r->pick && movable(r, p)) { frame(x - 1, y - h / 2, 107, h, RGB(232, 40, 48)); frame(x, y - h / 2 + 1, 105, h - 2, RGB(232, 40, 48)); } // the host's cursor
        if (pitch < 16) mini_in(chr, ok && !bot ? MINI_CHEER : MINI_DOWN, x + 8, y - h / 2, h); else sprite(&art_mini[chr], ok && !bot ? MINI_CHEER : MINI_DOWN, x + 8, y, 0);
        text_at(x + 20, y + 1, names[chr], p == me ? RED : DARK);
        if (pitch < 16) { if (bot || ok) text_at(x + 102 - text_width(bot ? "CPU" : "OK"), y + 1, bot ? "CPU" : "OK", bot ? DARK : GREEN); } // too close for tags
        else if (bot) ui_tag(x + 70, y, "CPU", GREY_TAG);
        else if (ok) ui_tag(x + 74, y, "OK", GREEN_TAG);
        ready += ok && !s->cpu; cpus += bot; real += !s->cpu;
    }
    snprintf(t, sizeof t, "Ready: %d of %d", ready, real);
    if (!teams_fit(r)) snprintf(t, sizeof t, "At most %d on a team!", team_cap(r)); // the CPUs fill up the smaller team (0142), the host can't start (0143)
    text(120, 156, !sides(r, 0) || !sides(r, 1) ? "Each team needs a player!" : t, YELLOW);
    if (me >= 0 && r->seat[me].ready) wait_hint(r, me, "B: Not ready");
    else ui_hint(me != r->boss || !cpus ? "A: Ready  Left/Right: Change team" : "A: Ready  +: Move yourself or a CPU");
}

// ---- the how-to: the game plays itself on a little Miyoo. Only for drawing, so this isn't part of the room.
static struct { int game, page, chr, teams, mine, frame, t, line; Match m; _Alignas(8) uint8_t state[GAME_BYTES]; } demo; // mine: the viewer's team
static uint16_t demo_px[90][120];
static int demo_buttons(const GameDef *d, const char *const *how, int p) {
    static const uint8_t dirs[8] = { BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP | BTN_RIGHT, BTN_LEFT, BTN_UP, BTN_RIGHT | BTN_DOWN, BTN_LEFT | BTN_DOWN };
    const Match *m = &demo.m;
    if (d->demo) return d->demo(demo.state, m, p, demo.line) & GAME_KEYS;
    char key = demo.line < 0 ? '+' : *how[demo.line];
    return dirs[(m->tick / 40 * 3 + p * 5) & 7] | (key != 'B' && (m->tick + p * 23) % 60 < 14 ? BTN_A : 0) | (key != 'A' && (m->tick + p * 31) % 90 > 80 ? BTN_B : 0);
}
#define DEMO_SKIP 0x8000 // a demo() that returns this for seat 0 (with its buttons) is fast-forwarded, up to 2 seconds a frame, until it stops: a how-to line about
                         // something that comes late in a game can show it at once (Snow Fort's blizzard, 0137). Never reaches the game (GAME_KEYS)
static void run_demo(const Room *r, int me) { // one step for every frame of the room
    const GameDef *d = games[r->game];
    Match *m = &demo.m;
    int page = me >= 0 && r->seat[me].page, chr = me >= 0 ? pick_order[r->seat[me].cursor] : 0, lines = 0, gap = r->frame - demo.frame;
    int mine = r->m.teams && me >= 0 && r->m.here[me] ? r->m.team[me] : 0; // seat 0 is you, in your team's colour: blue players see themselves blue
    const char *const *how = how_lines(r);
    while (lines < 3 && how[lines]) lines++;
    if (demo.game != r->game || demo.page != page || demo.chr != chr || demo.teams != r->m.teams || demo.mine != mine || m->endless != r->m.endless || gap > 30 || gap < -30 || !m->players) { demo.t = 0; m->over = 1; }
    else if (gap) demo.t++;
    int line = page && lines ? demo.t / 180 % lines : -1;
    demo.game = r->game; demo.page = page; demo.chr = chr; demo.teams = r->m.teams; demo.mine = mine; demo.frame = r->frame;
    demo.line = line; // the game just goes on when the line changes
    if (m->over) {
        memset(m, 0, sizeof *m); memset(demo.state, 0, sizeof demo.state);
        m->seed = 5; m->teams = r->m.teams; m->endless = r->m.endless; m->players = d->max < 4 ? d->max : 4;
        for (int p = 0; p < m->players; p++) { m->here[p] = 1; m->who[p] = (chr + p * 3) % 10; m->team[p] = m->teams ? (p & 1) ^ mine : 0; } // seats 0 and 2 on your team, 1 and 3 on the other
        d->start(demo.state, m);
    } else if (gap) {
        for (int p = 0; p < m->players; p++) { int b = demo_buttons(d, how, p); m->pressed[p] = b & ~m->held[p]; m->held[p] = b; }
        d->step(demo.state, m);
        m->tick++;
        for (int k = 0; k < 120 && d->demo && !m->over && d->demo(demo.state, m, 0, line) & DEMO_SKIP; k++) {
            for (int p = 0; p < m->players; p++) { int b = demo_buttons(d, how, p); m->pressed[p] = b & ~m->held[p]; m->held[p] = b; }
            d->step(demo.state, m);
            m->tick++;
        }
    }
    d->draw(demo.state, m, 0);
    for (int y = 0; y < 90; y++) for (int x = 0; x < 120; x++) { // half the size
        const uint16_t *s = small + y * 2 * GW + x * 2;
#define HALF(a, b) ((((a) & 0xF7DE) >> 1) + (((b) & 0xF7DE) >> 1))
        demo_px[y][x] = HALF(HALF(s[0], s[1]), HALF(s[GW], s[GW + 1]));
    }
}
static void draw_miyoo(int x, int y, int unused) { // 130x128. unused: buttons the game doesn't use, left out
    int b = demo.m.held[0], cx = x + 25, cy = y + 112;
    rect(x + 2, y, 126, 128, RGB(120, 128, 152)); rect(x, y + 2, 130, 124, RGB(120, 128, 152));
    rect(x + 2, y + 1, 126, 125, RGB(232, 236, 244)); rect(x + 1, y + 2, 128, 122, RGB(232, 236, 244));
    rect(x + 3, y + 3, 124, 94, RGB(24, 24, 40));
    for (int i = 0; i < 90; i++) memcpy(small + (y + 5 + i) * GW + x + 5, demo_px[i], sizeof demo_px[i]);
    if ((unused & 15) != 15) { rect(cx - 12, cy - 4, 25, 9, RGB(48, 48, 64)); rect(cx - 4, cy - 12, 9, 25, RGB(48, 48, 64)); } // no D-pad when the game has no use for it (Stop the Clock, 0144)
    if (b & BTN_LEFT) rect(cx - 11, cy - 3, 7, 7, RGB(248, 200, 32));
    if (b & BTN_RIGHT) rect(cx + 5, cy - 3, 7, 7, RGB(248, 200, 32));
    if (b & BTN_UP) rect(cx - 3, cy - 11, 7, 7, RGB(248, 200, 32));
    if (b & BTN_DOWN) rect(cx - 3, cy + 5, 7, 7, RGB(248, 200, 32));
    for (int i = 0, k = 0; i < 4 && k < 2; i++) if (b & (BTN_L << i)) { // L, R, X and Y only show while the game presses them, at most two
        static const char *const key[4] = { "L", "R", "X", "Y" };
        int bx = x + 47 + k++ * 16, by = y + 112;
        if (i < 2) { rect(bx - 7, by - 8, 15, 15, RGB(248, 200, 32)); rect(bx - 6, by - 7, 13, 13, RGB(48, 48, 64)); }
        else { disc(bx, by, 7, 7, RGB(248, 200, 32)); disc(bx, by, 6, 6, RGB(48, 48, 64)); }
        text(bx, by, key[i], WHITE);
    }
    for (int i = 0; i < 2; i++) { // B, A
        int down = b & (i ? BTN_A : BTN_B) ? 1 : 0, bx = x + 84 + i * 25, by = y + 115 - i * 6;
        if (unused & (i ? BTN_A : BTN_B)) continue;
        if (down) disc(bx, by, 11, 11, RGB(248, 200, 32));
        sprite(&art_buttons, (i ? 0 : 2) + down, bx, by + down, 0);
        text(bx + 1, by + 1 + down, i ? "A" : "B", WHITE);
    }
}
static void draw_howto(const Room *r, int me) {
    const GameDef *d = games[r->game];
    const Match *m = &r->m;
    char t[48];
    int in = me >= 0 && m->here[me], at = me >= 0 && r->seat[me].page, ready = 0, n = count_here(m), x = 4;
    run_demo(r, me);
    ui_page(d->name, r->frame);
    if (r->party_at >= 0) { party_label(r, t, sizeof t); text_at(4, 9, t, YELLOW); }
    snprintf(t, sizeof t, "< %d/2 >", at + 1); text_at(236 - text_width(t), 9, t, WHITE);
    draw_miyoo(1, 18, d->unused);
    box(133, 18, 104, 128);
    if (!at) {
        int c = r->game | (m->endless ? ENDLESS : 0);
        ui_picture(c, 161, 25, 1, r->frame);
        kind_tag(c, m->teams, 180 - text_width(kinds[kind(c, m->teams)]) / 2, 69);
        ui_wrap(141, 85, 92, goal_in(c, m->teams), DARK);
        if (m->teams && in) ui_tag(141, 133, m->team[me] ? "You are BLUE" : "You are RED", team_colors[m->team[me]]);
    } else for (int i = 0; i < 3; i++) if (how_lines(r)[i]) {
        if (i == demo.line) rect(137, 22 + i * 40, 96, 40, RGB(255, 228, 136));
        ui_wrap(140, 30 + i * 40, 92, how_lines(r)[i], i == demo.line ? RED : DARK);
    }
    for (int b = 0; b < 2; b++, x += m->teams ? 4 : 0) // everyone: green is ready. Red team left, blue team right
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == b) {
            int ok = r->seat[p].ready && !(r->gone >> p & 1 && !r->seat[p].stand);
            rect(x, 147, 16, 18, color_of(m, p)); rect(x + 1, 148, 14, 16, ok ? RGB(88, 208, 96) : RGB(56, 64, 104));
            sprite(&art_mini[m->who[p]], ok ? MINI_CHEER : MINI_DOWN, x + 8, 156, 0);
            ready += ok; x += 16;
        }
    snprintf(t, sizeof t, "Ready %d/%d", ready, n); text_at(236 - text_width(t), 156, t, ready * 2 >= n ? GREEN : WHITE);
    if (in && r->seat[me].ready) wait_hint(r, me, "B: Not ready"); else ui_hint(!in ? "You play in the next game" : at ? "A: Ready!  START: Menu" : "A: Next  START: Menu");
    if (r->decider && r->timer < 150) { // the Decider (0142): a big ribbon for 2.5 seconds, then "Decider!" stays at the top left
        int y = 58;
        rect(8, y + 6, 224, 30, RGB(136, 16, 32)); rect(16, y, 208, 42, RGB(208, 32, 48)); rect(16, y + 41, 208, 1, RGB(136, 16, 32)); // 208 wide: "Red 13 - 13 Blue: one more game" is 195
        text_big(120, y + 17, "Decider!", YELLOW, 2);
        snprintf(t, sizeof t, "Red %d - %d Blue: one more game", r->tally[0], r->tally[1]); text(120, y + 34, t, WHITE);
    }
}
static const char *const next_names[2] = { "Back to the park", "Play again" }; // by Room.again
static int choice_pill(int x, const char *t, int on, int cursor) { // a button in the bottom line, like the cabinet's. Returns its width. on 2: gray, it can't be chosen
    int w = text_width(t) + 12;
    rect(x, 165, w, 15, cursor ? RGB(248, 200, 32) : NIGHT_BLUE); rect(x + 2, 167, w - 4, 11, on == 2 ? GREY_TAG : on ? GREEN_TAG : RGB(48, 88, 200));
    text(x + w / 2, 173, t, on == 1 && cursor ? YELLOW : WHITE);
    return w;
}
static void again_hint(const Room *r, int me) { // a single game's results (0134): only the boss chooses (0145), everyone sees the choice and does nothing
    int boss = me == r->boss, ok = again_fits(r), again = r->again && ok;
    char t[64];
    if (r->timer < readable(r)) { ui_hint(""); return; }
    ui_hint("");
    if (boss && r->sure) { // the second question: it is for everyone
        box(24, 64, 192, 48);
        text(120, 78, "This is for everyone.", DARK);
        text(120, 96, again ? "Play again?" : "Back to the park?", RED);
        ui_hint("A: Yes  B: No");
        return;
    }
    if (boss) { // A, then the two buttons; Left/Right moves between them. Play again is gray when the room doesn't fit the game any more
        int w = 13 + 6 + text_width(next_names[1]) + 12 + 4 + text_width(next_names[0]) + 12, x = 120 - w / 2;
        ui_key(x + 5, 172, 'A'); x += 19;
        x += choice_pill(x, next_names[1], ok ? again : 2, again) + 4;
        choice_pill(x, next_names[0], !again, !again);
        ui_hint_wide = w;
        return;
    }
    int take = can_take(r, me); // the boss pressed nothing for 30 seconds: anyone who played may hold A to go on with what they chose (0148)
    snprintf(t, sizeof t, take ? "Hold A to go on:" : "%s chooses:", boss_name(r)); // everyone else: what the boss chose
    int w = text_width(t) + 4 + text_width(next_names[again]) + 12, x = 120 - w / 2;
    text_at(x, 173, t, WHITE); x += text_width(t) + 4;
    choice_pill(x, next_names[again], 1, 0);
    ui_hint_wide = w;
    if (take) hold_bar();
}
static void done_hint(const Room *r, int me, const char *t) {
    if (me >= 0 && r->seat[me].stand && r->timer >= readable(r)) { ui_hint("A CPU plays for you  A: I'm back!"); return; } // on a break (0148): the results and the podium too
    if (can_again(r)) { again_hint(r, me); return; }
    if (r->timer < readable(r)) ui_hint(r->phase == PODIUM ? "And the winner is..." : ""); else if (me >= 0 && waits(r) >> me & 1) ui_hint(t); else wait_hint(r, me, "");
}
// ---- the results page's extra lines (0140): a win count, a new personal best, the game's fun line. Where there is room under the places,
// one under the other (the last place takes turns when they don't all fit); without room in the title's ribbon, taking turns with the title
typedef struct { char t[4][64]; int n; } Lines;
static void add_line(Lines *l, const char *t) { if (l->n < 4 && *t) snprintf(l->t[l->n++], sizeof l->t[0], "%s", t); }
static const char *nth(int n) { int e = n % 100 / 10 == 1 ? 0 : n % 10; return e == 1 ? "st" : e == 2 ? "nd" : e == 3 ? "rd" : "th"; } // 1st, 2nd, 3rd, 11th, 12th, 13th, 21st
static int mine_now(const Room *r, int me) { return me >= 0 && me == scored_me && scored == r->run && !r->m.endless; } // this Miyoo counted this game for this seat
static int new_best(const Room *r, int me) { return mine_now(r, me) && fresh_best == 0; }
static void win_line(const Room *r, int me, Lines *l) { // "Adam's 5th win!"
    char t[64];
    if (!mine_now(r, me) || !win_now) return;
    snprintf(t, sizeof t, "%s's %d%s win!", names[r->m.who[me]], win_now, nth(win_now)); add_line(l, t);
}
static void best_line(const Room *r, int me, Lines *l) { // when the "Best!" tag had no room next to the number
    char t[64];
    best_text(t, sizeof t - 1, "New best: ", best_value(r, me), r->game); strcat(t, "!"); add_line(l, t);
}
static int fun_text(const Room *r, char *t, int size) { // the game's fun line, cut to 200 pixels if it wrote too much
    const GameDef *d = games[r->game];
    *t = 0;
    if (!d->fun || !d->fun(r->state, &r->m, t, size)) return 0;
    t[size - 1] = 0;
    for (int n = strlen(t); n && text_width(t) > 200; ) t[--n] = 0;
    return *t != 0;
}
static int best_tag(int left, int right, int cy, int draw) { // "Best!" against right, if it fits after left. Returns if it fits
    int w = text_width("Best!") + 8;
    if (right - w < left) return 0;
    if (draw) { rect(right - w, cy - 5, w, 11, NIGHT_BLUE); text_at(right - w + 4, cy, "Best!", YELLOW); } // 11 high: under a row (two columns) it stays clear of your row's white frame
    return 1;
}
static int put_lines(const Lines *l, int top, int bottom, int tick) { // in rows top .. bottom. Returns how many places there were for them, 0: no room
    int h = bottom - top + 1, k = h < 10 ? 0 : (h - 10) / 13 + 1;
    if (!l->n || !k) return 0;
    if (k > l->n) k = l->n;
    int cy = top + (h - (k - 1) * 13 - 10) / 2 + 5;
    for (int i = 0; i < k; i++, cy += 13) {
        const char *t = i < k - 1 ? l->t[i] : l->t[i + tick / 180 % (l->n - i)];
        int w = text_width(t);
        shade(120 - w / 2 - 4, cy - 6, w + 8, 12, NIGHT_BLUE, 24);
        text(120, cy, t, YELLOW);
    }
    return k;
}
extern int ui_title;
static int ribbon(const char *title, const Lines *l, int tick) { // the title's ribbon takes turns with the lines. Returns 1 while it shows one
    int at = tick / 180 % (l->n + 1);
    if (!at) return 0;
    const char *t = l->t[at - 1];
    int w = (text_width(t) > text_width(title) ? text_width(t) : text_width(title)) / 2 + 12, x = ui_title; // at least as wide as the title's, so it covers it
    rect(x - 8 - w, 4, 16 + 2 * w, 11, RGB(136, 16, 32));
    rect(x - w, 1, 2 * w, 15, RGB(208, 32, 48)); rect(x - w, 15, 2 * w, 1, RGB(136, 16, 32));
    text(x, 9, t, YELLOW);
    return 1;
}
static void draw_run(const Room *r, int me) { // after an endless run: the score and its top 5
    char t[64];
    Lines l = { .n = 0 };
    int known = scored == r->run, at = known ? fresh : -1, list = score_list(r->size, r->bots); // this Miyoo has added it
    int best = known && me >= 0 && me == scored_me && list >= 0 ? run_best[r->game][list][r->m.who[me]] : 0; // this Miyoo's person's own best (0140)
    ui_page(games[r->game]->name, r->frame);
    score_text(t, sizeof t, "", r->m.points, r->game);
    text_big(120, 31, t, YELLOW, 2);
    shade(4, 41, GW - 8, 31, RGB(16, 24, 72), 24); // over the string of lights and the tree, so the two lines can be read
    if (at < 0 && best > r->m.points) { score_text(t, sizeof t, "Good try! Your best: ", best, r->game); if (text_width(t) > 228) score_text(t, sizeof t, "Your best: ", best, r->game); } // missed the top 5
    else snprintf(t, sizeof t, "%s", at == 0 ? "New record!" : at > 0 ? "In the top 5!" : best ? "Good try! Your best yet!" : "Good try! Once more?");
    add_line(&l, t);
    if (fun_text(r, t, sizeof t)) add_line(&l, t);
    text(120, 49, l.t[r->timer / 180 % l.n], WHITE); // the fun line takes turns with it
    snprintf(t, sizeof t, "Top 5: %s", list_name(list));
    text(120, 65, t, WHITE);
    draw_top(r->game, list, 74, r->timer / 12 % 4 ? at : -1);
    done_hint(r, me, "A: Back to the park");
}
// The number next to a place (GameDef.shows or .result). brief: without the unit, when it doesn't fit
static void time_text(char *t, int size, const char *before, int frames, int brief) { // "42.17 s", "1:02.45"
    int cs = (int)((int64_t)abs(frames) * 100 / 60);
    if (cs >= 6000) snprintf(t, size, "%s%d:%02d.%02d", before, cs / 6000, cs / 100 % 60, cs % 100);
    else snprintf(t, size, brief ? "%s%d.%02d" : "%s%d.%02d s", before, cs / 100, cs % 100);
}
static int result_text(const Room *r, int p, char *t, int size, int brief) {
    const GameDef *d = games[r->game];
    const Match *m = &r->m;
    const char *unit = d->unit;
    int how = d->shows, v, n;
    *t = 0;
    if (d->result) return d->result(r->state, m, p, t, size) && *t;
    if (!how) return 0;
    v = how == SHOWS_SCORE ? m->score[p] : m->shown[p];
    if (how == SHOWS_TIME) {
        int best = 0;
        for (int q = 0; q < MAXP; q++) if (m->here[q] && m->shown[q] > 0 && (!best || m->shown[q] < best)) best = m->shown[q];
        if (v <= 0) snprintf(t, size, "-"); else time_text(t, size, v > best ? "+" : "", v > best ? v - best : v, brief);
        return 1;
    }
    n = unit && !brief ? (int)strlen(unit) : 0;
    if (how == SHOWS_SECONDS) { time_text(t, size, v < 0 ? "-" : "", v, 0); if (n) snprintf(t + strlen(t), size - strlen(t), " %s", unit); return 1; }
    if (n) snprintf(t, size, "%d %.*s", v, abs(v) == 1 && n > 1 && unit[n - 1] == 's' ? n - 1 : n, unit); else snprintf(t, size, "%d", v);
    return 1;
}
static const char OWN_TIME_UNIT[] = "s"; // count_text(): show a time in frames, "12.4 s"
static void count_text(char *t, int size, int v, const char *unit, int brief) { // "3 goals", "1 goal"; OWN_NONE: "-"
    int n = unit && !brief ? (int)strlen(unit) : 0;
    if (v == OWN_NONE) { snprintf(t, size, "-"); return; }
    if (unit == OWN_TIME_UNIT) { snprintf(t, size, brief ? "%d.%d" : "%d.%d s", v / 60, v % 60 * 10 / 60); return; } // .own_time: "12.4 s"
    if (n) snprintf(t, size, *unit == '%' ? "%d%.*s" : "%d %.*s", v, abs(v) == 1 && n > 1 && unit[n - 1] == 's' ? n - 1 : n, unit); else snprintf(t, size, "%d", v); // "%": "45%" (Paint the Snow, 0137)
}
static const char *own_unit(const GameDef *d) { return d->own_time ? OWN_TIME_UNIT : d->own; } // the unit count_text() gets for m->own[]
static int own_better(const GameDef *d, int a, int b) { // m->own[] value a goes before b: bigger, or with .own_time smaller; OWN_NONE last
    if (b == OWN_NONE) return a != OWN_NONE;
    if (a == OWN_NONE) return 0;
    return d->own_time ? a < b : a > b;
}
static void gain_text(const Room *r, int p, char *t, int size) { // Party Mode's points for a team: "+5". Team Party (0142): "+1" for a team that won (or tied), nothing for the other
    *t = 0;
    if (r->party_at >= 0 && (!r->party_teams || r->seat[p].gain)) snprintf(t, size, "+%d", r->seat[p].gain);
}
static void draw_tally(const Room *r, int right, int cy) { // a Team Party's points so far (0142): a red and a blue box with the numbers, right ending at right
    char t[8];
    for (int b = 1; b >= 0; b--) {
        snprintf(t, sizeof t, "%d", r->tally[b]);
        int w = text_width(t) + 8;
        right -= w;
        rect(right, cy - 7, w, 14, team_colors[b]); text(right + w / 2, cy, t, WHITE);
        if (b) { right -= 9; text(right + 4, cy, "-", WHITE); right -= 1; }
    }
}
// Team games (0132): a column per team, red left and blue right. On top the team's total, under it everyone with their own number (GameDef.own), best first.
// low: shorter columns, for a line under them (0140). Returns if a "Best!" tag fits next to your number
static void team_total(const Room *r, int p, int sum, char *num, int size, int brief) { // the number at the top of a team's column. p: its first person, sum: its m->own added up
    const GameDef *d = games[r->game];
    if (d->team_result) { if (!d->team_result(r->state, &r->m, r->m.team[p] & 1, num, size, brief)) *num = 0; } // Ping Pong's wins (0146)
    else if (d->add_up && d->own) count_text(num, size, r->m.score[p], d->own, brief); // the team's total (0142), .shows is for versus
    else if (d->shows || d->result) result_text(r, p, num, size, brief); else if (d->own) count_text(num, size, sum, own_unit(d), brief); else *num = 0;
}
static int best_is_own(const GameDef *d) { // the best is the same kind of number as m->own (metres, lanes), so "Best!" may go next to it. Not a time or clicks (Sled Race, Find the Elf in teams)
    const char *unit = d->best_unit ? d->best_unit : d->best == BEST_OWN ? d->own : d->unit;
    return d->own && !best_is_low(d) && (d->best == BEST_OWN || (unit && !strcmp(unit, d->own)));
}
static int draw_team_result(const Room *r, int me, int low) {
    const GameDef *d = games[r->game];
    const Match *m = &r->m;
    char t[48], num[48];
    int brief = 0, nb = new_best(r, me) && (!d->own || best_is_own(d)), tagged = 0; // otherwise the "New best" line says it
    for (int p = 0; p < MAXP; p++) if (m->here[p]) { // without the unit for everyone if one doesn't fit
        if (d->own) count_text(num, sizeof num, m->own[p], own_unit(d), 0); else if (!result_text(r, p, num, sizeof num, 0)) continue;
        brief |= 22 + text_width(names[m->who[p]]) + 6 + text_width(num) > 108 && !d->cut_names; // .cut_names: the name is cut instead (0146)
    }
    int lists[2][MAXP], ks[2] = { 0, 0 }, totals[2] = { 0, 0 }, places[2] = { MAXP, MAXP }, head_brief = 0;
    for (int b = 0; b < 2; b++) {
        int *list = lists[b], k = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == b) { // best first; equal ones by seat
            int at = k++;
            while (at > 0 && d->own && own_better(d, m->own[p], m->own[list[at - 1]])) { list[at] = list[at - 1]; at--; }
            list[at] = p; if (m->own[p] != OWN_NONE) totals[b] += m->own[p];
            if (r->seat[p].place < places[b]) places[b] = r->seat[p].place;
        }
        ks[b] = k;
        if (!k) continue;
        team_total(r, list[0], totals[b], num, sizeof num, 0);
        gain_text(r, list[0], t, sizeof t);
        head_brief |= 18 + text_width(b ? "Blue" : "Red") + (*t ? 6 + text_width(t) : 0) + 8 + text_width(num) > 108; // both teams without the unit if one doesn't fit
    }
    for (int b = 0; b < 2; b++) {
        int x = 4 + b * 118, *list = lists[b], k = ks[b], total = totals[b], place = places[b], h = low ? 126 : 144;
        rect(x, 20, 114, h, team_colors[b]); rect(x + 2, 36, 110, h - 18, b ? RGB(208, 224, 255) : RGB(255, 216, 216));
        if (k) sprite(&art_medals, place > 0, x + 9, 28, 0);
        text_at(x + 18, 28, b ? "Blue" : "Red", WHITE);
        if (!k) { text(x + 57, 60, "Nobody left", GREY); continue; }
        team_total(r, list[0], total, num, sizeof num, head_brief);
        gain_text(r, list[0], t, sizeof t);
        text_at(x + 110 - text_width(num), 28, num, WHITE);
        text_at(x + 18 + text_width(b ? "Blue" : "Red") + 6, 28, t, YELLOW);
        int pitch = k > 6 ? 124 / k : 20;
        for (int i = 0; i < k; i++) {
            int p = list[i], y = 38 + pitch / 2 + i * pitch, shown = r->timer >= 10 + i * 8, has = 1, n = (int)strlen(names[m->who[p]]);
            char who[24];
            if (d->own) count_text(num, sizeof num, m->own[p], own_unit(d), brief); else has = result_text(r, p, num, sizeof num, brief);
            snprintf(who, sizeof who, "%s", names[m->who[p]]);
            while (d->cut_names && has && n > 1 && 22 + text_width(who) + 4 + text_width(num) > 108) snprintf(who, sizeof who, "%.*s.", --n, names[m->who[p]]); // "Cher." (0146)
            if (p == me && nb && !(has && *num == '+')) tagged = best_tag(x + 22 + text_width(who) + 4, x + 108 - (has ? text_width(num) + 4 : 0), y + 1, 0) && pitch >= 12;
            if (!shown) continue;
            if (p == me) rect(x + 2, y - pitch / 2, 110, pitch, RGB(255, 236, 128));
            if (pitch < 16) mini_in(m->who[p], !place && r->timer / 16 % 2 ? MINI_CHEER : MINI_DOWN, x + 12, y - pitch / 2, pitch); // crowded: cut, so they don't cover each other
            else sprite(&art_mini[m->who[p]], !place && r->timer / 16 % 2 ? MINI_CHEER : MINI_DOWN, x + 12, y, 0);
            text_at(x + 22, y + 1, who, p == me ? RED : DARK);
            if (p == me && tagged) best_tag(0, x + 108 - (has ? text_width(num) + 4 : 0), y + 1, 1);
            if (has) text_at(x + 108 - text_width(num), y + 1, num, DARK);
        }
    }
    return tagged;
}
static const char *team_title(const Room *r) { // who won, in teams
    int won = -1, tie = 0;
    for (int p = 0; p < MAXP; p++) if (r->m.here[p] && !r->seat[p].place) { if (won >= 0 && won != r->m.team[p]) tie = 1; won = r->m.team[p]; }
    return tie || won < 0 ? "It's a tie!" : won ? "The blue team wins!" : "The red team wins!";
}
static void draw_result(const Room *r, int me) {
    if (r->m.endless) { draw_run(r, me); return; }
    const GameDef *d = games[r->game];
    const Match *m = &r->m;
    char t[48], num[48], fun[64];
    Lines l = { .n = 0 };
    int party = r->party_at >= 0, last = r->party_at + 1 >= lengths[r->party], nb = new_best(r, me), tagged = 0, bottom, put, turn = 0, tick = r->timer, more = decide(r);
    if (more) add_line(&l, "Tied! One more game: the Decider!"); // a Team Party (0142)
    win_line(r, me, &l);
    int has_fun = fun_text(r, fun, sizeof fun), extra = l.n + has_fun + nb; // extra: room is made for a line
    const char *title = m->teams && !d->together ? team_title(r) : d->name;
    ui_page(title, r->frame);
    if (m->teams && !d->together) {
        int low = extra && team_count(m, 0) <= 5 && team_count(m, 1) <= 5;
        tagged = draw_team_result(r, me, low);
        bottom = low ? 146 : GH;
    } else {
        int n = count_here(m), two = n > (d->together ? 4 : 5), rows = two ? (n + 1) / 2 : n, pitch = !d->together ? 26 : rows > 4 ? 16 : 19, row = 0, wide = two && party; // wide: room for everyone's total
        int top = d->together ? 78 : rows < 5 ? 34 : two && extra ? 22 : 26; // two columns with the number under each row: a little higher, for a line under them
        bottom = top + (rows - 1) * pitch + (two && !d->together && (d->shows || d->result) ? 24 : 13);
        if (d->together) for (int i = 0; i < 3; i++) { if (i < m->stars && r->timer > 15 + i * 15) sprite_big(&art_ornaments, 21, 76 + i * 44, 36, 0, 2); else disc(76 + i * 44, 36, 5, 5, RGB(64, 88, 152)); }
        int own_brief = 0; // together games with .own: without the unit for everyone if one doesn't fit
        for (int p = 0; p < MAXP; p++) if (d->together && d->own && m->here[p]) { count_text(num, sizeof num, m->own[p], own_unit(d), 0); own_brief |= 44 + text_width(names[m->who[p]]) > (two ? 108 : 168) - 8 - text_width(num); }
        int order[MAXP]; // together games with GameDef.own (Snowman Defense's hits, 0132): best first; otherwise by seat
        for (int i = 0; i < MAXP; i++) {
            int at = i;
            while (at > 0 && d->together && d->own && own_better(d, m->own[i], m->own[order[at - 1]])) { order[at] = order[at - 1]; at--; }
            order[at] = i;
        }
        for (int place = 0; place < MAXP; place++)
            for (int i = 0; i < MAXP; i++) {
                int p = order[i];
                if (!m->here[p] || (d->together ? place != 0 : r->seat[p].place != place)) continue;
                int w = wide ? 114 : two ? 108 : d->together ? 168 : 200, x = wide ? 4 + row / rows * 118 : two ? 8 + row / rows * 116 : d->together ? 36 : 20, y = top + row % rows * pitch;
                int yours = p == me && nb, name_end = x + (wide ? 34 : 38) + text_width(names[m->who[p]]) + 4; // yours: your new best gets a tag
                row++;
                snprintf(t, sizeof t, two ? "+%d" : "+%d  =  %d", r->seat[p].gain, r->seat[p].points);
                int edge = wide ? x + 74 : x + w - 8 - (party ? text_width(t) + 12 : 0); // where the row's right side starts
                if (d->together && d->own) count_text(num, sizeof num, m->own[p], own_unit(d), own_brief);
                else if (d->together || !result_text(r, p, num, sizeof num, 0)) *num = 0;
                else if (!two && edge - text_width(num) < x + 44 + text_width(names[m->who[p]])) result_text(r, p, num, sizeof num, 1);
                if (*num == '+') yours = 0; // a gap to the winner ("+1.20 s" in Sled, Red Light...), not your own number: the "New best" line says it
                if (yours) {
                    if (d->together && d->own) tagged = best_tag(name_end, x + w - 8 - text_width(num) - 4, y + 7, 0);
                    else if (!*num) tagged = best_tag(name_end, edge, y + 7, 0);
                    else if (two) tagged = best_tag(x + 14, x + w - 2 - text_width(num) - 4, y + 20, 0);
                    else tagged = best_tag(name_end, edge - text_width(num) - 4, y + 7, 0);
                }
                if (!d->together && r->timer < (n - row) * 8) continue;
                pill(m, p, me, x + 14, y, w - 14);
                if (!d->together) { if (place < 3 || m->teams) sprite(&art_medals, m->teams ? place > 0 : place, x + (wide ? 6 : 4), y + 6, 0); else { char k[8]; snprintf(k, sizeof k, "%d", place + 1); text(x + (wide ? 6 : 4), y + 7, k, WHITE); } }
                sprite(&art_mini[m->who[p]], place || d->together ? MINI_DOWN : MINI_CHEER, x + (wide ? 24 : 26), y + 5, 0);
                text_at(x + (wide ? 34 : 38), y + 7, names[m->who[p]], WHITE);
                if (wide) { text_at(x + 78, y + 7, t, YELLOW); snprintf(t, sizeof t, "%d", r->seat[p].points); text_at(x + w - 4 - text_width(t), y + 7, t, WHITE); }
                else if (party) text_at(x + w - 8 - text_width(t), y + 7, t, YELLOW);
                if (yours && tagged) {
                    if (d->together && d->own) best_tag(0, x + w - 8 - text_width(num) - 4, y + 7, 1);
                    else if (!*num) best_tag(0, edge, y + 7, 1);
                    else if (two) best_tag(0, x + w - 2 - text_width(num) - 4, y + 20, 1);
                    else best_tag(0, edge - text_width(num) - 4, y + 7, 1);
                }
                if (!*num) continue;
                if (d->together) text_at(x + w - 8 - text_width(num), y + 7, num, WHITE); // everyone's own number at the right of their row, without the unit if it doesn't fit
                else if (two) text_at(x + w - 2 - text_width(num), y + 20, num, WHITE); // under the row: two columns are too narrow
                else text_at(edge - text_width(num), y + 7, num, WHITE);
            }
    }
    if (nb && !tagged) best_line(r, me, &l);
    if (has_fun) add_line(&l, fun);
    if (tick < 90) l.n = 0; // after everyone is on the page
    put = put_lines(&l, bottom + 2, 163, tick);
    if (d->together) { // "Great teamwork!", or in turns with the lines that had no room
        int at = put || !l.n ? 0 : tick / 180 % (l.n + 1);
        text(120, 64, at ? l.t[at - 1] : m->stars >= 3 ? "Perfect teamwork!" : m->stars == 2 ? "Great teamwork!" : m->stars == 1 ? "You did it!" : "So close! Try again", YELLOW);
    } else if (!put && l.n) turn = ribbon(title, &l, tick);
    if (party && (!last || r->party_teams) && !turn) { party_label(r, t, sizeof t); text_at(4, 9, t, YELLOW); }
    if (team_party(r) && !turn) draw_tally(r, 236, 9); // Red 2 - 1 Blue (0142)
    done_hint(r, me, !party ? "A: Back to the park" : more ? "A: Decider!" : last ? "A: Who won?" : "A: Next game");
}
static void draw_team_podium(const Room *r, int me) { // Team Party (0142): the winning team on the top step, everyone on it. A tie: both teams, side by side
    static const char *const won[3] = { "Red team wins!", "Blue team wins!", "It's a tie!" };
    char t[64];
    int win = r->tally[0] > r->tally[1] ? 0 : r->tally[1] > r->tally[0] ? 1 : -1;
    backdrop(&art_title, 0, 0);
    shade(0, 0, GW, GH, RGB(16, 24, 72), 14);
    snow(r->frame);
    for (int b = 0; b < 2; b++) {
        if (win >= 0 && b != win) continue;
        int list[MAXP], k = 0;
        for (int p = 0; p < MAXP; p++) if (r->seat[p].on && r->seat[p].side == b && (r->seat[p].cpu || r->seat[p].played)) list[k++] = p; // not who joined after its last game
        if (!k || r->timer < 35) continue;
        int left = win >= 0 ? 4 : 4 + b * 118, w = win >= 0 ? 232 : 114, pitch = clampi(w / k, 16, 44), top = win >= 0 ? 104 : 112, names_ = pitch >= 44;
        int x0 = left + w / 2 - pitch * (k - 1) / 2;
        rect(left + w / 2 - pitch * k / 2 - 4, top, pitch * k + 8, GH - top, win >= 0 ? RGB(248, 200, 48) : RGB(192, 200, 216)); rect(left + w / 2 - pitch * k / 2 - 4, top, pitch * k + 8, 2, 0xFFFF);
        shade(left + w / 2 - pitch * k / 2 - 4, top + 2, pitch * k + 8, 4, team_colors[b], 20); // the team's color along the top
        if (win >= 0) sprite(&art_medals, 0, 120, top + 18, 0);
        snprintf(t, sizeof t, "%d", r->tally[b]); text(left + w / 2, win >= 0 ? 157 : top + 18, t, WHITE);
        if (r->timer < 70) continue;
        for (int i = 0; i < k; i++) {
            int p = list[i], x = x0 + i * pitch, chr = pick_order[r->seat[p].cursor];
            sprite(&art_people[chr], win >= 0 ? MAN_CHEER : MAN_DOWN, x, top - 15 - (win >= 0 && (r->timer / 8 + i) % 2 ? 2 : 0), 0);
            if (names_) { rect(x - 21, top - 46, 43, 13, p == me ? team_colors[b] : RGB(16, 24, 72)); text(x, top - 39, r->seat[p].cpu ? "CPU" : names[chr], WHITE); }
            else if (p == me) ui_arrow(x, top - 38, 0, 0xFFFF); // too close for names: an arrow over you
        }
    }
    if (r->timer > 110) {
        Lines l = { .n = 0 };
        char line[64];
        text_big(120, 22, won[win < 0 ? 2 : win], YELLOW, 2);
        if (crowned == r->run && party_now && win >= 0) { snprintf(line, sizeof line, "%s's %d%s Party win!", names[party_chr], party_now, nth(party_now)); add_line(&l, line); }
        snprintf(line, sizeof line, "Red %d - %d Blue", r->tally[0], r->tally[1]); add_line(&l, line);
        const char *s = l.t[(r->timer - 110) / 180 % l.n];
        rect(120 - text_width(s) / 2 - 5, 38, text_width(s) + 10, 13, RGB(16, 24, 72)); text(120, 45, s, YELLOW);
    }
    done_hint(r, me, "A: Back to the park");
}
static void draw_podium(const Room *r, int me) {
    if (team_party(r)) { draw_team_podium(r, me); return; }
    static const int16_t x[4] = { 120, 72, 168, 214 }, h[4] = { 52, 38, 26, 14 };
    static const uint16_t c[4] = { RGB(248, 200, 48), RGB(192, 200, 216), RGB(208, 136, 72), RGB(120, 128, 160) };
    char t[64];
    backdrop(&art_title, 0, 0);
    shade(0, 0, GW, GH, RGB(16, 24, 72), 14);
    snow(r->frame);
    int slot = 0, best = -1, tied = 0, mine = -1;
    for (int pts = 10 * 5; pts >= 0; pts--)
        for (int p = 0; p < MAXP; p++) {
            if (!r->seat[p].on || r->seat[p].points != pts) continue;
            if (slot > 3) { if (p == me) { mine = 0; for (int q = 0; q < MAXP; q++) mine += r->seat[q].on && r->seat[q].points > pts; } continue; } // not on the podium
            if (best < 0) best = p; else if (r->seat[best].points == pts) tied = 1;
            int rank = 0, s = slot++;
            for (int q = 0; q < MAXP; q++) rank += r->seat[q].on && r->seat[q].points > pts;
            if (r->timer < (3 - s) * 35) continue;
            int top = 152 - h[rank], chr = pick_order[r->seat[p].cursor];
            rect(x[s] - 21, top, 43, GH - top, c[rank]); rect(x[s] - 21, top, 43, 2, 0xFFFF);
            sprite(&art_people[chr], rank ? MAN_DOWN : MAN_CHEER, x[s], top - 15 - (rank ? 0 : r->timer / 8 % 2 * 2), 0);
            snprintf(t, sizeof t, "%d", rank + 1); if (rank < 3) sprite(&art_medals, rank, x[s], top + 11, 0); else text(x[s], top + 7, t, WHITE);
            rect(x[s] - 22, top - 46, 45, 13, p == me ? seat_color[p] : RGB(16, 24, 72)); text(x[s], top - 39, names[chr], WHITE);
            snprintf(t, sizeof t, "%d", pts); text(x[s], 157, t, WHITE);
        }
    if (best >= 0 && r->timer > 110) {
        if (tied) snprintf(t, sizeof t, "It's a tie!"); else snprintf(t, sizeof t, "%s wins!", names[pick_order[r->seat[best].cursor]]);
        text_big(120, 22, t, YELLOW, 2);
    }
    if (r->timer > 110 && (mine >= 0 || people(r) > 4)) { // the others are not on the podium
        int n = mine + 1, e = n % 100 / 10 == 1 ? 0 : n % 10;
        if (mine >= 0) snprintf(t, sizeof t, "You came %d%s with %d points", n, e == 1 ? "st" : e == 2 ? "nd" : e == 3 ? "rd" : "th", r->seat[me].points);
        else snprintf(t, sizeof t, "+%d more", people(r) - 4);
    } else *t = 0;
    if (r->timer > 110) { // and the winner's Party Mode wins, counted on this Miyoo (0140): in turns
        Lines l = { .n = 0 };
        char line[64];
        if (crowned == r->run && party_now && best >= 0 && !tied) { snprintf(line, sizeof line, "%s's %d%s Party win!", names[pick_order[r->seat[best].cursor]], party_now, nth(party_now)); add_line(&l, line); }
        add_line(&l, t);
        if (l.n) { const char *s = l.t[(r->timer - 110) / 180 % l.n]; rect(120 - text_width(s) / 2 - 5, 38, text_width(s) + 10, 13, RGB(16, 24, 72)); text(120, 45, s, YELLOW); }
    }
    done_hint(r, me, "A: Back to the park");
}
// Where the big words go, so they don't cover people or the game's own text: the middle of 3, 2, 1 and how big, GO! (zoom 3, or 2 if small; 0: none), the top of the
// "Finish!" ribbon and half its width, and the middle of the "You are RED" tag during 3, 2, 1 (0: the game says it itself). By name, because check.sh builds one game alone
// news: where the news line goes in this game, 0: under the top line (y 17). Volleyball: under its banner (0148)
static const struct Spot { const char *name; uint8_t x, y, zoom, go, end, half, tag, news; } spots[] = {
    { "Ping Pong", 120, 70, 4, 92, 137, 46, 24, 0 },       { "Snow Fort", 120, 33, 3, 33, 20, 46, 24, 0 },        { "Stop the Clock", 23, 52, 4, 0, 0, 84, 64, 0 }, // Stop the Clock: in the clock's box, under 10.00
    { "Red Light, Santa", 120, 70, 4, 70, 0, 56, 24, 0 }, { "Snowball Dodge", 120, 99, 3, 99, 0, 46, 24, 0 },    { "Hot Present", 120, 108, 4, 106, 160, 46, 24, 0 },
    { "Paint the Snow", 120, 88, 4, 93, 0, 46, 113, 0 },  { "Ice Bumpers", 120, 93, 3, 93, 142, 46, 24, 0 },     { "Cookie Grab", 120, 58, 4, 58, 20, 46, 24, 0 },
    { "Present Stack", 120, 70, 4, 70, 160, 46, 24, 0 },   { "Ice Hockey", 120, 156, 4, 155, 160, 46, 0, 0 },      { "Tug of War", 120, 70, 4, 70, 160, 46, 0, 0 },
    { "Curling", 120, 106, 3, 106, 124, 46, 130, 0 },      { "Snow Volleyball", 120, 70, 4, 70, 160, 46, 0, 36 }, // Curling: under the box with the end, on empty ice. Volleyball: its banner says the team
    { "Find the Elf", 120, 70, 4, 70, 160, 46, 42, 0 },   { "Road Crossing", 120, 70, 4, 70, 160, 46, 41, 0 },  { "Gingerbread Race", 120, 70, 4, 70, 160, 46, 96, 0 }, // the tag under the game's top lines:
    { "Reindeer Relay", 120, 70, 4, 70, 160, 46, 41, 0 }, // Find the Elf's "0 of 5", Crossing's "Your team's score counts!", Relay's "Red leg 1/5". The Race: under the 3, over the platforms
    { "Skate Race", 120, 70, 4, 70, 22, 46, 24, 0 }, // Curling and Skate Race: Finish! over the ice, clear of the score bar and the pack at the line
    { "", 120, 70, 4, 70, 160, 46, 24, 0 } }; // the others
static const char *const news_what[] = { "", "%s left", "%s was removed", "CPU plays for %s", "%s is back!", "Going on without %s", "Not enough people left", "Too many on one team! Even them out", "%s joined!", "Too many people for this game", "The room doesn't fit that game now",
                                       "%s takes a break", "%s goes on for %s" };
static void news_text(const Room *r, char *t, int size) { snprintf(t, size, news_what[r->news], names[r->news_who], names[r->news_by]); }
int news_width(const Room *r) { // the line that everyone sees for 4 seconds: its width, 0 when there is none
    char t[48];
    if (!r->news || r->frame - r->news_at > 240) return 0;
    news_text(r, t, sizeof t);
    return text_width(t) + 16;
}
static void draw_news(const Room *r) {
    char t[48];
    int w = news_width(r), y = news_y ? news_y : in_game(r) ? 17 : 18; // in a game under the top line, so the scores and the time stay visible, and never over people
    if (!w) return;
    news_text(r, t, sizeof t);
    if (y == NEWS_HINT) { rect(0, y, GW, 15, RGB(16, 24, 72)); rect(0, y, GW, 1, RGB(248, 200, 32)); text(120, y + 8, t, YELLOW); return; } // instead of the hint for 4 seconds
    rect(120 - w / 2, y, w, 15, RGB(248, 200, 32)); rect(121 - w / 2, y + 1, w - 2, 13, RGB(16, 24, 72)); text(120, y + 8, t, YELLOW);
}
static void draw_pause(const Room *r, int me) {
    char t[60];
    const char *by = r->pause ? who_are(r, 1 << (r->pause - 1)) : "";
    int mine = me >= 0 && r->wait >> me & 1;
    char go[48] = "";
    int take = can_take(r, me), pauser = r->pause - 1;
    if (take) strcpy(go, "Hold A to go on"); // 0148: everyone sees who can go on; after 30 seconds without a button from the boss anyone may
    else if (!mine && me != r->boss && r->wait) snprintf(go, sizeof go, "%s can go on", boss_name(r));
    else if (!mine && me != r->boss && r->pause && pauser != me) snprintf(go, sizeof go, pauser == r->boss ? "%s can go on" : "%s or %s can go on", by, boss_name(r));
    shade(0, 0, GW, GH, RGB(16, 24, 72), 16);
    box(16, 56, 208, *go ? 64 : 56);
    if (*go) text(120, 108, go, take ? GREEN : DARK);
    if (mine) strcpy(t, "Your connection is bad"); else if (r->wait) snprintf(t, sizeof t, "Waiting for %s%.*s", who_are(r, r->wait), r->frame / 30 % 4, "..."); else if (r->pause == me + 1) strcpy(t, "You paused the game"); else snprintf(t, sizeof t, "%s paused the game", by);
    text(120, 76, t, RED);
    int n = __builtin_popcount(r->wait), k = 0;
    if (n > 2 && !mine) { for (int p = 0; p < MAXP; p++) if (r->wait >> p & 1) sprite(&art_mini[r->m.who[p]], MINI_DOWN, 120 - n * 9 + 9 + k++ * 18, 93, 0); }
    else text(120, 92, mine ? "Trying again..." : r->wait ? "The connection was lost" : r->pause == me + 1 ? "START to go on" : "Please wait a moment", DARK);
    ui_hint(me == r->boss && r->wait ? "START: What now?" : take ? "Hold A to go on  START: Menu" : "START: Menu");
    if (take) hold_bar();
}
static void draw_phase(const Room *r, int me);
void room_draw(const Room *r, int me) { news_y = 0; draw_phase(r, me); draw_news(r); }
static void draw_phase(const Room *r, int me) {
    const Match *m = &r->m;
    if (me >= 0 && !r->seat[me].on) me = -1;
    if (me >= 0 && !r->seat[me].locked) { draw_who(r, me); return; }
    if (on_map(r, me) || (me < 0 && r->phase == LOBBY)) { draw_park(r, me); return; } // also someone who joined while a game is on (0145)
    int in = me >= 0 && m->here[me] ? me : -1;
    switch (r->phase) {
    case HOWTO: draw_howto(r, me); return;
    case TEAMS: draw_teams(r, me); return;
    case RESULT: draw_result(r, me); return;
    case PODIUM: draw_podium(r, me); return;
    }
    const struct Spot *s = spots;
    while (*s->name && strcmp(s->name, games[r->game]->name)) s++;
    if (s->news) news_y = s->news; // clear of the game's own banner
    int bots = 0;
    for (int p = 0; p < MAXP; p++) bots |= (m->here[p] && r->seat[p].stand) << m->who[p];
    marks(bots);
    games[r->game]->draw(r->state, m, in);
    marks(0);
    if (r->wait | r->pause) { draw_pause(r, me); return; }
    if (r->thaw) {
        char t[2] = { '0' + (r->thaw + 44) / 45, 0 };
        text_big(s->x, s->y, t, YELLOW, s->zoom);
    }
    if (r->phase == COUNT) {
        char t[2] = { '3' - r->timer / 45, 0 };
        int tag = s->tag, pick = 0;
        if (games[r->game]->duel) { int side[2] = { 0, 0 }; for (int p = 0; p < MAXP; p++) side[m->team[p] & 1] += m->here[p] != 0; pick = side[0] != 1 || side[1] != 1; } // Ping Pong's pick screen (more than 1 v 1)
        if (pick) { tag = 0; rect(4, 147, 232, 18, RGB(16, 24, 72)); text_big(120, 159, t, YELLOW, 2); } // its columns say the team; the 3 goes on its bottom line, never over the names (0148)
        else text_big(s->x, s->y, t, YELLOW, s->zoom);
        if (m->teams && in >= 0 && tag) ui_tag(120 - text_width(m->team[in] ? "You are BLUE" : "You are RED") / 2 - 5, tag < 40 && news_width(r) ? 40 : tag, m->team[in] ? "You are BLUE" : "You are RED", team_colors[m->team[in]]); // clear of people, and under the news
    }
    if (r->phase == PLAY && m->tick < 40 && s->go && !r->thaw) text_big(s->x, s->go, "GO!", YELLOW, s->x < 30 ? 2 : 3);
    if (r->phase == FINISH) { // a ribbon, so the last picture stays visible
        int y = in < 0 && s->end > 145 ? 145 : s->end, w = s->half; // above a watcher's hint
        rect(112 - w, y + 4, 16 + 2 * w, 13, RGB(136, 16, 32));
        rect(120 - w, y, 2 * w, 19, RGB(208, 32, 48)); rect(120 - w, y + 18, 2 * w, 1, RGB(136, 16, 32));
        text_big(120, y + 11, "Finish!", YELLOW, 2);
    }
    if (in < 0) ui_hint("You play in the next game");
    else if (r->seat[in].stand && r->phase == PLAY) ui_hint("A CPU plays for you  A: I'm back!"); // on a break (0148): any button
}
