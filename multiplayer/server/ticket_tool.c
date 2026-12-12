// For tests only: ticket-check KEY TICKET -> "ok CODE opener|joiner RID" or "no". Shows that the C and JavaScript sides agree.
#include <stdio.h>
#include <time.h>
#include "ticket.h"
int main(int argc, char **argv) {
    TicketInfo t;
    if (argc != 3) { fprintf(stderr, "ticket-check KEY TICKET\n"); return 2; }
    if (!ticket_check(argv[1], argv[2], (long)time(NULL), &t)) { puts("no"); return 1; }
    printf("ok %s %s %08x\n", t.code, t.opener ? "opener" : "joiner", t.rid);
    return 0;
}
