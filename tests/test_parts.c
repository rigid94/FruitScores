// test_parts.c - the parts that need no phone, on a PC: the parser on ESPN's own answers (testdata/, see trim.py: the
// *_live ones are made by hand), what is told and when, the pace of the requests, times, the team search, gzip.
#include <math.h>
#include <stdlib.h>
#include "../follow.h"
#include "../pace.h"
#include "../when.h"
#include "../fetch.h"

static int bad;
#define OK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: not so: %s\n", __FILE__, __LINE__, #c); bad++; } } while (0)
#define EQ(a, b) do { const char *x_ = (a), *y_ = (b); if (strcmp(x_, y_)) { fprintf(stderr, "%s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, x_, y_); bad++; } } while (0)

static char *load(const char *name) {
    char p[400]; snprintf(p, sizeof p, FB_TESTDATA "/%s.json", name); FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(1); }
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); char *b = malloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(1);
    fclose(f); b[n] = 0; return b;
}
static int league(const char *key) { for (int i = 0; i < LEAGUES_N; i++) if (!strcmp(LEAGUES[i].key, key)) return i; abort(); }
static struct game G[16];
static int board(const char *file, const char *key) { char *j = load(file); int n = parse_board(j, league(key), G, 16); free(j); return n; }
static const char *line(const struct game *g) { static char t[4][160]; static int k; k = (k + 1) % 4; score_line(t[k], sizeof t[k], g); return t[k]; }

static void test_parser(void) {
    OK(board("nfl", "nfl") == 3);                                    // before
    OK(G[0].state == G_PRE && G[0].time_known && G[0].start == 1797556500 && G[0].period == 0 && G[0].regulation == 4);
    EQ(G[0].id, "401873124"); EQ(G[0].away.name, "49ers"); EQ(G[0].home.full, "Los Angeles Chargers"); EQ(G[0].home.abbr, "LAC"); OK(G[0].home.id == 24 && G[0].away.id == 25);
    EQ(G[0].venue, "SoFi Stadium, Inglewood"); EQ(G[0].tv, "Prime Video");
    OK(board("nba", "nba") == 2); OK(G[0].state == G_POST && G[0].away.score == 114 && G[0].home.score == 119 && G[0].home.n == 4 && G[0].home.by[3] == 28);
    EQ(line(&G[0]), "Wizards 114 - 119 Celtics"); EQ(G[0].tv, "ESPN"); EQ(G[1].tv, "ClipperVision");
    OK(board("nhl", "nhl") == 2); EQ(G[1].detail, "Final/SO"); OK(G[1].period == 5 && G[1].away.by[4] == 1); EQ(G[0].tv, "TNT, truTV");
    { char p[12]; EQ(period_name(p, sizeof p, &G[1], 4), "OT"); EQ(period_name(p, sizeof p, &G[1], 5), "SO"); }
    OK(board("soccer", "epl") == 3);                                 // (the parser doesn't mind which soccer league)
    OK(G[0].state == G_POST); EQ(line(&G[0]), "C Palace 1 - 0 Sunderland"); EQ(G[0].last, "42' Quinten Timber");
    EQ(G[1].detail, "FT-Pens"); EQ(G[1].last, "24' Alieu Njie; 72' Costantino Favasuli"); OK(G[1].home.score == 1 && G[1].away.score == 1);   // (shootout kicks aren't goals)
    OK(G[2].state == G_OFF); EQ(G[2].detail, "Postponed"); EQ(G[2].away.full, "Sporting San Jos\xC3\xA9");
    OK(board("ncaaf", "ncaaf") == 2 && G[0].away.score == 51); EQ(G[0].away.full, "Prairie View A&M Panthers");
    OK(board("ncaab", "ncaab") == 3 && G[0].regulation == 2);
    { char p[12]; EQ(period_name(p, sizeof p, &G[2], 2), "2nd"); EQ(period_name(p, sizeof p, &G[2], 3), "OT"); EQ(period_name(p, sizeof p, &G[2], 4), "2OT"); }
    OK(board("mlb", "mlb") == 2 && G[0].home.n == 9 && G[0].away.score == 7); OK(G[1].state == G_PRE && !G[1].time_known);
    { char p[12]; EQ(period_name(p, sizeof p, &G[0], 11), "11th"); EQ(period_name(p, sizeof p, &G[0], 21), "21st"); }
    OK(board("wnba", "wnba") == 1);
    OK(board("nfl_live", "nfl") == 2); OK(G[0].state == G_LIVE && G[0].period == 3 && !G[0].period_over && periods_over(&G[0]) == 2);
    EQ(G[0].detail, "3:44 - 3rd"); EQ(line(&G[0]), "49ers 10 - 17 Chargers"); OK(!strncmp(G[0].last, "B.Purdy pass ", 13));
    OK(G[1].period_over && periods_over(&G[1]) == 2);
    OK(board("nba_live", "nba") == 1 && periods_over(&G[0]) == 3); OK(board("mlb_live", "mlb") == 1 && G[0].away.n == 5 && G[0].home.n == 4);
    OK(board("soccer_live", "epl") == 1 && G[0].state == G_LIVE && !strcmp(G[0].detail, "71'"));
    char *j = load("nba_game"); OK(!parse_game(j, 1, &G[0]) && G[0].home.score == 119);
    // damaged answers: cut anywhere, or other things than a board. Nothing is read past the end (the sanitizers watch).
    size_t n = strlen(j); for (size_t i = 0; i < n; i++) { char *c = malloc(i + 1); memcpy(c, j, i); c[i] = 0; OK(parse_game(c, 1, &G[0])); free(c); }
    free(j); j = load("soccer"); n = strlen(j);
    for (size_t i = 0; i < n; i += 7) { char *c = malloc(i + 1); memcpy(c, j, i); c[i] = 0; parse_board(c, 7, G, 16); free(c); }
    srand(1); for (int k = 0; k < 4000; k++) { char *c = malloc(n + 1); memcpy(c, j, n + 1); for (int m = 0; m < 6; m++) c[(size_t)rand() % n] = "{}[]\",:\\0x"[rand() % 10]; parse_board(c, 7, G, 16); free(c); }
    free(j);
    OK(parse_board("", 0, G, 16) == -1); OK(parse_board("<html>", 0, G, 16) == -1); OK(parse_board("{\"code\":404}", 0, G, 16) == -1); OK(parse_board("{\"events\":[]}", 0, G, 16) == 0);
    OK(parse_board("{\"events\":[{\"id\":\"1/../2\"}]}", 0, G, 16) == 0);   // (an id is digits only: it goes into an address)
    OK(date_seconds("2026-12-17T00:30Z") == 1797467400 && date_seconds("nonsense") == 0 && date_seconds("2026-13-17T00:30Z") == 0);
    char p[200]; board_path(p, sizeof p, 5); EQ(p, "/apis/site/v2/sports/football/college-football/scoreboard?groups=90&limit=400");
    game_path(p, sizeof p, 0, "401873124"); EQ(p, "/apis/site/v2/sports/football/nfl/scoreboard/401873124");
}

// ---- alerts
static struct watch W; static struct alert A; static struct game g; static struct alert_opts O; static double T;
static void begin(const char *key, int as, int hs, enum state st, int period) {
    memset(&g, 0, sizeof g); memset(&W, 0, sizeof W); O = (struct alert_opts){0, 1}; T = 1000;
    g.league = league(key); g.regulation = g.league == 2 ? 9 : g.league == 3 ? 3 : LEAGUES[g.league].group >= 6 ? 2 : 4; g.state = st; g.period = period; g.away.score = as; g.home.score = hs;
    snprintf(g.away.name, sizeof g.away.name, "Away"); snprintf(g.home.name, sizeof g.home.name, "Home"); snprintf(g.detail, sizeof g.detail, "1:23 - 2nd");
    OK(!alert_step(&W, &g, F_AWAY, &O, T, &A));   // the first look says nothing
}
static int look(int as, int hs, double s, int f) { T += s; g.away.score = as; g.home.score = hs; return alert_step(&W, &g, f, &O, T, &A); }
static void test_alerts(void) {
    begin("nfl", 14, 10, G_LIVE, 2);
    OK(!look(14, 10, 15, F_AWAY)); OK(look(21, 10, 15, F_AWAY) == A_SCORE); EQ(A.title, "Away score 7"); EQ(A.body, "Away 21 - 10 Home (1:23 - 2nd)");
    OK(!look(21, 10, 15, F_AWAY)); OK(!look(21, 13, 15, F_AWAY));                 // the other team's: off by default
    O.opponent = 1; OK(look(21, 16, 15, F_AWAY) == A_SCORE); EQ(A.title, "Home score 3");
    OK(look(28, 23, 15, F_AWAY) == A_SCORE); EQ(A.title, "Both teams scored"); O.opponent = 0;
    OK(look(35, 23, 15, F_AWAY | F_HOME) == A_SCORE);                             // both followed: one alert
    // taken back, and an answer from a moment ago
    OK(!look(28, 23, 15, F_AWAY)); OK(!look(35, 23, 15, F_AWAY));                 // back to what was told: quiet
    OK(look(38, 23, 15, F_AWAY) == A_SCORE); EQ(A.title, "Away score 3");
    OK(!look(32, 23, 15, F_AWAY)); OK(look(38, 23, 200, F_AWAY) == A_SCORE);      // much later it is a new score
    OK(!look(32, 23, 15, F_AWAY)); OK(look(41, 23, 15, F_AWAY) == A_SCORE); EQ(A.title, "Away score 3");   // (3 more than was told)
    g.state = G_POST; snprintf(g.detail, sizeof g.detail, "Final/OT"); OK(look(44, 23, 15, F_AWAY) == (A_SCORE | A_FINAL)); EQ(A.title, "Final"); EQ(A.body, "Away 44 - 23 Home (Final/OT)");
    OK(!look(45, 23, 15, F_AWAY)); g.state = G_LIVE; OK(!look(44, 23, 15, F_AWAY)); g.state = G_POST; OK(!look(44, 23, 15, F_AWAY));   // once only
    // starts and finals
    begin("nhl", 0, 0, G_PRE, 0); g.state = G_LIVE; g.period = 1; OK(look(0, 0, 30, F_AWAY) == A_START); EQ(A.title, "Game on"); EQ(A.body, "Away at Home");
    g.state = G_PRE; OK(!look(0, 0, 15, F_AWAY)); g.state = G_LIVE; OK(!look(0, 0, 15, F_AWAY));
    OK(look(1, 0, 15, F_AWAY) == A_SCORE); EQ(A.title, "Goal: Away"); g.period = 2; OK(!look(1, 0, 15, F_AWAY));   // (hockey's periods aren't told)
    begin("epl", 0, 0, G_PRE, 0); O.edges = 0; g.state = G_LIVE; g.period = 1; OK(!look(0, 0, 30, F_AWAY)); g.state = G_POST; OK(!look(0, 0, 30, F_AWAY));
    begin("epl", 0, 0, G_PRE, 0); g.state = G_LIVE; OK(look(0, 0, 30, F_HOME) == A_START); EQ(A.body, "Home v Away");
    OK(look(0, 1, 30, F_HOME) == A_SCORE); EQ(A.body, "Home 1 - 0 Away (1:23 - 2nd)"); g.state = G_POST; snprintf(g.detail, sizeof g.detail, "FT"); OK(look(0, 1, 30, F_HOME) == A_FINAL); EQ(A.body, "Home 1 - 0 Away");
    begin("mlb", 2, 2, G_LIVE, 4); OK(look(6, 2, 15, F_AWAY) == A_SCORE); EQ(A.title, "Away score 4");
    begin("nfl", 0, 0, G_PRE, 0); g.state = G_OFF; OK(!look(0, 0, 15, F_AWAY));                                    // postponed
    // basketball: no baskets, the periods, and who leads once it is late
    begin("nba", 20, 22, G_LIVE, 1); OK(!look(25, 22, 15, F_AWAY)); g.period_over = 1; OK(look(27, 26, 15, F_AWAY) == A_PERIOD); EQ(A.title, "End of 1st"); OK(!look(27, 26, 15, F_AWAY));
    g.period_over = 0; g.period = 2; OK(!look(27, 30, 15, F_AWAY)); g.period_over = 1; OK(look(50, 52, 15, F_AWAY) == A_PERIOD); EQ(A.title, "Halftime");
    g.period_over = 0; g.period = 4; OK(look(80, 82, 900, F_AWAY) == A_PERIOD); EQ(A.title, "End of 3rd");          // (seen a little late)
    OK(!look(82, 82, 15, F_AWAY)); OK(!look(82, 84, 15, F_AWAY)); OK(look(85, 84, 15, F_AWAY) == A_LEAD); EQ(A.title, "Away take the lead"); OK(look(85, 86, 15, F_AWAY) == A_LEAD);
    OK(look(86, 86, 15, F_AWAY) == 0); g.period = 5; OK(look(86, 86, 60, F_AWAY) == A_PERIOD); EQ(A.title, "End of 4th"); OK(look(89, 86, 60, F_AWAY) == A_LEAD);
    g.state = G_POST; OK(look(90, 86, 60, F_AWAY) == A_FINAL);
    begin("ncaab", 30, 22, G_LIVE, 1); g.period_over = 1; OK(look(30, 22, 15, F_AWAY) == A_PERIOD); EQ(A.title, "Halftime");
}

// ---- the rest
static void test_sched(void) {
    struct rate r = {0}; double t = 100; int n = 0;
    for (int i = 0; i < 6000; i++, t += .1) if (rate_left(&r, t) > 0) { rate_used(&r, t); n++; }       // ten minutes, as fast as it lets us
    OK(n <= 120 && n >= 110); OK(rate_left(&r, t + 61) == RATE_MAX);
    rate_back_off(&r, t, 1); OK(!rate_left(&r, t + 29) && rate_left(&r, t + 31)); rate_back_off(&r, t, 3); OK(!rate_left(&r, t + 119)); rate_back_off(&r, t, 50); OK(!rate_left(&r, t + 899) && rate_left(&r, t + 901));
    struct game x = {0}; x.state = G_LIVE; OK(game_every(&x, 0, 1) == LIVE_S); OK(fabs(game_every(&x, 0, 20) - 120) < 1e-9);
    x.state = G_PRE; x.time_known = 1; x.start = 1000000; OK(game_every(&x, 999999, 0) < 0 && game_every(&x, 1000000, 0) == LATE_S && game_every(&x, 1000000 + GIVE_UP_S, 0) < 0);
    x.time_known = 0; OK(game_every(&x, 1000001, 0) < 0); x.state = G_POST; OK(game_every(&x, 1000001, 0) < 0);
}
static const char *when(const char *utc, int zone, int h24, const char *now) { static char t[64]; struct game x = {0}; x.start = date_seconds(utc); x.time_known = 1; when_text(t, sizeof t, &x, &ZONES[zone], h24, date_seconds(now)); return t; }
static void test_when(void) {
    EQ(when("2026-12-18T01:15Z", 0, 0, "2026-12-17T20:00Z"), "8:15 PM"); EQ(when("2026-12-18T01:15Z", 0, 1, "2026-12-16T20:00Z"), "Thu 20:15"); EQ(when("2026-12-18T01:15Z", 4, 0, "2026-12-17T20:00Z"), "5:15 PM");
    EQ(when("2027-02-19T18:05Z", 0, 0, "2026-12-17T20:00Z"), "Feb 19, 1:05 PM"); EQ(when("2026-12-19T12:30Z", 8, 1, "2026-12-17T20:00Z"), "Sat 12:30"); EQ(when("2026-12-19T17:00Z", 0, 0, "2026-12-17T20:00Z"), "Sat 12:00 PM");
    // the hours the clocks change (US 2027: March 14 and November 7; EU: March 28 and October 31)
    EQ(when("2027-03-14T06:59Z", 0, 1, "2027-03-14T06:00Z"), "01:59"); EQ(when("2027-03-14T07:00Z", 0, 1, "2027-03-14T06:00Z"), "03:00");
    EQ(when("2027-11-07T05:59Z", 0, 1, "2027-11-07T05:00Z"), "01:59"); EQ(when("2027-11-07T06:00Z", 0, 1, "2027-11-07T05:00Z"), "01:00");
    EQ(when("2027-03-28T00:59Z", 9, 1, "2027-03-28T00:00Z"), "01:59"); EQ(when("2027-03-28T01:00Z", 9, 1, "2027-03-28T00:00Z"), "03:00"); EQ(when("2027-10-31T01:00Z", 8, 1, "2027-10-31T00:00Z"), "01:00");
    EQ(when("2026-07-01T18:00Z", 3, 1, "2026-07-01T12:00Z"), "11:00");   // Arizona has no summer time
    struct game x = {0}; char t[64]; x.start = date_seconds("2027-02-19T05:00Z"); when_text(t, sizeof t, &x, &ZONES[4], 0, date_seconds("2026-12-17T20:00Z")); EQ(t, "Feb 19, time not set");
    x.start = 0; when_text(t, sizeof t, &x, &ZONES[0], 0, 0); EQ(t, "Time not set");
}
static const char *first(const char *typed) { int o[4]; return team_search(typed, o, 4) ? TEAMS[o[0]].name : ""; }
static void test_teams(void) {
    OK(TEAMS_N > 1300); unsigned all = 0;
    for (int i = 0; i < TEAMS_N; i++) {
        OK(TEAMS[i].leagues && !(TEAMS[i].leagues >> LEAGUES_N)); all |= TEAMS[i].leagues; OK(team_by_id(TEAMS[i].group, TEAMS[i].id) == &TEAMS[i]);
        for (int l = 0; l < LEAGUES_N; l++) if (TEAMS[i].leagues >> l & 1) OK(LEAGUES[l].group == TEAMS[i].group);
    }
    OK(all == (1u << LEAGUES_N) - 1);
    EQ(first("falcons"), "Atlanta Falcons"); EQ(first("ATL fal"), "Atlanta Falcons"); EQ(first("braves"), "Atlanta Braves"); EQ(first("atletico madrid"), first("Atl\xC3\xA9tico Madrid")); OK(first("atletico madrid")[0]);
    EQ(first("arsenal"), "Arsenal"); EQ(first("zzzz"), ""); EQ(first(" . "), "");
    int o[2], n = team_search("a", o, 2); OK(n > 100);   // (counts past what fits)
    struct follow f = {0}; for (int i = 0; i < 25; i++) OK(follow_add(&f, TEAMS[i].group, TEAMS[i].id) == (i < 20 ? 0 : -1));
    struct follow b; for (int i = 0; i < 20; i++) { f.t[i].group = 6; f.t[i].id = 0; } int k = 0;                        // the longest ids there are still fit a setting (255)
    for (int d = 0; d < TEAMS_N && k < 20; d++) if (TEAMS[d].id > 99999) { f.t[k].group = TEAMS[d].group; f.t[k++].id = TEAMS[d].id; }
    f.n = k; char t[256]; follow_text(t, sizeof t, &f); follow_read(&b, t); OK(b.n == f.n); follow_read(&b, "0:1 junk"); OK(b.n == 1); follow_read(&b, "0:99999999 0:1"); OK(b.n == 1);
    follow_drop(&b, 0, 1); OK(!b.n);
    struct pins p = {0}, q; for (int i = 0; i < 12; i++) { char id[12]; snprintf(id, sizeof id, "4018731%02d", i); OK(pin_add(&p, i % LEAGUES_N, id, 1797556500) == (i < MAX_PINS ? 0 : -1)); }
    pin_text(t, sizeof t, &p); OK(strlen(t) < 255); pin_read(&q, t, 1797556500); OK(q.n == MAX_PINS && pin_at(&q, 9, "401873109") == 9 && q.p[9].start == 1797556500);
    pin_read(&q, t, 1797556500 + PIN_KEEP_S); OK(!q.n); pin_read(&q, "99:1:5 junk", 0); OK(!q.n); pin_drop(&p, 0); OK(p.n == 9 && pin_at(&p, 1, "401873101") == 0); OK(pin_add(&q, 0, "1234567890123", 0) == -1);
}
static void test_gzip(void) {
    size_t n;
    char path[400]; snprintf(path, sizeof path, FB_TESTDATA "/nba_game.json.gz"); FILE *f = fopen(path, "rb"); if (!f) { perror(path); exit(1); }
    static unsigned char in[20000]; size_t m = fread(in, 1, sizeof in, f); fclose(f);
    char *want = load("nba_game"), *got = gunzip(in, m, 1 << 20, &n); OK(got && n == strlen(want) && !memcmp(got, want, n + 1)); free(got);
    OK(!gunzip(in, m, 1000, &n));                                                                   // larger than allowed
    for (size_t i = 0; i < m; i++) { unsigned char *c = malloc(i ? i : 1); memcpy(c, in, i); OK(!gunzip(c, i, 1 << 20, &n)); free(c); }          // cut anywhere
    for (size_t i = 10; i < m; i++) { unsigned char *c = malloc(m); memcpy(c, in, m); c[i] ^= 0x10; char *o = gunzip(c, m, 1 << 20, &n); if (in[3] == 0 || i > 40) OK(!o); free(o); free(c); }   // one bit wrong
    free(want);
}
int main(void) {
    test_parser(); test_alerts(); test_sched(); test_when(); test_teams(); test_gzip();
    if (bad) { fprintf(stderr, "test_parts: %d wrong\n", bad); return 1; }
    puts("test_parts: ok"); return 0;
}
