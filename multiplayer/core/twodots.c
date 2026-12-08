// Two dots, one per player: our first libretro core, and the netplay test.
// Set TWODOTS_LOG=file and TWODOTS_FRAMES=n to record timing, then quit by itself.
// Log lines: "time_us frame player1_buttons player2_buttons". A frame number that
// repeats is RetroArch rolling back and replaying.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "libretro.h"

#define W 320
#define H 240
#define DOT 12
#define RATE 48000

typedef struct { uint32_t frame; int32_t x[2], y[2]; } State; // everything rollback must restore
typedef struct { int64_t at; uint32_t frame; uint16_t pad[2]; } Event;

static State st;
static uint16_t screen[W * H];
static Event *events;
static size_t count, cap;
static uint32_t stop_at;

static retro_environment_t env;
static retro_video_refresh_t video;
static retro_audio_sample_batch_t audio;
static retro_input_poll_t poll_input;
static retro_input_state_t input;

static void start(void) { st = (State){ 0, { 80, 228 }, { 114, 114 } }; }

static void write_log(void) {
    const char *path = getenv("TWODOTS_LOG");
    FILE *f = path && events ? fopen(path, "w") : NULL;
    if (f) {
        for (size_t i = 0; i < count; i++)
            fprintf(f, "%lld %u %u %u\n", (long long)events[i].at, events[i].frame, events[i].pad[0], events[i].pad[1]);
        fclose(f);
    }
    free(events);
    events = NULL;
}

void retro_run(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    poll_input();
    uint16_t pad[2] = { 0, 0 };
    for (int p = 0; p < 2; p++)
        for (int b = 0; b < 12; b++)
            if (input(p, RETRO_DEVICE_JOYPAD, 0, b)) pad[p] |= 1 << b;

    for (int p = 0; p < 2; p++) {
        int dx = !!(pad[p] & 1 << RETRO_DEVICE_ID_JOYPAD_RIGHT) - !!(pad[p] & 1 << RETRO_DEVICE_ID_JOYPAD_LEFT);
        int dy = !!(pad[p] & 1 << RETRO_DEVICE_ID_JOYPAD_DOWN) - !!(pad[p] & 1 << RETRO_DEVICE_ID_JOYPAD_UP);
        int x = st.x[p] + dx * 2, y = st.y[p] + dy * 2;
        st.x[p] = x < 0 ? 0 : x > W - DOT ? W - DOT : x;
        st.y[p] = y < 0 ? 0 : y > H - DOT ? H - DOT : y;
    }
    if (events && count < cap)
        events[count++] = (Event){ (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000, st.frame, { pad[0], pad[1] } };
    st.frame++;

    static const uint16_t color[2] = { 0xF9A6, 0x3D9F };
    for (int i = 0; i < W * H; i++) screen[i] = 0x10A4;
    for (int p = 0; p < 2; p++)
        for (int y = 0; y < DOT; y++)
            for (int x = 0; x < DOT; x++)
                screen[(st.y[p] + y) * W + st.x[p] + x] = pad[p] & 1 << RETRO_DEVICE_ID_JOYPAD_A ? 0xFFFF : color[p];
    video(screen, W, H, W * 2);
    static const int16_t silence[RATE / 60 * 2];
    audio(silence, RATE / 60);
    if (events && st.frame >= stop_at) {
        write_log();
        env(RETRO_ENVIRONMENT_SHUTDOWN, NULL);
    }
}

void retro_set_environment(retro_environment_t cb) {
    bool yes = true;
    env = cb;
    env(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &yes);
}

bool retro_load_game(const struct retro_game_info *game) {
    (void)game;
    enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_RGB565;
    if (!env(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt)) return false;
    const char *frames = getenv("TWODOTS_FRAMES");
    if (getenv("TWODOTS_LOG") && frames) {
        stop_at = (uint32_t)atoi(frames);
        cap = (size_t)stop_at * 8;
        events = calloc(cap, sizeof *events);
    }
    start();
    return true;
}

void retro_get_system_info(struct retro_system_info *i) {
    memset(i, 0, sizeof *i);
    i->library_name = "Two Dots";
    i->library_version = "0.1";
    i->valid_extensions = "dots";
}

void retro_get_system_av_info(struct retro_system_av_info *i) {
    memset(i, 0, sizeof *i);
    i->geometry = (struct retro_game_geometry){ W, H, W, H, 4.0f / 3 };
    i->timing = (struct retro_system_timing){ 60, RATE };
}

size_t retro_serialize_size(void) { return sizeof st; }
bool retro_serialize(void *d, size_t n) { if (n < sizeof st) return false; memcpy(d, &st, sizeof st); return true; }
bool retro_unserialize(const void *d, size_t n) { if (n < sizeof st) return false; memcpy(&st, d, sizeof st); return true; }
void retro_unload_game(void) { write_log(); }
void retro_reset(void) { start(); }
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
