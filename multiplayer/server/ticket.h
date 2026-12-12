// Tickets from the room code service (../relay/worker.js): "CODE.EXP.ROLE.RID.SIG", see server.c.
#pragma once
#include <stdint.h>
#define TICKET_TEXT 80
typedef struct { char code[5]; long expires; int opener; uint32_t rid; } TicketInfo;
// 1: signed with this key, not expired, and well formed. now: Unix seconds
int ticket_check(const char *key, const char *ticket, long now, TicketInfo *out);
void hmac_sha256(const uint8_t *key, int key_size, const uint8_t *msg, int size, uint8_t out[32]);
