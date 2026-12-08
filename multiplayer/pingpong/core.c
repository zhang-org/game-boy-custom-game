// Libretro core: buttons in, picture and sound out. The rules are in game.c.
// PINGPONG_SIDE=2 shows the table from player 2's end. It only changes the picture and which sounds you hear.
// The picture is a 240 pixel wide GBA screen (180 tall instead of 160), scaled to fill the Miyoo's 640x480.
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../core/libretro.h"
#include "game.h"

#define GW 240
#define GH 180
#define W 640
#define H 480
#define RATE 48000
#define PER_FRAME (RATE / 60)
#define RGB(r, g, b) ((r) >> 3 << 11 | (g) >> 2 << 5 | (b) >> 3)

static Game game;
static uint16_t small[GW * GH], screen[W * H];
static int view; // which player is at the bottom
static int ox, oy; // shake
static retro_environment_t env;
static retro_video_refresh_t video;
static retro_audio_sample_batch_t audio;
static retro_input_poll_t poll_input;
static retro_input_state_t input;

// ---- drawing. Positions are from the middle of the GBA screen, like in Christmas Park.
enum { WHITE, YELLOW, RED, BLUE };
static const uint16_t inks[][2] = {
    { RGB(248, 248, 248), RGB(40, 40, 56) }, { RGB(248, 224, 48), RGB(104, 56, 0) },
    { RGB(232, 48, 48), RGB(248, 192, 192) }, { RGB(112, 184, 248), RGB(24, 40, 96) } };
static const char *const names[10] = { "Adam", "Charly", "Billy", "Bo", "Cherry", "Lillian", "Cheng", "Ella", "Aiden", "Alyssa" };

static void dot(int x, int y, int c) { if (x >= 0 && x < GW && y >= 0 && y < GH) small[y * GW + x] = c; }

static void sprite(const Sheet *s, int frame, int cx, int cy, int flip) {
    const uint16_t *px = s->px + frame * s->w * s->h;
    int left = cx + GW / 2 - s->w / 2, top = cy + 80 - s->h / 2;
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++, px++)
            if (*px != CLEAR) dot(left + (flip ? s->w - 1 - x : x), top + y, *px);
}

static void background(const Sheet *s) {
    for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++) {
            int fx = x - ox, fy = y - oy; // repeat the edge while shaking
            fx = fx < 0 ? 0 : fx >= GW ? GW - 1 : fx;
            fy = fy < 0 ? 0 : fy >= GH ? GH - 1 : fy;
            int c = s->px[fy * s->w + fx];
            if (c != CLEAR) small[y * GW + x] = c;
        }
}

static int text_width(const char *t) { int w = 0; for (; *t; t++) w += art_font_width[*t - ' ']; return w; }
static void text_at(int x, int cy, const char *t, int ink) {
    for (x += GW / 2; *t; x += art_font_width[*t++ - ' ']) {
        if (*t == ' ') continue;
        const uint8_t *px = art_font + (*t - '!') * 128;
        for (int i = 0; i < 128; i++) if (px[i]) dot(x + i % 8, cy + 72 + i / 8, inks[ink][px[i] - 1]);
    }
}
static void text(int cx, int cy, const char *t, int ink) { text_at(cx - text_width(t) / 2, cy, t, ink); }

static int px(int32_t v) { return (v + (v < 0 ? -ONE / 2 : ONE / 2)) / ONE; }
static int flip_view(void) { return view ? -1 : 1; }
static int spot_x(Spot s) { return px(flip_view() * s.x); }
static int spot_y(Spot s) { return px(flip_view() * s.z - s.h) + 5; }
static int center_y(int p) { return px(p == view ? game.p[p].z : -game.p[p].z) + 1; }
static int who(int p) { return pick_order[game.p[p].cursor]; }

typedef struct { int t, x, y, frame, side; } Key;

static void draw_actor(int p) {
    const Player *me = &game.p[p];
    int near = p == view, m = near ? 1 : -1; // the far player is seen from the front: their right is screen left
    int x = m * px(me->x), cy = center_y(p), side = m * me->paddle_side, charge = m * me->charging, dir = m * me->serve_dir;
    int stance = game.phase == SERVE && game.server == p && game.aiming, cheering = game.phase == DONE && game.winner == p;
    int st = SMASH - me->smash, lift = !me->smash ? 0 : st < 4 ? st : st < 8 ? 8 - st : 0;
    int frame = near ? 3 : 0, flip = 0;
    if (cheering) frame = 11;
    else if (me->smash && st < 4) { frame = 6; flip = side < 0; }
    else if (stance || me->serve_swing) { frame = 6; flip = dir < 0; lift = stance ? -2 : 0; }
    else if (charge) { frame = 6; flip = charge < 0; }
    else if (me->moving) { int step = me->walk / 6 % 4; frame += step == 1 ? 1 : step == 3 ? 2 : 0; }
    if (cheering) lift = game.timer / 8 % 2 * 3;
    sprite(&art_people[who(p)], frame, x, cy - lift, flip);

    int f = 0, s = side, hx = x + side * 9, hy = cy + 3; // the paddle
    int ax = spot_x(me->aim) - side * 3, ay = spot_y(me->aim);
    if (cheering) hy = cy - 10 - lift;
    else if (me->smash) { // from low and back, through the ball, to high on the other side
        int top = cy - lift, k = 0;
        Key mine[] = { { 0, x + side * 11, top + 8, 3, side }, { SMASH_CONTACT, ax, ay, 1, side }, { 4, x + side * 5, top - 7, 4, side },
                       { 6, x - side, top - 13, 0, side }, { 8, x - side * 7, top - 15, 0, -side }, { SMASH, x - side * 7, top - 15, 0, -side } };
        Key far[] = { { 0, x + side * 11, top + 8, 3, side }, { SMASH_CONTACT, ax, ay, 1, side }, { 4, x + side * 3, top + 9, 1, side },
                      { 6, x - side * 5, top + 11, 1, -side }, { 8, x - side * 10, top + 8, 4, -side }, { SMASH, x - side * 10, top + 8, 4, -side } };
        const Key *keys = near ? mine : far;
        while (k < 4 && st >= keys[k + 1].t) k++;
        const Key *a = keys + k, *b = a + 1;
        int n = st - a->t, d = b->t - a->t;
        hx = a->x + (b->x - a->x) * n / d;
        hy = a->y + (b->y - a->y) * n / d;
        if (n * 2 >= d) a = b;
        f = a->frame; s = a->side;
    } else if (me->swing) {
        int t = SWING - me->swing + 1;
        if (t <= 3) { f = 1; hx += (ax - hx) * t / 3; hy += (ay - hy) * t / 3; }
        else if (t <= 8) { f = 2; hx = (hx + ax) / 2; hy = (hy + ay) / 2 + 2; }
    } else if (me->serve_swing) {
        int t = SERVE_SWING - me->serve_swing + 1;
        s = dir;
        if (t <= 3) { f = 2; s = -dir; hx = x - 9 * dir; hy = cy + 6; }
        else if (t <= 8) { f = 1; hx = x - 9 * dir + 21 * dir * (t - 3) / 5; hy = cy + 6 - 2 * (t - 3); }
        else { hx = x + 13 * dir; hy = cy - 9; }
    } else if (stance) { f = 2; s = -dir; hx = x - 9 * dir; hy = cy + 6; }
    else if (charge) { // winds up back and down as the meter fills, and trembles when it's full
        int c = me->charge, half = CHARGE_FULL / 2;
        f = c < half ? 1 : 3;
        s = charge;
        hx = x + charge * (9 + (c < half ? c * 4 / CHARGE_FULL : 2)) + (c == CHARGE_FULL && game.tick & 2 ? 1 : 0);
        hy = cy + 3 + (c < half ? c * 4 / CHARGE_FULL : 2 + (c - half) * 6 / CHARGE_FULL);
    }
    sprite(&art_paddle, f, hx, hy, s < 0);
}

static void draw_scenery(void) {
    static const uint8_t lights[8][2] = { { 214, 15 }, { 221, 23 }, { 208, 30 }, { 226, 36 }, { 213, 41 }, { 202, 50 }, { 229, 49 }, { 219, 53 } };
    for (int i = 0; i < 6; i++) { // snow outside the window
        int t = game.tick / (3 + i % 3) + i * 11;
        sprite(&art_flake, i & 1, -108 + (i * 7 + t / 22 * 13 + t % 22 / 5) % 40, -76 + t % 22, 0);
    }
    for (int i = 0; i < 8; i++) sprite(&art_light, (game.tick / 24 + i * 3) % 5 == 0, lights[i][0] - 119 + ox, lights[i][1] - 79 + oy, 0);
    static const int8_t cards[4] = { 4, 14, 27, 37 };
    int a = game.score[view] % 100, b = game.score[!view] % 100, digits[4] = { a / 10, a % 10, 10 + b / 10, 10 + b % 10 };
    for (int i = 0; i < 4; i++) sprite(&art_digits, digits[i], cards[i] - 115 + ox, 34 + oy, 0);
}

static void draw_crowd(void) {
    static const int8_t spots[8][3] = { { -104, -24, 1 }, { -86, -16, 1 }, { -104, 4, 1 }, { -86, 8, 1 }, { 86, 2, -1 }, { 104, 10, -1 }, { 86, 30, -1 }, { 104, 38, -1 } };
    for (int c = 0, n = 0; c < 10 && n < 8; c++) {
        if (c == who(0) || c == who(1)) continue;
        int hop = game.cheer && (game.cheer / 6 + n) % 2 == 0 ? 3 : 0;
        sprite(&art_crowd[c], game.cheer ? 2 : 1, spots[n][0], spots[n][1] - hop, spots[n][2] < 0);
        n++;
    }
}

static const char *message(const Player *me) {
    static const char *const texts[] = { "", "Your serve!", "Deuce! Your serve", " serves", "Too slow! Try again", "Perfect serve!", "Perfect spin!", "Strong serve!",
        "Weak serve...", "PERFECT SMASH!", "PERFECT SHOT!", "Smash!", "Power shot!", "Too late! Weak return", "Smash winner!", "Ace!", "Nice shot!", "Missed it!",
        "Net!", "Out!", "Bad serve!", "You win!", " wins!" };
    static char line[40];
    snprintf(line, sizeof line, "%s%s", texts[me->msg][0] == ' ' ? names[who(!view)] : "", texts[me->msg]);
    return line;
}

static void draw_match(void) {
    static const char *const hints[] = { "", "Early", "Late", "More power", "Too early" };
    const Player *me = &game.p[view];
    Spot at = { game.ball.x, game.ball.z, game.ball.h };
    int bx = spot_x(at), by = spot_y(at), z = flip_view() * at.z, hidden = game.phase == DONE || (game.phase == POINT && game.timer > POINT_PAUSE - 10);
    int ball = at.h > PX(24) ? 2 : at.h < PX(-4) ? 0 : 1, on_table = abs(at.x) <= TABLE_W && abs(at.z) <= TABLE_L && at.h >= 0;
    int shadow_y = px(z) + (on_table ? 5 : 15), shadow = at.h - (on_table ? 0 : FLOOR) > PX(20), far_shadow = !on_table && z < -TABLE_L + PX(2);
    int high = by < -57, behind_far = z < -game.p[!view].z, behind = !high && (behind_far || (z < -TABLE_L && at.h < 0));
    ox = oy = 0;
    if (game.shake) {
        int k = game.shake > 7 ? 2 : 1;
        ox = game.shake % 4 < 2 ? k : -k;
        oy = game.shake % 3 == 0 ? k : -k;
    }
    background(&art_hall);
    draw_scenery();
    if (!hidden && far_shadow) sprite(&art_shadow, shadow, bx, shadow_y, 0);
    if (!hidden && behind) sprite(&art_ball, ball, bx, by, 0);
    draw_actor(!view);
    background(&art_table);
    if (!hidden && !far_shadow) sprite(&art_shadow, shadow, bx, shadow_y, 0);
    draw_crowd();
    if (game.trail && !hidden) for (int i = 2; i < TRAIL; i += 3) sprite(&art_ball, 0, spot_x(game.history[i]), spot_y(game.history[i]), 0);
    int front = z > me->z;
    if (!hidden && !behind && !high && !front) sprite(&art_ball, ball, bx, by, 0);
    draw_actor(view);
    if (!hidden && !behind && !high && front) sprite(&art_ball, ball, bx, by, 0);
    int cy = center_y(view), x = px(me->x);
    if (me->charging) sprite(&art_vmeter, me->charge * 8 / CHARGE_FULL, x + me->charging * 21, cy - 2, 0);
    if (game.phase == SERVE && game.server == view && game.aiming) {
        int left = x - 20 * me->serve_dir, bottom = cy + 14;
        sprite(&art_vbar, 1, left, bottom - 16, 0);
        sprite(&art_vbar, 0, left, bottom - 48, 0);
        sprite(&art_vzone, 1, left, bottom - 2 - game.target, 0);
        sprite(&art_vmark, 0, left, bottom - 2 - px(game.mark), 0);
    }
    if (game.burst) sprite(&art_burst, game.burst <= 7, spot_x(game.burst_at), spot_y(game.burst_at), 0);

    char line[40];
    snprintf(line, sizeof line, "%s vs %s", names[who(view)], names[who(!view)]);
    text(0, -71, line, WHITE);
    if (!hidden && high) sprite(&art_ball, ball, bx, by, 0);
    if (me->msg_timer) text(0, -14, message(me), me->msg_red ? RED : me->msg == MSG_YOU_WIN || (me->msg >= MSG_PERFECT_SERVE && me->msg <= MSG_PERFECT_SPIN) ||
        (me->msg >= MSG_PERFECT_SMASH && me->msg <= MSG_POWER) || game.phase == POINT ? YELLOW : WHITE);
    if (me->hint_timer) text(x, cy - 26, hints[me->hint], WHITE);
    if (game.phase == SERVE && game.server == view) text_at(-116, 88, game.aiming ? "Let go in the red box!" : "Hold A: topspin  B: backspin", WHITE);
    if (game.flash) // PERFECT: white, fading
        for (int i = 0, k = game.flash * 8 / 5; i < GW * GH; i++) {
            int c = small[i], r = c >> 11, g = c >> 5 & 63, b = c & 31;
            small[i] = (r + (31 - r) * k / 32) << 11 | (g + (63 - g) * k / 32) << 5 | (b + (31 - b) * k / 32);
        }
}

static void draw_pick(void) {
    for (int i = 0; i < GW * GH; i++) small[i] = RGB(112, 160, 232);
    for (int i = 0; i < 40; i++) {
        int x = (i * 53 + (game.tick / 24 + i) / 4) % GW, y = (i * 37 + game.tick / (2 + i % 3)) % GH;
        dot(x, y, 0xFFFF);
        if (i % 3 == 0) { dot(x + 1, y, 0xFFFF); dot(x, y + 1, 0xFFFF); dot(x + 1, y + 1, 0xFFFF); }
    }
    text(0, -64, "Who's playing?", WHITE);
    for (int k = 0; k < 2; k++) { // theirs in blue, then yours in red on top
        int p = k ? view : !view, c = game.p[p].cursor, left = c % 5 * 48 - 96 + GW / 2 - 32, top = c / 5 * 50 - 32 + 80 - 32;
        int inset = !k && c == game.p[view].cursor ? 3 : 0; // both on the same one: blue inside red
        for (int i = 0; i < 64 * 64; i++) {
            int v = art_select.px[i], x = i % 64, y = i / 64;
            if (v == CLEAR) continue;
            if (!k) v = v == RGB(232, 48, 48) ? RGB(56, 104, 224) : RGB(24, 56, 152);
            dot(left + x + (x < 32 ? inset : -inset), top + y + (y < 32 ? inset : -inset), v);
        }
    }
    for (int i = 0; i < 10; i++) {
        int frame = 0, step = game.tick / 8 % 4;
        for (int p = 0; p < 2; p++) if (game.p[p].cursor == i) frame = game.p[p].ready ? 11 : frame == 11 ? 11 : step == 1 ? 1 : step == 3 ? 2 : 0;
        sprite(&art_people[pick_order[i]], frame, i % 5 * 48 - 96, i / 5 * 50 - 30, 0);
    }
    char line[40];
    const Player *me = &game.p[view], *them = &game.p[!view];
    snprintf(line, sizeof line, "You: %s", names[who(view)]);
    text(-60, 60, line, YELLOW);
    snprintf(line, sizeof line, "Them: %s", names[who(!view)]);
    text(60, 60, line, WHITE);
    if (me->ready) text(-60, 73, "Ready!", YELLOW);
    if (them->ready) text(60, 73, "Ready!", WHITE);
    text(0, 89, !me->ready ? "A: Choose" : them->ready ? "Let's play!" : "Waiting...  B: Change", WHITE);
}

// 3 pixels become 8: two of each, with a blend where they meet. Sharp, and every pixel the same size.
static inline uint16_t blend(uint32_t a, uint32_t b) { // two parts a, one part b
    a = (a | a << 16) & 0x07E0F81F;
    b = (b | b << 16) & 0x07E0F81F;
    a = (a * 21 + b * 11) >> 5 & 0x07E0F81F;
    return a | a >> 16;
}
static void blend_row(uint16_t *restrict out, const uint16_t *restrict a, const uint16_t *restrict b) { for (int x = 0; x < W; x++) out[x] = blend(a[x], b[x]); }
static void scale(void) {
    for (int y = 0; y < GH; y += 3) {
        uint16_t *out = screen + y / 3 * 8 * W;
        static const int8_t at[3] = { 0, 3, 6 };
        for (int r = 0; r < 3; r++) {
            const uint16_t *s = small + (y + r) * GW;
            uint16_t *d = out + at[r] * W;
            for (int x = 0; x < GW; x += 3, s += 3, d += 8) {
                d[0] = d[1] = s[0]; d[2] = blend(s[0], s[1]); d[3] = d[4] = s[1]; d[5] = blend(s[2], s[1]); d[6] = d[7] = s[2];
            }
        }
        memcpy(out + W, out, W * 2);
        blend_row(out + 2 * W, out, out + 3 * W);
        memcpy(out + 4 * W, out + 3 * W, W * 2);
        blend_row(out + 5 * W, out + 6 * W, out + 3 * W);
        memcpy(out + 7 * W, out + 6 * W, W * 2);
    }
}

static void draw(void) {
    if (game.phase == PICK) draw_pick();
    else draw_match();
    scale();
}

// ---- sound. What is playing is kept outside the game, so a rollback never cuts a sound short.
static void play_sound(void) {
    static struct { int id, tick, at; } voices[6];
    static int next;
    static int16_t out[PER_FRAME * 2];
    for (int i = 0; i < 4; i++) {
        const Noise *n = &game.noise[i];
        if (!n->id || !(n->who >> view & 1) || game.tick - n->tick > 6 || game.tick < n->tick) continue;
        bool known = false; // a rollback can move a sound by a few frames: don't play it twice
        for (int v = 0; v < 6; v++) known |= voices[v].id == n->id && abs(voices[v].tick - n->tick) <= 6;
        if (known) continue;
        voices[next].id = n->id; voices[next].tick = n->tick; voices[next].at = 0;
        next = (next + 1) % 6;
    }
    int song = music.length ? (int)((uint64_t)game.tick * (PER_FRAME / 2) % music.length) : 0;
    for (int i = 0; i < PER_FRAME / 2; i++) {
        int v = music.length ? music.data[song] * 115 : 0;
        if (++song >= music.length) song = 0;
        for (int k = 0; k < 6; k++) if (voices[k].at < sounds[voices[k].id].length) v += sounds[voices[k].id].data[voices[k].at++] * 150;
        v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
        out[i * 4] = out[i * 4 + 1] = out[i * 4 + 2] = out[i * 4 + 3] = v;
    }
    audio(out, PER_FRAME);
}

void retro_run(void) {
    static const uint8_t keys[][2] = { { RETRO_DEVICE_ID_JOYPAD_LEFT, BTN_LEFT }, { RETRO_DEVICE_ID_JOYPAD_RIGHT, BTN_RIGHT }, { RETRO_DEVICE_ID_JOYPAD_UP, BTN_UP },
        { RETRO_DEVICE_ID_JOYPAD_DOWN, BTN_DOWN }, { RETRO_DEVICE_ID_JOYPAD_A, BTN_A }, { RETRO_DEVICE_ID_JOYPAD_B, BTN_B } };
    int buttons[2] = { 0, 0 };
    poll_input();
    for (int p = 0; p < 2; p++) {
        for (int k = 0; k < 6; k++) if (input(p, RETRO_DEVICE_JOYPAD, 0, keys[k][0])) buttons[p] |= keys[k][1];
        if (input(p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START) && input(p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT)) buttons[p] |= BTN_QUIT;
    }
    game_step(&game, buttons);
    int av = 3; // RetroArch says when it is replaying: then nobody sees or hears this frame
    env(RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE, &av);
    if (av & 1) draw();
    video(av & 1 ? screen : NULL, W, H, W * 2);
    if (av & 2) play_sound();
    if (game.quit >= QUIT_FRAMES) env(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
}

void retro_set_environment(retro_environment_t cb) {
    bool yes = true;
    env = cb;
    env(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &yes);
}

bool retro_load_game(const struct retro_game_info *info) {
    (void)info;
    enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_RGB565;
    const char *s = getenv("PINGPONG_SIDE");
    view = s && *s == '2';
    game_start(&game);
    return env(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt);
}

void retro_get_system_info(struct retro_system_info *i) {
    memset(i, 0, sizeof *i);
    i->library_name = "Ping Pong Duo";
    i->library_version = "0.2";
    i->valid_extensions = "pong";
}

void retro_get_system_av_info(struct retro_system_av_info *i) {
    memset(i, 0, sizeof *i);
    i->geometry = (struct retro_game_geometry){ W, H, W, H, 4.0f / 3 };
    i->timing = (struct retro_system_timing){ 60, RATE };
}

size_t retro_serialize_size(void) { return sizeof game; }
bool retro_serialize(void *d, size_t n) { if (n < sizeof game) return false; memcpy(d, &game, sizeof game); return true; }
bool retro_unserialize(const void *d, size_t n) { if (n < sizeof game) return false; memcpy(&game, d, sizeof game); return true; }
void retro_reset(void) { game_start(&game); }
void retro_unload_game(void) {}
void retro_init(void) {}
void retro_deinit(void) {}
unsigned retro_api_version(void) { return RETRO_API_VERSION; }
unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
void retro_set_video_refresh(retro_video_refresh_t cb) { video = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { poll_input = cb; }
void retro_set_input_state(retro_input_state_t cb) { input = cb; }
void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port; (void)device; }
bool retro_load_game_special(unsigned t, const struct retro_game_info *i, size_t n) { (void)t; (void)i; (void)n; return false; }
void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned i, bool e, const char *c) { (void)i; (void)e; (void)c; }
void *retro_get_memory_data(unsigned id) { (void)id; return NULL; }
size_t retro_get_memory_size(unsigned id) { (void)id; return 0; }
