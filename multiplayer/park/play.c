// Christmas Park multiplayer in a window on the Mac: ./play.sh 2 opens two windows that can host and join each other.
// Arrows, X = A, Z = B, S = Y, A = X, Q = L, W = R, Tab = Select, Return = Start, Esc closes.
#include <SDL.h>
#include "../core/libretro.h"
static SDL_Renderer *ren;
static SDL_Texture *tex;
static SDL_AudioDeviceID dev;
static bool running = true;
static bool t_env(unsigned c, void *d) { (void)d; if (c == RETRO_ENVIRONMENT_SHUTDOWN) running = false; return true; }
static void t_video(const void *d, unsigned w, unsigned h, size_t p) { (void)w; (void)h; SDL_UpdateTexture(tex, NULL, d, (int)p); SDL_RenderCopy(ren, tex, NULL, NULL); SDL_RenderPresent(ren); }
static size_t t_audio(const int16_t *d, size_t n) { if (dev && SDL_GetQueuedAudioSize(dev) < 4800 * 4) SDL_QueueAudio(dev, d, (Uint32)n * 4); return n; }
static void t_poll(void) {}
static int16_t t_input(unsigned p, unsigned dv, unsigned i, unsigned id) {
    static const struct { unsigned id; SDL_Scancode key; } keys[] = { { RETRO_DEVICE_ID_JOYPAD_LEFT, SDL_SCANCODE_LEFT }, { RETRO_DEVICE_ID_JOYPAD_RIGHT, SDL_SCANCODE_RIGHT }, { RETRO_DEVICE_ID_JOYPAD_UP, SDL_SCANCODE_UP },
        { RETRO_DEVICE_ID_JOYPAD_DOWN, SDL_SCANCODE_DOWN }, { RETRO_DEVICE_ID_JOYPAD_A, SDL_SCANCODE_X }, { RETRO_DEVICE_ID_JOYPAD_B, SDL_SCANCODE_Z }, { RETRO_DEVICE_ID_JOYPAD_START, SDL_SCANCODE_RETURN },
        { RETRO_DEVICE_ID_JOYPAD_L, SDL_SCANCODE_Q }, { RETRO_DEVICE_ID_JOYPAD_R, SDL_SCANCODE_W }, { RETRO_DEVICE_ID_JOYPAD_SELECT, SDL_SCANCODE_TAB }, { RETRO_DEVICE_ID_JOYPAD_Y, SDL_SCANCODE_S },
        { RETRO_DEVICE_ID_JOYPAD_X, SDL_SCANCODE_A } };
    (void)dv; (void)i;
    for (int k = 0; p == 0 && k < (int)(sizeof keys / sizeof *keys); k++) if (keys[k].id == id) return SDL_GetKeyboardState(NULL)[keys[k].key];
    return 0;
}
int main(int argc, char **argv) {
    SDL_Event e;
    int n = argc > 1 ? atoi(argv[1]) : 0;
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    SDL_Window *w = SDL_CreateWindow("Christmas Park", 40 + n % 2 * 660, 60 + n / 2 * 400, 640, 480, 0);
    ren = SDL_CreateRenderer(w, -1, 0);
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, 640, 480);
    SDL_AudioSpec want = { .freq = 48000, .format = AUDIO_S16SYS, .channels = 2, .samples = 1024 };
    if (n == 0 && (dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0))) SDL_PauseAudioDevice(dev, 0); // only the first window has sound
    retro_set_environment(t_env); retro_set_video_refresh(t_video); retro_set_audio_sample_batch(t_audio); retro_set_input_poll(t_poll); retro_set_input_state(t_input);
    retro_load_game(NULL);
    for (double next = SDL_GetTicks(); running; next += 1000 / 60.0) {
        while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE) || (e.type == SDL_KEYDOWN && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE)) running = false;
        retro_run();
        double wait = next + 1000 / 60.0 - SDL_GetTicks();
        if (wait > 0) SDL_Delay((Uint32)wait); else if (wait < -200) next = SDL_GetTicks();
    }
    retro_unload_game();
    SDL_Quit();
    return 0;
}
