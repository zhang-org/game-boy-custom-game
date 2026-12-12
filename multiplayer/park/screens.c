// Pictures of the menus and the room without playing: ./screens.sh, then look at build/screens/sheet.png, or 001.png and so on at full size. Includes core.c, so it can set any screen up.
#include "core.c"
static int count;
static const char *dir = ".";
static void shot(void) {
    char path[300];
    ui_hint_wide = 0;
    draw(); scale();
    snprintf(path, sizeof path, "%s/%03d.ppm", dir, ++count);
    if (ui_hint_wide > 236) printf("screen %03d: the hint is %d pixels wide, more than 236\n", count, ui_hint_wide);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6 %d %d 255\n", SW, SH);
    for (int i = 0; i < SW * SH; i++) { int c = screen[i]; fputc((c >> 11) << 3, f); fputc((c >> 5 & 63) << 2, f); fputc((c & 31) << 3, f); }
    fclose(f);
}

static Room *const r = &net.live;
static int crowd, away, order; // order: for one frame
static void play(int frames, int buttons, int from) { // seats from "from" on press these in the last frame
    for (int f = 0; f < frames; f++) {
        Row row = { .present = (1 << crowd) - 1, .away = away, .order = order };
        order = 0;
        for (int p = 0; p < crowd; p++) row.in[p] = !r->frame ? pick_order[p] : f == frames - 1 && p >= from ? buttons : 0;
        room_step(r, &row);
        if (r->phase == PLAY && r->m.tick > 900) r->m.over = 1;
    }
    while (r->phase == LOBBY && r->starting) { Row row = { .present = (1 << crowd) - 1, .away = away }; room_step(r, &row); } // "starts in 3...": wait the 3 seconds
}
static void cab(void) { for (int f = r->picker == 1 ? 2 : 0; f < 4; f++) { Row row = { .present = (1 << crowd) - 1, .in = { f == 0 ? BTN_UP : f == 2 ? BTN_A : 0 } }; room_step(r, &row); } } // the room starter faces down (0148): Up turns to the game cabinet, A opens it (0145)
static void see(int seat) { net.seat = seat; hosting = net.hosting = !seat; net.status = NET_ON; where = ROOM; shot(); }
static void open_room(int people, int g) { crowd = people; mode = NEAR; room_start(r, 7, g); play(60, 0, 0); cab(); } // everyone in the park, the room starter at the open cabinet
static int find(int people, int kind) { for (int g = 0; g < game_count; g++) if (games[g]->max >= people && (kind == 3 ? games[g]->together : games[g]->teams == kind && !games[g]->together)) return g; return 0; } // kind 3: together
static void ready(void) { while (r->phase == HOWTO) { play(50, BTN_A, 0); play(1, 0, 0); } }

static void to_play(int people, int g, int frames) { away = 0; open_room(people, g); play(1, BTN_A, 0); ready(); play(136 + frames, 0, 0); }
static void menu(int page, int at) { leaving = page; cursor = at; see(net.seat); leaving = 0; }
static int named(const char *t) { int g = 0; while (g < game_count && strcmp(games[g]->name, t)) g++; return g; }
static void wish_for(int c, int from, int to_) { for (int f = 0; f < 2; f++) { Row row = { .present = (1 << crowd) - 1 }; for (int p = from; p < to_ && !f; p++) row.in[p] = WISH(c); room_step(r, &row); } }
static void turn(int k) { r->frame = 1800 * 180 + k * 180 + 20; } // the k-th line in the lobby's box
static void wishes_shots(void) { // decision 0127: wishes, the hold, totals for 10, team tags, CPUs with L and R, the code screen
    int fort = named("Snow Fort"), santa = named("Red Light, Santa"), dodge = named("Snowball Dodge"), stack = named("Present Stack"), defense = named("Snowman Defense"), paint = named("Paint the Snow");
    net.bars = ~0u; scores_load("scores-demo"); away = 0;
    open_room(10, fort); wish_for(PARTY, 1, 3); wish_for(santa, 3, 8); wish_for(dodge | ENDLESS, 8, 10); turn(1); see(0); see(1); turn(0); see(1); // the lobby: the top wish, and the goal
    ui_browse = PARTY; ui_browse_tab = TAB_ALL; see(1); see(5); ui_browse = santa; see(4); ui_browse_tab = TAB_ENDLESS; ui_browse = dodge | ENDLESS; see(9); ui_browse = defense | ENDLESS; see(1); ui_browse = -1;
    r->focus = 1; play(2, BTN_A, 9); { Row row = { .present = 1023, .in = { BTN_A } }; room_step(r, &row); } see(0); r->picking = 0; // the host's list
    wish_for(santa, 1, 10); turn(1); see(0); ui_browse = santa; ui_browse_tab = TAB_ALL; see(9); ui_browse = -1; wish_for(dodge | ENDLESS, 1, 10); turn(1); see(1); ui_browse_tab = TAB_ENDLESS; ui_browse = dodge | ENDLESS; see(2); ui_browse = -1; // 9 faces
    open_room(6, stack | ENDLESS); mode = FAR; wish_for(dodge, 3, 6); wish_for(dodge | ENDLESS, 1, 3); for (int k = 0; k < 3; k++) { turn(k); see(k == 2 ? 1 : 0); } open_room(4, fort); wish_for(defense | ENDLESS, 1, 3); turn(1); see(0); wish_for(defense | ENDLESS, 1, 4); turn(1); see(0); mode = NEAR; // with a score to beat and a code
    open_room(3, fort); play(1, BTN_A, 0); r->seat[0].ready = 1; r->seat[0].page = 1; r->timer = 100; see(0); ui_hold = 55; see(0); r->seat[1].ready = 1; ui_hold = 80; see(0); // the hold
    open_room(10, fort); play(1, BTN_A, 0); r->seat[0].ready = 1; r->seat[0].page = 1; r->timer = 100; ui_hold = 30; see(0);
    for (int n = 6; n < 11; n += 2) { open_room(n, PARTY); play(1, BTN_A, 0); while (r->phase != RESULT) { if (r->phase == HOWTO) ready(); play(1, 0, 0); } for (int p = 0; p < n; p++) r->seat[p].points = 50 - p * 4; play(120, 0, 0); see(n - 1); r->seat[0].ready = 1; ui_hold = 45; see(0); } // Party Mode's totals
    ui_hold = 0;
    for (int n = 6; n < 11; n += 4) { open_room(n, PARTY); play(1, BTN_A, 0); r->game = stack; r->m.stars = 2; r->phase = RESULT; for (int p = 0; p < n; p++) { r->seat[p].gain = 2; r->seat[p].points = 50 - p; } r->timer = 200; see(0); }
    for (int g = 0; g < game_count; g++) if (games[g]->teams) { open_room(games[g]->max, g); r->team_mode = 1; play(1, BTN_A, 0); ready(); play(20, 0, 0); see(0); play(1, 0, 0); int b = 0; while (r->m.team[b] == r->m.team[0]) b++; r->news = 3; r->news_at = r->frame; see(b); r->news = 0; }
    open_room(1, paint); play(1, BTN_UP, 0); see(0); wish_for(0, 0, 0); { Row row = { .present = 1, .in = { BTN_TAB | BTN_RIGHT } }; room_step(r, &row); } r->pick = 0; see(0); while (r->pick < 9 && r->seat[1].cursor != r->pick) r->pick++; see(0); // CPUs with R
    r->pick = 9; see(0); play(2, 0, 0); r->seat[3].on = 0; see(0); r->pick = 0; see(0); r->pick = r->seat[1].cursor; see(0);
    net.status = NET_OFF; go(CODE); strcpy(code, "0000"); shot(); cursor = 3; shot();
}
static void waiting(void) { // decision 0127: pauses, lost connections, the host's choices and the records
    int pong = 0, snow = 0, dodge = 0;
    for (int g = 0; g < game_count; g++) { if (!strcmp(games[g]->name, "Ping Pong")) pong = g; if (!strcmp(games[g]->name, "Snow Fort")) snow = g; if (!strcmp(games[g]->name, "Snowball Dodge")) dodge = g; }
    to_play(2, pong, 120); away = 2; play(60, 0, 0); see(0); menu(1, 1); asked = DO_CPU; asked_who = 1; menu(4, 0); asked = DO_REMOVE; menu(4, 0); see(1);
    away = 0; play(30, 0, 0); see(1); net.lost = 1; see(1); menu(1, 0); asked = DO_LEAVE; menu(4, 0); net.lost = 0;
    play(140, 0, 0); play(1, BTN_PAUSE, 1); see(0); see(1); menu(1, 0); set_at = SET_SOUND_VOLUME; menu(5, 0); set_at = 0; // Settings in a game: who you are only in the lobby, and the cursor skips it net.seat = 0; hosting = 1; menu(1, 0); play(1, BTN_GO, 0); play(140, 0, 0);
    order = ORDER_CPU | 1; play(30, 0, 0); see(0); play(250, 0, 0); see(0); play(1, BTN_LEFT, 1); play(20, 0, 0); see(0);
    to_play(6, snow, 60); away = 2 | 8 | 16; play(30, 0, 0); see(0); order = ORDER_CPU | 1; play(1, 0, 0); order = ORDER_CPU | 3; play(1, 0, 0); order = ORDER_WITHOUT | 4; play(200, 0, 0); see(0); menu(1, 2); menu(2, 1); person = 2; menu(3, 0); away = 0;
    open_room(5, snow); away = 4; play(90, 0, 0); see(0); see(1); away = 0; // lobby, how-to, results
    open_room(5, snow); play(1, BTN_A, 0); away = 4; for (int i = 0; i < 3; i++) play(30, BTN_A, 0); play(1, BTN_A, 0); r->phase = HOWTO; r->seat[0].ready = r->seat[4].ready = 1; r->seat[0].page = r->seat[4].page = 1; play(1, 0, 0); see(0); menu(1, 1); see(4); away = 0;
    to_play(3, snow, 10); while (r->phase != RESULT) play(1, 0, 0); play(120, 0, 0); see(1); play(1, BTN_A, 1); see(1); r->seat[0].ready = 1; r->seat[1].ready = 0; see(0);
    to_play(3, dodge | ENDLESS, 60); crowd = 2; play(20, 0, 0); see(0); play(1, BTN_PAUSE, 0); play(2, 0, 0); menu(1, 1); // someone left; High scores in the menu
    FILE *f = fopen("scores-demo", "w");
    fprintf(f, "2 37 7 0 1 Present Stack\n1 52 3 0 0 Present Stack\n1 31 3 0 1 Present Stack\n4 412 1023 0 1 Present Stack\n8 12 1023 992 1 Snowball Dodge\n0 9 2 0 1 Jump Rope\n" /* a game that is gone (0130): kept, never shown */ "win 0 7 Ping Pong\nwin 1 5 Ping Pong\nwin 1 12 Snow Fort\nwin 4 3 Snow Fort\nwin 5 2 Snow Fort\n");
    for (int c = 0; c < 10; c++) fprintf(f, "win %d %d Stop the Clock\n", c, 3 + c * 7 % 13);
    fclose(f);
    scores_load("scores-demo"); net.status = NET_OFF; me_chr = 1; go(SCORES); wins = 0; shot(); show_top(record_game(0, 0), -1); shot(); look_list = 8; look = dodge | ENDLESS; shot(); look = -1; wins = 1; shot(); cursor = record_count(1) - 1; shot();
    open_room(2, record_game(0, 1)); see(0); see(1); r->focus = 1; play(2, BTN_A, 0); r->tab = TAB_ENDLESS; r->pick = record_game(0, 0); r->frame = 200; see(0);
}

static void add_cpus(int from, int to) { for (int p = from; p < to; p++) r->seat[p] = (Seat){ .on = 1, .locked = 1, .ready = 1, .cpu = 1, .cursor = p, .side = p & 1 }; }
static void to_result(void) { if (r->phase != HOWTO) { printf("to_result: not on the how-to\n"); exit(1); } ready(); while (r->phase != RESULT) play(1, 0, 0); }
static void team_shots(void) { // decision 0132: CPUs on the teams screen, uneven teams, and the team results with everyone's own number
    int hockey = named("Ice Hockey"), tug = named("Tug of War");
    open_room(2, hockey); add_cpus(2, 5); r->team_mode = 2; r->focus = 0; play(1, BTN_A, 0); // 1 against 4, the host's cursor on a CPU
    for (int p = 0; p < 5; p++) r->seat[p].side = p > 0;
    r->pick = 3; see(0); see(1);
    play(30, 0, 0); play(1, BTN_A, 0); play(5, 0, 0); to_result(); // and its results
    for (int p = 0; p < 5; p++) r->m.own[p] = p == 0 ? 2 : p % 3;
    play(120, 0, 0); see(0); see(1);
    open_room(3, tug); add_cpus(3, 10); r->team_mode = 2; r->focus = 0; play(1, BTN_A, 0); // 10: 9 against 1
    for (int p = 0; p < 10; p++) r->seat[p].side = p != 1;
    r->pick = 6; r->seat[2].ready = 1; see(0); see(2);
    for (int p = 0; p < 10; p++) r->seat[p].side = 1; see(1); // an empty team
    open_room(10, hockey); play(1, BTN_A, 0); to_result(); // 5 against 5
    for (int p = 0; p < 10; p++) r->m.own[p] = (p * 7) % 5;
    play(120, 0, 0); see(0); see(7); r->party_at = 1; r->party = 1; for (int p = 0; p < 10; p++) r->seat[p].gain = 5; see(0); r->party_at = -1; // in Party Mode
    open_room(3, tug); add_cpus(3, 10); r->team_mode = 2; r->focus = 0; play(1, BTN_A, 0); // 9 against 1, to the results
    for (int p = 0; p < 10; p++) r->seat[p].side = p != 1;
    play(30, 0, 0); play(1, BTN_A, 0); play(5, 0, 0); to_result(); play(120, 0, 0); see(1); see(0);
    int fort = named("Snow Fort"), relay = named("Reindeer Relay"), defense = named("Snowman Defense"); // integration, 0132: Snow Fort chosen teams with exactly 3, Relay's "-", Defense's hits
    open_room(3, fort); r->team_mode = 2; r->focus = 0; play(1, BTN_A, 0); see(0); // Snow Fort, Choose teams, 3 people
    play(30, 0, 0); play(1, BTN_A, 0); play(5, 0, 0); to_result(); play(120, 0, 0); see(0);
    open_room(4, relay); play(1, BTN_A, 0); to_result();
    r->m.own[3] = OWN_NONE; play(120, 0, 0); see(0);
    open_room(4, defense); add_cpus(4, 8); play(1, BTN_A, 0); to_result();
    for (int p = 0; p < 8; p++) r->m.own[p] = (p * 5) % 13; play(120, 0, 0); see(0);
}

static void one(int p, int buttons) { Row row = { .present = (1 << crowd) - 1, .order = order }; order = 0; row.in[p] = buttons; room_step(r, &row); Row up = { .present = (1 << crowd) - 1 }; room_step(r, &up); while (r->phase == LOBBY && r->starting) room_step(r, &up); } // only seat p presses. A start waits the 3 seconds
static void walk_(int p, int b, int frames) { for (int f = 0; f < frames; f++) { Row row = { .present = (1 << crowd) - 1 }; row.in[p] = b; room_step(r, &row); } }
static void park_shots(void) { // 0145: the park map is the lobby
    printf("park: from screen %d\n", count + 1);
    int pong = named("Ping Pong");
    crowd = 4; mode = NEAR; room_start(r, 7, pong); play(60, 0, 0); see(0); see(2); // everyone next to the tree, nobody at the cabinet
    walk_(1, BTN_DOWN | BTN_B, 40); walk_(2, BTN_LEFT, 30); walk_(3, BTN_RIGHT, 50); walk_(3, 0, 20); see(1); see(3); // walking and running, the camera follows each one
    cab(); see(0); see(1); // the room starter opens it: "Ella is picking", for the others
    ui_browse = 0; ui_browse_tab = TAB_ALL; net.seat = 1; see(1); ui_browse = -1; // watching the picker's cursor
    one(0, BTN_A); see(0); see(2); // the game list: games for 2 are gray for 4 people
    r->pick = pong; one(0, BTN_A); see(0); one(0, BTN_B); one(0, BTN_B); see(0); // a gray one can't be picked; closed
    r->game = named("Snow Fort"); cab(); cab(); { Row row = { .present = 15 }; for (int f = 0; f < 60; f++) room_step(r, &row); } see(0); see(1); // "starts in 3..."
    play(1, 0, 0); ready(); play(100, 0, 0);
    crowd = 5; { Row row = { .present = 31 }; row.in[4] = 9; room_step(r, &row); } see(4); play(1, 0, 0); r->seat[4].locked = 1; play(40, 0, 0); see(4); see(0); // someone joins while the game is on: the map, alone, "NAME joined!" for the others
    net.seat = 4; menu(1, 0); // the START menu on the map
    crowd = 2; room_start(r, 7, 0); add_cpus(2, 5); play(200, 0, 0); see(0); // CPUs walk round on their own
}
static void extras_shots(void) { // 0145: the full tree, the cabinet, a snowball, a bench, the reindeer, the puff someone leaves in
    printf("extras: from screen %d\n", count + 1);
    crowd = 5; mode = NEAR; room_start(r, 7, named("Snow Fort")); play(60, 0, 0);
    r->walk[0] = (Walker){ .cx = 12, .cy = 13, .face = FACE_RIGHT }; r->walk[1] = (Walker){ .cx = 15, .cy = 11, .face = FACE_DOWN }; see(0); // the tree, someone behind it
    r->walk[0] = (Walker){ .cx = 15, .cy = 21, .face = FACE_UP }; r->walk[1] = (Walker){ .cx = 15, .cy = 24, .face = FACE_UP }; walk_(0, 0, 2);
    one(1, BTN_A); walk_(0, 0, 7); see(0); walk_(0, 0, 20); see(0); see(1); // a snowball in the air, then a splat
    r->walk[0].cx = 14; one(0, BTN_A); walk_(0, 0, 30); see(0); // on the snow
    r->walk[2] = (Walker){ .cx = 8, .cy = 7, .face = FACE_UP }; one(2, BTN_A); walk_(0, 0, 10); see(2); // a bench
    r->walk[3] = (Walker){ .cx = 5, .cy = 6, .face = FACE_UP }; see(3); one(3, BTN_A); walk_(0, 0, 8); see(3); walk_(0, 0, 40); see(3); // the reindeer: A: Pet, a hop, a heart
    crowd = 4; walk_(0, 0, 10); see(0); // Alyssa left: a puff of snow
    walk_(0, 0, 60); crowd = 5; cab(); r->picker = 1; r->walk[2] = (Walker){ .cx = 15, .cy = 19, .face = FACE_UP }; net.seat = 2; ui_browse = -1; see(2); // the picker's face on the cabinet
}
static void again_shots(void) { // 0134: "Play again" on a single game's results, and the host's skip without "are you sure"
    printf("again: from screen %d\n", count + 1);
    int hockey = named("Ice Hockey"), team[MAXP];
    open_room(4, hockey); add_cpus(4, 6); play(1, BTN_A, 0); to_result(); play(120, 0, 0);
    for (int p = 0; p < MAXP; p++) team[p] = r->seat[p].on ? r->seat[p].side : -1;
    int cpus = r->bots, extra = 0; for (int p = 0; p < MAXP; p++) extra += r->seat[p].extra;
    see(0); see(1); // the boss chooses (Play again first, 0145), a guest sees it
    one(0, BTN_RIGHT); see(0); see(1); // Back to the park
    one(0, BTN_LEFT); one(0, BTN_A); see(0); if (!r->sure) printf("again: A didn't ask a second time\n"); // "This is for everyone. Play again?"
    one(0, BTN_B); if (r->sure || r->seat[0].ready) printf("again: B didn't take the boss's choice back\n");
    one(1, BTN_A); if (r->sure || r->seat[1].ready) printf("again: a guest chose\n");
    one(0, BTN_A); one(0, BTN_A); // A, A: Play again for everyone
    if (r->phase != HOWTO || r->game != hockey || !r->m.teams) printf("again: not the same game again (phase %d)\n", r->phase);
    for (int p = 0; p < MAXP; p++) if (team[p] != (r->seat[p].on ? r->seat[p].side : -1)) printf("again: seat %d changed team\n", p);
    for (int p = 0; p < MAXP; p++) extra -= r->seat[p].extra;
    if (extra) printf("again: the CPUs that evened the teams changed\n");
    see(0); to_result(); play(120, 0, 0); if (r->bots != cpus) printf("again: other CPUs\n");
    see(0); // Play again first again
    one(0, BTN_RIGHT); one(0, BTN_A); see(0); one(0, BTN_A); if (r->phase != LOBBY) printf("again: Back to the park didn't go to the park\n");
    see(0); see(1); // everyone round the cabinet, nobody at it
    open_room(3, named("Present Stack") | ENDLESS); play(1, BTN_A, 0); to_result(); play(200, 0, 0); see(0); see(2); // an endless run
    one(0, BTN_A); one(0, BTN_A); if (r->phase != HOWTO || !r->m.endless) printf("again: the endless run didn't start again\n");
}
// Decision 0140: bests, win counts, Party wins, "Your best" on endless pages and fun lines. The games don't have the new fields yet: copies of them with the fields get swapped in
static GameDef dressed[8];
static int dressed_n;
static void dress(int g, int best, int low, const char *unit, int (*fun)(const void *, const Match *, char *, int)) {
    GameDef *d = &dressed[dressed_n++ % 8];
    *d = *games[g]; d->best = best; d->best_low = low; d->best_unit = unit; d->fun = fun; games[g] = d;
}
static int fun_rally(const void *s, const Match *m, char *t, int size) { (void)s; (void)m; snprintf(t, size, "Longest rally: 14"); return 1; }
static int fun_hat(const void *s, const Match *m, char *t, int size) { (void)s; snprintf(t, size, "Hat trick: %s!", names[m->who[2]]); return 1; }
static int fun_stack(const void *s, const Match *m, char *t, int size) { (void)s; (void)m; snprintf(t, size, "Most rows at once: 3"); return 1; }
static int fun_long(const void *s, const Match *m, char *t, int size) { (void)s; (void)m; snprintf(t, size, "A line much too long for the page, that the room cuts off"); return 1; } // cut at 200 px
static void finished(int seats, int winner) { // the results of the game in the room, with winner first and the others by seat
    for (int p = 0; p < seats; p++) { r->seat[p].place = p == winner ? 0 : 1 + p; r->m.score[p] = 10 - r->seat[p].place; r->m.shown[p] = 10 - r->seat[p].place; }
}
static int add(Room *room, int seat) { static int k; room->run += 7919 * ++k; return scores_add(room, seat); } // each its own run: the rooms here all start the same
static void records_shots(void) {
    int pong = named("Ping Pong"), hockey = named("Ice Hockey"), sled = named("Sled Race"), elf = named("Find the Elf"), stack = named("Present Stack"), defense = named("Snowman Defense"), tug = named("Tug of War"), clock_ = named("Stop the Clock");
    remove("scores-0140"); scores_load("scores-0140");
    dress(pong, BEST_SCORE, 0, "points", fun_rally); dress(hockey, BEST_OWN, 0, NULL, fun_hat); dress(sled, BEST_SHOWN, 0, NULL, NULL); dress(elf, BEST_SHOWN, 1, "clicks", NULL);
    dress(stack, 0, 0, NULL, fun_stack); dress(defense, 0, 0, NULL, fun_long); dress(tug, BEST_OWN, 0, NULL, fun_long); dress(clock_, 0, 0, NULL, fun_rally);
    FILE *f = fopen("scores-0140", "w");
    fprintf(f, "best 1 2470 3 0 1 Sled Race\nbest 1 2611 3 0 0 Sled Race\nbest 3 2390 15 0 1 Sled Race\nbest 0 7 1 0 1 Find the Elf\nbest 1 4 3 0 1 Find the Elf\nbest 1 9 3 0 0 Find the Elf\nbest 9 3 1 0 1 Ice Hockey\n" // 9: a list that doesn't exist, skipped
               "best 7 4 1023 960 4 Ice Hockey\nparty 1 2\nparty 0 1\nmine 2 1 140 Present Stack\n");
    fclose(f);
    scores_load("scores-0140"); net.status = NET_OFF; me_chr = 1;
    go(SCORES); wins = REC_BESTS; cursor = 0; shot(); show_top(sled | BESTS, -1); shot(); look = elf | BESTS; look_list = 1; shot(); look = -1; // the Bests tab, a top 5 of times and the fewest clicks
    wins = REC_WINS; cursor = 0; shot(); // Party Mode's row
    // Ping Pong, 2 people: Adam's 1st win, a new best with its tag, and the fun line
    to_play(2, pong, 30); while (r->phase != RESULT) play(1, 0, 0); finished(2, 1); r->m.score[1] = 5; r->m.score[0] = 3; add(r, 1); r->timer = 120; see(1); see(0);
    add(r, 1); r->timer = 120; see(1); // the 2nd win, no new best (the same score)
    // Stop the Clock with 5 and 10: only the fun line, one row and two columns
    to_play(5, clock_, 30); while (r->phase != RESULT) play(1, 0, 0); finished(5, 0); add(r, 0); r->timer = 120; see(0);
    to_play(10, clock_, 30); while (r->phase != RESULT) play(1, 0, 0); finished(10, 0); add(r, 0); r->timer = 120; see(0); r->timer = 200; see(0);
    // Ice Hockey 5 against 5: a new best in goals (tag in the column), the win line and the fun line in shorter columns
    open_room(10, hockey); play(1, BTN_A, 0); to_result();
    for (int p = 0; p < 10; p++) { r->m.own[p] = (p * 7) % 5; r->seat[p].place = r->m.team[p] != r->m.team[0]; } r->m.own[0] = 6;
    add(r, 0); r->timer = 120; see(0); r->timer = 300; see(0); r->party_at = 1; r->party = 1; for (int p = 0; p < 10; p++) r->seat[p].gain = 5; r->timer = 120; see(0); r->party_at = -1;
    // Tug of War 9 against 1: no room under the columns, so the lines take turns with the title
    open_room(3, tug); add_cpus(3, 10); r->team_mode = 2; r->focus = 0; play(1, BTN_A, 0);
    for (int p = 0; p < 10; p++) r->seat[p].side = p != 1;
    play(30, 0, 0); play(1, BTN_A, 0); play(5, 0, 0); to_result(); for (int p = 0; p < 10; p++) r->seat[p].place = r->m.team[p] != r->m.team[1]; r->m.own[1] = 40;
    add(r, 1); r->timer = 100; see(1); r->timer = 200; see(1); r->timer = 380; see(1); r->timer = 560; see(1);
    // Snowman Defense (together) with everyone's hits: 4 people (the line under them) and 10 (in turns with "Great teamwork!")
    open_room(4, defense); play(1, BTN_A, 0); to_result(); for (int p = 0; p < 4; p++) r->m.own[p] = (p * 5) % 13; r->m.stars = 2; add(r, 0); r->timer = 120; see(0);
    open_room(4, defense); add_cpus(4, 10); play(1, BTN_A, 0); to_result(); for (int p = 0; p < 10; p++) r->m.own[p] = (p * 5) % 13; r->m.stars = 3; add(r, 0); r->timer = 120; see(0); r->timer = 200; see(0);
    // Present Stack endless: a run that missed the top 5, with this person's best; and in turns the fun line
    open_room(3, stack | ENDLESS); play(1, BTN_A, 0); ready(); while (r->phase != RESULT) play(1, 0, 0);
    for (int k = 0; k < 5; k++) { r->m.points = 150 + k * 10; add(r, 2); }
    r->m.points = 30; add(r, 0); r->timer = 120; see(0); r->timer = 200; see(0); // Charly: his best is 140 (a "mine" line in the file)
    r->m.points = 20; add(r, 1); r->timer = 120; see(1); // Adam's first run here: his best yet
    // Party Mode's podium: the winner's Party wins
    open_room(4, PARTY); play(1, BTN_A, 0);
    while (r->phase != PODIUM) { if (r->phase == HOWTO) ready(); play(1, r->phase == RESULT && r->timer > 100 && r->timer % 2 ? BTN_A : 0, 0); }
    for (int p = 0; p < 4; p++) r->seat[p].points = 20 - p * 3; r->seat[1].points = 25; // Adam wins: his 3rd
    scores_party(r, 0); play(240, 0, 0); see(0); r->timer = 480; see(0);
    open_room(10, PARTY); play(1, BTN_A, 0);
    while (r->phase != RESULT) { if (r->phase == HOWTO) ready(); play(1, 0, 0); }
    for (int p = 0; p < 10; p++) r->seat[p].points = 3 + (p * 7) % 11;
    r->phase = PODIUM; r->timer = 0; scores_party(r, 8); r->timer = 400; see(8); r->timer = 600; see(8);
    // Sled Race with 10 (a time: the tag under the row, left of the number) and in Party Mode; Find the Elf with 5 (the fewest clicks)
    to_play(10, sled, 30); while (r->phase != RESULT) play(1, 0, 0); for (int p = 0; p < 10; p++) { r->seat[p].place = p; r->m.shown[p] = 2400 + p * 30; }
    add(r, 1); r->timer = 120; see(1); // Adam, 2nd, first in this list: his best is his own time, not the "+0.50 s" gap his row shows, so a line, not a tag
    add(r, 0); r->timer = 120; see(0); r->party_at = 1; r->party = 1; for (int p = 0; p < 10; p++) { r->seat[p].gain = 5 - p / 2; r->seat[p].points = 20 - p; } see(0); r->party_at = -1;
    to_play(5, elf, 30); while (r->phase != RESULT) play(1, 0, 0); finished(5, 2); r->m.shown[2] = 3; add(r, 2); r->timer = 120; see(2);
    go(SCORES); wins = REC_BESTS; cursor = 0; shot(); show_top(sled | BESTS, -1); shot(); show_top(hockey | BESTS, -1); shot(); look = -1; wins = REC_WINS; shot(); // the records afterwards
    f = fopen("scores-0140", "r"); char all[2000] = ""; all[fread(all, 1, sizeof all - 1, f)] = 0; fclose(f); printf("%s", all);
}
// Decision 0142: Team Party. The settings box in the lobby, the party's teams screen, results with the team tally, the Decider, the podium; and a team game that adds up
static void party_to(int phase_, int win) { // plays the room on until phase_; a game that ends is won by team win (-1: as it was)
    for (int f = 0; r->phase != phase_; f++) {
        if (f > 60 * 60 * 5) { printf("team party: stuck in phase %d\n", r->phase); exit(1); }
        if (r->phase == HOWTO) ready();
        if (r->phase == FINISH && win >= 0) for (int p = 0; p < MAXP; p++) r->m.score[p] = r->m.team[p] == win;
        play(1, r->phase == RESULT && r->timer > 200 && r->timer % 2 ? BTN_A : 0, 0);
    }
}
// Ping Pong in teams (0146): the pick screen when a pick lost the race, and the results for 10 with every long name ("won 5-3", names cut instead)
static void step_rows(int frames, const uint16_t *in) { for (int f = 0; f < frames; f++) { Row row = { .present = (1 << crowd) - 1 }; for (int p = 0; p < crowd; p++) row.in[p] = f == frames - 1 ? in[p] : 0; room_step(r, &row); } }
static void pingpong_shots(void) {
    int pong = named("Ping Pong");
    uint16_t in[MAXP] = { 0 };
    to_play(6, pong, 30); // 3 against 3 on the pick screen: every red presses A on the same frame, so two reds that point at the same blue: one gets them, one misses
    for (int p = 0; p < MAXP; p++) in[p] = p < crowd && !r->m.team[p] ? BTN_A : 0;
    step_rows(2, in); play(10, 0, 0);
    for (int p = 0; p < crowd; p++) see(p);
    open_room(1, pong); add_cpus(1, 10); play(1, BTN_A, 0); ready(); // 5 against 5 with every name, to the results: the host picks, serves now and then
    for (int f = 0; f < 60 * 60 * 20 && r->phase != RESULT; f++) { Row row = { .present = 1 }; row.in[0] = f % 40 < 20 && f % 400 < 300 ? BTN_A : 0; room_step(r, &row); }
    play(150, 0, 0); see(0);
}
static void team_party_shots(void) {
    int penguin = named("Penguin Slide");
    open_room(4, PARTY); r->focus = 3; one(0, BTN_A); see(0); // the settings box: Games
    one(0, BTN_DOWN); one(0, BTN_RIGHT); see(0); one(0, BTN_RIGHT); see(0); // Teams: Random, then Choose
    one(0, BTN_LEFT); one(0, BTN_A); see(0); see(1); // the lobby: "5 in teams", and a guest's goal line
    open_room(5, PARTY); r->party_teams = 2; r->focus = 0; one(0, BTN_A); r->seat[0].side = 0; r->seat[1].side = 0; r->seat[2].side = 1; r->seat[3].side = 1; r->seat[4].side = 0; see(0); see(3); // 5 people: the party's teams
    play(30, 0, 0); for (int k = 0; k < 3; k++) play(2, BTN_A, 0);
    play(30, 0, 0); if (r->phase != HOWTO) { printf("team party: not on the how-to\n"); exit(1); } see(0); // the first game's how-to: a CPU evened out the teams (3 v 3)
    party_to(RESULT, 0); play(1, 0, 0); r->party_at = 1; r->tally[0] = 2; r->tally[1] = 1; r->timer = 120; see(0); see(3); // game 2 of 5: red won, Red 2 - 1 Blue
    r->timer = 300; see(0);
    r->party_at = 4; r->tally[0] = r->tally[1] = 3; for (int p = 0; p < MAXP; p++) r->seat[p].gain = 1; r->timer = 200; see(0); r->timer = 380; see(0); // the last game was a tie: 3 - 3, the Decider comes
    for (int f = 0; r->phase == RESULT && f < 2000; f++) play(1, r->timer % 2 ? BTN_A : 0, 0);
    play(30, 0, 0); see(0); see(2); r->tally[0] = r->tally[1] = 13; see(0); r->tally[0] = r->tally[1] = 3; play(150, 0, 0); see(0); // the Decider's how-to; its ribbon's longest line (13 - 13)
    party_to(RESULT, 1); r->timer = 200; see(0); // the Decider's results
    party_to(PODIUM, 1); scores_party(r, 0); r->timer = 400; see(0); see(2); r->timer = 600; see(2); // the podium: blue won 4 - 3, 3 people
    open_room(4, PARTY); r->party_teams = 1; one(0, BTN_A); r->phase = PODIUM; r->timer = 0; r->tally[0] = 3; r->tally[1] = 2; r->run += 99; scores_party(r, 0); r->timer = 400; see(0); r->timer = 600; see(0); // 2 v 2
    open_room(10, PARTY); r->party_teams = 1; one(0, BTN_A); r->phase = PODIUM; r->timer = 0; r->tally[0] = 4; r->tally[1] = 6; r->run += 199; scores_party(r, 5); r->timer = 400; for (int p = 0; p < 10; p++) if (r->seat[p].side) { see(p); break; } // 5 v 5
    for (int p = 0; p < 10; p++) if (!r->seat[p].side) { r->timer = 600; see(p); break; }
    r->tally[0] = r->tally[1] = 5; r->timer = 400; see(0); // still a tie after the Deciders
    open_room(10, PARTY); r->party_teams = 1; one(0, BTN_A); party_to(RESULT, 0); r->timer = 120; see(0); // 10 people in a Team Party's results
    // a team game that adds up (Penguin Slide with .add_up, before its builder adds it): the team's total and everyone's own points
    dress(penguin, BEST_SCORE, 0, NULL, NULL); ((GameDef *)games[penguin])->teams = TEAMS_CAN; ((GameDef *)games[penguin])->add_up = 1; ((GameDef *)games[penguin])->own = "points";
    open_room(5, penguin); r->team_mode = 2; r->focus = 0; one(0, BTN_A); for (int p = 0; p < 5; p++) r->seat[p].side = p == 1; play(30, 0, 0); for (int k = 0; k < 3; k++) play(2, BTN_A, 0); play(30, 0, 0); see(0); // 4 against 1 by hand: 3 CPUs join
    to_result(); for (int p = 0; p < MAXP; p++) r->m.own[p] = r->m.here[p] ? (p * 3) % 7 : 0; team_sum(&r->m);
    for (int p = 0; p < MAXP; p++) { r->seat[p].place = 0; for (int q = 0; q < MAXP; q++) r->seat[p].place += r->m.here[q] && r->m.score[q] > r->m.score[p]; }
    r->timer = 120; see(0);
    open_room(9, PARTY); r->party_teams = 2; r->focus = 0; one(0, BTN_A); for (int p = 0; p < 9; p++) r->seat[p].side = p == 1; see(0); // chosen 1 v 8: at most 5 on a team
    play(30, 0, 0); one(0, BTN_A); if (r->phase != TEAMS || r->seat[0].ready) printf("team party: started with 8 on a team\n"); see(0); see(4); // 0143: the host presses A, everyone sees why it won't start
    order = ORDER_GO; play(1, 0, 0); if (r->phase != TEAMS) printf("team party: the hold-to-go started with 8 on a team\n");
}
static int has_item(int act) { leaving = 1; build_menu(); leaving = 0; for (int i = 0; i < items; i++) if (item[i].act == act) return 1; return 0; }
static void review_shots(void) { // Adam's answers to the review of 0145 (2026-12-12)
    printf("review: from screen %d\n", count + 1);
    int fort = named("Snow Fort");
    open_room(4, fort); crowd = 5; { Row row = { .present = 31 }; row.in[4] = ALYSSA; room_step(r, &row); } play(40, 0, 0); see(0); // the picker's cabinet menu: "NAME joined!" under its top box
    r->picking = 3; r->game = PARTY; see(0); r->picking = 0; r->game = fort; // Party Mode's settings box too
    ui_browse = fort; ui_browse_tab = TAB_ALL; net.seat = 1; see(1); ui_browse = -1; // someone watching
    crowd = 2; mode = NEAR; room_start(r, 7, 0); play(60, 0, 0); add_cpus(2, 8); play(2, 0, 0); // CPUs close together near the cabinet: close ones share a tag, "CPU x2"
    r->walk[0] = (Walker){ .cx = 15, .cy = 19, .face = FACE_UP }; r->walk[2] = (Walker){ .cx = 14, .cy = 18, .face = FACE_RIGHT }; r->walk[3] = (Walker){ .cx = 15, .cy = 18, .face = FACE_RIGHT, .left = 90 };
    r->walk[4] = (Walker){ .cx = 16, .cy = 18, .face = FACE_LEFT, .left = 60 }; r->walk[5] = (Walker){ .cx = 16, .cy = 19, .face = FACE_UP, .left = 120 }; r->walk[6] = (Walker){ .cx = 13, .cy = 18, .face = FACE_DOWN };
    r->walk[7] = (Walker){ .cx = 14, .cy = 19, .face = FACE_UP, .left = 140 }; see(0);
    open_room(3, fort); { Row row = { .present = 7, .in = { BTN_A } }; room_step(r, &row); row.in[0] = 0; for (int f = 0; f < 60; f++) room_step(r, &row); } // "starts in 3...", and someone joins: they play the next game
    crowd = 4; { Row row = { .present = 15 }; row.in[3] = ALYSSA; room_step(r, &row); row.in[3] = 0; room_step(r, &row); room_step(r, &row); } see(3); see(0);
    if (!r->seat[3].late || !r->starting) printf("review: a late joiner called off the start\n");
    play(200, 0, 0); if (r->phase != HOWTO || r->m.here[3]) printf("review: the game didn't start without the late joiner\n");
    // the cabinet's CPUs with a person who takes a CPU's seat: a puff where the CPU stood
    crowd = 2; room_start(r, 7, 0); play(60, 0, 0); add_cpus(2, 10); play(2, 0, 0); r->walk[0] = (Walker){ .cx = 15, .cy = 19, .face = FACE_UP }; r->walk[4] = (Walker){ .cx = 14, .cy = 19, .face = FACE_DOWN };
    { Row row = { .present = 1 | 2 | 16 }; row.in[4] = pick_order[4]; room_step(r, &row); row.in[4] = 0; for (int f = 0; f < 8; f++) room_step(r, &row); } see(0);
    // "Someone can't play?": never on the park map, only from the 3-2-1 to the podium
    open_room(3, fort); one(0, BTN_B); net.seat = 0; hosting = 1; if (has_item(PEOPLE)) printf("review: \"Someone can't play?\" on the park map\n");
    to_play(3, fort, 60); net.seat = 0; if (!has_item(PEOPLE)) printf("review: no \"Someone can't play?\" in a game\n");
    while (r->phase != RESULT) play(1, 0, 0); play(100, 0, 0); if (!has_item(PEOPLE)) printf("review: no \"Someone can't play?\" on the results\n");
    // the connection screens' new words
    net.status = NET_OFF; go(MENU); shot(); join_tab = NEAR; room_count = 0; go(ROOMS); shot(); join_tab = FAR; go(CODE); strcpy(code, "4700"); shot();
    say("No room has that code.\nAsk for the code again.", CODE); shot(); say("You were taken\nout of the room.", MENU); shot();
    to_play(2, fort, 30); net.lost = 1; see(1); net.lost = 0;
}
static void idle(int frames) { for (int f = 0; f < frames; f++) { Row row = { .present = (1 << crowd) - 1, .away = away }; room_step(r, &row); } } // nobody presses anything
static void away_shots(void) { // 0148: breaks, going on for someone who walked off, joining after a game
    printf("away: from screen %d\n", count + 1);
    int fort = named("Snow Fort"), dodge = named("Snowball Dodge");
    away = 0; crowd = 5; mode = NEAR; room_start(r, 7, fort); play(60, 0, 0); see(0); // the room opener faces down like everyone else
    net.seat = 2; hosting = 0; menu(1, 0); // a guest's START menu on the map: "Take a break"
    one(2, CMD_BREAK); play(40, 0, 0); see(0); see(2); // a bench and a Break tag; the one on the break: "A: I'm back!"
    one(3, CMD_BREAK); one(4, CMD_BREAK); one(1, CMD_BREAK); play(40, 0, 0); see(1); see(0); // every bench taken: on the snow, with a Break tag for the others
    Walker keep = r->walk[0]; r->walk[0] = (Walker){ .cx = 9, .cy = 8, .face = FACE_LEFT }; see(0); r->walk[0] = keep; // a bench
    if (!r->seat[2].stand || r->walk[2].sit < 1 || r->walk[2].sit > 3) printf("away: no bench for a break\n");
    one(1, BTN_A); one(3, BTN_A); one(4, BTN_A); play(40, 0, 0); see(1); // back: "NAME is back!"
    cab(); net.seat = 0; hosting = 1; menu(1, 0); menu(2, 0); person = 1; menu(3, 0); asked = DO_CPU; asked_who = 1; menu(4, 0); // the picker: put someone on a break
    leaving = 1; cursor = 0; build_menu(); for (int i = 0; i < items; i++) if (item[i].act == DO_LEAVE) choose_item(DO_LEAVE, 0);
    if (leaving != 4 || cursor != 0) printf("away: Close the room didn't ask first, on No\n");
    see(0); leaving = 0; // "This ends the room for everyone."
    // The cabinet: the picker pressed nothing for a minute; someone at it may go on for them
    r->walk[1] = (Walker){ .cx = 14, .cy = 17, .face = FACE_RIGHT }; idle(IDLE_CABINET + 10);
    if (!can_take(r, 1)) printf("away: nobody can go on for the picker after a minute\n");
    see(1); ui_hold = 50; see(1); ui_browse = 0; ui_browse_tab = TAB_ALL; see(1); ui_browse = -1; ui_hold = 0; // on the map, then watching
    one(1, CMD_TAKE); play(10, 0, 0); see(0); see(1); // "Charly goes on for Ella"
    // The how-to: who can go on, and after 30 seconds "Hold A to go on"
    open_room(4, fort); play(1, BTN_A, 0); play(30, 0, 0); r->seat[1].ready = r->seat[2].ready = r->seat[1].page = r->seat[2].page = 1; see(1); // "Charly can go on"
    r->seat[0].ready = r->seat[0].page = 1; see(0); see(2); // the boss: "Hold A: a CPU plays for Billy"; the others: "Charly can go on"
    r->seat[0].ready = 0; idle(IDLE_BOSS); see(1); ui_hold = 60; see(2); ui_hold = 0; if (r->phase != HOWTO) printf("away: the how-to went on by itself\n");
    // A pause: "Charly can go on", after 30 seconds "Hold A to go on"
    to_play(4, fort, 60); away = 8; play(20, 0, 0); see(1); idle(IDLE_BOSS); see(1); ui_hold = 30; see(2); ui_hold = 0; away = 0; play(30, 0, 0);
    one(1, CMD_TAKE); play(200, 0, 0); play(1, BTN_PAUSE, 2); play(2, 0, 0); see(3); // a START pause: "Bo or Charly can go on"
    play(1, BTN_GO, 2); play(150, 0, 0); one(3, CMD_BREAK); play(30, 0, 0); see(3); // in a game, on a break: "A CPU plays for you"
    // The results and Party Mode's pages
    while (r->phase != RESULT) play(1, 0, 0); play(100, 0, 0); idle(IDLE_BOSS); see(2); ui_hold = 70; see(2); ui_hold = 0;
    open_room(3, PARTY); r->party = 0; play(1, BTN_A, 0); ready(); while (r->phase != RESULT) play(1, 0, 0); play(120, 0, 0); see(1); idle(IDLE_BOSS); see(1);
    // Joining a full room during a game: "Joining after this game..."
    net.status = NET_JOINING; net.later = 1; where = ROOM; hosting = 0; to.chr = CHARLY; shot(); net.later = 0;
    to_play(3, dodge, 60);
}
// 0148's games and looks: Ping Pong's watching and "CPUs finish", its pick screen's 3-2-1, Curling's order, the news in Volleyball and over the game menu, Brawl's how-to
typedef struct { int32_t stage, timer, tables, hold, holder, finish; int8_t table[MAXP], cur[MAXP], watch[MAXP]; } PongHead; // the start of games/pingpong.c's Pong
typedef struct { int32_t phase, t, end, turn, turns, lead, thrower; } CurlHead;                                                 // ... and curling.c's Curl
static void row_in(int frames, int p, int b) { for (int f = 0; f < frames; f++) { Row row = { .present = (1 << crowd) - 1 }; row.in[p] = b; room_step(r, &row); } }
static void looks_shots(void) {
    printf("looks: from screen %d\n", count + 1);
    int pong = named("Ping Pong"), curl = named("Curling"), volley = named("Snow Volleyball"), brawl = named("Snow Brawl"), fort = named("Snow Fort");
    const PongHead *P = (const PongHead *)r->state;
    const CurlHead *C = (const CurlHead *)r->state;
    away = 0;
    open_room(6, pong); play(1, BTN_A, 0); ready(); play(20, 0, 0); if (r->phase != COUNT) printf("looks: not in 3-2-1\n"); see(0); play(50, 0, 0); see(3); // the pick screen's 3, 2, 1
    open_room(1, pong); add_cpus(1, 6); play(1, BTN_A, 0); ready(); // 3 v 3, a CPU plays for the boss until their match is over
    row_in(1, 0, CMD_BREAK); row_in(2, 0, 0);
    for (int f = 0; f < 60 * 60 * 20 && (r->phase != PLAY || P->stage != 2 || P->watch[0] < 0); f++) row_in(1, 0, 0);
    row_in(1, 0, BTN_A); row_in(3, 0, 0); see(0); // back: watching the closest match, "Waiting for 2 matches", "Hold A: CPUs finish the rest"
    row_in(50, 0, BTN_A); see(0); // the green bar
    int mid = -1; for (int p = 1; p < 6; p++) if (P->table[p] >= 0 && P->watch[p] < 0) mid = p;
    if (mid > 0) see(mid); // someone still playing: no line
    row_in(45, 0, BTN_A); row_in(2, 0, 0); if (!P->finish) printf("looks: the boss's held A didn't let CPUs finish\n");
    for (int p = 1; p < 6; p++) if (P->table[p] >= 0 && P->watch[p] == P->table[p]) { see(p); break; } // "A CPU finishes your match"
    // Curling 2 v 2: the order in the box at the start of the end, then "You're up again!"
    open_room(1, curl); add_cpus(1, 4); play(1, BTN_A, 0); ready(); row_in(1, 0, CMD_BREAK); play(140, 0, 0); see(0);
    int first = -1; for (int f = 0; f < 60 * 60 && !(C->turn == 1 && C->phase == 0 && first >= 0); f++) { if (C->turn == 0 && C->phase == 0) first = C->thrower; row_in(1, 0, 0); }
    if (first >= 0) see(first); else printf("looks: no second stone in Curling\n");
    // The news under Volleyball's banner
    to_play(4, volley, 30); r->news = 8; r->news_who = CHARLY; r->news_at = r->frame; see(0); r->news = 0;
    // "NAME joined!" in the hint line over the game cabinet's menu, its game list, and for someone watching the picker
    open_room(3, fort); r->news = 8; r->news_who = CHARLY; r->news_at = r->frame; see(0); r->picking = 1; see(0); r->picking = 0; ui_browse = fort; ui_browse_tab = TAB_ALL; see(1); ui_browse = -1; r->news = 0;
    // Brawl's how-to, the line with Up+B
    open_room(4, brawl); play(1, BTN_A, 0); r->seat[0].page = 1; for (int f = 0; f < 400; f++) { play(1, 0, 0); net.seat = 0; draw(); } see(0);
}
// 0147: the Park server. Join's four tabs (Direct is Far away's new name), the fourth way to open a room, its messages, and a room on the server:
// nobody is its host, everyone has "Leave the room", and the boss may remove whoever is in seat 0
static void server_see(int seat) { net.seat = seat; hosting = net.hosting = 0; net.status = NET_ON; where = ROOM; shot(); }
static void server_shots(void) {
    printf("server: from screen %d\n", count + 1);
    int fort = named("Snow Fort");
    net.status = NET_OFF; hosting = opener = 0; strcpy(wifi_name, "URHome");
    go(HOW); shot(); cursor = 2; shot(); cursor = 3; shot(); // the four ways to open a room
    join_tab = NEAR; room_count = 0; go(ROOMS); shot(); join_tab = LAN; go(ROOMS); room_count = 0; shot(); // what each tab is, in one line
    join_tab = FAR; go(CODE); strcpy(code, "4700"); cursor = 3; shot(); // Direct
    join_tab = SRV; go(CODE); srv_on = -1; srv_asking = 1; shot(); srv_asking = 0; srv_on = 1; shot(); srv_on = 0; shot(); srv_on = -2; shot(); srv_on = 1; // Park server: asking, on, off, couldn't ask
    say(server_off, HOW); shot(); say(server_other, CODE); shot(); say("The Park server didn't let\nthis Miyoo in. Try again,\nor try Direct.", CODE); shot();
    say("The Park server is busy.\nTry again in a minute,\nor try Direct.", HOW); shot(); say("The Park server doesn't answer.\nTry again, or try Direct.", CODE); shot();
    say("Couldn't reach the Park server.\nCheck the Wi-Fi and try again.", CODE); shot();
    opener = 1; mode = SRV; net.status = NET_JOINING; net.later = 0; go(LINKING); shot(); opener = 0; // "Opening your room..."
    // a room on the server: the code in the park, seat 0 is a guest like anyone
    away = 0; open_room(4, fort); r->server = 1; mode = SRV; strcpy(code, "4747"); net.bars = ~0u & ~3u; server_see(0); server_see(1);
    net.seat = 0; hosting = 0; menu(1, 0); asked = DO_LEAVE; menu(4, 0); // "Leave the room", never "Close the room"
    leaving = 1; build_menu(); for (int i = 0; i < items; i++) if (!strcmp(item[i].t, "Close the room")) printf("server: \"Close the room\" in a Park server room\n"); leaving = 0;
    to_play(4, fort, 60); r->server = 1; mode = SRV; net.bars = ~0u & ~3u; net.seat = 1; hosting = 0; r->boss = 1; play(1, BTN_PAUSE, 1); play(2, 0, 0); // the boss (seat 1) about seat 0
    menu(1, 0); menu(2, 0); person = 0; menu(3, 0); leaving = 3; build_menu();
    int remove = 0; for (int i = 0; i < items; i++) remove |= item[i].act == DO_REMOVE && item[i].who == 0; leaving = 0;
    if (!remove) printf("server: the boss can't remove seat 0 in a Park server room\n");
    r->server = 0; leaving = 3; build_menu(); for (int i = 0; i < items; i++) if (item[i].act == DO_REMOVE && item[i].who == 0) printf("server: seat 0 can be removed in a Miyoo host's room\n"); leaving = 0; r->server = 1;
    play(1, BTN_GO, 1); play(30, 0, 0); server_see(1); // seat 0's bad signal shows for the others
    r->server = 0; mode = NEAR; net.bars = ~0u;
}
int main(int argc, char **argv) {
    ticks = 100;
    if (argc > 1) dir = argv[1];
    shot(); go(WHO); cursor = 3; shot(); go(MENU); shot();
    cursor = 3; shot(); go(SETTINGS); shot(); set_at = SET_MUSIC_VOLUME; set.music_volume = 3; shot(); set_at = SET_SOUND_VOLUME; set.sound = 0; shot(); set_at = SET_WHO; shot(); // Settings
    set_at = 0; set.music_volume = LOUDEST; set.sound = 1; set.music = 0; toast = ticks + 40; go(MENU); shot(); set.music = 1; toast = 0; // SELECT's note
    go(HOW); shot();
    join_tab = NEAR; go(ROOMS); shot(); // Join's tabs (0138): Nearby, Home Wi-Fi with a long name, after 10 s, with rooms
    join_tab = LAN; strcpy(wifi_name, "Adam's iPhone Super Long Network Name"); go(ROOMS); shot(); since = 700; shot(); since = 0;
    room_count = 4; cursor = 0;
    rooms[0] = (struct Listed){ "", ELLA, 4, 3, 10, 1, 5 }; rooms[1] = (struct Listed){ "XPark-A2-11", CHERRY, PARTY, 2, 10, 1, 0 };
    rooms[2] = (struct Listed){ "", CHARLY, 0, 10, 10, 1, 6 }; rooms[3] = (struct Listed){ "XPark-A2-12", LILLIAN, 3, -1, 10, 0, 0 };
    shot(); cursor = 3; shot(); join_tab = NEAR; shot();
    join_tab = FAR; strcpy(wifi_name, "URHome"); go(CODE); strcpy(code, "4700"); cursor = 2; shot();
    say("No room has that code.\nAsk for the code again.", CODE); shot();
    hosting = 1; go(LINKING); shot();
    strcpy(code, "4702");
    open_room(1, PARTY); mode = FAR; see(0); open_room(4, PARTY); mode = LAN; strcpy(wifi_name, "Adam's iPhone Super Long Network Name"); see(0); mode = FAR; strcpy(wifi_name, "URHome"); see(0);
    { int can = 0; while (can < game_count - 1 && games[can]->teams != TEAMS_CAN) can++; // the teams button on each setting, and Party Mode's: all four buttons fit (0130)
      for (int k = 0; k < 3; k++) { open_room(4, can); r->focus = 3; r->team_mode = k; see(0); }
      open_room(4, PARTY); r->focus = 3; r->party = 2; see(0); mode = NEAR; }
    for (int n = 2; n < 11; n += 8) {
        int g = find(n, TEAMS_NO), t = find(n, TEAMS_ALWAYS), with = find(n, 3);
        if (games[g]->max < n || games[g]->teams != TEAMS_NO || games[g]->together) g = find(n, TEAMS_CAN); // 0142: most versus games can be played in teams now, none for 10 is never in teams
        open_room(n, g); see(0); // lobby: the host, a guest, someone who chooses, the host's grid
        mode = FAR; see(1); mode = NEAR;
        play(2, BTN_B, 1); if (n > 2) see(1);
        open_room(n, g); r->focus = 1; play(2, BTN_A, 0); if (n > 2) see(0);
        open_room(n, t); // teams
        if (games[t]->teams) { r->focus = 3; r->team_mode = 2; see(0); r->focus = 0; play(1, BTN_A, 0); play(40, BTN_A, n / 2); if (n > 2) see(1); }
        open_room(n, g); play(1, BTN_A, 0); // how-to
        for (int i = 0; i < 170; i++) { play(1, 0, 0); net.seat = 1; draw(); }
        see(1);
        play(1, BTN_A, 0); play(5, BTN_A, n / 2);
        for (int i = 0; i < 120; i++) { play(1, 0, 0); net.seat = 0; draw(); }
        see(0);
        ready(); while (r->phase != RESULT) play(1, 0, 0); // results
        play(120, 0, 0); see(1);
        open_room(n, with); play(1, BTN_A, 0); ready(); while (r->phase != RESULT) play(1, 0, 0);
        r->m.stars = 2; play(120, 0, 0); see(0);
    }
    open_room(1, 1); play(1, BTN_UP, 0); see(0); // CPUs
    for (int k = 0; k < 3; k++) { play(2, BTN_A, 0); play(2, BTN_RIGHT, 0); } see(0);
    play(2, BTN_B, 0); see(0); crowd = 3; play(3, 0, 0); see(1); play(2, BTN_B, 1); play(2, BTN_DOWN, 2); see(2);
    open_room(4, PARTY); play(1, BTN_A, 0); // Party Mode
    while (r->phase != PODIUM) { if (r->phase == HOWTO) ready(); play(1, r->phase == RESULT && r->timer > 100 && r->timer % 2 ? BTN_A : 0, 0); if (r->phase == RESULT && r->timer == 99 && r->party_at == 1) see(0); }
    play(240, 0, 0); see(0);
    open_room(3, named("Present Stack") | ENDLESS); net.bars = ~0u << 6 | 1 << 4 | 2 << 2; see(0); scores_load("/dev/null"); play(1, BTN_A, 0); ready(); play(200, 0, 0); see(1); while (r->phase != RESULT) play(1, 0, 0);
    r->m.points = 37; scores_add(r, 0); r->run++; r->m.points = 52; scores_add(r, 0); play(100, 0, 0); see(0); net.bars = ~0u;
    open_room(4, 1); net.seat = 0; hosting = 1; menu(1, 0); asked = DO_LEAVE; menu(4, 0);
    net.seat = 2; hosting = 0; menu(1, 0); set_at = SET_WHO; menu(5, 0); set_at = 0; net.seat = 0; hosting = 1; // a guest's Settings in the lobby
    if (PARTY_MAX < 10) goto done;
    open_room(10, PARTY); play(1, BTN_A, 0);
    while (r->phase != RESULT) { if (r->phase == HOWTO) ready(); play(1, 0, 0); }
    play(100, 0, 0); see(8);
    for (int p = 0; p < 10; p++) r->seat[p].points = 3 + (p * 7) % 11;
    r->phase = PODIUM; r->timer = 400; see(8); see(0);
done:
    pingpong_shots(); park_shots(); away_shots(); extras_shots(); review_shots(); again_shots(); team_shots(); waiting(); wishes_shots(); looks_shots(); records_shots(); team_party_shots(); server_shots(); // pingpong_shots and looks_shots before records_shots: it dresses games (dressed[] holds 8)
    printf("%d screens\n", count);
}
