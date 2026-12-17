// pace.h - what to ask the server for next, and when: never more than RATE_MAX requests a minute, whatever is on.
// No phone, no network: tests/test_parts.c.
#pragma once
#include "source.h"

#define RATE_MAX 12            // requests in any 60 seconds (two of them kept for what the player asks for)
#define RATE_SPARE 2
#define LIVE_S 15.0            // a live game is looked at this often (less often when more than two are on)
#define LATE_S 30.0            // a game that should have started but hasn't
#define BOARD_S 600.0          // the boards of the leagues with a followed team
#define VIEW_S 30.0            // the board on the phone's screen, while it has a live game
#define GIVE_UP_S (6 * 3600)   // a game still "not started" this long after its time is left to the board

struct rate { double at[RATE_MAX]; int i, n; double hold; };
static int rate_left(const struct rate *r, double now) {
    if (now < r->hold) return 0;
    int used = 0; for (int i = 0; i < r->n; i++) if (now - r->at[i] < 60.0) used++;
    return RATE_MAX - used;
}
static void rate_used(struct rate *r, double now) { r->at[r->i] = now; r->i = (r->i + 1) % RATE_MAX; if (r->n < RATE_MAX) r->n++; }
// The server said no (429, 403, 5xx) or couldn't be reached: `fails` in a row -> wait 30 s, 1, 2, 4 ... 15 minutes.
static void rate_back_off(struct rate *r, double now, int fails) { double s = 30; while (--fails > 0 && s < 900) s *= 2; r->hold = now + (s > 900 ? 900 : s); }

// How long to wait between two looks at a game; < 0: no need to look at it on its own.
static double game_every(const struct game *g, long long wall, int live) {
    if (g->state == G_LIVE) { double s = live * 60.0 / (RATE_MAX - RATE_SPARE); return s > LIVE_S ? s : LIVE_S; }
    if (g->state == G_PRE && g->time_known && g->start && wall >= g->start && wall < g->start + GIVE_UP_S) return LATE_S;
    return -1;
}
