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

int lobby_size(int g) { return g == PARTY ? 4 : games[g]->max; }
const char *game_name(int g) { return g == PARTY ? "Party Mode" : games[g]->name; }
const char *game_goal(int g) { return g == PARTY ? "Random games, one winner" : games[g]->goal; }
int color_of(const Match *m, int p) { return m->teams ? m->team[p] ? RGB(56, 112, 232) : RGB(224, 56, 56) : seat_color[p]; }
int shade_of(const Match *m, int p) { return m->teams ? m->team[p] ? RGB(24, 56, 144) : RGB(136, 24, 32) : seat_shade[p]; }
int team_count(const Match *m, int team) { int n = 0; for (int p = 0; p < MAXP; p++) n += m->here[p] && m->team[p] == team; return n; }
int people(const Room *r) { int n = 0; for (int p = 0; p < MAXP; p++) n += r->seat[p].on; return n; }
int room_song(const Room *r) { return r->phase == LOBBY || r->phase == PODIUM ? SONG_MAP : games[r->game]->song; }

void room_start(Room *r, uint32_t seed, int game) {
    memset(r, 0, sizeof *r);
    r->m.seed = seed;
    r->game = game;
    r->party_at = -1; // not in a party
    r->party = 1; // which of lengths[]: 5 games
}

static void phase(Room *r, int to) { r->phase = to; r->timer = 0; for (int p = 0; p < MAXP; p++) r->seat[p].ready = 0; }
static bool taken(const Room *r, int cursor, int but) {
    for (int p = 0; p < MAXP; p++) if (p != but && r->seat[p].on && r->seat[p].locked && r->seat[p].cursor == cursor) return true;
    return false;
}

static void next_game(Room *r) { // Party Mode: one that fits and wasn't played yet
    int can[32], n = 0, last = r->used ? r->game : -1;
    for (int again = 0; again < 2 && !n; again++) {
        for (int g = 0; g < game_count; g++) if (games[g]->max >= 4 && !(r->used >> g & 1) && (!again || g != last)) can[n++] = g;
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
    int can = r->game == PARTY ? TEAMS_NO : games[r->game]->teams;
    return can == TEAMS_ALWAYS ? r->team_mode == 2 ? 2 : 1 : can == TEAMS_CAN && people(r) > 2 ? r->team_mode : 0;
}
static void open_game(Room *r, int teams) {
    Match *m = &r->m;
    if (teams == 1) random_teams(r);
    if (teams) even_out(r);
    m->teams = teams != 0;
    phase(r, HOWTO);
    m->tick = m->players = m->stars = m->over = 0;
    memset(r->state, 0, sizeof r->state);
    for (int p = 0; p < MAXP; p++) {
        m->here[p] = r->seat[p].on; m->who[p] = pick_order[r->seat[p].cursor]; m->score[p] = 0; m->held[p] = m->pressed[p] = 0;
        m->players += r->seat[p].on;
        m->team[p] = m->teams && r->seat[p].on ? r->seat[p].side : 0;
    }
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
        s->gain = games[r->game]->together ? clampi(m->stars, 0, 3) : prize[s->place > 3 ? 3 : s->place];
        if (r->party_at >= 0) s->points += s->gain;
    }
    phase(r, RESULT);
}
static void to_lobby(Room *r) {
    if (r->party_at >= 0) r->game = PARTY;
    r->party_at = -1;
    phase(r, LOBBY);
}

static void lobby(Room *r, const uint8_t *press) {
    for (int p = 0; p < MAXP; p++) {
        Seat *s = &r->seat[p];
        if (!s->on) continue;
        if (!s->locked) {
            int c = s->cursor, b = press[p];
            if (b & BTN_LEFT) c = c % 5 ? c - 1 : c + 4;
            if (b & BTN_RIGHT) c = c % 5 < 4 ? c + 1 : c - 4;
            if (b & (BTN_UP | BTN_DOWN)) c = (c + 5) % 10;
            if (c != s->cursor) { s->cursor = c; sfx(&r->m, SFX_SELECT, p); }
            if (b & BTN_A) { if (taken(r, c, p)) sfx(&r->m, SFX_MISS, p); else { s->locked = 1; sfx(&r->m, SFX_CONFIRM, EVERYONE); } }
            continue;
        }
        if (press[p] & BTN_B) { s->locked = 0; sfx(&r->m, SFX_BACK, p); continue; }
        if (p) continue;
        int step = press[0] & BTN_LEFT ? game_count : press[0] & BTN_RIGHT ? 1 : 0;
        if (step) {
            do r->game = (r->game + step) % (game_count + 1); while (lobby_size(r->game) < people(r));
            sfx(&r->m, SFX_SELECT, EVERYONE);
        }
        if (r->game == PARTY && press[0] & (BTN_UP | BTN_DOWN)) { r->party = (r->party + (press[0] & BTN_DOWN ? 2 : 1)) % 3; sfx(&r->m, SFX_SELECT, EVERYONE); }
        if (r->game != PARTY && press[0] & (BTN_UP | BTN_DOWN) && games[r->game]->teams) {
            int at = team_mode(r), always = games[r->game]->teams == TEAMS_ALWAYS;
            r->team_mode = always ? 3 - at : (at + (press[0] & BTN_DOWN ? 1 : 2)) % 3;
            sfx(&r->m, SFX_SELECT, EVERYONE);
        }
        if (press[0] & BTN_A && people(r) >= 2 && people(r) <= lobby_size(r->game)) {
            for (int q = 0; q < MAXP; q++) if (r->seat[q].on && !r->seat[q].locked) { // still choosing: whoever they point at, or the next free one
                while (taken(r, r->seat[q].cursor, q)) r->seat[q].cursor = (r->seat[q].cursor + 1) % 10;
                r->seat[q].locked = 1;
            }
            sfx(&r->m, SFX_CONFIRM, EVERYONE);
            if (r->game == PARTY) {
                r->party_at = r->used = 0;
                for (int q = 0; q < MAXP; q++) r->seat[q].points = 0;
                open_party_game(r);
            } else if (team_mode(r) == 2) phase(r, TEAMS);
            else open_game(r, team_mode(r));
            return;
        }
    }
}

void room_step(Room *r, const Row *row) {
    Match *m = &r->m;
    uint8_t press[MAXP], held[MAXP];
    m->clock = r->frame++;
    r->timer++;
    for (int p = 0; p < MAXP; p++) {
        Seat *s = &r->seat[p];
        int on = row->present >> p & 1;
        held[p] = on ? row->in[p] : 0;
        if (on && !s->on) {
            int like = held[p] % 10;
            memset(s, 0, sizeof *s);
            s->on = 1;
            for (int c = 0; c < 10; c++) if (pick_order[c] == like) s->cursor = c;
            s->locked = !taken(r, s->cursor, p);
            held[p] = r->last[p] = 0xFF; // nothing counts as pressed until they let go
            sfx(m, SFX_DOOR, EVERYONE);
        } else if (!on && s->on) { s->on = s->locked = m->here[p] = 0; sfx(m, SFX_BACK, EVERYONE); }
        press[p] = held[p] & ~r->last[p];
        r->last[p] = held[p];
        if (held[p] == 0xFF) held[p] = 0;
    }
    if (press[0] & BTN_END && r->phase != LOBBY) { to_lobby(r); return; }
    int all = 1;
    for (int p = 0; p < MAXP; p++) {
        if (press[p] & (BTN_A | BTN_B) && r->timer > 20) r->seat[p].ready = 1;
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
        if (people(r) < 2) to_lobby(r);
        else if ((go && abs(sides(r, 0) - sides(r, 1)) < 2) || r->timer > 60 * 40) open_game(r, 2);
        break;
    }
    case HOWTO: if ((all && r->timer > 40) || r->timer > 60 * 15) phase(r, COUNT); break;
    case COUNT:
        if (r->timer % 45 == 1 && r->timer < 135) sfx(m, SFX_COUNTDOWN, EVERYONE);
        if (r->timer >= 135) { sfx(m, SFX_GO, EVERYONE); phase(r, PLAY); }
        break;
    case PLAY:
        for (int p = 0; p < MAXP; p++) { m->held[p] = m->here[p] ? held[p] & 63 : 0; m->pressed[p] = m->here[p] ? press[p] & 63 : 0; }
        games[r->game]->step(r->state, m);
        m->tick++;
        if (count_here(m) < 2 || m->tick > 60 * 60 * 10) m->over = 1;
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
static void draw_lobby(const Room *r, int me) {
    static const char *const how[3] = { "Everyone for themselves", "Random teams", "Choose your team" };
    char t[64];
    const Seat *my = me >= 0 ? &r->seat[me] : NULL;
    fill(RGB(112, 160, 232));
    snow(r->frame);
    int w = text_width(game_name(r->game)) / 2 + 12, nudge = r->frame / 20 & 1;
    text(120, 12, game_name(r->game), YELLOW);
    if (me == 0 && my->locked) { text(120 - w - nudge, 12, "<", WHITE); text(120 + w + nudge, 12, ">", WHITE); }
    if (r->game == PARTY) snprintf(t, sizeof t, "%d random games, one winner", lengths[r->party]);
    else if (games[r->game]->teams && people(r) > 2) snprintf(t, sizeof t, "%s", how[team_mode(r)]);
    else snprintf(t, sizeof t, "%s", game_goal(r->game));
    text(120, 27, t, WHITE);
    for (int i = 0; i < 10; i++) {
        int cx = 24 + i % 5 * 48, cy = 62 + i / 5 * 48, n = 0, f = 0, by = -1;
        for (int p = 0; p < MAXP; p++) {
            const Seat *s = &r->seat[p];
            if (!s->on || s->cursor != i) continue;
            if (s->locked) { by = p; f = MAN_CHEER; }
        }
        if (by >= 0) { rect(cx - 20, cy - 21, 40, 42, seat_color[by]); shade(cx - 20, cy - 21, 40, 42, 0xFFFF, 10); frame(cx - 21, cy - 22, 42, 44, seat_shade[by]); frame(cx - 20, cy - 21, 40, 42, seat_color[by]); }
        for (int p = 0; p < MAXP; p++) if (r->seat[p].on && !r->seat[p].locked && r->seat[p].cursor == i) {
            for (int k = 0; k < (p == me ? 2 : 1); k++) frame(cx - 21 + n + k, cy - 22 + n + k, 42 - 2 * (n + k), 44 - 2 * (n + k), seat_color[p]);
            n += 2;
            if (by < 0) f = walk_frame(r->frame);
        }
        sprite(&art_people[pick_order[i]], f, cx, cy, 0);
        if (by >= 0 && by == me) sprite(&art_arrow, r->frame / 16 & 1, cx, cy - 20, 0);
    }
    if (my) snprintf(t, sizeof t, "You: %s    %d of %d here", names[pick_order[my->cursor]], people(r), lobby_size(r->game));
    else snprintf(t, sizeof t, "%d of %d here", people(r), lobby_size(r->game));
    text(120, 147, t, WHITE);
    const char *hint = !my ? "Watching" : !my->locked ? taken(r, my->cursor, me) ? "Taken! Choose someone else" : "Who are you?  A: Choose" :
        me ? "Waiting for the host...  B: Change" : people(r) < 2 ? "Waiting for someone to join..." : "A: Start   < > Game   B: Change";
    int can = r->game == PARTY ? TEAMS_NO : games[r->game]->teams;
    if (can && people(r) > (can == TEAMS_CAN ? 2 : 1)) {
        if (me == 0 && my->locked) hint = "A: Start   < > Game   Up/Down: Teams";
    }
    if (me == 0 && my->locked && r->game == PARTY && people(r) > 1) hint = "A: Start   < > Game   Up/Down: Length";
    text(120, 166, hint, my && !my->locked ? YELLOW : WHITE);
}
static const uint16_t team_colors[2] = { RGB(224, 56, 56), RGB(56, 112, 232) };
static void draw_teams(const Room *r, int me) {
    int row[2] = { 0, 0 };
    fill(RGB(112, 160, 232));
    snow(r->frame);
    text(120, 12, "Choose your team", YELLOW);
    for (int b = 0; b < 2; b++) {
        rect(8 + b * 116, 24, 108, 122, team_colors[b]); shade(10 + b * 116, 40, 104, 104, 0xFFFF, 20);
        text(62 + b * 116, 32, b ? "Blue" : "Red", WHITE);
    }
    for (int p = 0; p < MAXP; p++) if (r->seat[p].on) {
        int b = r->seat[p].side, k = row[b]++, tight = sides(r, b) > 6, chr = pick_order[r->seat[p].cursor], x = 24 + b * 116, y = 50 + k * (tight ? 10 : 16);
        sprite(&art_mini[chr], r->seat[p].ready ? MINI_CHEER : MINI_DOWN, x, y, 0);
        text_at(x + 12, y + 1, names[chr], p == me ? RED : DARK);
        if (r->seat[p].ready) text_at(x + 72, y + 1, "OK", GREEN);
    }
    int odd = abs(sides(r, 0) - sides(r, 1)) > 1;
    text(120, 156, odd ? "Make the teams even" : me >= 0 && r->seat[me].ready ? "Waiting for the others..." : "", YELLOW);
    text(120, 170, "< > Team   A: Ready", WHITE);
}
static void draw_howto(const Room *r, int me) {
    const GameDef *d = games[r->game];
    char t[40];
    d->draw(r->state, &r->m, me);
    shade(0, 0, GW, GH, RGB(16, 24, 56), 18);
    if (r->party_at >= 0 && (!r->m.teams || me < 0)) { snprintf(t, sizeof t, "Game %d of %d", r->party_at + 1, lengths[r->party]); text(120, 10, t, WHITE); }
    box(8, 20, 224, 120);
    text(120, 35, d->name, RED);
    text(120, 52, d->goal, DARK);
    for (int i = 0; i < 3; i++) if (d->how[i]) {
        const char *c = strchr(d->how[i], ':');
        int y = 74 + i * 20, n = c ? c - d->how[i] : 0, f = n == 1 && *d->how[i] == 'A' ? 0 : n == 1 && *d->how[i] == 'B' ? 2 : n == 1 && *d->how[i] == '+' ? 13 : -1;
        if (f >= 0) { sprite(&art_buttons, f, 30, y, 0); text_at(46, y, c + 2, DARK); if (f < 13) text(30, y + 1, f ? "B" : "A", WHITE); }
        else text_at(24, y, d->how[i], DARK);
    }

    int x = 120 - r->m.players * 9 + (r->m.teams ? 0 : 9);
    for (int b = 0; b < (r->m.teams ? 2 : 1); b++, x += 18) // red on the left, blue on the right
        for (int p = 0; p < MAXP; p++) if (r->m.here[p] && r->m.team[p] == b) { mini(&r->m, p, r->seat[p].ready ? MINI_CHEER : MINI_DOWN, x, 152, 0, -1); x += 18; }
    if (r->m.teams && me >= 0) text(120, 12, r->m.team[me] ? "You're in the BLUE team" : "You're in the RED team", YELLOW);
    text(120, 170, me < 0 || !r->m.here[me] ? "You play in the next game" : r->seat[me].ready ? "Waiting for the others..." : "A: Ready!", me >= 0 && !r->seat[me].ready ? YELLOW : WHITE);
}
static void draw_result(const Room *r, int me) {
    const GameDef *d = games[r->game];
    const Match *m = &r->m;
    char t[48];
    int n = count_here(m), two = n > 5, row = 0;
    fill(RGB(24, 40, 96));
    snow(r->frame);
    if (m->teams) {
        int won = -1, tie = 0;
        for (int p = 0; p < MAXP; p++) if (m->here[p] && !r->seat[p].place) { if (won >= 0 && won != m->team[p]) tie = 1; won = m->team[p]; }
        text(120, 13, tie || won < 0 ? "It's a tie!" : won ? "The blue team wins!" : "The red team wins!", YELLOW);
    } else text(120, 13, d->name, YELLOW);
    if (d->together) {
        text(120, 32, m->stars >= 3 ? "Perfect teamwork!" : m->stars == 2 ? "Great teamwork!" : m->stars == 1 ? "You did it!" : "So close! Try again", WHITE);
        for (int i = 0; i < 3; i++) { if (i < m->stars && r->timer > 15 + i * 15) sprite_big(&art_ornaments, 21, 76 + i * 44, 62, 0, 2); else disc(76 + i * 44, 62, 4, 4, RGB(64, 88, 152)); }
    }
    for (int place = 0; place < MAXP; place++)
        for (int p = 0; p < MAXP; p++) {
            if (!m->here[p] || (d->together ? place != 0 : r->seat[p].place != place)) continue;
            int w = two ? 108 : 160, x = two ? 8 + (row >= 5) * 116 : 40, y = (d->together ? 88 : 34) + (two ? row % 5 : row) * (d->together ? 15 : 24);
            row++;
            if (!d->together && r->timer < (n - row) * 8) continue;
            pill(m, p, me, x + 14, y, w - 14);
            if (!d->together) { if (place < 3 || m->teams) sprite(&art_medals, m->teams ? place > 0 : place, x + 4, y + 6, 0); else { snprintf(t, sizeof t, "%d", place + 1); text(x + 4, y + 7, t, WHITE); } }
            sprite(&art_mini[m->who[p]], place || d->together ? MINI_DOWN : MINI_CHEER, x + 26, y + 5, 0);
            text_at(x + 38, y + 7, names[m->who[p]], WHITE);
            if (r->party_at >= 0) { snprintf(t, sizeof t, "+%d   %d", r->seat[p].gain, r->seat[p].points); text_at(x + w - 8 - text_width(t), y + 7, t, YELLOW); }
        }
    text(120, 168, r->party_at >= 0 ? me >= 0 && r->seat[me].ready ? "Waiting for the others..." : "A: Next" : me == 0 ? "A: Back to the lobby" : "Waiting for the host...", WHITE);
}
static void draw_podium(const Room *r, int me) {
    static const int16_t x[4] = { 120, 72, 168, 212 }, h[4] = { 56, 40, 28, 12 };
    static const uint16_t c[4] = { RGB(248, 200, 48), RGB(192, 200, 216), RGB(208, 136, 72), RGB(120, 128, 160) };
    char t[40];
    backdrop(&art_title, 0, 0);
    shade(0, 0, GW, GH, RGB(16, 24, 64), 12);
    snow(r->frame);
    int slot = 0, best = -1, tied = 0;
    for (int pts = 10 * 5; pts >= 0; pts--)
        for (int p = 0; p < MAXP; p++) {
            if (!r->seat[p].on || r->seat[p].points != pts || slot > 3) continue;
            if (best < 0) best = p; else if (r->seat[best].points == pts) tied = 1;
            int rank = 0, s = slot++;
            for (int q = 0; q < MAXP; q++) rank += r->seat[q].on && r->seat[q].points > pts;
            if (r->timer < (3 - s) * 35) continue;
            int top = 160 - h[rank], chr = pick_order[r->seat[p].cursor];
            rect(x[s] - 20, top, 40, GH - top, c[rank]); rect(x[s] - 20, top, 40, 2, 0xFFFF);
            sprite(&art_people[chr], rank ? MAN_DOWN : MAN_CHEER, x[s], top - 15 - (rank ? 0 : r->timer / 8 % 2 * 2), 0);
            snprintf(t, sizeof t, "%d", rank + 1); text(x[s], top + 9, t, WHITE);
            text(x[s], top - 38, names[chr], p == me ? YELLOW : WHITE);
            snprintf(t, sizeof t, "%d", pts); text(x[s], 171, t, WHITE);
        }
    if (best >= 0 && r->timer > 110) {
        if (tied) snprintf(t, sizeof t, "It's a tie!"); else snprintf(t, sizeof t, "%s wins!", names[pick_order[r->seat[best].cursor]]);
        text_big(120, 20, t, YELLOW, 2);
        if (me == 0 && r->timer > 180) text(30, 100, "A: Lobby", WHITE);
    }
}
void room_draw(const Room *r, int me) {
    const Match *m = &r->m;
    if (me >= 0 && !r->seat[me].on) me = -1;
    int in = me >= 0 && m->here[me] ? me : -1;
    switch (r->phase) {
    case LOBBY: draw_lobby(r, me); return;
    case HOWTO: draw_howto(r, in); return;
    case TEAMS: draw_teams(r, me); return;
    case RESULT: draw_result(r, me); return;
    case PODIUM: draw_podium(r, me); return;
    }
    games[r->game]->draw(r->state, m, in);
    if (r->phase == COUNT) {
        char t[2] = { '3' - r->timer / 45, 0 };
        text_big(120, 70, t, YELLOW, 4);
    }
    if (r->phase == PLAY && m->tick < 40) text_big(120, 70, "GO!", YELLOW, 3);
    if (r->phase == FINISH) { shade(0, 44, GW, 52, RGB(16, 16, 40), 24); text_big(120, 70, "Finish!", YELLOW, 3); }
    if (in < 0) text(120, 172, "You play in the next game", YELLOW);
}
