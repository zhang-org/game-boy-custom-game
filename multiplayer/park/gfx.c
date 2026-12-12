// Drawing, text and whole-number math. The picture is 240x180, scaled to the Miyoo's 640x480.
#include "room.h"

uint16_t small[GW * GH], screen[SW * SH];
const uint16_t seat_color[MAXP] = { RGB(232, 48, 48), RGB(56, 112, 240), RGB(40, 176, 72), RGB(248, 200, 32), RGB(176, 72, 216),
                                    RGB(248, 136, 24), RGB(40, 200, 216), RGB(248, 120, 184), RGB(136, 88, 48), RGB(120, 128, 144) };
const uint16_t seat_shade[MAXP] = { RGB(144, 16, 32), RGB(24, 56, 152), RGB(16, 104, 48), RGB(176, 120, 8), RGB(104, 32, 136),
                                    RGB(168, 80, 8), RGB(16, 120, 136), RGB(176, 56, 112), RGB(80, 48, 24), RGB(72, 80, 96) };
const char *const names[10] = { "Adam", "Charly", "Billy", "Bo", "Cherry", "Lillian", "Cheng", "Ella", "Aiden", "Alyssa" };
static const uint16_t inks[][2] = { { RGB(248, 248, 248), RGB(40, 40, 56) }, { RGB(248, 224, 48), RGB(104, 56, 0) }, { RGB(232, 48, 48), RGB(248, 200, 200) },
                                    { RGB(112, 184, 248), RGB(24, 40, 96) }, { RGB(56, 48, 64), RGB(224, 216, 200) }, { RGB(96, 224, 96), RGB(8, 72, 32) },
                                    { RGB(144, 144, 160), RGB(224, 216, 200) } };

static inline void dot(int x, int y, int c) { if ((unsigned)x < GW && (unsigned)y < GH) small[y * GW + x] = c; }
void fill(int c) { for (int i = 0; i < GW * GH; i++) small[i] = c; }
void rect(int x, int y, int w, int h, int c) {
    int r = x + w > GW ? GW : x + w, b = y + h > GH ? GH : y + h;
    if (x < 0) x = 0;
    for (y = y < 0 ? 0 : y; y < b; y++) for (int i = x; i < r; i++) small[y * GW + i] = c;
}
void frame(int x, int y, int w, int h, int c) { rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c); rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c); }
static int half_width(int rx, int ry, int dy) { return ry ? isqrt((int64_t)rx * rx * ((int64_t)ry * ry - dy * dy) / ((int64_t)ry * ry)) : rx; }
void disc(int cx, int cy, int rx, int ry, int c) {
    for (int dy = -ry; dy <= ry; dy++) { int w = half_width(rx, ry, dy); rect(cx - w, cy + dy, 2 * w + 1, 1, c); }
}
void ellipse(int cx, int cy, int rx, int ry, int c) {
    for (int dy = -ry; dy <= ry; dy++) {
        int w = half_width(rx, ry, dy), n = dy == ry || dy == -ry ? 0 : half_width(rx, ry, abs(dy) + 1);
        if (n >= w) n = w - 1;
        if (n < 0) n = 0;
        rect(cx - w, cy + dy, w - n + 1, 1, c); rect(cx + n, cy + dy, w - n + 1, 1, c);
    }
}
void line(int x0, int y0, int x1, int y1, int c) {
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (int n = dx - dy; n >= 0; n--) {
        dot(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
static inline int mix(int a, int b, int k) {
    int r = a >> 11, g = a >> 5 & 63, l = a & 31;
    return (r + ((b >> 11) - r) * k / 32) << 11 | (g + ((b >> 5 & 63) - g) * k / 32) << 5 | (l + ((b & 31) - l) * k / 32);
}
void shade(int x, int y, int w, int h, int c, int amount) {
    int r = x + w > GW ? GW : x + w, b = y + h > GH ? GH : y + h;
    if (x < 0) x = 0;
    for (y = y < 0 ? 0 : y; y < b; y++) for (int i = x; i < r; i++) small[y * GW + i] = mix(small[y * GW + i], c, amount);
}
void backdrop(const Sheet *s, int sx, int sy) {
    sx = (sx % s->w + s->w) % s->w; sy = (sy % s->h + s->h) % s->h;
    for (int y = 0; y < GH; y++) {
        const uint16_t *row = s->px + (y + sy) % s->h * s->w;
        for (int x = 0, u = sx; x < GW; x++) { if (row[u] != CLEAR) small[y * GW + x] = row[u]; if (++u == s->w) u = 0; }
    }
}
static void blit(const Sheet *s, int f, int cx, int cy, int flip, int zoom, int color) {
    if (f < 0 || f >= s->frames) return;
    const uint16_t *px = s->px + f * s->w * s->h;
    int left = cx - s->w * zoom / 2, top = cy - s->h * zoom / 2;
    if (left >= GW || top >= GH || left + s->w * zoom <= 0 || top + s->h * zoom <= 0) return;
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++, px++) {
            if (*px == CLEAR) continue;
            int c = color < 0 ? *px : color, u = flip ? s->w - 1 - x : x;
            if (zoom == 1) dot(left + u, top + y, c);
            else rect(left + u * zoom, top + y * zoom, zoom, zoom, c);
        }
}
// A small "CPU" on the people a CPU plays for: every picture of them is noted while a game draws, so no game has to know about it
static int marked, spots;
static struct { int16_t x, y; } spot[40];
static void note(const Sheet *s, int cx, int cy) {
    for (int c = 0; c < 10; c++) if (marked >> c & 1 && (s == &art_mini[c] || s == &art_people[c]) && cx > 0 && cx < GW && cy > 0 && cy < GH && spots < 40) { spot[spots].x = cx; spot[spots++].y = cy - s->h / 2; }
}
void marks(int who) { // who: characters (bits). 0: draws the marks
    static const char *const cpu[] = { "kkkkkkkkkkkkk", "kkYYkYYYkYkYk", "kYkkkYkYkYkYk", "kYkkkYYYkYkYk", "kYkkkYkkkYkYk", "kkYYkYkkkYYYk", "kkkkkkkkkkkkk" };
    for (int i = 0; i < spots && !who; i++) art(cpu, 7, clampi(spot[i].x, 6, GW - 7), clampi(spot[i].y - 2, 3, GH - 4), 0);
    marked = who; spots = 0;
}
void sprite(const Sheet *s, int f, int cx, int cy, int flip) { blit(s, f, cx, cy, flip, 1, -1); if (marked) note(s, cx, cy); }
void sprite_big(const Sheet *s, int f, int cx, int cy, int flip, int zoom) { blit(s, f, cx, cy, flip, zoom, -1); }
void sprite_flat(const Sheet *s, int f, int cx, int cy, int flip, int color) { blit(s, f, cx, cy, flip, 1, color); }
void art(const char *const *rows, int count, int cx, int cy, int flip) {
    static const char keys[] = "kwsSeErRoOyYgGbBpPnNtTcC";
    static const uint16_t colors[] = { RGB(32, 24, 40), RGB(248, 248, 248), RGB(136, 168, 216), RGB(208, 224, 248), RGB(96, 104, 120), RGB(176, 184, 200),
        RGB(144, 16, 32), RGB(232, 48, 48), RGB(176, 88, 8), RGB(248, 144, 32), RGB(192, 136, 16), RGB(248, 224, 48), RGB(16, 88, 40), RGB(48, 168, 72),
        RGB(24, 48, 128), RGB(64, 120, 240), RGB(120, 48, 168), RGB(248, 128, 192), RGB(80, 40, 16), RGB(152, 88, 40), RGB(208, 152, 88), RGB(248, 240, 208),
        RGB(16, 120, 128), RGB(96, 224, 240) };
    int w = strlen(rows[0]);
    for (int y = 0; y < count; y++)
        for (int x = 0; x < w && rows[y][x]; x++) {
            const char *k = strchr(keys, rows[y][x]);
            if (k) dot(cx - w / 2 + (flip ? w - 1 - x : x), cy - count / 2 + y, colors[k - keys]);
        }
}
int text_width(const char *t) { int w = 0; for (; *t; t++) if (*t >= ' ' && *t < 127) w += art_font_width[*t - ' ']; return w; }
static void letters(int x, int top, const char *t, int ink, int zoom) {
    for (; *t; t++) {
        if (*t < ' ' || *t >= 127) continue;
        const uint8_t *px = art_font + (*t - '!') * 128;
        if (*t != ' ') for (int i = 0; i < 128; i++) if (px[i]) {
            if (zoom == 1) dot(x + i % 8, top + i / 8, inks[ink][px[i] - 1]);
            else rect(x + i % 8 * zoom, top + i / 8 * zoom, zoom, zoom, inks[ink][px[i] - 1]);
        }
        x += art_font_width[*t - ' '] * zoom;
    }
}
void text_at(int left, int cy, const char *t, int ink) { letters(left, cy - 8, t, ink, 1); }
void text(int cx, int cy, const char *t, int ink) { letters(cx - text_width(t) / 2, cy - 8, t, ink, 1); }
void text_big(int cx, int cy, const char *t, int ink, int zoom) { letters(cx - text_width(t) * zoom / 2, cy - 8 * zoom, t, ink, zoom); }
void box(int x, int y, int w, int h) {
    for (int r = 0; r < h / 8; r++)
        for (int c = 0; c < w / 8; c++) {
            int t = r == 0 ? c == 0 ? 11 : c == w / 8 - 1 ? 3 : 2 : r == h / 8 - 1 ? c == 0 ? 7 : c == w / 8 - 1 ? 9 : 8 : c == 0 ? 4 : c == w / 8 - 1 ? 6 : 5;
            sprite(&art_box, t, x + c * 8 + 4, y + r * 8 + 4, 0);
        }
}
void person_tag(const Match *m, int p, int cx, int cy, int me) {
    disc(cx, cy, 3, 3, shade_of(m, p)); disc(cx, cy, 2, 2, color_of(m, p));
    if (p == me) text(cx, cy - 10, "YOU", YELLOW);
}
void mini(const Match *m, int p, int f, int cx, int cy, int flip, int me) {
    ellipse(cx, cy + 6, 9, 4, shade_of(m, p)); ellipse(cx, cy + 5, 9, 4, color_of(m, p)); ellipse(cx, cy + 5, 8, 3, color_of(m, p));
    sprite(&art_mini[m->who[p]], f, cx, cy, flip);
    if (p == me) sprite(&art_arrow, m->tick / 16 & 1, cx, cy - 14, 0);
}
int walk_frame(int tick) { int s = tick / 6 & 3; return s == 1 ? 1 : s == 3 ? 2 : 0; }

// ---- the look of the menus
#define NIGHT RGB(16, 24, 72)
int ui_title = 120; // the middle of the ribbon. core.c moves it to make room for the room's code
void ui_page(const char *title, int tick) { // the title screen at night, with a red ribbon
    int w = text_width(title) / 2 + 12, x = ui_title;
    backdrop(&art_title, 0, 0);
    shade(0, 0, GW, GH, NIGHT, 21);
    snow(tick);
    rect(x - 8 - w, 4, 16 + 2 * w, 11, RGB(136, 16, 32));
    rect(x - w, 1, 2 * w, 15, RGB(208, 32, 48)); rect(x - w, 15, 2 * w, 1, RGB(136, 16, 32));
    text(x, 9, title, WHITE);
}
void ui_card(int y, int on) { // one of three on a page
    box(4, y, 232, 48);
    if (on) { rect(8, y + 4, 224, 40, RGB(255, 236, 168)); for (int i = 0; i < 3; i++) frame(2 + i, y - 2 + i, 236 - 2 * i, 52 - 2 * i, RGB(248, 200, 32)); }
}
void ui_card_short(int y, int on) { // one of four on a page: 32 high, 36 apart
    box(4, y, 232, 32);
    if (on) { rect(8, y + 4, 224, 24, RGB(255, 236, 168)); for (int i = 0; i < 3; i++) frame(2 + i, y - 2 + i, 236 - 2 * i, 36 - 2 * i, RGB(248, 200, 32)); }
}
int ui_tag(int left, int cy, const char *t, int color) { // a label. Returns its width
    int w = text_width(t) + 10;
    rect(left, cy - 7, w, 13, color); rect(left - 1, cy - 6, w + 2, 11, color);
    text_at(left + 5, cy, t, WHITE);
    return w;
}
void ui_arrow(int cx, int cy, int up, int color) { for (int i = 0; i < 5; i++) rect(cx - i, cy + (up ? i : -i), 2 * i + 1, 1, color); }
void ui_face(int chr, int x, int y) { // the character's mini at double size (32x32), in the middle of a 32x40 slot: x, y is its top left. Adam: minis on every character screen, never cut off by the label below
    sprite_big(&art_mini[chr], MINI_DOWN, x + 16, y + 20, 0, 2);
}
static void button(int cx, int cy, char key) { // 11 pixels
    char t[2] = { key, 0 };
    if (key == '+') { rect(cx - 5, cy - 2, 11, 4, RGB(56, 48, 64)); rect(cx - 2, cy - 5, 4, 10, RGB(56, 48, 64)); return; }
    sprite(&art_buttons, key == 'A' ? 9 : 11, cx, cy, 0);
    text(cx + 1, cy, t, WHITE);
}
void ui_key(int cx, int cy, char key) { button(cx, cy, key); }
static bool is_key(const char *t) { return (*t == 'A' || *t == 'B' || *t == '+') && t[1] == ':'; }
int ui_wrap(int left, int cy, int w, const char *t, int ink) { // text over more lines; "A: ..." gets the button's picture (also "X:" and "Y:", only here). Returns the next line's cy
    char part[64];
    int in = is_key(t) || ((*t == 'X' || *t == 'Y') && t[1] == ':') ? 14 : 0;
    if (in) { button(left + 5, cy, *t); t += 3; }
    while (*t) {
        int fit = 0;
        for (int n = 1; n < 60; n++) {
            if (t[n] && t[n] != ' ') continue;
            snprintf(part, sizeof part, "%.*s", n, t);
            if (fit && text_width(part) > w - in) break;
            fit = n;
            if (!t[n]) break;
        }
        if (!fit) break;
        snprintf(part, sizeof part, "%.*s", fit, t);
        text_at(left + in, cy, part, ink);
        t += fit; t += *t == ' ';
        cy += 12; in = 0;
    }
    return cy;
}
int ui_hint_wide; // how wide the last hint was: screens.sh warns over 236
void ui_hint(const char *t) { // the bottom line, what the buttons do: "A: Join  B: Back". Always in this order: A, B, X, Y, L/R, START, SELECT
    char part[64];
    ui_hint_wide = 0;
    rect(0, 165, GW, 15, NIGHT);
    for (int pass = 0, x = 0, w = 0; pass < 2; pass++, x = 120 - (w - 10) / 2)
        for (const char *s = t; *s;) {
            const char *end = strstr(s, "  ");
            int n = end ? (int)(end - s) : (int)strlen(s), key = is_key(s) ? 3 : 0;
            snprintf(part, sizeof part, "%.*s", n - key, s + key);
            if (pass) { if (key) button(x + 5, 172, *s); text_at(x + (key ? 13 : 0), 173, part, WHITE); }
            int wide = text_width(part) + (key ? 13 : 0) + 10;
            x += wide; if (!pass) w += wide;
            s += n + (end ? 2 : 0);
            if (!pass) ui_hint_wide = w - 10;
        }
}

// ---- math
int rnd(Match *m, int n) { m->seed = m->seed * 1664525u + 1013904223u; return n > 0 ? (int)(((uint64_t)(m->seed ^ m->seed >> 15) * (uint32_t)n) >> 32) : 0; }
void sfx(Match *m, int id, int who) { m->noise[m->next_noise++ & 15] = (Noise){ id, m->clock, who }; m->next_noise &= 15; }
int isin(int a) {
    static const int16_t q[65] = { 0, 6, 13, 19, 25, 31, 38, 44, 50, 56, 62, 68, 74, 80, 86, 92, 98, 104, 109, 115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177,
        181, 185, 190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234, 237, 239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256, 256 };
    a &= 255;
    return a < 64 ? q[a] : a < 128 ? q[128 - a] : a < 192 ? -q[a - 128] : -q[256 - a];
}
int icos(int a) { return isin(a + 64); }
int isqrt(int64_t v) {
    int64_t r = 0, b = (int64_t)1 << 40;
    if (v <= 0) return 0;
    while (b > v) b >>= 2;
    for (; b; b >>= 2) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; }
    return r;
}
int iatan(int dy, int dx) {
    int best = 0;
    int64_t top = INT64_MIN;
    for (int step = 32, from = 0; step; step /= 2) { // the angle that points the same way best
        int at = best;
        for (int a = step == 32 ? 0 : from - step; a <= (step == 32 ? 224 : from + step); a += step) {
            int64_t v = (int64_t)dx * icos(a) + (int64_t)dy * isin(a);
            if (v > top) { top = v; at = a; }
        }
        best = from = at;
    }
    return best & 255;
}
int count_here(const Match *m) { int n = 0; for (int p = 0; p < MAXP; p++) n += m->here[p]; return n; }

// 3 pixels become 8: two of each, with a blend where they meet. Sharp, and every pixel the same size.
static inline uint16_t blend(uint32_t a, uint32_t b) { // two parts a, one part b
    a = (a | a << 16) & 0x07E0F81F;
    b = (b | b << 16) & 0x07E0F81F;
    a = (a * 21 + b * 11) >> 5 & 0x07E0F81F;
    return a | a >> 16;
}
static void blend_row(uint16_t *restrict out, const uint16_t *restrict a, const uint16_t *restrict b) { for (int x = 0; x < SW; x++) out[x] = blend(a[x], b[x]); }
void scale(void) {
    for (int y = 0; y < GH; y += 3) {
        uint16_t *out = screen + y / 3 * 8 * SW;
        for (int r = 0; r < 3; r++) {
            const uint16_t *s = small + (y + r) * GW;
            uint16_t *d = out + r * 3 * SW;
            for (int x = 0; x < GW; x += 3, s += 3, d += 8) {
                d[0] = d[1] = s[0]; d[2] = blend(s[0], s[1]); d[3] = d[4] = s[1]; d[5] = blend(s[2], s[1]); d[6] = d[7] = s[2];
            }
        }
        memcpy(out + SW, out, SW * 2);
        blend_row(out + 2 * SW, out, out + 3 * SW);
        memcpy(out + 4 * SW, out + 3 * SW, SW * 2);
        blend_row(out + 5 * SW, out + 6 * SW, out + 3 * SW);
        memcpy(out + 7 * SW, out + 6 * SW, SW * 2);
    }
}
