// FruitScores: live scores on the phone. While the game runs, the app looks at the games of the teams the player follows
// and tells when one scores: the game's toast and a shake of the controller.
// source.h reads the scores (ESPN's site feed), alerts.h decides what to tell, pace.h how often to ask, buzz.c shakes.
// Texts, ints, pages and icons: see layout.py. Requests and shakes run on the SDK's two workers, one request at a time.
// Test triggers (empty files in the app's folder): "probe" looks at the boards now and logs how it went, "sample" shows
// made-up games, "replay" plays a made-up game's scores as alerts (no network), "probetoast" shows a toast, "probebuzz"
// notes the code of the game's shake function (shake.sig; without it nothing shakes) and then shakes once.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "phone.h"
#include "proto.h"
#include "app_gen.h"
#include "follow.h"
#include "pace.h"
#include "when.h"
#include "fetch.h"
#include "buzz.h"

enum { T_STATUS, T_SHOW, T_TEAMS, T_SCORE = 4, T_AT, T_BY, T_INFO, T_MUTE };
enum { T_ALERTS = 4, T_BUZZ, T_OPP, T_EDGES, T_CLOCK, T_ZONE };
enum { I_MORE = 2 };
enum { PAGE_SCORES, PAGE_TEAMS, PAGE_SETTINGS, PAGE_FIND, PAGE_GAME };
enum { IC_LIVE = 1, IC_SOON, IC_OVER, IC_LIVE_STAR, IC_SOON_STAR, IC_OVER_STAR, IC_STAR, IC_PLUS };
enum { MINE = -1 };              // `view`: the followed teams' games; else a league
#define ROWS PHONE_ROWS_MAX
#define MAX_GAMES 240            // one board (a college basketball Saturday is about 170)
#define MAX_TRACK 40             // games of followed teams
#define MAX_TOASTS 8
#define FORGET_S 900.0           // a game not looked at for this long: what happened meanwhile isn't told
static const int STRENGTH[] = {0, 80, 120, 170};   // of 256 (full is far too strong in the hand, FruityMusic found)
static const char *const STRENGTH_NAME[] = {"Off", "Light", "Medium", "Strong"};

struct track { struct game g; struct watch w; int muted; double due, looked; };
struct req { int league; char id[24]; };   // id "": the league's board
struct res { int net, status, n; struct game *g; char why[200]; };
struct toast { char title[80], body[200]; int pattern, popup; double until, next; };   // popup: it goes there, not to a toast

// everything here belongs to the main loop (app_init, app_tick, app_event and the jobs' done callbacks)
static struct follow follow; static struct pins pins;
static struct track track[MAX_TRACK]; static int ntrack;
static int view = MINE, first, page, dirty = 1, sample;
static struct game *board; static int nboard, board_league = -2; static double board_at;   // the viewed league's board
static double board_due[LEAGUES_N], view_due = -1; static int view_wanted;
static struct game shown; static int have_shown; static double shown_due;                    // the Game page's
static int found[ROWS], nfound, nfound_all; static char typed[64];
static struct game mine[MAX_TRACK]; static struct follow listed;                             // what the rows on screen are
static struct rate rate; static int busy, fails;
static char status[300];        // why there are no scores; "": there are
static int alerts_on = 1, strength = 2, opponent, edges = 1, h24, zone;
static struct toast toasts[MAX_TOASTS]; static int ntoasts;
static double tick_now, paint_t; static int asking;
static int replay_step = -1; static double replay_due; static struct watch replay_watch;
static int buzzes_out, buzz_note = -1;

#ifdef FB_TEST   // the PC test sets the clock and reads what the app did
long long test_wall; const char *test_teams, *test_pins; int test_toasts; char test_title[80], test_body[200], test_opened[300];
static long long wall(void) { return test_wall; }
int test_toast_rc, test_popup_rc, test_popups; char test_popup[300]; unsigned long long test_feed;   // what the host and the PS5 answer; where FEED_MGR is
static int TOAST(const char *t, const char *b) { if (!test_toast_rc) { test_toasts++; snprintf(test_title, sizeof test_title, "%s", t); snprintf(test_body, sizeof test_body, "%s", b); } return test_toast_rc; }
static int NOTIFY(const char *m) { if (!test_popup_rc) { test_popups++; snprintf(test_popup, sizeof test_popup, "%s", m); } return test_popup_rc; }
static uint64_t SYM(const char *n) { return !strcmp(n, "FEED_MGR") ? test_feed : 0; }
static int SYMS_READY(void) { return 1; }
#else
static long long wall(void) { return (long long)time(NULL); }
#define TOAST phone_toast
#define NOTIFY phone_notify
#define SYM phone_sym
#define SYMS_READY phone_syms_ready
#endif

// ---- settings
static void save_follow(void) { char t[256]; follow_text(t, sizeof t, &follow); if (phone_pref_set_text("teams", t)) phone_log("the teams couldn't be saved"); phone_pref_save(); }
static void save_pins(void) { char t[256]; pin_text(t, sizeof t, &pins); if (phone_pref_set_text("games", t)) phone_log("the picked games couldn't be saved"); phone_pref_save(); }
static int pref_in(const char *key, int fallback, int max) { int v = phone_pref_int(key, fallback); return v < 0 || v > max ? fallback : v; }

// ---- toasts and shakes
struct buzz_job { int pattern, strength, learn, e; char why[160]; };
static void *buzz_work(void *arg) {
    struct buzz_job *b = arg; b->e = BUZZ_OK;
    if (b->learn) { b->e = buzz_learn(b->why, sizeof b->why); phone_log("shake: %s", b->why); }
    if (!b->e) b->e = buzz(b->pattern, b->strength, b->why, sizeof b->why);
    return NULL;
}
static void buzz_done(void *r, int st, void *arg) {
    (void)r; struct buzz_job *b = arg; buzzes_out--;
    if (st == PHONE_JOB_DONE) { if (b->e) phone_log("no shake: %s", b->why); else if (buzz_note) phone_log("shake: done"); buzz_note = b->e; dirty = 1; }
    free(b);
}
static void shake(int pattern, int learn) {
    if ((!strength && !learn) || buzzes_out >= 3) return;
    struct buzz_job *b = calloc(1, sizeof *b); if (!b) return;
    b->pattern = pattern; b->strength = STRENGTH[strength ? strength : 2]; b->learn = learn;
    if (phone_job(buzz_work, b, buzz_done) > 0) buzzes_out++; else free(b);
}
static void tell(const char *title, const char *body, int pattern) {
    if (ntoasts == MAX_TOASTS) { memmove(toasts, toasts + 1, sizeof toasts[0] * (MAX_TOASTS - 1)); ntoasts--; }   // (the oldest goes)
    struct toast *t = &toasts[ntoasts++]; snprintf(t->title, sizeof t->title, "%s", title); snprintf(t->body, sizeof t->body, "%s", body);
    t->pattern = pattern; t->popup = 0; t->next = 0; t->until = tick_now + 30;   // (the game takes one toast every 2 seconds, from every app together)
}
// true: the game is holding its toasts back: while it hides its own display (watching the TV, for one) it takes them, draws
// none, and plays them all afterwards. The sign is FruitDabs' find (recorded on 01.002.001): its queue (FEED_MGR) has a
// word of the kinds it shows now, a bit each, at +0x14c4, and the same as a byte each from +0x1464; a toast is kind 12.
// Both have to say it; anything unreadable is "no". Read only.
#define TOAST_KIND 12
static uint64_t feed_addr;   // the address of the pointer to the queue in this game, 0: not known (yet)
static int toasts_held(void) {
    uint64_t q = 0; uint32_t kinds = 0; uint8_t shown_now = 1;
    if (!feed_addr && SYMS_READY()) feed_addr = SYM("FEED_MGR");
    if (!feed_addr || phone_game_read(feed_addr, &q, sizeof q) || !q) return 0;
    if (phone_game_read(q + 0x14c4, &kinds, sizeof kinds) || phone_game_read(q + 0x1464 + TOAST_KIND, &shown_now, 1)) return 0;
    return !(kinds >> TOAST_KIND & 1) && !shown_now;
}
// The game's toast, or the PS5's own popup when a toast wouldn't be seen; never both. 1: said. 0: the place it goes to is
// taken just now (a toast every 2 seconds from all apps together, a popup every 3 from this one), ask again shortly.
static int toast_send(struct toast *t) {
    if (!t->popup && toasts_held()) { t->popup = 1; phone_log("alert: %s (no toast: the game holds them back now)", t->title); }
    if (!t->popup) {
        int r = phone_toasts_supported() ? TOAST(t->title, t->body) : PHONE_TOAST_OFF;
        if (r == PHONE_TOAST_LIMITED || r == PHONE_TOAST_BUSY) return 0;
        if (!r) { phone_log("alert: %s: %s (toast)", t->title, t->body); return 1; }
        t->popup = 1;                                            // (FruitBasket shows no toasts)
    }
    char m[300]; snprintf(m, sizeof m, "%s: %s", t->title, t->body);
    int r = NOTIFY(m); if (r == -2) return 0;
    phone_log("alert: %s (PS5 popup%s)", m, r ? " failed" : ""); return 1;
}
static void toast_tick(void) {
    if (!ntoasts || tick_now < toasts[0].next) return;
    struct toast *t = &toasts[0]; int late = tick_now > t->until;
    if (late) phone_log("alert: %s: %s (dropped: nowhere to show it)", t->title, t->body);
    else if (!toast_send(t)) { t->next = tick_now + .5; return; }
    if (!late) shake(t->pattern, 0);
    ntoasts--; memmove(toasts, toasts + 1, sizeof toasts[0] * (size_t)ntoasts);
}
static void tell_alert(const struct alert *a) { tell(a->title, a->body, a->what & A_FINAL ? BUZZ_DOUBLE : a->what & A_SCORE ? BUZZ_LONG : BUZZ_SHORT); }

// ---- the games of followed teams, and the picked ones
static int pinned(const struct game *g) { return !sample && pin_at(&pins, g->league, g->id) >= 0; }
static int want_bits(const struct game *g) { int b = follow_bits(&follow, g); return b ? b : pinned(g) ? F_AWAY | F_HOME : 0; }   // (a picked game: both teams' scores)
static double every_of(const struct game *g, int live) {   // a picked game may be in a league whose board nobody asks for
    double e = game_every(g, wall(), live), left = (double)(g->start - wall()); if (e >= 0 || g->state != G_PRE || !pinned(g)) return e;
    return g->time_known && left > 0 && left < BOARD_S ? left : BOARD_S;   // (and at its start)
}
static struct track *track_of(int league, const char *id) {
    for (int i = 0; i < ntrack; i++) if (track[i].g.league == league && !strcmp(track[i].g.id, id)) return &track[i];
    return NULL;
}
static void track_drop(int i) { ntrack--; memmove(&track[i], &track[i + 1], sizeof track[0] * (size_t)(ntrack - i)); }
static int live_count(void) { int n = 0; for (int i = 0; i < ntrack; i++) n += track[i].g.state == G_LIVE; return n; }
static void track_look(const struct game *g) {   // one more look at a game
    int bits = want_bits(g); struct track *t = track_of(g->league, g->id);
    if (!bits) { if (t) track_drop((int)(t - track)); return; }
    if (!t) {
        if (ntrack == MAX_TRACK) {   // the one that matters least goes: one that is over, else the last to start
            int k = -1;
            for (int i = 0; i < ntrack; i++) {
                if (track[i].g.state == G_LIVE || pinned(&track[i].g)) continue;
                if (k < 0 || (track[k].g.state == G_PRE && (track[i].g.state != G_PRE || track[i].g.start > track[k].g.start))) k = i;
            }
            if (k < 0 || (track[k].g.state == G_PRE && g->state != G_LIVE && !pinned(g) && g->start >= track[k].g.start)) return;
            track_drop(k);
        }
        t = &track[ntrack++]; memset(t, 0, sizeof *t);
    }
    if (t->w.have && tick_now - t->looked > FORGET_S) t->w.have = 0;
    struct alert_opts o = {opponent, edges}; struct alert a;
    if (alert_step(&t->w, g, bits, &o, tick_now, &a) && alerts_on && !t->muted) tell_alert(&a);
    t->g = *g; t->looked = tick_now; dirty = 1;
    double every = every_of(g, live_count()); t->due = every < 0 ? 0 : tick_now + every;
}

// ---- requests
static void *work(void *arg) {
    struct req *q = arg; struct res *r = calloc(1, sizeof *r); if (!r) return NULL;
    char path[200], *body = NULL; size_t n = 0;
    if (q->id[0]) game_path(path, sizeof path, q->league, q->id); else board_path(path, sizeof path, q->league);
    r->net = fetch(path, &body, &n, &r->status, r->why, sizeof r->why); r->n = -1;
    if (!r->net && r->status == 200) {
        int max = q->id[0] ? 1 : MAX_GAMES; r->g = malloc(sizeof *r->g * (size_t)max);
        if (r->g) r->n = q->id[0] ? (parse_game(body, q->league, r->g) ? -1 : 1) : parse_board(body, q->league, r->g, max);
        if (r->n < 0) { free(r->g); r->g = NULL; }
    }
    free(body); return r;
}
static void failure_text(char *out, size_t cap, const struct res *r) {
    if (!r) snprintf(out, cap, "Out of memory.");
    else if (r->net) snprintf(out, cap, "Couldn't reach the scores: %s.", net_strerror(r->net));
    else if (r->status == 429) snprintf(out, cap, "The scores' server says too many requests. Trying again in a while.");
    else if (r->status != 200) snprintf(out, cap, "Scores aren't available right now (the server answered %d).", r->status);
    else snprintf(out, cap, "Scores aren't available: the answer couldn't be read.");
}
static int state_order(const struct game *g) { return g->state == G_LIVE ? 0 : g->state == G_PRE ? 1 : g->state == G_POST ? 2 : 3; }
static int by_state(const void *a, const void *b) {   // live first, then what comes next, then what is over
    const struct game *x = a, *y = b; int d = state_order(x) - state_order(y); if (d) return d;
    if (x->start != y->start) return x->start < y->start ? -1 : 1;
    return strcmp(x->id, y->id);
}
static void take_board(int league, struct res *r) {
    phone_log("board %s: %d games", LEAGUES[league].key, r->n);
    for (int i = 0; i < r->n; i++) track_look(&r->g[i]);
    for (int i = ntrack - 1; i >= 0; i--) {   // games gone from the board: kept only while they are being played
        int on = 0; if (track[i].g.league != league || track[i].g.state == G_LIVE || pinned(&track[i].g)) continue;
        for (int k = 0; k < r->n && !on; k++) on = !strcmp(r->g[k].id, track[i].g.id);
        if (!on) track_drop(i);
    }
    for (int i = 0; have_shown && i < r->n; i++) if (shown.league == league && !strcmp(shown.id, r->g[i].id)) shown = r->g[i];
    if (view == league && !sample) {
        qsort(r->g, (size_t)r->n, sizeof *r->g, by_state);
        free(board); board = r->g; nboard = r->n; board_league = league; board_at = tick_now; r->g = NULL;
        if (first >= nboard) first = 0;
    }
}
static void done(void *result, int st, void *arg) {
    struct req *q = arg; struct res *r = result; busy = 0;
    if (st == PHONE_JOB_DONE) {
        dirty = 1;
        if (r && r->g) {
            if (fails) phone_log("scores are back after %d failed requests", fails);
            fails = 0; status[0] = 0;
            if (!q->id[0]) take_board(q->league, r);
            else {
                if (have_shown && shown.league == q->league && !strcmp(shown.id, q->id)) shown = r->g[0];
                track_look(&r->g[0]);
            }
        } else if (r && !r->net && r->status == 404 && q->id[0]) {   // this game is gone; the rest goes on
            struct track *t = track_of(q->league, q->id); if (t) track_drop((int)(t - track));
            int p = pin_at(&pins, q->league, q->id); if (p >= 0) { pin_drop(&pins, p); save_pins(); }
            if (have_shown && shown.league == q->league && !strcmp(shown.id, q->id)) shown.state = G_OFF;
            phone_log("game %s isn't there any more", q->id);
        } else {
            fails++; rate_back_off(&rate, tick_now, r && r->net && fails > 3 ? 3 : fails);   // (no network: every 2 minutes at least)
            failure_text(status, sizeof status, r);
            phone_log("request failed (%d in a row): %s %s: net %d, HTTP %d %s", fails, LEAGUES[q->league].key, q->id[0] ? q->id : "board", r ? r->net : 0, r ? r->status : 0, r ? r->why : "");
            if (!q->id[0]) { board_due[q->league] = tick_now + 60; if (view == q->league) { view_wanted = 1; view_due = tick_now; } }
        }
    }
    if (r) { free(r->g); free(r); }
    free(q);
}
static int ask(int league, const char *id) {
    struct req *q = calloc(1, sizeof *q); if (!q) return -1;
    q->league = league; snprintf(q->id, sizeof q->id, "%s", id ? id : "");
    if (phone_job(work, q, done) <= 0) { free(q); return -1; }
    busy = 1; rate_used(&rate, tick_now); if (!id) board_due[league] = tick_now + BOARD_S;
    return 0;
}
// The next request, if there is one to make: what the player is waiting for, then live games, then the boards.
static void pump(void) {
    double now = tick_now, every; long long w = wall();
    int left = rate_left(&rate, now), on = phone_shown() == 1; if (busy || left < 1) return;
    if (on && view_wanted && view != MINE && now >= view_due) { if (!ask(view, NULL)) view_wanted = 0; return; }
    if (!on && (!alerts_on || !phone_game_pid())) return;   // nobody to tell
    if (left <= RATE_SPARE) return;
    if (on && page == PAGE_GAME && have_shown && !sample && now >= shown_due && (every = game_every(&shown, w, live_count())) >= 0) {
        if (!ask(shown.league, shown.id)) { struct track *t = track_of(shown.league, shown.id); shown_due = now + every; if (t) t->due = now + every; }
        return;
    }
    struct track *t = NULL;
    for (int i = 0; i < ntrack; i++) if (now >= track[i].due && every_of(&track[i].g, 1) >= 0 && (!t || track[i].due < t->due)) t = &track[i];
    if (t) { t->due = now + LIVE_S; ask(t->g.league, t->g.id); return; }
    for (int i = 0; i < pins.n; i++) if (now >= pins.p[i].due && !track_of(pins.p[i].league, pins.p[i].id)) {   // (picked before the app was restarted)
        pins.p[i].due = now + BOARD_S; ask(pins.p[i].league, pins.p[i].id); return;
    }
    if (on && page == PAGE_SCORES && view != MINE && board_league == view && now - board_at >= VIEW_S && nboard && board[0].state == G_LIVE) { ask(view, NULL); return; }
    unsigned m = follow_leagues(&follow); int k = -1;
    for (int i = 0; i < LEAGUES_N; i++) if (m >> i & 1 && now >= board_due[i] && (k < 0 || board_due[i] < board_due[k])) k = i;
    if (k >= 0) ask(k, NULL);
}

// ---- the screens
static int soccer(const struct game *g) { return LEAGUES[g->league].group == SOCCER; }
static void at_text(char *out, size_t cap, const struct game *g) {
    if (g->state == G_PRE) when_text(out, cap, g, &ZONES[zone], h24, wall());
    else snprintf(out, cap, "%s", g->detail[0] ? g->detail : g->state == G_LIVE ? "Live" : "Over");
}
static void game_row(int i, const struct game *g, int star, int league) {
    char title[160], sub[200], at[64]; const struct side *a = soccer(g) ? &g->home : &g->away, *b = soccer(g) ? &g->away : &g->home;
    at_text(at, sizeof at, g);
    if (g->state == G_LIVE || g->state == G_POST) score_line(title, sizeof title, g); else snprintf(title, sizeof title, "%s %s %s", a->name, soccer(g) ? "v" : "at", b->name);
    snprintf(sub, sizeof sub, "%s%s%s%s%s", at, league ? " - " : "", league ? LEAGUES[g->league].name : "", g->state != G_POST && g->tv[0] ? " - " : "", g->state != G_POST ? g->tv : "");
    phone_list_row(0, i, (g->state == G_LIVE ? IC_LIVE : g->state == G_PRE ? IC_SOON : IC_OVER) + (star ? 3 : 0), title, sub);
}
static void paint_scores(void) {
    char t[320]; int n = 0, have = sample || board_league == view;
    phone_text(T_SHOW, sample ? "Made-up games" : view == MINE ? "My teams" : LEAGUES[view].name);
    if (view == MINE && !sample) {
        unsigned m = follow_leagues(&follow); int waiting = 0, live = live_count();
        for (int i = 0; i < LEAGUES_N; i++) if (m >> i & 1 && !board_due[i]) waiting = 1;
        for (int i = 0; i < ntrack; i++) mine[i] = track[i].g;
        qsort(mine, (size_t)ntrack, sizeof mine[0], by_state);
        for (; n < ntrack && n < ROWS; n++) game_row(n, &mine[n], 0, 1);
        if (!follow.n && !pins.n) snprintf(t, sizeof t, "Add the teams you follow in Teams, or choose a league with Left and Right.");
        else if (status[0]) snprintf(t, sizeof t, "%s", status);
        else if (!n) snprintf(t, sizeof t, waiting || busy ? "Looking..." : "None of your games is on the boards right now.");
        else if (live) snprintf(t, sizeof t, "%d of your games %s on now.", live, live == 1 ? "is" : "are");
        else snprintf(t, sizeof t, "Your games.");
    } else {
        for (int i = first; have && i < nboard && n < ROWS; i++, n++) game_row(n, &board[i], want_bits(&board[i]) != 0, sample);
        if (sample) snprintf(t, sizeof t, "Made-up games (the \"sample\" test).");
        else if (status[0]) snprintf(t, sizeof t, "%s", status);
        else if (!have) snprintf(t, sizeof t, "Looking...");
        else if (!nboard) snprintf(t, sizeof t, "No games listed.");
        else if (nboard > ROWS) snprintf(t, sizeof t, "Games %d to %d of %d.", first + 1, first + n, nboard);
        else snprintf(t, sizeof t, "%d game%s.", nboard, nboard == 1 ? "" : "s");
    }
    phone_int(I_MORE, view != MINE && have && nboard > ROWS);
    phone_list_count(0, n); phone_text(T_STATUS, t);
}
static void team_row(int i, int group, int id) {
    const struct team *t = team_by_id(group, id); char sub[160]; if (!t) return;
    team_leagues(sub, sizeof sub, t); phone_list_row(0, i, follow_at(&follow, group, id) >= 0 ? IC_STAR : IC_PLUS, t->name, sub);
}
static void paint_teams(void) {
    char t[200];
    if (!listed.n) snprintf(t, sizeof t, "No teams yet. Add one to get its scores here and a buzz when it scores.");
    else snprintf(t, sizeof t, "You follow %d of %d teams. Choose one to stop following it.", follow.n, MAX_FOLLOW);
    for (int i = 0; i < listed.n; i++) team_row(i, listed.t[i].group, listed.t[i].id);
    phone_list_count(0, listed.n); phone_text(T_TEAMS, t);
}
static void paint_found(void) {
    char t[200];
    if (!nfound) snprintf(t, sizeof t, "No team matches \"%s\".", typed);
    else if (follow.n == MAX_FOLLOW) snprintf(t, sizeof t, "You follow %d teams, as many as fit. To add one, remove one first.", follow.n);
    else if (nfound_all > nfound) snprintf(t, sizeof t, "The first %d of %d matches for \"%s\". Add a word to narrow it down.", nfound, nfound_all, typed);
    else snprintf(t, sizeof t, "Choose a team to follow it, again to stop.");
    for (int i = 0; i < nfound; i++) team_row(i, TEAMS[found[i]].group, TEAMS[found[i]].id);
    phone_list_count(0, nfound); phone_text(T_TEAMS, t);
}
static void paint_settings(void) {
    char t[48];
    if (strength && !buzz_known()) snprintf(t, sizeof t, "Not set up");
    else snprintf(t, sizeof t, "%s%s", STRENGTH_NAME[strength], strength && buzz_note > BUZZ_NOGAME ? " (failed)" : "");
    phone_text(T_ALERTS, alerts_on ? "On" : "Off"); phone_text(T_BUZZ, t);
    phone_text(T_OPP, opponent ? "On" : "Off"); phone_text(T_EDGES, edges ? "On" : "Off");
    phone_text(T_CLOCK, h24 ? "24-hour" : "12-hour"); phone_text(T_ZONE, ZONES[zone].name);
}
static int made_up_game(const struct game *g) { return !strcmp(g->venue, "A made-up game"); }
static int can_pick(const struct game *g) { return g->state == G_PRE || g->state == G_LIVE; }
static void paint_game(void) {
    const struct game *g = &shown; char t[640], at[64], p[12]; if (!have_shown) return;
    int soc = soccer(g), played = g->state == G_LIVE || g->state == G_POST; const struct side *a = soc ? &g->home : &g->away, *b = soc ? &g->away : &g->home;
    if (played) snprintf(t, sizeof t, "%s  %d~n~%s  %d", a->name, a->score, b->name, b->score); else snprintf(t, sizeof t, "%s~n~%s %s", a->name, soc ? "v" : "at", b->name);
    phone_text(T_SCORE, t); at_text(at, sizeof at, g); phone_text(T_AT, at);
    int k = a->n > b->n ? a->n : b->n; t[0] = 0;
    if (played && !soc && k) {   // (a line for each period: the phone's letters have no one width, so no columns)
        size_t n = (size_t)snprintf(t, sizeof t, "%s - %s by %s:", a->abbr, b->abbr, LEAGUES[g->league].rules == R_RUNS ? "inning" : "period");
        for (int i = 0; i < k && n + 40 < sizeof t; i++) n += (size_t)snprintf(t + n, sizeof t - n, "~n~%s  %d - %d", period_name(p, sizeof p, g, i + 1), i < a->n ? a->by[i] : 0, i < b->n ? b->by[i] : 0);
    }
    phone_text(T_BY, t[0] ? t : " ");
    snprintf(t, sizeof t, "%s %s %s~n~%s%s%s%s%s%s%s", a->full, soc ? "v" : "at", b->full, LEAGUES[g->league].name, g->venue[0] ? "~n~" : "", g->venue, g->tv[0] ? "~n~On " : "", g->tv, !g->last[0] ? "" : soc ? "~n~Goals: " : "~n~", g->last);
    phone_text(T_INFO, t);
    struct track *k2 = track_of(g->league, g->id); int mine_too = follow_bits(&follow, g) != 0;
    phone_text(T_MUTE, !can_pick(g) ? "Game is over" : !alerts_on ? "Off in Settings" : mine_too ? k2 && k2->muted ? "Off" : "On" : pinned(g) ? "On" : pins.n == MAX_PINS ? "10 games picked" : "Off");
}
static void paint(void) {
    if (!dirty && tick_now - paint_t < 60) return;   // (every minute anyway: "Thu" becomes today)
    dirty = 0; paint_t = tick_now;
    if (page == PAGE_SCORES) paint_scores();
    else if (page == PAGE_TEAMS) paint_teams();
    else if (page == PAGE_SETTINGS) paint_settings();
    else if (page == PAGE_FIND) paint_found();
    else paint_game();
}

// ---- what the player does
static void want_view(double delay) { if (view != MINE) { view_wanted = 1; view_due = tick_now + delay; } }
static int view_old(void) { return view != MINE && !sample && (board_league != view || tick_now - board_at > 60); }
static void set_view(int v) {
    view = v; first = 0; sample = 0; dirty = 1; view_wanted = 0;
    if (view_old()) want_view(0.7);   // (a moment later: Left and Right go past leagues nobody wants)
    phone_pref_set_text("view", v == MINE ? "mine" : LEAGUES[v].key);
}
static void look_again(double older) {   // the followed teams' boards, those asked for more than `older` seconds ago
    unsigned m = follow_leagues(&follow);
    for (int i = 0; i < LEAGUES_N; i++) if (m >> i & 1 && board_due[i] - BOARD_S < tick_now - older) board_due[i] = 0;
}
static void toggle(int group, int id) {
    const struct team *t = team_by_id(group, id); if (!t) return;
    if (follow_at(&follow, group, id) >= 0) {
        follow_drop(&follow, group, id);
        for (int i = ntrack - 1; i >= 0; i--) if (!want_bits(&track[i].g)) track_drop(i);
    } else {
        if (follow_add(&follow, group, id)) return;
        for (int i = 0; i < LEAGUES_N; i++) if (t->leagues >> i & 1) board_due[i] = 0;
    }
    save_follow(); dirty = 1; phone_log("following %d teams", follow.n);
}
static void toggle_game(void) {   // "Alerts for this game"
    if (!have_shown || !can_pick(&shown) || made_up_game(&shown)) return;
    struct track *t = track_of(shown.league, shown.id); int p = pin_at(&pins, shown.league, shown.id); dirty = 1;
    if (follow_bits(&follow, &shown)) { if (t) t->muted = !t->muted; return; }   // a followed team's: told anyway, unless muted
    if (p >= 0) { pin_drop(&pins, p); if (t) track_drop((int)(t - track)); }
    else { if (pin_add(&pins, shown.league, shown.id, shown.start)) return; track_look(&shown); }
    save_pins(); phone_log("%d games picked", pins.n);
}
static void open_game(const struct game *g) { shown = *g; have_shown = 1; shown_due = 0; page = PAGE_GAME; dirty = 1; phone_page(PAGE_GAME); }

// ---- made-up games
static void made_up(struct game *g, int league, const char *away, const char *home, int as, int hs, enum state st, int period, const char *detail) {
    memset(g, 0, sizeof *g);
    g->league = league; g->state = st; g->period = period; g->regulation = league == 2 ? 9 : league == 3 ? 3 : LEAGUES[league].group == SOCCER ? 2 : 4;
    g->time_known = 1; g->start = wall() + (st == G_PRE ? 5400 : -5400);
    snprintf(g->id, sizeof g->id, "%d", 1 + league); snprintf(g->detail, sizeof g->detail, "%s", detail); snprintf(g->venue, sizeof g->venue, "A made-up game");
    struct { struct side *s; const char *n; int v; } S[] = {{&g->away, away, as}, {&g->home, home, hs}};
    for (int i = 0; i < 2; i++) {
        struct side *s = S[i].s; s->score = S[i].v;
        snprintf(s->name, sizeof s->name, "%s", S[i].n); snprintf(s->full, sizeof s->full, "The %s", S[i].n); snprintf(s->abbr, sizeof s->abbr, "%.3s", S[i].n);
        if (st != G_PRE) { s->n = 2; s->by[0] = (short)(s->score / 2); s->by[1] = (short)(s->score - s->score / 2); }
    }
}
static void make_sample(void) {
    struct game *g = calloc(6, sizeof *g); if (!g) return;
    made_up(&g[0], 0, "Oranges", "Lemons", 14, 10, G_LIVE, 2, "3:44 - 2nd"); made_up(&g[1], 1, "Grapes", "Limes", 88, 91, G_LIVE, 4, "1:12 - 4th");
    made_up(&g[2], 7, "Plums", "Pears", 1, 2, G_LIVE, 2, "71'"); made_up(&g[3], 3, "Figs", "Dates", 0, 0, G_PRE, 0, "");
    made_up(&g[4], 2, "Mangoes", "Papayas", 5, 4, G_POST, 10, "Final/10"); made_up(&g[5], 4, "Cherries", "Kiwis", 0, 0, G_OFF, 0, "Postponed");
    free(board); board = g; nboard = 6; board_league = -2; sample = 1; first = 0; dirty = 1; phone_log("sample games");
}
static void replay_tick(void) {
    static const struct { int a, h; enum state s; int p; const char *d; } S[] = {
        {0, 0, G_PRE, 0, ""}, {0, 0, G_LIVE, 1, "15:00 - 1st"}, {6, 0, G_LIVE, 1, "9:31 - 1st"}, {7, 0, G_LIVE, 1, "9:31 - 1st"},
        {0, 0, G_LIVE, 1, "9:31 - 1st"}, {7, 0, G_LIVE, 1, "8:02 - 1st"},   // (an old answer, then the score again: quiet)
        {7, 3, G_LIVE, 2, "2:10 - 2nd"}, {10, 3, G_LIVE, 4, "0:41 - 4th"}, {10, 3, G_POST, 4, "Final"}};
    if (replay_step < 0 || tick_now < replay_due) return;
    if (replay_step >= (int)(sizeof S / sizeof S[0])) { replay_step = -1; phone_log("replay: over"); return; }
    struct game g; made_up(&g, 0, "Oranges", "Lemons", S[replay_step].a, S[replay_step].h, S[replay_step].s, S[replay_step].p, S[replay_step].d);
    struct alert_opts o = {opponent, edges}; struct alert a; int what = alert_step(&replay_watch, &g, F_AWAY, &o, tick_now, &a);
    phone_log("replay: step %d, %d - %d, alert %d", replay_step, g.away.score, g.home.score, what);
    if (what) tell_alert(&a);
    replay_step++; replay_due = tick_now + 6;
}

// ---- the app
void app_init(void) {
    char t[256]; phone_pref_text("teams", t, sizeof t, ""); follow_read(&follow, t);
#ifdef FB_TEST
    if (test_teams) follow_read(&follow, test_teams);
#endif
    listed = follow;
    phone_pref_text("games", t, sizeof t, ""); pin_read(&pins, t, wall());
#ifdef FB_TEST
    if (test_pins) pin_read(&pins, test_pins, wall());
#endif
    alerts_on = pref_in("alerts", 1, 1); strength = pref_in("buzz", 2, 3); opponent = pref_in("opponent", 0, 1); edges = pref_in("edges", 1, 1); h24 = pref_in("h24", 0, 1);
    phone_pref_text("zone", t, sizeof t, "et"); for (int i = 0; i < ZONES_N; i++) if (!strcmp(ZONES[i].key, t)) zone = i;
    phone_pref_text("view", t, sizeof t, "mine"); for (int i = 0; i < LEAGUES_N; i++) if (!strcmp(LEAGUES[i].key, t)) view = i;
    phone_log("started: %d teams, %d games, alerts %s, buzz %s%s", follow.n, pins.n, alerts_on ? "on" : "off", STRENGTH_NAME[strength], buzz_known() ? "" : " (not set up: \"probebuzz\")");
    paint();
}
void app_tick(double now) {
    tick_now = now;
    if (phone_trigger("probe")) { look_again(0); if (!busy && rate_left(&rate, now) > 0) ask(view == MINE ? 0 : view, NULL); }
    if (phone_trigger("sample")) make_sample();
    if (phone_trigger("replay")) { replay_step = 0; replay_due = now; memset(&replay_watch, 0, sizeof replay_watch); }
    if (phone_trigger("probetoast")) tell("Falcons score 7", "Falcons 14 - 10 Saints (3:44 - 2nd)", BUZZ_LONG);
    if (phone_trigger("probebuzz")) shake(BUZZ_LONG, 1);
    pump(); replay_tick(); toast_tick(); paint();
}
static int step(int v, int n, int left) { return (v + (left ? n - 1 : 1)) % n; }
static void row_chosen(int i) {
    if (page == PAGE_SCORES) {
        if (view == MINE && !sample) { if (i < ntrack) open_game(&mine[i]); }
        else if ((sample || board_league == view) && first + i < nboard) open_game(&board[first + i]);
    }
    else if (page == PAGE_TEAMS && i < listed.n) toggle(listed.t[i].group, listed.t[i].id);   // (it stays listed until the page is left: a slip can be undone)
    else if (page == PAGE_FIND && i < nfound) toggle(TEAMS[found[i]].group, TEAMS[found[i]].id);
}
static void typed_text(void) {
    char t[PHONE_TEXT_MAX * 3 + 1]; int was = asking; asking = 0;
    if (!was || phone_text_input_result(t, sizeof t) != PHONE_TEXT_OK) return;
    for (char *c = t; *c; c++) if (*c == '~') *c = ' ';   // (the game's text codes start with it)
    size_t a = strspn(t, " "), n = strlen(t); while (n > a && t[n - 1] == ' ') t[--n] = 0;
    if (!t[a]) return;
    for (n = a; t[n] && n - a < sizeof typed - 4; n++) {}   // (cut at a whole character)
    while (n > a && ((unsigned char)t[n] & 0xC0) == 0x80) n--;
    t[n] = 0; snprintf(typed, sizeof typed, "%s", t + a);
    nfound_all = team_search(typed, found, ROWS); nfound = nfound_all < ROWS ? nfound_all : ROWS;
    page = PAGE_FIND; dirty = 1; phone_page(PAGE_FIND);
}
static void handle(int ev) {
    int left = PHONE_EV_IS_LEFT(ev), e = left ? ev & 0x7f : ev;
    if (PHONE_EV_IS_ROW(ev)) row_chosen(PHONE_EV_ROW_OF(ev));
    else if (ev >= PHONE_EV_PAGE(0) && ev <= PHONE_EV_PAGE(PAGE_GAME)) {
        page = ev - PHONE_EV_PAGE(0); dirty = 1;
        if (page == PAGE_TEAMS) listed = follow;
        if (page == PAGE_SCORES) { look_again(120); if (view_old()) want_view(0); }
    }
    else if (ev == PHONE_EV_SHOWN) { dirty = 1; look_again(120); if (view_old()) want_view(0); }
    else if (ev == PHONE_EV_GAME) { buzz_note = -1; feed_addr = 0; dirty = 1; }
    else if (ev == PHONE_EV_TEXT) typed_text();
    else if (e == EV_FS_SHOW) set_view((view + 1 + (left ? LEAGUES_N : 1)) % (LEAGUES_N + 1) - 1);
    else if (ev == EV_FS_REFRESH) {
        sample = 0; dirty = 1;
        if (view == MINE) { look_again(15); for (int i = 0; i < ntrack; i++) track[i].due = 0; } else want_view(0);
    }
    else if (ev == EV_FS_MORE) { first = first + ROWS < nboard ? first + ROWS : 0; dirty = 1; }
    else if (ev == EV_FS_ADD) { if (!phone_text_input("Team, city or short name", "", 40)) asking = 1; }
    else if (e == EV_FS_ALERTS) { alerts_on = !alerts_on; phone_pref_set_int("alerts", alerts_on); dirty = 1; }
    else if (e == EV_FS_BUZZ) { strength = step(strength, 4, left); phone_pref_set_int("buzz", strength); dirty = 1; shake(BUZZ_SHORT, 0); }
    else if (e == EV_FS_OPP) { opponent = !opponent; phone_pref_set_int("opponent", opponent); dirty = 1; }
    else if (e == EV_FS_EDGES) { edges = !edges; phone_pref_set_int("edges", edges); dirty = 1; }
    else if (e == EV_FS_CLOCK) { h24 = !h24; phone_pref_set_int("h24", h24); dirty = 1; }
    else if (e == EV_FS_ZONE) { zone = step(zone, ZONES_N, left); phone_pref_set_text("zone", ZONES[zone].key); dirty = 1; }
    else if (e == EV_FS_MUTE) toggle_game();
    else if (ev == EV_FS_PAGE && have_shown && !made_up_game(&shown)) {
        char u[200]; game_page(u, sizeof u, &shown);
#ifdef FB_TEST
        snprintf(test_opened, sizeof test_opened, "%s", u);
#endif
        if (phone_open_url(u)) phone_log("the browser didn't open");
    }
}
void app_event(int ev) { handle(ev); paint(); }   // (what the press changed shows at once)
void app_stop(void) { free(board); board = NULL; nboard = 0; }
