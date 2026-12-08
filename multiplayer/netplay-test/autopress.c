// Runs on a Miyoo: autopress PID
// Presses the D-pad, A and B by itself while process PID (RetroArch) is alive.
// One button changes every 100 ms, in Gray code order, so the log shows which press is which.
#include <fcntl.h>
#include <linux/input.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const int keys[6] = { KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_SPACE, KEY_LEFTCTRL };

static void set(int fd, int key, int down) {
    struct input_event e[2];
    memset(e, 0, sizeof e);
    e[0].type = EV_KEY; e[0].code = key; e[0].value = down;
    e[1].type = EV_SYN;
    if (write(fd, e, sizeof e) < 0) _exit(1);
}

int main(int argc, char **argv) {
    pid_t pid = argc > 1 ? atoi(argv[1]) : 0;
    int fd = open("/dev/input/event0", O_WRONLY);
    if (pid < 2 || fd < 0) return 1;
    for (int i = 1, old = 0; kill(pid, 0) == 0; i = (i + 1) % 64) {
        int g = i ^ i >> 1, d = g ^ old, b = 0;
        while (!(d >> b & 1)) b++;
        set(fd, keys[b], g >> b & 1);
        old = g;
        usleep(100000);
    }
    for (int b = 0; b < 6; b++) set(fd, keys[b], 0);
    return 0;
}
