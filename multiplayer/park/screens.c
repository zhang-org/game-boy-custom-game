// Pictures of the menus and the room without playing: ./screens.sh, then look at build/screens/sheet.png. Includes core.c, so it can set any screen up.
#include "core.c"
static uint16_t shots[54][SW * SH];
static int count;
static void shot(void) { draw(); scale(); if (count < 54) memcpy(shots[count++], screen, sizeof screen); }
static void save(const char *dir) { // screens.sh puts 3 x 6 pictures together: each is 3 screens high, so there's room for 54
    for (int k = 0; k < 18; k++) {
        char path[300];
        snprintf(path, sizeof path, "%s/%02d.ppm", dir, k);
        FILE *f = fopen(path, "wb");
        fprintf(f, "P6 %d %d 255\n", SW, SH * 3);
        for (int i = 0; i < SW * SH * 3; i++) { int c = shots[k / 3 * 9 + k % 3 + i / (SW * SH) * 3][i % (SW * SH)]; fputc((c >> 11) << 3, f); fputc((c >> 5 & 63) << 2, f); fputc((c & 31) << 3, f); }
        fclose(f);
    }
}

static Room *const r = &net.live;
static int crowd;
static void play(int frames, int buttons, int from) { // seats from "from" on press these in the last frame
    for (int f = 0; f < frames; f++) {
        Row row = { .present = (1 << crowd) - 1 };
        for (int p = 0; p < crowd; p++) row.in[p] = !r->frame ? pick_order[p] : f == frames - 1 && p >= from ? buttons : 0;
        room_step(r, &row);
        if (r->phase == PLAY && r->m.tick > 900) r->m.over = 1;
    }
}
static void see(int seat) { net.seat = seat; hosting = net.hosting = !seat; net.status = NET_ON; where = ROOM; shot(); }
static void open_room(int people, int g) { crowd = people; mode = NEAR; room_start(r, 7, g); play(60, 0, 0); }
static int find(int people, int kind) { for (int g = 0; g < game_count; g++) if (games[g]->max >= people && (kind == 3 ? games[g]->together : games[g]->teams == kind && !games[g]->together)) return g; return 0; } // kind 3: together
static void ready(void) { while (r->phase == HOWTO) { play(50, BTN_A, 0); play(1, 0, 0); } }

int main(int argc, char **argv) {
    ticks = 100;
    shot(); go(WHO); cursor = 3; shot(); go(MENU); shot();
    go(PICK_GAME); cursor = PARTY; shot(); tab = TAB_ENDLESS; few = 1; cursor = grid_move(tab, few, PARTY, 0); shot(); go(HOW); shot();
    go(ROOMS); shot();
    room_count = 4; cursor = 0;
    rooms[0] = (struct Listed){ "", ELLA, 4, 3, 10, 0, 5 }; rooms[1] = (struct Listed){ "XPark-A2-11", CHERRY, PARTY, 2, 4, 1, 0 };
    rooms[2] = (struct Listed){ "", CHARLY, 0, 2, 2, 0, 6 }; rooms[3] = (struct Listed){ "XPark-A2-12", LILLIAN, 3, -1, 10, 0, 0 };
    shot(); cursor = 4; shot();
    go(CODE); strcpy(code, "4700"); cursor = 2; shot();
    say("No room has that code.\nAsk the host for it again.", CODE); shot();
    hosting = 1; go(LINKING); shot();
    strcpy(code, "4702");
    open_room(1, PARTY); mode = FAR; see(0);
    for (int n = 2; n < 11; n += 8) {
        int g = find(n, TEAMS_NO), t = find(n, TEAMS_ALWAYS), with = find(n, 3);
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
    open_room(3, 10 | ENDLESS); net.bars = ~0u << 6 | 1 << 4 | 2 << 2; see(0); scores_load("/dev/null"); play(1, BTN_A, 0); ready(); play(200, 0, 0); see(1); while (r->phase != RESULT) play(1, 0, 0);
    r->m.points = 37; scores_add(r); r->run++; r->m.points = 52; scores_add(r); play(100, 0, 0); see(0); go(SCORES); cursor = 10 | ENDLESS; score_list = 2; shot(); net.bars = ~0u;
    open_room(4, 1); leaving = 1; see(0); leaving = 2; see(0); leaving = 0;
    if (PARTY_MAX < 10) goto done;
    open_room(10, PARTY); play(1, BTN_A, 0);
    while (r->phase != RESULT) { if (r->phase == HOWTO) ready(); play(1, 0, 0); }
    play(100, 0, 0); see(8);
    for (int p = 0; p < 10; p++) r->seat[p].points = 3 + (p * 7) % 11;
    r->phase = PODIUM; r->timer = 400; see(8); see(0);
done:
    printf("%d screens\n", count);
    save(argc > 1 ? argv[1] : ".");
}
