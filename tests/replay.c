// replay.c - `make replay`: the app's PC build, phone put away, on a recording served by tools/replay.py (port 8099).
// replay RECORDING SPEED "0:24 1:2" (the followed teams, group:id). Prints every alert with the recording's time.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "phone_desktop.h"
#include "fetch.h"
extern long long test_wall; extern const char *test_teams; extern int test_toasts; extern char test_title[80], test_body[200];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
int main(int argc, char **argv) {
    if (argc < 4) { fputs("replay RECORDING SPEED TEAMS\n", stderr); return 2; }
    double t0 = 0, t1 = 0, speed = atof(argv[2]); char *line = NULL; size_t cap = 0; FILE *f = fopen(argv[1], "r"); if (!f) { perror(argv[1]); return 1; }
    while (getline(&line, &cap, f) > 0) { double t; if (sscanf(line, "{\"t\": %lf", &t) == 1) { if (!t0) t0 = t; t1 = t; } }
    fclose(f); free(line); assert(t0 > 0 && speed > 0);
    fetch_endpoint("127.0.0.1", 8099, 0); test_teams = argv[3]; test_wall = (long long)t0;
    desktop_start(); desktop_caps(PH_CAP_EXT | PH_CAP_ROWS | PH_CAP_SHOWN | PH_CAP_TOAST); desktop_phone(1, 0, 0); desktop_game(77, "01.002.001");
    double s0 = now(), last = 0; int seen = 0;
    for (;;) {
        double at = (now() - s0) * speed; if (at > t1 - t0 + 60) break;
        test_wall = (long long)(t0 + at); desktop_advance((unsigned)((at - last) * 1000)); last = at;
        if (test_toasts != seen) { seen = test_toasts; time_t w = (time_t)test_wall; char c[16]; strftime(c, sizeof c, "%H:%M:%S", gmtime(&w)); printf("ALERT %s UTC  %s: %s\n", c, test_title, test_body); fflush(stdout); }
        usleep(20000);
    }
    desktop_stop(); printf("replay: %d alerts in %.0f minutes\n", seen, (t1 - t0) / 60); return 0;
}
