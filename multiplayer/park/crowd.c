// Network test: crowd HOST_ADDRESS PEOPLE SECONDS. Joins a room PEOPLE times with random buttons, without a picture. Prints how it went.
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include "net.h"
static Net net[MAXP];
static int sock[MAXP];
static void out(void *ctx, int to, const void *d, int n) { (void)to; if (send(*(int *)ctx, d, n, 0) < 0) {} }
int main(int argc, char **argv) {
    static _Alignas(8) uint8_t b[65536];
    time_t t0 = time(NULL);
    int n = argc > 2 ? atoi(argv[2]) : 1, frames = (argc > 3 ? atoi(argv[3]) : 30) * 60, hold[MAXP] = { 0 };
    struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(55445) };
    struct timespec t;
    inet_pton(AF_INET, argc > 1 ? argv[1] : "127.0.0.1", &a.sin_addr);
    for (int i = 0; i < n; i++) {
        int tos = 0xB8;
        sock[i] = socket(AF_INET, SOCK_DGRAM, 0);
        if (connect(sock[i], (struct sockaddr *)&a, sizeof a)) {}
        fcntl(sock[i], F_SETFL, O_NONBLOCK); setsockopt(sock[i], 0, 1, &tos, sizeof tos);
        net_join(&net[i], out, &sock[i], i, (uint32_t)t0 * 16 + i + 1);
    }
    clock_gettime(CLOCK_MONOTONIC, &t);
    int64_t next = t.tv_sec * 1000000000LL + t.tv_nsec;
    for (int f = 0; f < frames; f++) {
        for (int i = 0, size; i < n; i++) {
            while ((size = recv(sock[i], b, sizeof b, 0)) > 0) net_receive(&net[i], 0, b, size);
            if (rand() % 12 == 0) hold[i] = rand() & GAME_KEYS;
            int lobby = net[i].status == NET_ON && net[i].live.phase == LOBBY;
            net_tick(&net[i], lobby ? net[i].live.seat[net[i].seat].locked ? 0 : f & 8 ? BTN_A | BTN_RIGHT : 0 : net[i].status == NET_ON && net[i].live.phase != PLAY ? f & 8 ? BTN_A : 0 : hold[i]);
        }
        next += 16666667;
        clock_gettime(CLOCK_MONOTONIC, &t);
        int64_t wait = next - (t.tv_sec * 1000000000LL + t.tv_nsec);
        if (wait > 0) usleep(wait / 1000);
    }
    for (int i = 0; i < n; i++) {
        printf("joiner %d: status %d seat %d people %d frame %d, replays %d (%d frames, deepest %d), drift %.1f, resyncs %d\n", i, net[i].status, net[i].seat, people(&net[i].live), net[i].livef, net[i].rollbacks, net[i].replayed, net[i].deepest, net[i].drift, net[i].resyncs);
        net_leave(&net[i]);
    }
}
