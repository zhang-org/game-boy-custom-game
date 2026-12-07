// Headless mGBA test harness: plays a ROM with scripted button presses and saves screenshots.
// Optional developer tool (the game does not need it). Build with tools/harness/build_harness.sh.
//
// Usage: gbaharness <rom.gba> <script.txt> <out_dir> [--sav file.sav] [--wav sound.wav] [--shot-on-log]
//                   [--frames-log]
// --wav records the sound output (32768 Hz stereo, 16-bit) to check volume levels.
// --shot-on-log: when the game logs a line "SHOT <name>" (SB_SHOT in the dev ROM), save out_dir/<name>.png.
//   The log comes mid-frame, so the shot is taken at the end of the next frame: it shows what the game set
//   up before its next bn::core::update() (log SB_SHOT, then update). A repeated name gets _2, _3...
//   Shots still pending when the script ends are taken then.
// --frames-log prefixes each game log line with its frame number: "LOG f1234: ..." (the number the SHOT
//   lines would show after that frame). Off by default, so the output stays "LOG: ...".
//
// Script commands, one per line (# starts a comment):
//   wait N                 run N frames with no buttons held
//   hold KEYS N            hold KEYS (e.g. A, A+RIGHT, START) for N frames
//   tap KEYS               hold KEYS for 3 frames, then release for 3 frames
//   shot NAME              save the current screen to out_dir/NAME.png
//   mash N SEED [-K1-K2..] press random buttons for N frames (crash/softlock fuzzing; never presses L/R).
//                          Optional mask: never press these keys, e.g. "mash 3000 7 -B-START" stays in a game
//                          (B alone leaves most games within ~200 frames). Same random sequence as without it.
//   peek ADDR              print the byte at ADDR (hex)
//   waitlog TEXT N         run frames with no buttons until a game log line contains TEXT (may have spaces),
//                          at most N frames. Prints "WAITLOG OK TEXT (frame F)" or "WAITLOG TIMEOUT TEXT".
//                          It stops on the frame of that log line: add "wait 1" before a "shot" of its state.
//   state save|load FILE   make / load a save state as RetroArch does on a Miyoo: loading leaves SRAM as it is
//   sram save|load FILE    copy SRAM to FILE / replace all of it (a short FILE: the rest is 0xFF). With "power" a power cut:
//                          "sram save" = what reached the SD card, "sram load" + "power" = the next start
//   sram off               from now on there's no working SRAM (reads give 0xFF); it stays off until a "sram load"
//   power                  off and on again: everything but SRAM is gone
//   poke ADDR BYTE         write a byte (hex)
// Key names: A B SELECT START RIGHT LEFT UP DOWN R L
// The game's BN_LOG / mGBA debug output is printed to stdout, prefixed with "LOG:".

#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/core/serialize.h>
#include <mgba/internal/gba/gba.h>
#include <mgba-util/png-io.h>
#include <mgba/core/blip_buf.h>
#include <mgba-util/vfs.h>

#include <ctype.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_errors = 0;
static long frame_no = 0;

// --shot-on-log: names asked for by "SHOT <name>" log lines, waiting for their frame (see run()).
static int shot_on_log = 0;
static int frames_log = 0;
#define MAX_PENDING 16
static struct { char name[128]; int frames_left; } pending[MAX_PENDING];
static int pending_count = 0;

// waitlog: the text being waited for, and whether a log line has contained it.
static const char* wait_text = NULL;
static int wait_found = 0;

static void on_game_log(const char* msg) {
    if (wait_text && strstr(msg, wait_text)) {
        wait_found = 1;
    }
    if (shot_on_log && strncmp(msg, "SHOT ", 5) == 0) {
        if (pending_count == MAX_PENDING) {
            fprintf(stderr, "Too many pending shots, dropped: %s\n", msg + 5);
            return;
        }
        // Keep the file name safe: letters, digits, '-', '_' and '.' only.
        char* name = pending[pending_count].name;
        size_t n = 0;
        for (const char* c = msg + 5; *c && n < sizeof(pending[0].name) - 1; ++c) {
            if (*c == ' ' && n == 0) continue;
            name[n++] = (isalnum((unsigned char) *c) || *c == '-' || *c == '_' || *c == '.') ? *c : '_';
        }
        while (n > 0 && name[n - 1] == '_') --n;
        if (n == 0) { strcpy(name, "shot"); n = 4; }
        name[n] = 0;
        pending[pending_count].frames_left = 1;    // run() takes it at the end of the next frame
        ++pending_count;
    }
}

static void log_cb(struct mLogger* logger, int category, enum mLogLevel level, const char* format, va_list args) {
    (void) logger;
    const char* cat = mLogCategoryName(category);
    int is_game = cat && strcmp(cat, "GBA Debug") == 0;
    if (!is_game && !(level & (mLOG_FATAL | mLOG_ERROR))) {
        return;
    }
    if (!is_game) {
        ++g_errors;
        printf("EMU %s: ", cat);
        vprintf(format, args);
        printf("\n");
        return;
    }
    char msg[1024];
    vsnprintf(msg, sizeof(msg), format, args);
    if (frames_log) {
        printf("LOG f%ld: %s\n", frame_no + 1, msg);
    } else {
        printf("LOG: %s\n", msg);
    }
    on_game_log(msg);
}

static uint32_t parse_keys(const char* s) {
    static const char* names[] = { "A", "B", "SELECT", "START", "RIGHT", "LEFT", "UP", "DOWN", "R", "L" };
    uint32_t keys = 0;
    char buf[128];
    strncpy(buf, s, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = 0;
    for (char* tok = strtok(buf, "+"); tok; tok = strtok(NULL, "+")) {
        int found = 0;
        for (int i = 0; i < 10; ++i) {
            if (strcasecmp(tok, names[i]) == 0) {
                keys |= 1u << i;
                found = 1;
            }
        }
        if (!found && strcasecmp(tok, "NONE") != 0) {
            fprintf(stderr, "Unknown key: %s\n", tok);
            exit(2);
        }
    }
    return keys;
}

static struct mCore* core;
static color_t* framebuffer;
static unsigned width, height;
static const char* outdir;

static FILE* wav_file = NULL;
static long wav_samples = 0;

static void drain_audio(void) {
    if (!wav_file) return;
    struct blip_t* left = core->getAudioChannel(core, 0);
    struct blip_t* right = core->getAudioChannel(core, 1);
    short l[1024], r[1024], lr[2048];
    int avail;
    while ((avail = blip_samples_avail(left)) > 0) {
        if (avail > 1024) avail = 1024;
        int n = blip_read_samples(left, l, avail, 0);
        blip_read_samples(right, r, n, 0);
        for (int i = 0; i < n; ++i) { lr[2 * i] = l[i]; lr[2 * i + 1] = r[i]; }
        fwrite(lr, sizeof(short), 2 * n, wav_file);
        wav_samples += n;
    }
}

static void shot(const char* dir, const char* name);

// --shot-on-log: a repeated name gets _2, _3...
static void take_log_shot(const char* name) {
    static struct { char name[128]; int count; } seen[256];
    static int seen_count = 0;
    int count = 1;
    int i = 0;
    for (; i < seen_count; ++i) {
        if (strcmp(seen[i].name, name) == 0) {
            count = ++seen[i].count;
            break;
        }
    }
    if (i == seen_count && seen_count < 256) {
        strcpy(seen[seen_count].name, name);
        seen[seen_count].count = 1;
        ++seen_count;
    }
    char file[160];
    if (count > 1) {
        snprintf(file, sizeof(file), "%s_%d", name, count);
    } else {
        snprintf(file, sizeof(file), "%s", name);
    }
    shot(outdir, file);
}

// Takes the pending --shot-on-log shots whose frame has come (all of them if `all`), in the order asked.
static void take_pending_shots(int all) {
    int kept = 0;
    for (int i = 0; i < pending_count; ++i) {
        if (all || pending[i].frames_left <= 0) {
            take_log_shot(pending[i].name);
        } else {
            pending[kept++] = pending[i];
        }
    }
    pending_count = kept;
}

static void run(uint32_t keys, int frames) {
    core->setKeys(core, keys);
    for (int i = 0; i < frames; ++i) {
        // Shots asked for before this frame count it down; ones logged during it start counting next frame.
        int before = pending_count;
        core->runFrame(core);
        drain_audio();
        ++frame_no;
        if (pending_count) {
            for (int p = 0; p < before; ++p) --pending[p].frames_left;
            for (int p = before; p < pending_count; ++p) pending[p].frames_left = 1;
            take_pending_shots(0);
        }
    }
}

static void shot(const char* dir, const char* name) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s.png", dir, name);
    struct VFile* vf = VFileOpen(path, O_CREAT | O_TRUNC | O_WRONLY);
    if (!vf) {
        fprintf(stderr, "Can't write %s\n", path);
        return;
    }
    png_structp png = PNGWriteOpen(vf);
    png_infop info = PNGWriteHeader(png, width, height);
    PNGWritePixels(png, width, height, width, framebuffer);
    PNGWriteClose(png, info);
    vf->close(vf);
    printf("SHOT: %s (frame %ld)\n", path, frame_no);
}

int main(int argc, char** argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: %s rom.gba script.txt out_dir [--sav file.sav]\n", argv[0]);
        return 2;
    }
    const char* rom = argv[1];
    const char* script = argv[2];
    outdir = argv[3];
    const char* sav = NULL;
    const char* wav = NULL;
    for (int i = 4; i < argc; ++i) {
        if (strcmp(argv[i], "--sav") == 0 && i + 1 < argc) {
            sav = argv[i + 1];
        } else if (strcmp(argv[i], "--wav") == 0 && i + 1 < argc) {
            wav = argv[i + 1];
        } else if (strcmp(argv[i], "--shot-on-log") == 0) {
            shot_on_log = 1;
        } else if (strcmp(argv[i], "--frames-log") == 0) {
            frames_log = 1;
        }
    }

    static struct mLogger logger = { .log = log_cb };
    mLogSetDefaultLogger(&logger);

    core = mCoreFind(rom);
    if (!core || !core->init(core)) {
        fprintf(stderr, "Can't load core for %s\n", rom);
        return 1;
    }
    mCoreInitConfig(core, NULL);
    core->desiredVideoDimensions(core, &width, &height);
    framebuffer = calloc(width * height, sizeof(color_t));
    core->setVideoBuffer(core, framebuffer, width);
    if (!mCoreLoadFile(core, rom)) {
        fprintf(stderr, "Can't load ROM %s\n", rom);
        return 1;
    }
    if (sav) {
        // Same as the real emulator: the .sav file is attached before the game starts.
        struct VFile* save_vf = VFileOpen(sav, O_CREAT | O_RDWR);
        if (!save_vf || !core->loadSave(core, save_vf)) {
            fprintf(stderr, "Can't open save %s\n", sav);
            return 1;
        }
    }
    core->reset(core);

    if (wav) {
        wav_file = fopen(wav, "wb");
        unsigned char header[44] = { 0 };
        fwrite(header, 1, 44, wav_file);
        core->setAudioBufferSize(core, 2048);
        blip_set_rates(core->getAudioChannel(core, 0), core->frequency(core), 32768);
        blip_set_rates(core->getAudioChannel(core, 1), core->frequency(core), 32768);
    }

    FILE* sf = fopen(script, "r");
    if (!sf) {
        fprintf(stderr, "Can't open script %s\n", script);
        return 1;
    }
    char line[512];
    while (fgets(line, sizeof(line), sf)) {
        char* hash = strchr(line, '#');
        if (hash) *hash = 0;
        char cmd[64] = { 0 }, a1[256] = { 0 }, a2[256] = { 0 }, a3[128] = { 0 };
        int n = sscanf(line, "%63s %255s %255s %127s", cmd, a1, a2, a3);
        if (n <= 0) continue;
        if (strcmp(cmd, "wait") == 0) {
            run(0, atoi(a1));
        } else if (strcmp(cmd, "hold") == 0) {
            run(parse_keys(a1), atoi(a2));
        } else if (strcmp(cmd, "tap") == 0) {
            run(parse_keys(a1), 3);
            run(0, 3);
        } else if (strcmp(cmd, "shot") == 0) {
            shot(outdir, a1);
        } else if (strcmp(cmd, "mash") == 0) {
            int frames = atoi(a1);
            srand(n > 2 ? (unsigned) atoi(a2) : 1);
            uint32_t allowed = 0xFF;
            if (n > 3) {
                if (a3[0] != '-') {
                    fprintf(stderr, "mash: the key mask is -KEY-KEY... (got %s)\n", a3);
                    exit(2);
                }
                for (char* k = a3; *k; ++k) {
                    if (*k == '-') *k = '+';        // "-B-START" -> "+B+START" for parse_keys
                }
                allowed &= ~parse_keys(a3);
            }
            for (int i = 0; i < frames; i += 4) {
                run((uint32_t) rand() & allowed, 4);
            }
        } else if (strcmp(cmd, "waitlog") == 0) {
            // TEXT is everything between "waitlog" and the last word (N).
            char* text = line + strspn(line, " \t");
            text += strlen(cmd);
            text += strspn(text, " \t");
            char* end = text + strlen(text);
            while (end > text && isspace((unsigned char) end[-1])) *--end = 0;
            char* last = strrchr(text, ' ');
            char* tab = strrchr(text, '\t');
            if (tab > last) last = tab;
            if (!last) {
                fprintf(stderr, "waitlog needs TEXT and N\n");
                return 2;
            }
            int frames = atoi(last + 1);
            while (last > text && isspace((unsigned char) last[-1])) --last;
            *last = 0;
            wait_text = text;
            wait_found = 0;
            int waited = 0;
            while (!wait_found && waited < frames) {
                run(0, 1);
                ++waited;
            }
            wait_text = NULL;
            if (wait_found) {
                printf("WAITLOG OK %s (frame %ld)\n", text, frame_no);
            } else {
                printf("WAITLOG TIMEOUT %s\n", text);
            }
        } else if (strcmp(cmd, "state") == 0) {
            int saving = strcmp(a1, "save") == 0;
            struct VFile* vf = VFileOpen(a2, saving ? O_CREAT | O_TRUNC | O_RDWR : O_RDONLY);
            int ok = vf && (saving ? mCoreSaveStateNamed(core, vf, SAVESTATE_RTC) : mCoreLoadStateNamed(core, vf, SAVESTATE_RTC));
            if (vf) vf->close(vf);
            printf("STATE %s %s: %s (frame %ld)\n", a1, a2, ok ? "ok" : "REFUSED", frame_no);
        } else if (strcmp(cmd, "sram") == 0) {
            struct GBASavedata* savedata = &((struct GBA*) core->board)->memory.savedata;
            if (strcmp(a1, "off") == 0) {
                savedata->type = SAVEDATA_FORCE_NONE;
            } else if (strcmp(a1, "save") == 0) {
                void* sram = NULL;
                size_t size = core->savedataClone(core, &sram);
                FILE* f = fopen(a2, "wb");
                if (f) { fwrite(sram, 1, size, f); fclose(f); }
                free(sram);
                printf("SRAM saved %s: %zu bytes (frame %ld)\n", a2, size, frame_no);
            } else {
                unsigned char sram[32768];
                memset(sram, 0xFF, sizeof(sram));
                FILE* f = fopen(a2, "rb");
                size_t size = f ? fread(sram, 1, sizeof(sram), f) : 0;
                if (f) fclose(f);
                if (savedata->type != SAVEDATA_SRAM) GBASavedataForceType(savedata, SAVEDATA_SRAM);
                core->savedataRestore(core, sram, sizeof(sram), true);
                printf("SRAM loaded %s: %zu bytes (frame %ld)\n", a2, size, frame_no);
            }
        } else if (strcmp(cmd, "power") == 0) {
            core->reset(core);
            printf("POWER off and on (frame %ld)\n", frame_no);
        } else if (strcmp(cmd, "poke") == 0) {
            core->rawWrite8(core, (uint32_t) strtoul(a1, NULL, 16), -1, (uint8_t) strtoul(a2, NULL, 16));
        } else if (strcmp(cmd, "peek") == 0) {
            uint32_t addr = (uint32_t) strtoul(a1, NULL, 16);
            printf("PEEK %08X = %u\n", addr, core->rawRead8(core, addr, -1));
        } else {
            fprintf(stderr, "Unknown command: %s\n", cmd);
            return 2;
        }
    }
    fclose(sf);
    take_pending_shots(1);

    if (wav_file) {
        unsigned int data = (unsigned int) (wav_samples * 4), rate = 32768, brate = 32768 * 4, riff = 36 + data;
        unsigned short fmt = 1, ch = 2, align = 4, bits = 16;
        unsigned int fmt_len = 16;
        fseek(wav_file, 0, SEEK_SET);
        fwrite("RIFF", 1, 4, wav_file); fwrite(&riff, 4, 1, wav_file); fwrite("WAVEfmt ", 1, 8, wav_file);
        fwrite(&fmt_len, 4, 1, wav_file); fwrite(&fmt, 2, 1, wav_file); fwrite(&ch, 2, 1, wav_file);
        fwrite(&rate, 4, 1, wav_file); fwrite(&brate, 4, 1, wav_file); fwrite(&align, 2, 1, wav_file);
        fwrite(&bits, 2, 1, wav_file); fwrite("data", 1, 4, wav_file); fwrite(&data, 4, 1, wav_file);
        fclose(wav_file);
        printf("Wrote %s (%ld samples)\n", wav, wav_samples);
    }
    printf("DONE: %ld frames, %d emulator errors\n", frame_no, g_errors);
    core->deinit(core);
    return 0;
}
