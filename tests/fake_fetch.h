// fake_fetch.h - the PC test's stand-in for fetch.c: a made-up server whose games the test moves along.
#pragma once
struct fake_game { int league; const char *id; int away, home, as, hs; const char *state, *name; int period; const char *detail; long long start; };   // state: "pre", "in", "post"
extern struct fake_game fake[64]; extern int fake_n;
extern int fake_asked, fake_boards, fake_singles;   // requests so far: all, boards, single games
extern char fake_last[300];      // the last address
extern int fake_status;          // not 0: every request is answered with this HTTP status
extern int fake_down;            // 1: every request fails (no network)
extern int fake_junk;            // 1: every answer is a web page
