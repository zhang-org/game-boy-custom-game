// Plays the real core with two simple robot players. Checks that rolling back and replaying gives
// exactly the same game, that matches end, and saves pictures. Usage: test [OUTDIR]
#include "core.c"
#include <assert.h>

static int pads[2], shown;
static bool t_env(unsigned c, void *d) { if (c == RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE) *(int *)d = shown ? 3 : 0; return true; }
static void t_video(const void *d, unsigned w, unsigned h, size_t p) { (void)d; (void)w; (void)h; (void)p; }
static size_t t_audio(const int16_t *d, size_t n) { (void)d; return n; }
static void t_poll(void) {}
static int16_t t_input(unsigned p, unsigned dev, unsigned i, unsigned id) {
    (void)dev; (void)i;
    int b = id == RETRO_DEVICE_ID_JOYPAD_LEFT ? BTN_LEFT : id == RETRO_DEVICE_ID_JOYPAD_RIGHT ? BTN_RIGHT : id == RETRO_DEVICE_ID_JOYPAD_UP ? BTN_UP :
            id == RETRO_DEVICE_ID_JOYPAD_DOWN ? BTN_DOWN : id == RETRO_DEVICE_ID_JOYPAD_A ? BTN_A : id == RETRO_DEVICE_ID_JOYPAD_B ? BTN_B : 0;
    return (pads[p] & b) != 0;
}
static int robot(int p) {
    static int delay[2], letgo[2], button[2];
    const Player *me = &game.p[p];
    int s = p ? -1 : 1, b = 0;
    if (game.phase == PICK) return rand() % 6 ? 0 : rand() % 3 ? 1 << rand() % 4 : BTN_A;
    if (game.phase == SERVE) {
        if (game.server != p) return 0;
        if (!game.aiming) { letgo[p] = rand() % 9 - 4; button[p] = rand() % 2 ? BTN_A : BTN_B; return rand() % 20 ? 0 : button[p]; }
        return (px(game.mark) < game.target + letgo[p] ? (game.aiming == 1 ? BTN_A : BTN_B) : 0) | rand() % 3;
    }
    if (game.phase != RALLY) return rand() % 64;
    if (game.hitter == p) { delay[p] = 12 + rand() % 16; letgo[p] = -10 + rand() % 14; button[p] = rand() % 3 == 0 ? 0 : rand() % 2 ? BTN_A : BTN_B; return me->x > PX(3) ? BTN_LEFT : me->x < PX(-3) ? BTN_RIGHT : 0; }
    if (delay[p]-- > 0) return 0; // a fifth to almost half a second to react
    int32_t n = game.ball.vz * s > 0 ? (me->z - s * game.ball.z) / (game.ball.vz * s) : 0, d = s * (game.ball.x + game.ball.vx * (n > 0 ? n : 0)) - me->x;
    if (d > PX(6)) b |= BTN_RIGHT;
    if (d < PX(-6)) b |= BTN_LEFT;
    if (button[p] && (game.bounces == 0 || s * game.ball.z - me->z < letgo[p] * ONE)) b |= button[p];
    return b;
}
static void picture(const char *dir, const char *name, int v) {
    char path[500];
    snprintf(path, sizeof path, "%s/%s-%d.ppm", dir, name, v + 1);
    view = v;
    draw();
    view = 0;
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6 %d %d 255\n", W, H);
    for (int i = 0; i < W * H; i++) { int c = screen[i]; fputc((c >> 11) * 255 / 31, f); fputc((c >> 5 & 63) * 255 / 63, f); fputc((c & 31) * 255 / 31, f); }
    fclose(f);
}
int main(int argc, char **argv) {
    enum { N = 60 * 60 * 20 };
    static Game saved[N + 1];
    static int log[N][2];
    static const char *const names_[] = { "pick", "ready", "serve", "rally", "charge", "perfect", "over", "smash" };
    int matches = 0, hits = 0, points = 0, longest = 0, wins[2] = { 0, 0 }, ends[32] = { 0 }, says[32] = { 0 }, pics = 0;
    retro_set_environment(t_env); retro_set_video_refresh(t_video); retro_set_audio_sample_batch(t_audio);
    retro_set_input_poll(t_poll); retro_set_input_state(t_input); retro_load_game(NULL);
    for (int f = 0; f < N; f++) {
        saved[f] = game;
        Game was = game;
        shown = f % 5 == 0;
        for (int p = 0; p < 2; p++) log[f][p] = robot(p);
        pads[0] = log[f][0]; pads[1] = log[f][1];
        retro_run();
        for (int p = 0; p < 2; p++) if (game.p[p].msg_timer > was.p[p].msg_timer) says[game.p[p].msg]++;
        if (was.phase == RALLY && game.phase == POINT) { points++; hits += game.hits; ends[game.p[!game.winner].msg]++; if (game.hits > longest) longest = game.hits; }
        if (was.phase != DONE && game.phase == DONE) { matches++; wins[game.winner]++; }
        if (argc > 1) {
            int now[] = { f == 30, game.phase == PICK && game.p[0].ready && game.p[1].ready, game.aiming && game.mark > PX(20), game.phase == RALLY && game.hits == 2,
                          game.p[0].charge > 15 && game.bounces, game.phase == RALLY && game.flash == 6 && !game.serve_pending, game.phase == DONE && game.timer > 20, game.p[1].smash == 7 };
            for (int i = 0; i < 8; i++) if (!(pics >> i & 1) && now[i]) { pics |= 1 << i; picture(argv[1], names_[i], 0); picture(argv[1], names_[i], 1); }
        }
        if (f >= 12 && f % 7 == 0) { // roll back 12 frames, replay wrong buttons, then the right ones
            Game now = game;
            shown = 0;
            for (int wrong = 1; wrong >= 0; wrong--) {
                retro_unserialize(&saved[f - 11], sizeof game);
                for (int k = f - 11; k <= f; k++) { pads[0] = log[k][0]; pads[1] = wrong ? 0 : log[k][1]; retro_run(); }
            }
            assert(!memcmp(&now, &game, sizeof game));
        }
    }
    printf("20 minutes: %d matches (%d-%d), %d points, %.1f hits a point, longest %d. Rollback is exact. State: %d bytes.\n",
           matches, wins[0], wins[1], points, (double)hits / points, longest, (int)sizeof game);
    printf("Points lost: %d missed, %d net, %d out, %d bad serve. Perfect serves %d, spins %d, smashes %d, shots %d; smashes %d, power shots %d, blocks %d, aces %d\n",
           ends[MSG_MISSED], ends[MSG_NET], ends[MSG_OUT], ends[MSG_BAD_SERVE], says[MSG_PERFECT_SERVE], says[MSG_PERFECT_SPIN], says[MSG_PERFECT_SMASH], says[MSG_PERFECT_SHOT],
           says[MSG_SMASH], says[MSG_POWER], says[MSG_BLOCK], says[MSG_ACE]);
    assert(matches > 3);
    return 0;
}
