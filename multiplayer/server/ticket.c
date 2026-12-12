// SHA-256 (FIPS 180-4) and HMAC (RFC 2104), only what tickets need. Checked against Python's hmac in test.sh.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ticket.h"

typedef struct { uint32_t h[8]; uint8_t buf[64]; uint64_t size; int used; } Sha;
static const uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
static uint32_t ror(uint32_t v, int n) { return v >> n | v << (32 - n); }
static void block(Sha *s, const uint8_t *p) {
    uint32_t w[64], v[8];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = ror(w[i - 15], 7) ^ ror(w[i - 15], 18) ^ w[i - 15] >> 3, s1 = ror(w[i - 2], 17) ^ ror(w[i - 2], 19) ^ w[i - 2] >> 10;
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    memcpy(v, s->h, sizeof v);
    for (int i = 0; i < 64; i++) {
        uint32_t t1 = v[7] + (ror(v[4], 6) ^ ror(v[4], 11) ^ ror(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i];
        uint32_t t2 = (ror(v[0], 2) ^ ror(v[0], 13) ^ ror(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof *v);
        v[4] += t1; v[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++) s->h[i] += v[i];
}
static void sha_start(Sha *s) {
    static const uint32_t h0[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memcpy(s->h, h0, sizeof h0); s->size = 0; s->used = 0;
}
static void sha_add(Sha *s, const uint8_t *d, int n) {
    for (int i = 0; i < n; i++) { s->buf[s->used++] = d[i]; if (s->used == 64) { block(s, s->buf); s->used = 0; } }
    s->size += n;
}
static void sha_end(Sha *s, uint8_t out[32]) {
    uint64_t bits = s->size * 8;
    uint8_t one = 0x80, zero = 0, len[8];
    sha_add(s, &one, 1);
    while (s->used != 56) sha_add(s, &zero, 1);
    for (int i = 0; i < 8; i++) len[i] = bits >> (56 - 8 * i);
    sha_add(s, len, 8);
    for (int i = 0; i < 32; i++) out[i] = s->h[i / 4] >> (24 - 8 * (i % 4));
}
void hmac_sha256(const uint8_t *key, int key_size, const uint8_t *msg, int size, uint8_t out[32]) {
    uint8_t k[64] = { 0 }, pad[64], inner[32];
    Sha s;
    if (key_size > 64) { sha_start(&s); sha_add(&s, key, key_size); sha_end(&s, k); } else memcpy(k, key, key_size);
    for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x36;
    sha_start(&s); sha_add(&s, pad, 64); sha_add(&s, msg, size); sha_end(&s, inner);
    for (int i = 0; i < 64; i++) pad[i] = k[i] ^ 0x5c;
    sha_start(&s); sha_add(&s, pad, 64); sha_add(&s, inner, 32); sha_end(&s, out);
}

int ticket_check(const char *key, const char *t, long now, TicketInfo *out) {
    char code[5], role, rid[9], sig[33], signed_part[64], rest;
    long exp;
    if (strlen(t) > 70 || sscanf(t, "%4[0-9].%ld.%c.%8[0-9a-f].%32[0-9a-f]%c", code, &exp, &role, rid, sig, &rest) != 5) return 0;
    if (strlen(code) != 4 || strlen(rid) != 8 || strlen(sig) != 32 || (role != 'h' && role != 'j')) return 0;
    if (exp < now || exp > now + 24 * 3600) return 0; // expired, or not from our service (it gives at most a few hours)
    int n = snprintf(signed_part, sizeof signed_part, "park-server-1:%s.%ld.%c.%s", code, exp, role, rid);
    uint8_t mac[32];
    hmac_sha256((const uint8_t *)key, strlen(key), (const uint8_t *)signed_part, n, mac);
    char hex[33];
    for (int i = 0; i < 16; i++) snprintf(hex + i * 2, 3, "%02x", mac[i]);
    int diff = 0;
    for (int i = 0; i < 32; i++) diff |= hex[i] ^ sig[i]; // the same time whatever is wrong
    if (diff) return 0;
    memcpy(out->code, code, 5); out->expires = exp; out->opener = role == 'h';
    out->rid = (uint32_t)strtoul(rid, NULL, 16);
    return 1;
}
