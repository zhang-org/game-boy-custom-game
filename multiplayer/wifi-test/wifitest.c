// Two-way UDP timing test. Run one copy on each device.
//   wifitest LISTEN_PORT PEER_IP|- PEER_PORT SECONDS RUN_ID LOGFILE
// "-" as PEER_IP: wait for the other side's first packet and answer to its address.
// Sends 60 packets a second, like the game will. Only records times, in memory,
// and writes the log at the end so the SD card can't disturb the test.
// Log lines: "S seq scheduled_us actual_us" and "R seq arrived_us". analyze.py does the rest.
#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#define MAGIC 0x4d495930u
#define PACKET_BYTES 48
#define WAIT_FOR_PEER_US (120 * 1000000LL)
#define TAIL_US 1000000LL // keep sending a little longer, so the other side finishes too

typedef struct { uint32_t seq; int64_t scheduled, at; char kind; } Event;

static int64_t now_us(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

int main(int argc, char **argv) {
    if (argc != 7) {
        fprintf(stderr, "usage: wifitest LISTEN_PORT PEER_IP|- PEER_PORT SECONDS RUN_ID LOGFILE\n");
        return 1;
    }
    int seconds = atoi(argv[4]);
    uint32_t run = (uint32_t)strtoul(argv[5], NULL, 10);
    if (seconds < 1 || seconds > 3600) { fprintf(stderr, "bad SECONDS\n"); return 1; }

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in me = {0}, peer = {0};
    me.sin_family = peer.sin_family = AF_INET;
    me.sin_port = htons(atoi(argv[1]));
    peer.sin_port = htons(atoi(argv[3]));
    int have_peer = strcmp(argv[2], "-") != 0;
    if (have_peer && inet_pton(AF_INET, argv[2], &peer.sin_addr) != 1) { fprintf(stderr, "bad PEER_IP\n"); return 1; }
    if (fd < 0 || bind(fd, (struct sockaddr *)&me, sizeof me)) { perror("socket"); return 1; }

    size_t cap = (size_t)(seconds + 125) * 60 * 3, n = 0;
    Event *ev = calloc(cap, sizeof *ev);
    FILE *log = fopen(argv[6], "w");
    if (!ev || !log) { perror("log"); return 1; }

    int64_t start = now_us(), heard = 0;
    uint32_t tick = 0, received = 0, send_errors = 0;
    for (;;) {
        int64_t now = now_us(), due = start + (int64_t)tick * 1000000 / 60;
        if (heard && now > heard + seconds * 1000000LL + TAIL_US) break;
        if (!heard && now > start + WAIT_FOR_PEER_US) { fprintf(stderr, "never heard the other device\n"); return 2; }
        if (now >= due) {
            if (have_peer) {
                uint32_t p[PACKET_BYTES / 4] = { htonl(MAGIC), htonl(run), htonl(tick) };
                if (n < cap) ev[n++] = (Event){ tick, due, now_us(), 'S' };
                if (sendto(fd, p, sizeof p, 0, (struct sockaddr *)&peer, sizeof peer) < 0) send_errors++;
            }
            tick++;
            continue;
        }
        struct timeval tv = { 0, (int)(due - now) };
        fd_set r;
        FD_ZERO(&r);
        FD_SET(fd, &r);
        if (select(fd + 1, &r, NULL, NULL, &tv) <= 0) continue;
        uint32_t p[PACKET_BYTES / 4];
        struct sockaddr_in from;
        socklen_t len = sizeof from;
        ssize_t got = recvfrom(fd, p, sizeof p, 0, (struct sockaddr *)&from, &len);
        int64_t at = now_us();
        if (got != sizeof p || ntohl(p[0]) != MAGIC || ntohl(p[1]) != run) continue;
        if (!have_peer) { peer = from; have_peer = 1; }
        if (!heard) heard = at;
        received++;
        if (n < cap) ev[n++] = (Event){ ntohl(p[2]), 0, at, 'R' };
    }
    for (size_t i = 0; i < n; i++) {
        if (ev[i].kind == 'S') fprintf(log, "S %u %lld %lld\n", ev[i].seq, (long long)ev[i].scheduled, (long long)ev[i].at);
        else fprintf(log, "R %u %lld\n", ev[i].seq, (long long)ev[i].at);
    }
    fprintf(log, "END %u\n", send_errors);
    if (fclose(log)) { perror("log"); return 1; }
    printf("done: sent %u, received %u, send errors %u\n", tick, received, send_errors);
    return 0;
}
