// A whole Miyoo without a screen, for test.sh's end-to-end test (decision 0147): the real core (core.c, with link.c, net.c, room.c and
// far.sh) runs on this computer, with nobody pressing anything but its own test bot (PARK_AUTO, PARK_BOT, PARK_CPUS). Only for tests; never the real keys.
//   park-e2e SECONDS OUT [GAME]
// The environment says what it does, like on a Miyoo under test: PARK_AUTO=host or join, PARK_MODE=s (the Park server), PARK_FAR (far.sh, whose far.cfg
// points to the room code service, run by ../relay/test.mjs --serve), PARK_RUN, PARK_SAVE, PARK_WHO. Whoever opens the room picks GAME (a name) in its
// ticket and writes the room's code to E2E_CODE once it is in; the others read it from PARK_RUN/code (core.c's automatic()).
// OUT gets a line "frame hash" for every certain frame (net.base: the same on every Miyoo if nothing went wrong). The last line of the output says
// how it went: "seat S status N frames F played P cpus C resyncs R rollbacks B replayed X deepest D". A message screen (the server is off, ...) ends it.
#include "core.c"

static bool e_env(unsigned cmd, void *data) { (void)cmd; (void)data; return true; }
static void e_video(const void *d, unsigned w, unsigned h, size_t pitch) { (void)d; (void)w; (void)h; (void)pitch; }
static size_t e_audio(const int16_t *d, size_t n) { (void)d; return n; }
static void e_poll(void) {}
static int16_t e_input(unsigned port, unsigned device, unsigned index, unsigned id) { (void)port; (void)device; (void)index; (void)id; return 0; }
static double e_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static uint32_t e_hash(const void *p, int n) { const uint8_t *b = p; uint32_t h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u; return h; }

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "park-e2e SECONDS OUT [GAME]\n"); return 2; }
    char g[8];
    for (int k = 0; argc > 3 && k < game_count; k++) if (!strcmp(games[k]->name, argv[3])) { snprintf(g, sizeof g, "%d", k); setenv("PARK_GAME", g, 1); }
    FILE *out = fopen(argv[2], "w");
    const char *code_file = getenv("E2E_CODE");
    if (!out) return 2;
    retro_set_environment(e_env); retro_set_video_refresh(e_video); retro_set_audio_sample_batch(e_audio); retro_set_input_poll(e_poll); retro_set_input_state(e_input);
    retro_load_game(NULL);
    double start = e_now(), next = start, seconds = atof(argv[1]);
    int last = -1, played = 0, cpus = 0, told = 0, status = NET_OFF;
    while (e_now() - start < seconds) {
        retro_run();
        if (where == MESSAGE) { printf("message: %s\n", message); return 1; } // something went wrong: what a person would read
        if (where == ROOM && net.status == NET_ON) {
            if (code_file && !told) { FILE *f = fopen(code_file, "w"); if (f) { fprintf(f, "%s\n", code); fclose(f); told = 1; } }
            if (net.basef != last) { last = net.basef; fprintf(out, "%d %08x\n", net.basef, e_hash(&net.base, sizeof net.base)); }
            if (net.base.phase == PLAY) { played++; if (people(&net.base) - humans(&net.base) > cpus) cpus = people(&net.base) - humans(&net.base); }
        }
        status = net.status;
        next += 1.0 / 60;
        double wait = next - e_now();
        if (wait > 0) { struct timespec t = { 0, (long)(wait * 1e9) }; nanosleep(&t, NULL); }
    }
    fclose(out);
    printf("seat %d status %d frames %d played %d cpus %d resyncs %d rollbacks %d replayed %d deepest %d server %d\n", net.seat, status, net.basef, played, cpus, net.resyncs, net.rollbacks, net.replayed, net.deepest, (int)net.live.server);
    retro_unload_game(); // leaves the room
    return 0;
}
