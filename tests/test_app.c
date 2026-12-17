// test_app.c - the whole app on a PC: FruitBasket's desktop phone (sdk/desktop), a made-up server (fake_fetch.c), a set
// clock and a made-up game whose shake calls are noted. Runs in build/host/run (the app writes shake.sig there).
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "phone_desktop.h"
#include "app_gen.h"
#include "fake_fetch.h"
#include "pace.h"

extern long long test_wall; extern int test_toasts; extern int test_toast_rc, test_popup_rc, test_popups; extern char test_popup[300]; extern unsigned long long test_feed; extern char test_title[80], test_body[200], test_opened[300];
enum { T_STATUS, T_SHOW, T_TEAMS, T_4 = 4, T_5, T_6, T_7, T_8, T_9 };
#define EQ(a, b) do { if (strcmp((a), (b))) { fprintf(stderr, "%s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); abort(); } } while (0)
#define HAS(a, b) do { if (!strstr((a), (b))) { fprintf(stderr, "%s:%d: \"%s\" lacks \"%s\"\n", __FILE__, __LINE__, (a), (b)); abort(); } } while (0)
static const struct desktop_screen *s;
#define START 1797540000LL   // 2026-12-17 20:40 UTC, 3:40 PM Eastern

// ---- the game: the shake function's code, and the calls made to it
static unsigned char code[16] = {0x55, 0x48, 0x89, 0xe5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
static int shakes; static uint64_t shake_ms, shake_strength;
static uint32_t feed_kinds = 0xffffffff; static uint8_t feed_toast = 1; static int feed_gone;   // the game's toast queue
static int g_read(uint64_t a, void *b, uint32_t n) {
    uint64_t q = 0x500000; if (a == 0x1000 && n == 8) { if (feed_gone) return -1; memcpy(b, &q, 8); return 0; }
    if (a == q + 0x14c4 && n == 4) { memcpy(b, &feed_kinds, 4); return 0; }
    if (a == q + 0x1464 + 12 && n == 1) { *(uint8_t *)b = feed_toast; return 0; }
    assert(a == 0x702F3B0 && n == 16); memcpy(b, code, 16); return 0; }
static int g_write(uint64_t a, const void *b, uint32_t n) { (void)a; (void)b; (void)n; abort(); }   // (it never writes to the game)
static int g_native(uint64_t fn, const uint64_t *a, int n, uint64_t r[3], unsigned fl) {
    assert(fn == 0x702F3B0 && n == 3 && a[0] == 0 && a[1] >= 50 && a[1] <= 1000 && a[2] >= 1 && a[2] <= 256 && fl & PHONE_NATIVE_ANY_TIME);
    shakes++; shake_ms = a[1]; shake_strength = a[2]; if (r) memset(r, 0, 24); return 0;
}

// ---- time: half-second ticks; and the requests of the last minute, never more than 12
static double clock_s; static double asked_at[20000]; static int asked_n;
static void pass(double sec) {
    for (int i = 0; i < (int)(sec * 2 + .5); i++) {
        int before = fake_asked; clock_s += .5; test_wall = START + (long long)clock_s;
        desktop_advance(500); assert(!desktop_wait_jobs(5000)); desktop_advance(0);
        for (int k = before; k < fake_asked; k++) asked_at[asked_n++] = clock_s;
        int n = 0; for (int k = asked_n - 1; k >= 0 && clock_s - asked_at[k] < 59.4; k--) n++;
        if (n > RATE_MAX) { fprintf(stderr, "%d requests in a minute at %.0f s\n", n, clock_s); abort(); }
    }
}
static void type(const char *text) { desktop_event(EV_FS_ADD); assert(desktop_keyboard()); assert(!desktop_keyboard_finish(PHONE_TEXT_OK, text)); desktop_advance(0); }
static int add(const char *text) { type(text); assert(s->page == 3 && s->row_count > 0); desktop_event(PHONE_EV_ROW(0)); return s->row_count; }
static void page(int p) { desktop_event(PHONE_EV_PAGE(p)); desktop_advance(0); }
static int row(const char *what) { for (int i = 0; i < s->row_count; i++) if (strstr(s->rows[i].title, what)) return i; fprintf(stderr, "no row \"%s\"\n", what); abort(); }

int main(void) {
    remove("shake.sig"); test_wall = START;
    desktop_start(); desktop_caps(PH_CAP_EXT | PH_CAP_ROWS | PH_CAP_SHOWN | PH_CAP_TOAST | PH_CAP_NATIVE); desktop_phone(1, 1, 1);
    desktop_game_calls((struct desktop_game_calls){g_read, g_write, g_native}); desktop_game(77, "01.002.001");
    s = desktop_screen(); desktop_advance(0);
    EQ(s->texts[T_SHOW], "My teams"); HAS(s->texts[T_STATUS], "Add the teams you follow"); assert(!s->row_count);
    pass(30); assert(!fake_asked);                                  // no teams: nothing is asked

    fake[0] = (struct fake_game){0, "401", 1, 18, 0, 0, "pre", "STATUS_SCHEDULED", 0, "12/17 - 4:00 PM EST", START + 1200};   // Falcons at Saints, 4:00 PM
    fake[1] = (struct fake_game){0, "402", 25, 24, 3, 0, "in", "STATUS_IN_PROGRESS", 1, "9:00 - 1st", START - 600};           // 49ers at Chargers
    fake[2] = (struct fake_game){1, "403", 27, 2, 60, 58, "in", "STATUS_HALFTIME", 2, "Halftime", START - 3600};             // Wizards at Celtics
    fake[3] = (struct fake_game){7, "404", 366, 384, 0, 1, "in", "STATUS_SECOND_HALF", 2, "71'", START - 5000};              // Sunderland at Crystal Palace
    fake_n = 4;

    // a league's board
    desktop_event(EV_FS_SHOW); EQ(s->texts[T_SHOW], "NFL"); EQ(s->texts[T_STATUS], "Looking..."); desktop_event(EV_FS_SHOW); desktop_event(PHONE_EV_LEFT | EV_FS_SHOW);
    pass(2); assert(fake_asked == 1); EQ(fake_last, "/apis/site/v2/sports/football/nfl/scoreboard");      // (going past the NBA asked nothing)
    assert(s->row_count == 2); EQ(s->rows[0].title, "49ers 3 - 0 Chargers"); EQ(s->rows[0].subtitle, "9:00 - 1st"); assert(s->rows[0].icon == 1);
    EQ(s->rows[1].title, "Falcons at Saints"); EQ(s->rows[1].subtitle, "4:00 PM"); assert(s->rows[1].icon == 2); EQ(s->texts[T_STATUS], "2 games."); assert(!s->ints[2]);
    pass(60); assert(fake_asked >= 2 && fake_asked <= 4);           // it has a live game: a look every 30 s

    // finding and following
    page(1); HAS(s->texts[T_TEAMS], "No teams yet");
    type("  ~fal~  "); assert(s->page == 3 && !strstr(s->texts[T_TEAMS], "~")); type("zzz"); EQ(s->texts[T_TEAMS], "No team matches \"zzz\"."); assert(!s->row_count);
    add("falcons"); EQ(s->rows[0].title, "Atlanta Falcons"); EQ(s->rows[0].subtitle, "NFL"); assert(s->rows[0].icon == 7);
    desktop_event(PHONE_EV_ROW(0)); assert(s->rows[0].icon == 8); desktop_event(PHONE_EV_ROW(0)); assert(s->rows[0].icon == 7);
    add("wizards"); add("crystal palace");
    page(1); assert(s->row_count == 3); HAS(s->texts[T_TEAMS], "You follow 3 of 20"); EQ(s->rows[2].title, "Crystal Palace");
    desktop_event(PHONE_EV_ROW(2)); assert(s->row_count == 3 && s->rows[2].icon == 8); desktop_event(PHONE_EV_ROW(2)); assert(s->rows[2].icon == 7);   // a slip, undone
    page(0); desktop_event(PHONE_EV_LEFT | EV_FS_SHOW); EQ(s->texts[T_SHOW], "My teams"); pass(10);
    assert(s->row_count == 3); EQ(s->rows[row("Falcons")].subtitle, "4:00 PM - NFL"); EQ(s->rows[row("Wizards")].title, "Wizards 60 - 58 Celtics"); EQ(s->rows[row("Crystal")].title, "Crystal Palace 1 - 0 Sunderland");
    assert(!test_toasts);                                           // what was so already isn't told

    // the shake isn't set up: the toast comes all the same
    page(2); EQ(s->texts[T_4], "On"); EQ(s->texts[T_5], "Not set up"); desktop_trigger("probetoast"); pass(1); assert(test_toasts == 1 && !shakes);
    desktop_trigger("probebuzz"); pass(1); assert(shakes == 1 && shake_ms == 500 && shake_strength == 120); page(2); EQ(s->texts[T_5], "Medium");
    desktop_event(EV_FS_BUZZ); pass(1); EQ(s->texts[T_5], "Strong"); assert(shakes == 2 && shake_ms == 150 && shake_strength == 170);
    desktop_event(PHONE_EV_LEFT | EV_FS_BUZZ); pass(1); EQ(s->texts[T_5], "Medium");
    desktop_event(EV_FS_CLOCK); EQ(s->texts[T_8], "24-hour"); desktop_event(EV_FS_CLOCK); desktop_event(PHONE_EV_LEFT | EV_FS_ZONE); EQ(s->texts[T_9], "Central Europe"); desktop_event(EV_FS_ZONE); EQ(s->texts[T_9], "Eastern");

    // the phone put away: the game goes on, and so do the looks
    desktop_phone(1, 0, 0); shakes = 0; test_toasts = 0; fake_singles = 0;
    fake[3].hs = 2; fake[3].detail = "75'"; pass(30); assert(test_toasts == 1 && shakes == 1 && shake_ms == 500 && shake_strength == 120); EQ(test_title, "Goal: Crystal Palace"); EQ(test_body, "Crystal Palace 2 - 0 Sunderland (75')");
    pass(60); assert(test_toasts == 1); fake[3].as = 1; pass(30); assert(test_toasts == 1);                                   // the other team's goal
    fake[2].period = 3; fake[2].name = "STATUS_IN_PROGRESS"; fake[2].as = 75; fake[2].hs = 80; pass(30); assert(test_toasts == 1);   // baskets
    fake[2].name = "STATUS_END_PERIOD"; fake[2].detail = "End of 3rd"; pass(30); assert(test_toasts == 2 && shake_ms == 150); EQ(test_title, "End of 3rd");
    // at its time the Falcons' game is looked at, and its start told within a minute
    { double left = 1200 - clock_s; assert(left > 100); pass(left - 5); } int before = test_toasts; fake[0].state = "in"; fake[0].name = "STATUS_IN_PROGRESS"; fake[0].period = 1; fake[0].detail = "15:00 - 1st"; pass(60); assert(test_toasts == before + 1); EQ(test_title, "Game on"); EQ(test_body, "Falcons at Saints");
    fake[0].as = 7; fake[0].detail = "9:31 - 1st"; pass(30); assert(test_toasts == before + 2); EQ(test_title, "Falcons score 7");
    // the same code no longer there: toasts only, the game isn't called
    shakes = 0; code[9] ^= 1; fake[0].as = 10; pass(30); assert(test_toasts == before + 3 && !shakes); code[9] ^= 1; fake[0].as = 13; pass(30); assert(shakes == 1);
    desktop_game(78, "01.003.000"); shakes = 0; fake[0].as = 14; pass(30); assert(test_toasts == before + 5 && !shakes);       // another build of the game
    // no game running: nobody to tell, nothing is asked; afterwards nothing old is told
    desktop_game(0, ""); pass(5); int asked = fake_asked; fake[0].as = 21; pass(1000); assert(fake_asked == asked);
    desktop_game(79, "01.002.001"); before = test_toasts; pass(40); assert(test_toasts == before); fake[0].as = 24; pass(30); assert(test_toasts == before + 1); EQ(test_title, "Falcons score 3");

    // the Game page, and its own switch
    desktop_phone(1, 1, 1); page(0); pass(1); desktop_event(PHONE_EV_ROW(row("Falcons"))); desktop_advance(0); assert(s->page == 4);
    EQ(s->texts[T_4], "Falcons  24~n~Saints  0"); EQ(s->texts[T_5], "9:31 - 1st"); HAS(s->texts[T_6], "ATL - NO by period:~n~1st  24 - 0"); EQ(s->texts[T_7], "Atlanta Falcons at New Orleans Saints~n~NFL~n~The Place"); EQ(s->texts[T_8], "On");
    desktop_event(EV_FS_PAGE); EQ(test_opened, "https://www.espn.com/nfl/game/_/gameId/401");
    before = test_toasts; desktop_event(EV_FS_MUTE); EQ(s->texts[T_8], "Off"); fake[0].as = 31; pass(30); assert(test_toasts == before); HAS(s->texts[T_4], "Falcons  31"); desktop_event(EV_FS_MUTE); EQ(s->texts[T_8], "On");
    fake[0].state = "post"; fake[0].name = "STATUS_FINAL"; fake[0].detail = "Final"; pass(30); assert(test_toasts == before + 1); EQ(test_title, "Final"); EQ(test_body, "Falcons 31 - 0 Saints"); EQ(s->texts[T_5], "Final");

    desktop_event(EV_FS_MUTE); EQ(s->texts[T_8], "Game is over");

    // a game of two teams nobody follows: alerts for it alone, both teams' scores; in My teams too; and off again
    page(0); desktop_event(EV_FS_SHOW); pass(3); EQ(s->texts[T_SHOW], "NFL"); assert(s->rows[row("49ers")].icon == 1); desktop_event(PHONE_EV_ROW(row("49ers"))); desktop_advance(0); EQ(s->texts[T_8], "Off");
    before = test_toasts; fake[1].as = 6; pass(40); assert(test_toasts == before);
    desktop_event(EV_FS_MUTE); EQ(s->texts[T_8], "On"); desktop_phone(1, 0, 0); pass(5); fake[1].as = 9; pass(30); assert(test_toasts == before + 1); EQ(test_title, "49ers score 3");
    fake[1].hs = 7; pass(30); assert(test_toasts == before + 2); EQ(test_title, "Chargers score 7");
    desktop_phone(1, 1, 1); page(0); pass(2); assert(s->rows[row("49ers")].icon == 4); desktop_event(PHONE_EV_LEFT | EV_FS_SHOW); EQ(s->texts[T_SHOW], "My teams"); assert(s->row_count == 4);
    desktop_event(PHONE_EV_ROW(row("49ers"))); desktop_advance(0); desktop_event(EV_FS_MUTE); EQ(s->texts[T_8], "Off"); page(0); assert(s->row_count == 3); fake[1].as = 12; pass(40); assert(test_toasts == before + 2);

    // the server says no, or can't be reached, or talks nonsense: fewer and fewer requests, the reason on screen, and back
    page(0); fake_status = 429; asked = fake_asked; pass(600); HAS(s->texts[T_STATUS], "too many requests"); assert(fake_asked - asked <= 6 && fake_asked > asked); assert(s->row_count == 3);
    fake_status = 0; fake_down = 1; pass(900); HAS(s->texts[T_STATUS], "Couldn't reach the scores: couldn't connect."); fake_down = 0; fake_junk = 1; pass(900); HAS(s->texts[T_STATUS], "couldn't be read");
    fake_junk = 0; pass(901); HAS(s->texts[T_STATUS], "of your games");
    fake_down = 1; pass(1500); fake_down = 0; pass(125); HAS(s->texts[T_STATUS], "of your games");   // the network is back: seen within 2 minutes

    // many games at once: 20 teams' games on, and the limit holds (pass() checks every minute)
    static char ids[20][8]; static const int T[] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 19, 20};
    for (int i = 0; i < 17; i++) { snprintf(ids[i], 8, "5%02d", i); fake[fake_n++] = (struct fake_game){0, ids[i], T[i], T[(i + 1) % 17], 0, 0, "in", "STATUS_IN_PROGRESS", 1, "5:00 - 1st", START}; }
    page(1); for (int i = 0; i < 17; i++) add(team_by_id(0, T[i])->name);
    page(1); assert(s->row_count == 20); type("eagles"); HAS(s->texts[T_TEAMS], "as many as fit"); int r0 = s->rows[0].icon; desktop_event(PHONE_EV_ROW(0)); assert(s->rows[0].icon == 8 && r0 == 8);
    desktop_phone(1, 0, 0); pass(300); before = test_toasts; for (int i = 4; i < fake_n; i++) fake[i].as = 7;
    asked = fake_asked; pass(150); printf("20 teams: %d requests in 150 s, %d alerts\n", fake_asked - asked, test_toasts - before); assert(fake_asked - asked <= 30 && test_toasts - before >= 15);

    // toasts and the PS5's popup: one or the other
    { int tn = test_toasts; shakes = 0; test_feed = 0x1000; desktop_game(80, "01.002.001"); pass(1);
      desktop_trigger("probetoast"); pass(1); assert(test_toasts == tn + 1 && !test_popups && shakes == 1);                       // shown: a toast
      feed_kinds = 0xffffe2f8; feed_toast = 0; desktop_trigger("probetoast"); pass(1); assert(test_toasts == tn + 1 && test_popups == 1 && shakes == 2); EQ(test_popup, "Falcons score 7: Falcons 14 - 10 Saints (3:44 - 2nd)");   // held back: the popup
      test_popup_rc = -2; desktop_trigger("probetoast"); pass(2); assert(test_popups == 1); feed_kinds = 0xffffffff; feed_toast = 1; test_popup_rc = 0; pass(1); assert(test_popups == 2 && test_toasts == tn + 1);   // it waits its turn, and stays a popup
      feed_kinds = 0xffffe2f8; desktop_trigger("probetoast"); pass(1); assert(test_toasts == tn + 2 && test_popups == 2);         // one sign alone isn't enough
      feed_toast = 0; feed_gone = 1; desktop_trigger("probetoast"); pass(1); assert(test_toasts == tn + 3 && test_popups == 2); feed_gone = 0; feed_kinds = 0xffffffff; feed_toast = 1;
      test_toast_rc = PHONE_TOAST_LIMITED; desktop_trigger("probetoast"); pass(3); assert(test_toasts == tn + 3 && test_popups == 2); test_toast_rc = 0; pass(1); assert(test_toasts == tn + 4);   // another app's toast first
      test_toast_rc = PHONE_TOAST_OFF; desktop_trigger("probetoast"); pass(1); assert(test_popups == 3 && test_toasts == tn + 4); // game notifications are off
      test_toast_rc = PHONE_TOAST_BUSY; shakes = 0; desktop_trigger("probetoast"); pass(40); test_toast_rc = 0; pass(5); assert(test_toasts == tn + 4 && test_popups == 3 && !shakes); }   // too old: dropped

    // alerts off: nothing is asked with the phone away
    desktop_phone(1, 1, 1); page(2); desktop_event(EV_FS_ALERTS); EQ(s->texts[T_4], "Off"); desktop_phone(1, 0, 0); pass(1); asked = fake_asked; pass(120); assert(fake_asked == asked); desktop_event(EV_FS_ALERTS);

    // made-up games, and the made-up game's alerts (an old answer in the middle of it must stay quiet)
    desktop_phone(1, 1, 1); page(0); desktop_trigger("sample"); desktop_advance(0); assert(s->row_count == 6); EQ(s->rows[0].title, "Oranges 14 - 10 Lemons"); EQ(s->rows[2].title, "Pears 2 - 1 Plums"); EQ(s->rows[3].title, "Figs at Dates");
    desktop_event(PHONE_EV_ROW(1)); desktop_advance(0); assert(s->page == 4); HAS(s->texts[T_4], "Grapes  88"); test_opened[0] = 0; desktop_event(EV_FS_PAGE); assert(!test_opened[0]); desktop_event(EV_FS_MUTE); EQ(s->texts[T_8], "Off");
    asked = fake_asked; fake_n = 0; page(0); desktop_event(EV_FS_REFRESH); pass(60); assert(fake_asked - asked >= 8);              // (games gone from the server: no waiting)
    desktop_phone(1, 0, 0); pass(5); before = test_toasts; desktop_trigger("replay"); pass(70); printf("replay: %d alerts\n", test_toasts - before); assert(test_toasts - before == 5); EQ(test_title, "Final");
    desktop_stop(); puts("test_app: ok"); return 0;
}
