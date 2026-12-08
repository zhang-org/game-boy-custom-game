#include "room.h"

#define DEF(x) extern const GameDef x;
#include "games/list.h"
#undef DEF
#define DEF(x) &x,
const GameDef *const games[] = {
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
static const char *const *how_lines(const Room *r) { const GameDef *d = games[r->game]; return r->m.endless && d->endless->how[0] ? d->endless->how : d->how; }
static int together(const Room *r) { return r->m.endless || games[r->game]->together; }
static void choose(Room *r, int c) { r->game = PLAIN(c); r->endless = c != PARTY && c & ENDLESS && games[r->game]->endless; }
int color_of(const Match *m, int p) { return m->teams ? m->team[p] ? RGB(56, 112, 232) : RGB(224, 56, 56) : seat_color[p]; }
int shade_of(const Match *m, int p) { return m->teams ? m->team[p] ? RGB(24, 56, 144) : RGB(136, 24, 32) : seat_shade[p]; }
int team_count(const Match *m, int team) { int n = 0; for (int p = 0; p < MAXP; p++) n += m->here[p] && m->team[p] == team; return n; }
int people(const Room *r) { int n = 0; for (int p = 0; p < MAXP; p++) n += r->seat[p].on; return n; }
int humans(const Room *r) { int n = 0; for (int p = 0; p < MAXP; p++) n += r->seat[p].on && !r->seat[p].cpu; return n; }
static int choosing(const Room *r) { for (int p = 0; p < MAXP; p++) if (r->seat[p].on && !r->seat[p].locked && r->seat[p].wait < 600) return p; return -1; } // the host waits for them, at most 10 seconds
int room_song(const Room *r) { return r->phase == LOBBY || r->phase == PODIUM ? SONG_MAP : games[r->game]->song; }

void room_start(Room *r, uint32_t seed, int game) {
    memset(r, 0, sizeof *r);
    r->m.seed = seed;
    choose(r, game);
    r->tab = r->endless ? TAB_ENDLESS : TAB_ALL;
    r->party_at = -1; // not in a party
    r->party = 1; // which of lengths[]: 5 games
}

static void phase(Room *r, int to) { r->phase = to; r->timer = 0; for (int p = 0; p < MAXP; p++) { r->seat[p].ready = r->seat[p].cpu; r->seat[p].page = 0; } }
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
static void drop_cpus(Room *r) { // no more than fit in the game: people go first
    for (int p = MAXP - 1; p > 0 && people(r) > lobby_size(r->game); p--) if (r->seat[p].cpu) memset(&r->seat[p], 0, sizeof r->seat[p]);
}
static void give_way(Room *r, int cursor, int p) { // a person takes a CPU's character: that CPU goes
    int c = cpu_as(r, cursor);
    if (c >= 0 && c != p) memset(&r->seat[c], 0, sizeof r->seat[c]);
}
static void settle(Room *r, int p) { // gives them the character they point at, or the next free one
    Seat *s = &r->seat[p];
    while (taken(r, s->cursor, p)) s->cursor = (s->cursor + 1) % 10;
    s->locked = 1;
}

static void next_game(Room *r) { // Party Mode: one that fits and wasn't played yet
    int can[32], n = 0, last = r->used ? r->game : -1;
    for (int again = 0; again < 2 && !n; again++) {
        for (int g = 0; g < game_count; g++) if (games[g]->max >= 4 && games[g]->max >= people(r) && !(r->used >> g & 1) && (!again || g != last)) can[n++] = g;
        if (!n) r->used = 0;
    }
    r->game = n ? can[rnd(&r->m, n)] : 0;
    r->used |= 1 << r->game;
}
static int sides(const Room *r, int side) { int n = 0; for (int p = 0; p < MAXP; p++) n += r->seat[p].on && r->seat[p].side == side; return n; }
static void even_out(Room *r) { // at most one person apart
    for (int b = 0; b < 2; b++) while (sides(r, b) > sides(r, !b) + 1) {
        int skip = rnd(&r->m, sides(r, b)), p = 0;
        while (!r->seat[p].on || r->seat[p].side != b || skip--) p++;
        r->seat[p].side = !b;
    }
}
static void random_teams(Room *r) {
    int n = people(r), old = r->split;
    for (int tries = 0; tries < 12; tries++) { // other partners than last time, if possible
        int left = n, blue = n / 2 + (n % 2 ? rnd(&r->m, 2) : 0), mask = 0, all = 0;
        for (int p = 0; p < MAXP; p++) if (r->seat[p].on) {
            r->seat[p].side = rnd(&r->m, left--) < blue;
            blue -= r->seat[p].side;
            mask |= r->seat[p].side << p; all |= 1 << p;
        }
        r->split = mask;
        if (mask != (old & all) && (mask ^ all) != (old & all)) break;
    }
}
// How the chosen game is played: 0 everyone for themselves, 1 random teams, 2 choose
static int team_mode(const Room *r) {
    int can = r->game == PARTY || r->endless ? TEAMS_NO : games[r->game]->teams;
    return can == TEAMS_ALWAYS ? r->team_mode == 2 ? 2 : 1 : can == TEAMS_CAN && people(r) > 2 ? r->team_mode : 0;
}
static void open_game(Room *r, int teams) {
    Match *m = &r->m;
    if (teams == 1) random_teams(r);
    if (teams) even_out(r);
    m->teams = teams != 0;
    m->endless = r->endless && r->party_at < 0;
    m->points = 0;
    r->run = (int32_t)(m->seed ^ (uint32_t)r->frame * 2654435761u); r->crew = r->bots = 0;
    phase(r, HOWTO);
    r->until = 60 * 40;
    m->tick = m->players = m->stars = m->over = 0;
    memset(r->state, 0, sizeof r->state);
    for (int p = 0; p < MAXP; p++) {
        if (r->seat[p].on && !r->seat[p].locked) settle(r, p); // joined during Party Mode
        m->here[p] = r->seat[p].on; m->who[p] = pick_order[r->seat[p].cursor]; m->score[p] = 0; m->held[p] = m->pressed[p] = 0;
        m->players += r->seat[p].on;
        if (r->seat[p].on) { r->crew |= 1 << m->who[p]; if (r->seat[p].cpu) r->bots |= 1 << m->who[p]; }
        m->team[p] = m->teams && r->seat[p].on ? r->seat[p].side : 0;
    }
    r->size = m->players;
    games[r->game]->start(r->state, m);
}
static void open_party_game(Room *r) { // games that can be played in teams mostly are, with 4 people
    next_game(r);
    int can = games[r->game]->teams;
    open_game(r, can == TEAMS_ALWAYS || (can == TEAMS_CAN && people(r) > 3 && rnd(&r->m, 3)));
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
        if (r->party_at >= 0) s->points += s->gain;
    }
    phase(r, RESULT);
}
static void to_lobby(Room *r) {
    if (r->party_at >= 0) { r->game = PARTY; r->endless = 0; }
    r->party_at = -1;
    r->focus = 1; // another game
    r->picking = 0;
    phase(r, LOBBY);
}

static int on_tab(int c, int tab) {
    if (c == PARTY || tab == TAB_ALL) return tab == TAB_ALL;
    if (c & ENDLESS) return tab == TAB_ENDLESS;
    const GameDef *d = games[c];
    return tab == TAB_VERSUS ? !d->together && d->teams != TEAMS_ALWAYS : tab == TAB_TEAMS ? d->teams != TEAMS_NO : tab == TAB_TOGETHER && d->together;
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
static int fit(const Room *r) { int n = humans(r); return n > 1 ? n : 0; } // alone in the room: the others may still come, or CPUs
// The host's buttons in the lobby: start, pick a game, CPUs, and sometimes how long (Party Mode) or which teams
static int buttons(const Room *r) {
    int can = r->game == PARTY || r->endless ? TEAMS_NO : games[r->game]->teams;
    return r->game == PARTY || can == TEAMS_ALWAYS || (can == TEAMS_CAN && people(r) > 2) ? 4 : 3;
}
static void start_game(Room *r) {
    if (r->timer < 30) return; // a second tap of the button that opened the lobby
    if (people(r) < least(choice(r)) || people(r) > lobby_size(r->game) || choosing(r) >= 0) { sfx(&r->m, SFX_MISS, 0); return; }
    sfx(&r->m, SFX_CONFIRM, EVERYONE);
    for (int p = 0; p < MAXP; p++) if (r->seat[p].on && !r->seat[p].locked) settle(r, p);
    if (r->game == PARTY) {
        r->party_at = r->used = 0;
        for (int p = 0; p < MAXP; p++) r->seat[p].points = 0;
        open_party_game(r);
    } else if (team_mode(r) == 2) { random_teams(r); phase(r, TEAMS); } // a fair start, then everyone moves
    else open_game(r, team_mode(r));
}
static void host(Room *r, int press) {
    Match *m = &r->m;
    if (r->picking == 2) { // up among the characters, to switch CPUs on and off
        int at = grid_who(r->pick, press), c = cpu_as(r, r->pick);
        if (press & BTN_B || (press & BTN_DOWN && r->pick > 4)) { r->picking = 0; r->focus = people(r) >= least(choice(r)) ? 0 : 2; sfx(m, SFX_BACK, 0); }
        else if (press & BTN_UP && r->pick < 5) return;
        else if (at != r->pick) { r->pick = at; sfx(m, SFX_SELECT, 0); }
        else if (!(press & BTN_A)) return;
        else if (c >= 0) { memset(&r->seat[c], 0, sizeof r->seat[c]); sfx(m, SFX_BACK, EVERYONE); }
        else if (taken(r, r->pick, -1) || people(r) >= lobby_size(r->game) || !add_cpu(r, r->pick)) sfx(m, SFX_MISS, 0);
        else sfx(m, SFX_DOOR, EVERYONE);
        return;
    }
    if (r->picking) {
        if (r->last[0] & BTN_TAB) { // L and R
            if (press & BTN_TAB) { r->tab = (r->tab + (r->last[0] & BTN_LEFT ? TABS - 1 : 1)) % TABS; r->pick = PARTY; sfx(m, SFX_SELECT, 0); } // PARTY: the first game of any tab
            press = 0;
        }
        int here = fit(r), now = grid_move(r->tab, here, r->pick, 0), at = grid_move(r->tab, here, now, press); // now: the list can change while they look
        r->pick = at;
        if (at != now) sfx(m, SFX_SELECT, 0);
        else if (press & BTN_B) { r->picking = 0; sfx(m, SFX_BACK, 0); }
        else if (press & BTN_A) {
            choose(r, at);
            if (r->tab == TAB_TEAMS && !r->team_mode) r->team_mode = 1; else if (r->tab == TAB_VERSUS) r->team_mode = 0;
            r->picking = r->focus = 0; sfx(m, SFX_CONFIRM, EVERYONE);
        }
        return;
    }
    int n = buttons(r), step = press & BTN_LEFT ? n - 1 : press & BTN_RIGHT ? 1 : 0;
    if (r->focus >= n) r->focus = 0;
    if (press & BTN_UP || (press & BTN_A && r->focus == 2)) { r->picking = 2; r->pick = 5; while (r->pick < 9 && taken(r, r->pick, -1)) r->pick++; sfx(m, SFX_SELECT, 0); }
    else if (step) { r->focus = (r->focus + step) % n; sfx(m, SFX_SELECT, 0); }
    else if (!(press & BTN_A)) return;
    else if (!r->focus) start_game(r);
    else if (r->focus == 1) { r->picking = 1; r->pick = choice(r); int list[48], n = grid_list(r->tab, fit(r), list); if (!n || list[grid_find(list, n, r->pick)] != r->pick) r->tab = TAB_ALL; sfx(m, SFX_CONFIRM, 0); }
    else {
        if (r->game == PARTY) r->party = (r->party + 1) % 3;
        else r->team_mode = games[r->game]->teams == TEAMS_ALWAYS ? 3 - team_mode(r) : (team_mode(r) + 1) % 3;
        sfx(m, SFX_SELECT, EVERYONE);
    }
}
int grid_who(int at, int press) { // 5 in a row
    if (press & BTN_LEFT) at = at % 5 ? at - 1 : at + 4;
    if (press & BTN_RIGHT) at = at % 5 < 4 ? at + 1 : at - 4;
    return press & (BTN_UP | BTN_DOWN) ? (at + 5) % 10 : at;
}
static void lobby(Room *r, const uint8_t *press) {
    drop_cpus(r);
    for (int p = 0; p < MAXP && r->phase == LOBBY; p++) {
        Seat *s = &r->seat[p];
        if (!s->on || s->cpu) continue;
        if (s->locked) {
            if (press[p] & BTN_B && (p || !r->picking)) { s->locked = s->wait = 0; sfx(&r->m, SFX_BACK, p); }
            else if (!p) host(r, press[0]);
            else if (press[p] & BTN_A) sfx(&r->m, SFX_MISS, p); // only the host starts
            continue;
        }
        int c = grid_who(s->cursor, press[p]);
        s->wait += s->wait < 600;
        if (c != s->cursor) { s->cursor = c; sfx(&r->m, SFX_SELECT, p); }
        if (press[p] & BTN_A) give_way(r, c, p);
        if (press[p] & BTN_A && taken(r, c, p)) sfx(&r->m, SFX_MISS, p);
        else if (press[p] & BTN_A) { s->locked = 1; sfx(&r->m, SFX_CONFIRM, EVERYONE); }
    }
}
static void howto(Room *r, const uint8_t *press, const uint8_t *held) {
    int ready = 0, n = 0; // of the people, not the CPUs
    for (int p = 0; p < MAXP; p++) {
        Seat *s = &r->seat[p];
        int b = r->timer > 20 ? press[p] : 0, was = s->page, ok = s->ready;
        if (!s->on || s->cpu) continue;
        if (b & BTN_SKIP && (held[p] & BTN_SKIP) == BTN_SKIP) s->page = s->ready = 1;
        else if (b & BTN_A) { s->ready |= s->page; s->page = 1; }
        else if (b & BTN_B) { if (ok) s->ready = 0; else s->page = 0; }
        else if (b & BTN_SKIP) s->page = b & BTN_RIGHT ? 1 : 0;
        if (s->ready > ok) sfx(&r->m, SFX_CONFIRM, p); else if (s->ready < ok) sfx(&r->m, SFX_BACK, p); else if (s->page != was) sfx(&r->m, SFX_SELECT, p);
        ready += r->m.here[p] && s->ready; n += r->m.here[p];
    }
    if (ready * 2 >= n && r->until > r->timer + 60 * 15) r->until = r->timer + 60 * 15; // half are ready: 15 seconds for the others
    if ((ready == n && r->timer > 40) || r->timer >= r->until) phase(r, COUNT);
}

static int cpu_buttons(const Room *r, int p) { const GameDef *d = games[r->game]; return (d->cpu ? d->cpu(r->state, &r->m, p) : d->demo(r->state, &r->m, p, -1)) & 63; }

void room_step(Room *r, const Row *row) {
    Match *m = &r->m;
    uint8_t press[MAXP], held[MAXP];
    m->clock = r->frame++;
    r->timer++;
    for (int p = 0; p < MAXP; p++) {
        Seat *s = &r->seat[p];
        int on = row->present >> p & 1;
        held[p] = on ? row->in[p] : 0;
        if (on && s->cpu && r->phase != LOBBY) { // they take over from a CPU, in the middle of the game
            s->cpu = s->ready = s->page = 0; s->wait = 0;
            held[p] = r->last[p] = 0xFF;
            sfx(m, SFX_DOOR, EVERYONE);
        } else if (on && (!s->on || s->cpu)) {
            int like = held[p] % 10, move = s->cpu, was = s->cursor;
            memset(s, 0, sizeof *s);
            s->side = sides(r, 0) > sides(r, 1);
            s->on = 1;
            for (int c = 0; c < 10; c++) if (pick_order[c] == like) s->cursor = c;
            if (r->phase == LOBBY) give_way(r, s->cursor, p);
            s->locked = !taken(r, s->cursor, p);
            if (move && !(s->cursor == was && s->locked) && people(r) < lobby_size(r->game)) add_cpu(r, was); // the CPU that sat here moves over, unless they are that character
            held[p] = r->last[p] = 0xFF; // nothing counts as pressed until they let go
            sfx(m, SFX_DOOR, EVERYONE);
        } else if (!on && s->on && !s->cpu) { s->on = s->locked = m->here[p] = 0; sfx(m, SFX_BACK, EVERYONE); }
        press[p] = held[p] & ~r->last[p];
        r->last[p] = held[p];
        if (held[p] == 0xFF) held[p] = 0;
    }
    if (press[0] & BTN_END && r->phase == PLAY && m->endless) { m->over = 1; phase(r, FINISH); return; } // the score so far counts
    if (press[0] & BTN_END && r->phase != LOBBY) { to_lobby(r); return; }
    int all = 1;
    for (int p = 0; p < MAXP; p++) {
        if (press[p] & BTN_A && r->timer > 20 && r->phase != HOWTO) r->seat[p].ready = 1;
        if (m->here[p] && !r->seat[p].ready) all = 0;
    }
    switch (r->phase) {
    case LOBBY: lobby(r, press); break;
    case TEAMS: { // everyone chooses a side
        int go = people(r) > 1;
        for (int p = 0; p < MAXP; p++) {
            Seat *s = &r->seat[p];
            if (!s->on) continue;
            int to = press[p] & BTN_LEFT ? 0 : press[p] & BTN_RIGHT ? 1 : s->side;
            if (to != s->side) { s->side = to; s->ready = 0; sfx(m, SFX_SELECT, EVERYONE); }
            if (press[p] & BTN_B) s->ready = 0;
            go &= s->ready;
        }
        for (int p = 0; p < MAXP; p++) { Seat *s = &r->seat[p]; if (s->on && s->cpu && sides(r, s->side) > sides(r, !s->side) + 1) s->side = !s->side; } // CPUs keep the teams even
        if (people(r) < 2) to_lobby(r);
        else if ((go && abs(sides(r, 0) - sides(r, 1)) < 2) || r->timer > 60 * 40) open_game(r, 2);
        break;
    }
    case HOWTO: howto(r, press, held); break;
    case COUNT:
        if (r->timer % 45 == 1 && r->timer < 135) sfx(m, SFX_COUNTDOWN, EVERYONE);
        if (r->timer >= 135) { sfx(m, SFX_GO, EVERYONE); phase(r, PLAY); }
        break;
    case PLAY:
        for (int p = 0; p < MAXP; p++) if (m->here[p] && r->seat[p].cpu) { held[p] = cpu_buttons(r, p); press[p] = held[p] & ~m->held[p]; r->last[p] = held[p]; }
        for (int p = 0; p < MAXP; p++) { m->held[p] = m->here[p] ? held[p] & 63 : 0; m->pressed[p] = m->here[p] ? press[p] & 63 : 0; }
        games[r->game]->step(r->state, m);
        m->tick++;
        if (count_here(m) < (m->endless ? games[r->game]->endless->min : 2) || m->tick > 60 * 60 * (m->endless ? 60 : 10)) m->over = 1;
        if (m->over) phase(r, FINISH);
        break;
    case FINISH: if (r->timer > 100) { finish(r); sfx(m, SFX_RECORD, EVERYONE); } break;
    case RESULT:
        if (r->party_at >= 0) {
            if (people(r) < 2) to_lobby(r);
            else if ((all && r->timer > 60) || r->timer > 60 * 12) {
                if (++r->party_at >= lengths[r->party]) { phase(r, PODIUM); sfx(m, SFX_BELLS, EVERYONE); }
                else open_party_game(r);
            }
        } else if ((press[0] & (BTN_A | BTN_B) && r->timer > 60) || r->timer > 60 * 30) to_lobby(r);
        break;
    case PODIUM: if ((press[0] & (BTN_A | BTN_B) && r->timer > 180) || r->timer > 60 * 60) to_lobby(r); break;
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
void ui_picture(int choice, int x, int y, int zoom, int tick) {
    int g = PLAIN(choice);
    uint16_t px[32][48];
    if (g == PARTY) party_icon(x, y, tick); else if (games[g]->icon) games[g]->icon(x, y, tick); else letter_icon(games[g], g, x, y);
    if (zoom > 1) {
        for (int i = 0; i < 32; i++) memcpy(px[i], small + (y + i) * GW + x, sizeof px[i]);
        for (int i = 0; i < 32 * 48; i++) rect(x + i % 48 * zoom, y + i / 48 * zoom, zoom, zoom, px[i / 48][i % 48]);
    }
    frame(x - 1, y - 1, 48 * zoom + 2, 32 * zoom + 2, RGB(40, 48, 88));
    if (choice & ENDLESS) { // a golden "forever" sign in the corner
        static const char *const sign[] = { "kkkkkkkkkkkkkkk", "kkYYYkkkkkYYYkk", "kYYkYYkkkYYkYYk", "kYkkkYYkYYkkkYk", "kYkkkkYYYkkkkYk", "kYkkkYYkYYkkkYk", "kYYkYYkkkYYkYYk", "kkYYYkkkkkYYYkk", "kkkkkkkkkkkkkkk" };
        art(sign, 9, x + 48 * zoom - 8, y + 32 * zoom - 5, 0);
    }
}
static int kind(int c) { return c == PARTY ? 0 : c & ENDLESS ? 3 : games[c]->together ? 2 : games[c]->teams == TEAMS_ALWAYS; }
static const char *const kinds[4] = { "Versus", "Teams", "Together", "Endless" };
static int kind_tag(int g, int left, int cy) { // returns its width
    static const uint16_t c[4] = { RGB(208, 48, 56), RGB(48, 88, 200), GREEN_TAG, RGB(200, 112, 0) };
    return ui_tag(left, cy, kinds[kind(g)], c[kind(g)]);
}

// ---- high scores of the endless games: a top 5 for 1, 2, 3, 4 and more people, and for 2, 3, 4 and more with CPUs
static void score_text(char *t, int size, const char *before, int points, int g) { // "12 rows", "1 row"
    const char *u = games[g]->endless->unit;
    int n = strlen(u);
    snprintf(t, size, "%s%d %.*s", before, points, points == 1 && n > 1 && u[n - 1] == 's' ? n - 1 : n, u);
}
static struct Score { int points, crew, bots; } scores[32][SCORE_LISTS][5];
static char scores_path[300];
static int32_t scored; // the last run that was added
static int fresh = -1; // its place in its list
static int list_of(int size, int cpus) { return cpus ? 3 + clampi(size, 2, 5) : clampi(size, 1, 5) - 1; }
static const char *list_name(int list) { static const char *const t[SCORE_LISTS] = { "Alone", "2 people", "3 people", "4 people", "5 or more", "2 with CPUs", "3 with CPUs", "4 with CPUs", "5 or more, with CPUs" }; return t[list]; }
static int place_score(int g, int list, struct Score s) {
    struct Score *top = scores[g][list];
    int at = 0;
    while (at < 5 && top[at].points >= s.points) at++;
    if (at == 5 || s.points <= 0) return -1;
    memmove(top + at + 1, top + at, sizeof *top * (4 - at));
    top[at] = s;
    return at;
}
void scores_load(const char *path) { // lines of "list points crew bots name of the game"
    char line[100], name[40];
    int list;
    struct Score s;
    snprintf(scores_path, sizeof scores_path, "%s", path);
    memset(scores, 0, sizeof scores);
    FILE *f = fopen(path, "r");
    while (f && fgets(line, sizeof line, f))
        if (sscanf(line, "%d %d %d %d %39[^\r\n]", &list, &s.points, &s.crew, &s.bots, name) == 5 && list >= 0 && list < SCORE_LISTS)
            for (int g = 0; g < game_count && g < 32; g++) if (!strcmp(games[g]->name, name)) place_score(g, list, s);
    if (f) fclose(f);
}
void scores_add(const Room *r) {
    char part[310];
    if (!r->m.endless || r->run == scored) return;
    scored = r->run;
    fresh = place_score(r->game, list_of(r->size, r->bots), (struct Score){ r->m.points, r->crew, r->bots });
    if (fresh < 0 || !*scores_path) return;
    snprintf(part, sizeof part, "%s.new", scores_path); // then renamed, so a power cut never leaves half a file
    FILE *f = fopen(part, "w");
    if (!f) return;
    for (int g = 0; g < game_count && g < 32; g++) for (int l = 0; l < SCORE_LISTS; l++) for (int i = 0; i < 5; i++) {
        const struct Score *s = &scores[g][l][i];
        if (s->points) fprintf(f, "%d %d %d %d %s\n", l, s->points, s->crew, s->bots, games[g]->name);
    }
    int ok = !fflush(f) && !ferror(f);
    if (!fclose(f) && ok) rename(part, scores_path);
}
int scores_best(int game, int size, int cpus) { return scores[PLAIN(game)][list_of(size, cpus)][0].points; }
static void draw_top(int g, int list, int y, int mark) { // 5 rows of 17
    char t[24];
    for (int i = 0; i < 5; i++, y += 17) {
        const struct Score *s = &scores[g][list][i];
        int n = 0, x = 84;
        rect(8, y, 224, 16, i == mark ? RGB(168, 96, 0) : RGB(24, 40, 96));
        if (i == mark) frame(8, y, 224, 16, RGB(248, 200, 32));
        if (i < 3) sprite(&art_medals, i, 18, y + 7, 0); else { snprintf(t, sizeof t, "%d", i + 1); text(18, y + 8, t, WHITE); }
        if (!s->points) { text_at(32, y + 8, "-", WHITE); continue; }
        score_text(t, sizeof t, "", s->points, g); text_at(32, y + 8, t, i == mark ? YELLOW : WHITE);
        for (int c = 0; c < 10; c++) n += s->crew >> c & 1;
        if (32 + text_width(t) + 6 > x) x = 38 + text_width(t);
        int wide = n == 1 ? 0 : clampi((232 - 18 - x) / (n - 1), 8, 18);
        for (int two = 1; two >= 0; two--) for (int c = 0, k = 0; c < 10; c++) if (s->crew >> c & 1) { // CPUs are dark, and behind
            int bot = s->bots >> c & 1;
            if (bot == two) { sprite(&art_mini[c], MINI_DOWN, x + 8 + k * wide, y + 7, 0); if (bot) sprite_flat(&art_mini[c], MINI_DOWN, x + 8 + k * wide, y + 7, 0, RGB(80, 96, 144)); }
            k++;
        }
        if (n == 1) for (int c = 0; c < 10; c++) if (s->crew >> c & 1) text_at(x + 20, y + 8, names[c], WHITE);
    }
}
void ui_scores(int game, int list, int tick) {
    int g = PLAIN(game);
    ui_page("High scores", tick);
    box(4, 18, 232, 48);
    ui_picture(game, 10, 25, 1, tick);
    text_at(68, 33, games[g]->name, RED); text_at(68, 49, list_name(list), DARK);
    draw_top(g, list, 72, -1);
    ui_hint("+: Game and people  B: Back");
}

static const uint16_t tab_color[TABS] = { RGB(96, 72, 160), RGB(208, 48, 56), RGB(48, 88, 200), GREEN_TAG, RGB(200, 112, 0) };
void ui_pick(int at, int tab, int here, int filter, int tick) {
    static const char *const tabs[TABS] = { "All", "Versus", "Teams", "Together", "Endless" };
    char t[48];
    int list[48], n = grid_list(tab, here, list), pos = grid_find(list, n, at), g = n ? list[pos] : PARTY, x = 13, gap = 0;
    int rows = (n + 3) / 4, top = clampi(pos / 4 - 1, 0, rows > 3 ? rows - 3 : 0), max = lobby_size(g);
    ui_page("", tick);
    for (int i = 0; i < TABS; i++) gap += text_width(tabs[i]);
    gap = (214 - gap) / TABS;
    rect(0, 0, GW, 17, RGB(16, 24, 72));
    text(7, 9, "L", YELLOW); text(234, 9, "R", YELLOW);
    for (int i = 0; i < TABS; i++) {
        int w = text_width(tabs[i]) + gap;
        if (i == tab) { rect(x, 0, w, 17, 0xFFFF); rect(x + 1, 1, w - 2, 15, tab_color[i]); }
        text(x + w / 2, 9, tabs[i], WHITE);
        x += w;
    }
    for (int i = top * 4; i < n && i < top * 4 + 12; i++) {
        int px = 13 + i % 4 * 55, y = 20 + (i / 4 - top) * 36;
        ui_picture(list[i], px, y, 1, i == pos ? tick : 0);
        if (i == pos) for (int k = 1; k < 4; k++) frame(px - k, y - k, 46 + 2 * k + 2, 30 + 2 * k + 2, tick / 16 & 1 ? RGB(248, 200, 32) : RGB(255, 240, 160));
    }
    if (top) ui_arrow(231, 24, 1, 0xFFFF);
    if (top + 3 < rows) ui_arrow(231, 122, 0, 0xFFFF);
    box(4, 126, 232, 40);
    if (n) {
        text_at(12, 137, game_name(g), RED);
        int end = 24 + text_width(game_name(g)); end += kind_tag(g, end - 6, 137);
        snprintf(t, sizeof t, max > 2 ? "%d-%d people" : "2 people", least(g), max);
        if (end + text_width(t) > 228) snprintf(t, sizeof t, "%d-%d", least(g), max); // a long name
        text_at(228 - text_width(t), 137, t, DARK);
        text(120, 153, game_goal(g), DARK);
    } else text(120, 146, "No games here for that many people", DARK);
    snprintf(t, sizeof t, here == 1 ? "A: Pick  B: Back  SELECT: 1 person" : here ? "A: Pick  B: Back  SELECT: %d people" : "A: Pick  B: Back  SELECT: People", here);
    if (!filter) snprintf(t, sizeof t, here ? "A: Pick  B: Back    For %d people" : "A: Pick  B: Back", here);
    ui_hint(t);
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
uint32_t ui_bars = ~0u; // everyone's connection, see net.h
void ui_signal(int x, int y, int level) { // 11x9. 3 good, 2 fair, 1 bad, 0 nothing
    static const uint16_t c[4] = { RGB(248, 64, 64), RGB(248, 64, 64), RGB(248, 200, 32), RGB(96, 232, 96) };
    rect(x, y, 11, 9, RGB(16, 24, 72));
    for (int i = 0; i < 3; i++) rect(x + 1 + i * 3, y + 6 - i * 2, 2, 2 + i * 2, i < level || (!i && !level) ? c[level] : RGB(80, 96, 144));
}
// The lobby is the character screen: everyone sees who is a person, a CPU or free. The host also has a row of buttons
static void draw_lobby(const Room *r, int me) {
    static const char *const how[3] = { "No teams", "Random", "Choose" };
    char t[64], len[16];
    const char *boss = names[pick_order[r->seat[0].cursor]];
    int n = people(r), real = humans(r), max = lobby_size(r->game), late = choosing(r), choose = me >= 0 && !r->seat[me].locked, cpus = !me && !choose && r->picking == 2;
    if (!me && !choose && r->picking == 1) { ui_pick(r->pick, r->tab, fit(r), 0, r->frame); return; }
    ui_page("", r->frame);
    box(4, 0, 232, 41); // the game
    ui_picture(choice(r), 8, 4, 1, r->frame);
    text_at(64, 9, game_name(r->game), RED);
    int w = kind_tag(choice(r), 65, 20), best = r->endless ? scores_best(r->game, n, n > real) : 0, few = least(choice(r));
    snprintf(t, sizeof t, "%d of %d", n, max); text_at(65 + w + 6, 20, t, n > max ? RED : DARK);
    if (best && r->frame / 180 & 1) score_text(t, sizeof t, "Best: ", best, r->game);
    else if (!me && real < 2 && few > 1) snprintf(t, sizeof t, ui_code ? "Tell the others the code" : "Others press \"Join a game\"");
    else if (r->game == PARTY) snprintf(t, sizeof t, "%d random games", lengths[r->party]);
    else snprintf(t, sizeof t, "%s", game_goal(choice(r)));
    if (text_width(t) < 168) text_at(64, 31, t, DARK);
    if (ui_code) { snprintf(t, sizeof t, "Code %s", ui_code); ui_tag(222 - text_width(t), 10, t, GREEN_TAG); }
    for (int c = 0; c < 10; c++) {
        int x = 4 + c % 5 * 47, y = 42 + c / 5 * 52, p = 0, chr = pick_order[c];
        while (p < MAXP && !(r->seat[p].on && r->seat[p].locked && r->seat[p].cursor == c)) p++;
        int on = p < MAXP, cpu = on && r->seat[p].cpu;
        rect(x, y, 44, 51, on ? seat_shade[p] : RGB(72, 88, 136)); rect(x + 1, y + 1, 42, 38, on ? seat_color[p] : RGB(104, 120, 168));
        if (on) shade(x + 1, y + 1, 42, 38, RGB(16, 24, 72), 10);
        ui_face(chr, x + 6, y + 1 - (on && !cpu && r->frame / 16 % 10 == c));
        if (!on) shade(x + 1, y + 1, 42, 38, RGB(40, 56, 112), 18); // free
        rect(x + 1, y + 39, 42, 11, on ? seat_shade[p] : RGB(72, 88, 136));
        if (cpu) rect(x + 1, y + 39, 42, 11, RGB(24, 32, 64));
        text(x + 22, y + 45, cpu ? "CPU" : names[chr], p == me ? YELLOW : WHITE);
        if (!on) shade(x + 1, y + 39, 42, 11, RGB(72, 88, 136), 14);
        if (on && p && !cpu) ui_signal(x + 32, y + 2, ui_bars >> p * 2 & 3); // the host is the one the others connect to
        if (on && p == me) frame(x, y, 44, 51, 0xFFFF);
    }
    for (int p = MAXP; p >= 0; p--) { // where people are looking: first the others, then me
        int q = p ? p - 1 : me;
        if (q < 0 || (p && q == me) || !r->seat[q].on || (r->seat[q].locked && !(q == me && cpus))) continue;
        int c = q == me && cpus ? r->pick : r->seat[q].cursor, x = 4 + c % 5 * 47, y = 42 + c / 5 * 52;
        for (int k = 0; k < (q == me ? 3 : 2); k++) frame(x + 1 - k, y + 1 - k, 42 + 2 * k, 49 + 2 * k, q == me ? r->frame / 16 & 1 ? RGB(248, 200, 32) : RGB(255, 240, 160) : seat_color[q]);
    }
    if (choose) {
        int c = r->seat[me].cursor, gone = taken(r, c, me) && cpu_as(r, c) < 0;
        text(120, 156, "Who are you?", YELLOW);
        ui_hint(gone ? "Taken! Choose someone else" : cpu_as(r, c) >= 0 ? "A: That's me! (instead of the CPU)" : "A: That's me!");
        return;
    }
    if (late >= 0) snprintf(t, sizeof t, "Someone is still choosing...");
    else if (n > max) snprintf(t, sizeof t, "Too many people. Pick another game");
    else if (me) snprintf(t, sizeof t, r->picking == 1 ? "%s is picking a game..." : "%s starts the game", boss);
    else t[0] = 0;
    if (me) { text(120, 156, t, YELLOW); ui_hint(me < 0 ? "START: Leave" : "B: Change who you are  START: Leave"); return; }
    const char *label[4] = { "Start!", "Games", "CPUs", how[team_mode(r)] };
    if (r->game == PARTY) { snprintf(len, sizeof len, "%d games", lengths[r->party]); label[3] = len; }
    int all = buttons(r), x = 123;
    for (int i = 0; i < all; i++) x -= (text_width(label[i]) + 18) / 2;
    for (int i = 0; i < all; i++) {
        int wide = text_width(label[i]) + 12, on = i == (cpus ? 2 : r->focus), no = !i && (n < few || n > max || late >= 0);
        rect(x, 148, wide, 15, on ? RGB(248, 200, 32) : RGB(24, 40, 88)); rect(x + 2, 150, wide - 4, 11, no ? GREY_TAG : i ? RGB(48, 88, 200) : GREEN_TAG);
        text(x + wide / 2, 156, label[i], on ? YELLOW : WHITE);
        x += wide + 6;
    }
    if (cpus) ui_hint(cpu_as(r, r->pick) >= 0 ? "A: Take the CPU away  B: Done" : taken(r, r->pick, -1) ? "A person plays this one  B: Done" : n >= max ? "The game is full  B: Done" : "A: Make this a CPU  B: Done");
    else ui_hint(r->focus == 1 ? "A: See all games  B: Change who you are" : r->focus == 2 ? "A: Let the Miyoo play some characters" : r->focus == 3 && all > 3 ? r->game == PARTY ? "A: 3, 5 or 10 games" : team_mode(r) == 2 ? "Everyone chooses a team  A: Change" : team_mode(r) ? "Random teams  A: Change" : "Everyone for themselves  A: Change" :
            t[0] ? t : n < few ? "Alone? Press Up to add CPUs" : "A: Start  B: Character  START: Leave");
}
static void draw_teams(const Room *r, int me) {
    int row[2] = { 0, 0 }, ready = 0;
    char t[48];
    ui_page("Choose your team", r->frame);
    for (int b = 0; b < 2; b++) {
        rect(4 + b * 118, 20, 114, 126, team_colors[b]); rect(6 + b * 118, 36, 110, 108, b ? RGB(208, 224, 255) : RGB(255, 216, 216));
        snprintf(t, sizeof t, b ? "Blue: %d" : "Red: %d", sides(r, b)); text(61 + b * 118, 28, t, WHITE);
    }
    for (int p = 0; p < MAXP; p++) if (r->seat[p].on) {
        int b = r->seat[p].side, k = row[b]++, two = sides(r, b) > 5, chr = pick_order[r->seat[p].cursor], x = (two ? 6 : 8) + b * 118 + k / 5 * 55, y = 47 + k % 5 * 21, ok = r->seat[p].ready;
        if (p == me) { rect(two ? x : x - 1, y - 10, two ? 55 : 107, 20, RGB(255, 236, 128)); }
        sprite(&art_mini[chr], ok ? MINI_CHEER : MINI_DOWN, x + 8, y, 0);
        text_at(x + (two ? 16 : 20), y + 1, names[chr], p == me ? RED : DARK);
        if (ok && !two) ui_tag(x + 74, y, "OK", GREEN_TAG);
        ready += ok;
    }
    snprintf(t, sizeof t, r->timer > 60 * 30 ? "Ready: %d of %d     Starts in %d" : "Ready: %d of %d", ready, people(r), (60 * 40 - r->timer) / 60 + 1);
    text(120, 156, abs(sides(r, 0) - sides(r, 1)) > 1 ? "Make the teams even!" : t, YELLOW);
    ui_hint(me >= 0 && r->seat[me].ready ? "B: Not ready" : "Left/Right: Change team  A: Ready");
}

// ---- the how-to: the game plays itself on a little Miyoo. Only for drawing, so this isn't part of the room.
static struct { int game, page, chr, teams, frame, t, line; Match m; _Alignas(8) uint8_t state[GAME_BYTES]; } demo;
static uint16_t demo_px[90][120];
static int demo_buttons(const GameDef *d, const char *const *how, int p) {
    static const uint8_t dirs[8] = { BTN_RIGHT, BTN_DOWN, BTN_LEFT, BTN_UP | BTN_RIGHT, BTN_LEFT, BTN_UP, BTN_RIGHT | BTN_DOWN, BTN_LEFT | BTN_DOWN };
    const Match *m = &demo.m;
    if (d->demo) return d->demo(demo.state, m, p, demo.line) & 63;
    char key = demo.line < 0 ? '+' : *how[demo.line];
    return dirs[(m->tick / 40 * 3 + p * 5) & 7] | (key != 'B' && (m->tick + p * 23) % 60 < 14 ? BTN_A : 0) | (key != 'A' && (m->tick + p * 31) % 90 > 80 ? BTN_B : 0);
}
static void run_demo(const Room *r, int me) { // one step for every frame of the room
    const GameDef *d = games[r->game];
    Match *m = &demo.m;
    int page = me >= 0 && r->seat[me].page, chr = me >= 0 ? pick_order[r->seat[me].cursor] : 0, lines = 0, gap = r->frame - demo.frame;
    const char *const *how = how_lines(r);
    while (lines < 3 && how[lines]) lines++;
    if (demo.game != r->game || demo.page != page || demo.chr != chr || demo.teams != r->m.teams || m->endless != r->m.endless || gap > 30 || gap < -30 || !m->players) { demo.t = 0; m->over = 1; }
    else if (gap) demo.t++;
    int line = page && lines ? demo.t / 180 % lines : -1;
    demo.game = r->game; demo.page = page; demo.chr = chr; demo.teams = r->m.teams; demo.frame = r->frame;
    demo.line = line; // the game just goes on when the line changes
    if (m->over) {
        memset(m, 0, sizeof *m); memset(demo.state, 0, sizeof demo.state);
        m->seed = 5; m->teams = r->m.teams; m->endless = r->m.endless; m->players = d->max < 4 ? d->max : 4;
        for (int p = 0; p < m->players; p++) { m->here[p] = 1; m->who[p] = (chr + p * 3) % 10; m->team[p] = m->teams ? p & 1 : 0; }
        d->start(demo.state, m);
    } else if (gap) {
        for (int p = 0; p < m->players; p++) { int b = demo_buttons(d, how, p); m->pressed[p] = b & ~m->held[p]; m->held[p] = b; }
        d->step(demo.state, m);
        m->tick++;
    }
    d->draw(demo.state, m, 0);
    for (int y = 0; y < 90; y++) for (int x = 0; x < 120; x++) { // half the size
        const uint16_t *s = small + y * 2 * GW + x * 2;
#define HALF(a, b) ((((a) & 0xF7DE) >> 1) + (((b) & 0xF7DE) >> 1))
        demo_px[y][x] = HALF(HALF(s[0], s[1]), HALF(s[GW], s[GW + 1]));
    }
}
static void draw_miyoo(int x, int y) { // 130x128
    int b = demo.m.held[0], cx = x + 25, cy = y + 112;
    rect(x + 2, y, 126, 128, RGB(120, 128, 152)); rect(x, y + 2, 130, 124, RGB(120, 128, 152));
    rect(x + 2, y + 1, 126, 125, RGB(232, 236, 244)); rect(x + 1, y + 2, 128, 122, RGB(232, 236, 244));
    rect(x + 3, y + 3, 124, 94, RGB(24, 24, 40));
    for (int i = 0; i < 90; i++) memcpy(small + (y + 5 + i) * GW + x + 5, demo_px[i], sizeof demo_px[i]);
    rect(cx - 12, cy - 4, 25, 9, RGB(48, 48, 64)); rect(cx - 4, cy - 12, 9, 25, RGB(48, 48, 64));
    if (b & BTN_LEFT) rect(cx - 11, cy - 3, 7, 7, RGB(248, 200, 32));
    if (b & BTN_RIGHT) rect(cx + 5, cy - 3, 7, 7, RGB(248, 200, 32));
    if (b & BTN_UP) rect(cx - 3, cy - 11, 7, 7, RGB(248, 200, 32));
    if (b & BTN_DOWN) rect(cx - 3, cy + 5, 7, 7, RGB(248, 200, 32));
    for (int i = 0; i < 2; i++) { // B, A
        int down = b & (i ? BTN_A : BTN_B) ? 1 : 0, bx = x + 84 + i * 25, by = y + 115 - i * 6;
        if (down) disc(bx, by, 11, 11, RGB(248, 200, 32));
        sprite(&art_buttons, (i ? 0 : 2) + down, bx, by + down, 0);
        text(bx + 1, by + 1 + down, i ? "A" : "B", WHITE);
    }
}
static void draw_howto(const Room *r, int me) {
    const GameDef *d = games[r->game];
    const Match *m = &r->m;
    char t[48];
    int in = me >= 0 && m->here[me], at = me >= 0 && r->seat[me].page, ready = 0, n = count_here(m), x = 4, left = (r->until - r->timer) / 60 + 1;
    run_demo(r, me);
    ui_page(d->name, r->frame);
    if (r->party_at >= 0) { snprintf(t, sizeof t, "%d of %d", r->party_at + 1, lengths[r->party]); text_at(4, 9, t, YELLOW); }
    snprintf(t, sizeof t, "< %d/2 >", at + 1); text_at(236 - text_width(t), 9, t, WHITE);
    draw_miyoo(1, 18);
    box(133, 18, 104, 128);
    if (!at) {
        int c = r->game | (m->endless ? ENDLESS : 0);
        ui_picture(c, 161, 25, 1, r->frame);
        kind_tag(c, 180 - text_width(kinds[kind(c)]) / 2, 69);
        ui_wrap(141, 85, 92, game_goal(c), DARK);
        if (m->teams && in) ui_tag(141, 133, m->team[me] ? "You are BLUE" : "You are RED", team_colors[m->team[me]]);
    } else for (int i = 0; i < 3; i++) if (how_lines(r)[i]) {
        if (i == demo.line) rect(137, 22 + i * 40, 96, 40, RGB(255, 228, 136));
        ui_wrap(140, 30 + i * 40, 92, how_lines(r)[i], i == demo.line ? RED : DARK);
    }
    for (int b = 0; b < 2; b++, x += m->teams ? 4 : 0) // everyone: green is ready. Red team left, blue team right
        for (int p = 0; p < MAXP; p++) if (m->here[p] && m->team[p] == b) {
            int ok = r->seat[p].ready;
            rect(x, 147, 16, 18, color_of(m, p)); rect(x + 1, 148, 14, 16, ok ? RGB(88, 208, 96) : RGB(56, 64, 104));
            sprite(&art_mini[m->who[p]], ok ? MINI_CHEER : MINI_DOWN, x + 8, 156, 0);
            ready += ok; x += 16;
        }
    snprintf(t, sizeof t, "Ready %d/%d", ready, n); text_at(236 - text_width(t), 156, t, ready * 2 >= n ? GREEN : WHITE);
    if (in && r->seat[me].ready) snprintf(t, sizeof t, left <= 15 ? "Waiting for the others... %d" : "Waiting for the others...", left);
    else snprintf(t, sizeof t, !in ? "You play in the next game" : left <= 15 ? "%s  START: Skip  Starts in %d" : "%s  START: Skip", at ? "A: Ready!" : "A: Next", left);
    ui_hint(t);
}
static void draw_run(const Room *r, int me) { // after an endless run: the score and its top 5
    char t[60];
    int known = scored == r->run, at = known ? fresh : -1; // this Miyoo has added it
    ui_page(games[r->game]->name, r->frame);
    score_text(t, sizeof t, "", r->m.points, r->game);
    text_big(120, 31, t, YELLOW, 2);
    text(120, 49, at == 0 ? "A new record!" : at > 0 ? "In the top 5!" : "Good try! Once more?", WHITE);
    snprintf(t, sizeof t, "Top 5: %s", list_name(list_of(r->size, r->bots)));
    text(120, 65, t, WHITE);
    draw_top(r->game, list_of(r->size, r->bots), 74, r->timer / 12 % 4 ? at : -1);
    ui_hint(me ? "Waiting for the host..." : "A: Back to the lobby");
}
static void draw_result(const Room *r, int me) {
    if (r->m.endless) { draw_run(r, me); return; }
    const GameDef *d = games[r->game];
    const Match *m = &r->m;
    char t[48];
    int n = count_here(m), party = r->party_at >= 0, two = n > (d->together ? 4 : 5), rows = two ? (n + 1) / 2 : n, pitch = !d->together ? 26 : rows > 4 ? 16 : 19, row = 0;
    const char *title = d->name;
    if (m->teams && !d->together) {
        int won = -1, tie = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && !r->seat[p].place) { if (won >= 0 && won != m->team[p]) tie = 1; won = m->team[p]; }
        title = tie || won < 0 ? "It's a tie!" : won ? "The blue team wins!" : "The red team wins!";
    }
    ui_page(title, r->frame);
    if (d->together) {
        for (int i = 0; i < 3; i++) { if (i < m->stars && r->timer > 15 + i * 15) sprite_big(&art_ornaments, 21, 76 + i * 44, 36, 0, 2); else disc(76 + i * 44, 36, 5, 5, RGB(64, 88, 152)); }
        text(120, 64, m->stars >= 3 ? "Perfect teamwork!" : m->stars == 2 ? "Great teamwork!" : m->stars == 1 ? "You did it!" : "So close! Try again", YELLOW);
    }
    for (int place = 0; place < MAXP; place++)
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p] || (d->together ? place != 0 : r->seat[p].place != place)) continue;
            int w = two ? 108 : 168, x = two ? 8 + row / rows * 116 : 36, y = (d->together ? 78 : rows < 5 ? 34 : 26) + row % rows * pitch;
            row++;
            if (!d->together && r->timer < (n - row) * 8) continue;
            pill(m, p, me, x + 14, y, w - 14);
            if (!d->together) { if (place < 3 || m->teams) sprite(&art_medals, m->teams ? place > 0 : place, x + 4, y + 6, 0); else { snprintf(t, sizeof t, "%d", place + 1); text(x + 4, y + 7, t, WHITE); } }
            sprite(&art_mini[m->who[p]], place || d->together ? MINI_DOWN : MINI_CHEER, x + 26, y + 5, 0);
            text_at(x + 38, y + 7, names[m->who[p]], WHITE);
            snprintf(t, sizeof t, two ? "+%d" : "+%d  =  %d", r->seat[p].gain, r->seat[p].points);
            if (party) text_at(x + w - 8 - text_width(t), y + 7, t, YELLOW);
        }
    int last = r->party_at + 1 >= lengths[r->party], ok = me >= 0 && r->seat[me].ready;
    if (party && !last) { snprintf(t, sizeof t, "%d of %d", r->party_at + 1, lengths[r->party]); text_at(4, 9, t, YELLOW); }
    ui_hint(party ? ok || me < 0 ? "Waiting for the others..." : last ? "A: Who won?" : "A: Next game" : me ? "Waiting for the host..." : "A: Back to the lobby");
}
static void draw_podium(const Room *r, int me) {
    static const int16_t x[4] = { 120, 72, 168, 216 }, h[4] = { 52, 38, 26, 14 };
    static const uint16_t c[4] = { RGB(248, 200, 48), RGB(192, 200, 216), RGB(208, 136, 72), RGB(120, 128, 160) };
    char t[40];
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
        rect(120 - text_width(t) / 2 - 5, 38, text_width(t) + 10, 13, RGB(16, 24, 72)); text(120, 45, t, YELLOW);
    }
    ui_hint(r->timer < 180 ? "And the winner is..." : me ? "Waiting for the host..." : "A: Back to the lobby");
}
// Where the big words go, so they don't cover people or the game's own text: the middle of 3, 2, 1 and how big, GO! (zoom 3, or 2 if small), the top of the
// "Finish!" ribbon and half its width. By name, because check.sh builds one game alone
static const struct Spot { const char *name; uint8_t x, y, zoom, go, end, half; } spots[] = {
    { "Ping Pong", 120, 70, 4, 92, 137, 46 },       { "Snow Fort", 120, 33, 3, 33, 20, 46 },        { "Stop the Clock", 23, 52, 4, 48, 0, 84 },
    { "Red Light, Santa", 120, 70, 4, 70, 0, 56 }, { "Snowball Dodge", 120, 99, 3, 99, 0, 46 },    { "Hot Present", 120, 108, 4, 106, 160, 46 },
    { "Paint the Snow", 120, 95, 4, 93, 0, 46 },    { "Ice Bumpers", 120, 93, 3, 93, 142, 46 },     { "Cookie Grab", 120, 58, 4, 58, 160, 46 },
    { "Present Stack", 120, 70, 4, 70, 160, 46 },   { "Avalanche Run", 120, 70, 4, 70, 20, 46 },    { "Giant Snowball", 120, 125, 4, 122, 160, 60 },
    { "Ice Hockey", 120, 156, 4, 155, 160, 46 },    { "Light Trails", 120, 84, 4, 84, 161, 46 },    { "Gift Vault", 120, 70, 4, 70, 22, 46 },
    { "Roped Together", 120, 70, 4, 70, 0, 46 },
    { "", 120, 70, 4, 70, 160, 46 } }; // the others
void room_draw(const Room *r, int me) {
    const Match *m = &r->m;
    if (me >= 0 && !r->seat[me].on) me = -1;
    int in = me >= 0 && m->here[me] ? me : -1;
    switch (r->phase) {
    case LOBBY: draw_lobby(r, me); return;
    case HOWTO: draw_howto(r, me); return;
    case TEAMS: draw_teams(r, me); return;
    case RESULT: draw_result(r, me); return;
    case PODIUM: draw_podium(r, me); return;
    }
    const struct Spot *s = spots;
    while (*s->name && strcmp(s->name, games[r->game]->name)) s++;
    games[r->game]->draw(r->state, m, in);
    if (r->phase == COUNT) {
        char t[2] = { '3' - r->timer / 45, 0 };
        text_big(s->x, s->y, t, YELLOW, s->zoom);
    }
    if (r->phase == PLAY && m->tick < 40) text_big(s->x, s->go, "GO!", YELLOW, s->x < 30 ? 2 : 3);
    if (r->phase == FINISH) { // a ribbon, so the last picture stays visible
        int y = in < 0 && s->end > 145 ? 145 : s->end, w = s->half; // above a watcher's hint
        rect(112 - w, y + 4, 16 + 2 * w, 13, RGB(136, 16, 32));
        rect(120 - w, y, 2 * w, 19, RGB(208, 32, 48)); rect(120 - w, y + 18, 2 * w, 1, RGB(136, 16, 32));
        text_big(120, y + 11, "Finish!", YELLOW, 2);
    }
    if (in < 0) ui_hint("You play in the next game");
}
