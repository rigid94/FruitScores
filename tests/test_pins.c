// test_pins.c - a game picked before the app was restarted: it is found again without its league's board, its start and
// both teams' scores are told, and one the server no longer has is forgotten.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "phone_desktop.h"
#include "fake_fetch.h"
extern long long test_wall; extern const char *test_pins; extern int test_toasts; extern char test_title[80];
#define START 1797540000LL
static int t; static void pass(int sec) { while (sec--) { test_wall = START + ++t; desktop_advance(1000); assert(!desktop_wait_jobs(5000)); desktop_advance(0); } }
int main(void) {
    fake[0] = (struct fake_game){0, "402", 25, 24, 0, 0, "pre", "STATUS_SCHEDULED", 0, "later", START + 900}; fake_n = 1;
    test_wall = START; test_pins = "0:402:1797540900 1:77:1797540900 3:55:1797400000";   // (the last is days old)
    desktop_start(); desktop_caps(PH_CAP_EXT | PH_CAP_ROWS | PH_CAP_SHOWN | PH_CAP_TOAST); desktop_phone(1, 0, 0); desktop_game(77, "01.002.001");
    pass(30); assert(fake_singles == 2 && !fake_boards); pass(800); printf("picked game, 14 minutes before it starts: %d requests\n", fake_asked); assert(fake_asked <= 5 && !test_toasts);
    pass(75); fake[0].state = "in"; fake[0].name = "STATUS_IN_PROGRESS"; fake[0].period = 1; fake[0].detail = "15:00 - 1st"; pass(45); assert(test_toasts == 1 && !strcmp(test_title, "Game on"));
    fake[0].hs = 3; pass(20); assert(test_toasts == 2 && !strcmp(test_title, "Chargers score 3")); fake[0].as = 7; pass(20); assert(test_toasts == 3 && !strcmp(test_title, "49ers score 7"));
    fake[0].state = "post"; fake[0].name = "STATUS_FINAL"; fake[0].detail = "Final"; pass(20); assert(test_toasts == 4 && !strcmp(test_title, "Final")); int n = fake_asked; pass(900); assert(fake_asked == n && test_toasts == 4);
    desktop_stop(); puts("test_pins: ok"); return 0;
}
