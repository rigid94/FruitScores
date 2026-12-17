// source.h - where the scores come from: the leagues, the addresses, and the answers read into struct game. Everything
// that knows ESPN is in here; the rest of the app only sees leagues, teams and games, so another source can take its
// place. ESPN's site feed is not documented and not offered to apps: it can change or close at any time.
// No phone and no network in here: tests/test_parts.c runs it on a PC.
#pragma once
#include "json.h"
#include "teams_gen.h"

#define API_HOST "site.api.espn.com"
#define API_BASE "/apis/site/v2/sports/"
#define MAX_PERIODS 16

enum rules { R_POINTS, R_HOOPS, R_GOALS, R_RUNS };   // how a game's score is told about (alerts.h)
struct league { const char *key, *name, *path, *query; int group; enum rules rules; };
// The order is the one in tools/leagues.py (the team table's bits). query: college boards leave most games out without it.
static const struct league LEAGUES[] = {
    {"nfl", "NFL", "football/nfl", "", 0, R_POINTS},
    {"nba", "NBA", "basketball/nba", "", 1, R_HOOPS},
    {"mlb", "MLB", "baseball/mlb", "", 2, R_RUNS},
    {"nhl", "NHL", "hockey/nhl", "", 3, R_GOALS},
    {"wnba", "WNBA", "basketball/wnba", "", 4, R_HOOPS},
    {"ncaaf", "College football", "football/college-football", "?groups=90&limit=400", 5, R_POINTS},
    {"ncaab", "College basketball", "basketball/mens-college-basketball", "?groups=50&limit=400", 6, R_HOOPS},
    {"epl", "Premier League", "soccer/eng.1", "", 7, R_GOALS},
    {"mls", "MLS", "soccer/usa.1", "", 7, R_GOALS},
    {"laliga", "La Liga", "soccer/esp.1", "", 7, R_GOALS},
    {"bundesliga", "Bundesliga", "soccer/ger.1", "", 7, R_GOALS},
    {"seriea", "Serie A", "soccer/ita.1", "", 7, R_GOALS},
    {"ligue1", "Ligue 1", "soccer/fra.1", "", 7, R_GOALS},
    {"ligamx", "Liga MX", "soccer/mex.1", "", 7, R_GOALS},
    {"ucl", "Champions League", "soccer/uefa.champions", "", 7, R_GOALS},
};
#define LEAGUES_N ((int)(sizeof LEAGUES / sizeof LEAGUES[0]))
#define SOCCER 7   // the group of the soccer clubs: home team first, "v" and not "at"

enum state { G_PRE, G_LIVE, G_POST, G_OFF };   // G_OFF: postponed, canceled: no game (now)
struct side { int id, score; char abbr[12], name[48], full[72]; int n; short by[MAX_PERIODS]; };
struct game {
    int league; char id[24];
    long long start;            // Unix seconds (0: not said)
    int time_known;             // 0: the day is set, the hour is not
    enum state state;
    int period, regulation;     // the one being played (or just over), and how many a game has
    int period_over;            // between two periods (halftime, the end of a quarter)
    char detail[40];            // ESPN's own words: "3:44 - 3rd", "Top 5th", "Final/OT", "Postponed"
    struct side away, home;
    char venue[80], tv[48], last[200];
};

static void board_path(char *out, size_t cap, int league) { snprintf(out, cap, API_BASE "%s/scoreboard%s", LEAGUES[league].path, LEAGUES[league].query); }
static void game_path(char *out, size_t cap, int league, const char *id) { snprintf(out, cap, API_BASE "%s/scoreboard/%s", LEAGUES[league].path, id); }
// The game's page for the PS5's browser.
static void game_page(char *out, size_t cap, const struct game *g) {
    const char *p = LEAGUES[g->league].path, *l = strchr(p, '/') + 1;
    if (LEAGUES[g->league].group == SOCCER) snprintf(out, cap, "https://www.espn.com/soccer/match/_/gameId/%s", g->id);
    else snprintf(out, cap, "https://www.espn.com/%s/game/_/gameId/%s", l, g->id);
}

// "2026-12-17T00:30Z" (seconds allowed) -> Unix seconds; 0: not a date
static long long days_civil(int y, int m, int d) {   // days since 1970-01-01 (Howard Hinnant's method)
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400, doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static long long date_seconds(const char *s) {
    int y, mo, d, h, mi, se = 0;
    if (sscanf(s, "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h, &mi, &se) < 5) return 0;
    if (y < 1970 || y > 2200 || mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 || se < 0 || se > 60) return 0;
    return days_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + se;
}

static int read_side(struct side *s, const char *a, const char *b) {
    const char *t, *te = json_in(a, b, "team", &t); if (!te) return -1;
    s->id = json_int(json_key(t, te, "id"), 0); s->score = json_int(json_key(a, b, "score"), 0);
    json_string(s->abbr, sizeof s->abbr, json_key(t, te, "abbreviation"));
    json_string(s->name, sizeof s->name, json_key(t, te, "shortDisplayName"));
    json_string(s->full, sizeof s->full, json_key(t, te, "displayName"));
    if (!s->full[0]) json_string(s->full, sizeof s->full, json_key(t, te, "name"));
    if (!s->name[0]) snprintf(s->name, sizeof s->name, "%.47s", s->full[0] ? s->full : s->abbr);
    if (!s->full[0]) snprintf(s->full, sizeof s->full, "%s", s->name);
    if (!s->abbr[0]) snprintf(s->abbr, sizeof s->abbr, "%.8s", s->name);
    const char *l, *le = json_in(a, b, "linescores", &l), *e, *p;
    if (le) while (s->n < MAX_PERIODS && (p = json_next(&l, le, &e))) s->by[s->n++] = (short)json_int(json_key(p, e, "value"), 0);
    return s->name[0] ? 0 : -1;
}
static void add_text(char *out, size_t cap, const char *sep, const char *s) {
    size_t n = strlen(out); if (!s[0] || n + strlen(sep) + strlen(s) + 1 > cap) return;
    snprintf(out + n, cap - n, "%s%s", n ? sep : "", s);
}
// One event (a game) at a..b. 0: read; -1: not a game with two teams.
static int read_game(struct game *g, int league, const char *a, const char *b) {
    memset(g, 0, sizeof *g); g->league = league;
    json_string(g->id, sizeof g->id, json_key(a, b, "id"));
    for (const char *c = g->id; *c; c++) if (*c < '0' || *c > '9') return -1;   // (it goes into an address)
    const char *cs, *ce = json_in(a, b, "competitions", &cs), *c, *cend; if (!g->id[0] || !ce) return -1;
    if (!(c = json_next(&cs, ce, &cend))) return -1;
    char t[48]; json_string(t, sizeof t, json_key(a, b, "date")); g->start = date_seconds(t);
    const char *tv = json_key(c, cend, "timeValid"); g->time_known = !tv || json_true(tv);

    const char *st, *se = json_in(a, b, "status", &st), *ty, *tye;
    if (!se) se = json_in(c, cend, "status", &st);
    if (!se || !(tye = json_in(st, se, "type", &ty))) return -1;
    char name[48], state[16]; json_string(name, sizeof name, json_key(ty, tye, "name")); json_string(state, sizeof state, json_key(ty, tye, "state"));
    json_string(g->detail, sizeof g->detail, json_key(ty, tye, "shortDetail"));
    g->period = json_int(json_key(st, se, "period"), 0);
    g->period_over = !strcmp(name, "STATUS_HALFTIME") || !strcmp(name, "STATUS_END_PERIOD");
    if (!strcmp(name, "STATUS_POSTPONED") || !strcmp(name, "STATUS_CANCELED") || !strcmp(name, "STATUS_FORFEIT") || !strcmp(name, "STATUS_ABANDONED")) {
        g->state = G_OFF; if (!g->detail[0]) json_string(g->detail, sizeof g->detail, json_key(ty, tye, "description"));
    } else g->state = !strcmp(state, "in") ? G_LIVE : !strcmp(state, "post") ? G_POST : G_PRE;

    const char *f, *fe = json_in(c, cend, "format", &f), *r, *re;
    if (fe && (re = json_in(f, fe, "regulation", &r))) g->regulation = json_int(json_key(r, re, "periods"), 0);
    if (g->regulation < 1) g->regulation = LEAGUES[league].rules == R_RUNS ? 9 : LEAGUES[league].group == SOCCER || league == 6 ? 2 : league == 3 ? 3 : 4;

    const char *co, *coe = json_in(c, cend, "competitors", &co), *p, *e; int got = 0;
    if (!coe) return -1;
    while ((p = json_next(&co, coe, &e))) {
        char where[16]; json_string(where, sizeof where, json_key(p, e, "homeAway"));
        int home = where[0] == 'h'; if (!read_side(home ? &g->home : &g->away, p, e)) got |= 1 << home;
    }
    if (got != 3) return -1;

    const char *v, *ve = json_in(c, cend, "venue", &v);
    if (ve) {
        char vn[80], city[40] = ""; json_string(vn, sizeof vn, json_key(v, ve, "fullName"));
        const char *ad, *ade = json_in(v, ve, "address", &ad); if (ade) json_string(city, sizeof city, json_key(ad, ade, "city"));
        add_text(g->venue, sizeof g->venue, "", vn); add_text(g->venue, sizeof g->venue, ", ", city);
    }
    const char *br, *bre = json_in(c, cend, "broadcasts", &br);
    if (bre) while ((p = json_next(&br, bre, &e))) {   // the national ones; with none of those, the first there is
        char m[24]; json_string(m, sizeof m, json_key(p, e, "market")); const char *n = json_key(p, e, "names");
        if (!n || *n != '[' || (strcmp(m, "national") && g->tv[0])) continue;
        for (n++; *n && *n != ']'; ) {
            if (*n != '"') { n++; continue; }
            char one[32]; json_string(one, sizeof one, n); if (!strstr(g->tv, one)) add_text(g->tv, sizeof g->tv, ", ", one);
            for (n++; *n && *n != '"'; n++) if (*n == '\\' && n[1]) n++;   // past the string
            if (*n) n++;
        }
    }
    // what happened last: the play (the US sports), or the goals (soccer)
    const char *si, *sie = json_in(c, cend, "situation", &si), *lp, *lpe;
    if (sie && (lpe = json_in(si, sie, "lastPlay", &lp))) json_string(g->last, sizeof g->last, json_key(lp, lpe, "text"));
    const char *de, *dee = json_in(c, cend, "details", &de);
    if (dee && LEAGUES[league].group == SOCCER) while ((p = json_next(&de, dee, &e))) {
        if (!json_true(json_key(p, e, "scoringPlay")) || json_true(json_key(p, e, "shootout"))) continue;
        char at[20] = "", who[40] = "", one[80]; const char *k, *ke = json_in(p, e, "clock", &k), *m, *me = json_in(p, e, "athletesInvolved", &m), *q, *qe;
        if (ke) json_string(at, sizeof at, json_key(k, ke, "displayValue"));
        if (me && (q = json_next(&m, me, &qe))) json_string(who, sizeof who, json_key(q, qe, "displayName"));
        int tid = 0; if ((ke = json_in(p, e, "team", &k))) tid = json_int(json_key(k, ke, "id"), 0);
        snprintf(one, sizeof one, "%s %s%s%s", at, who[0] ? who : tid == g->home.id ? g->home.abbr : g->away.abbr,
                 json_true(json_key(p, e, "ownGoal")) ? " (own goal)" : "", json_true(json_key(p, e, "penaltyKick")) ? " (pen)" : "");
        add_text(g->last, sizeof g->last, "; ", one);
    }
    return 0;
}
// A board (the league's games of the day, or of the week). Games read into g (max at most), or -1: not a board.
static int parse_board(const char *j, int league, struct game *g, int max) {
    while (js_space(*j)) j++;
    const char *end = *j == '{' ? json_skip(j) : NULL, *ev, *eve, *p, *e; int n = 0;
    if (!end || !(eve = json_in(j, end, "events", &ev))) return -1;
    while (n < max && (p = json_next(&ev, eve, &e))) if (!read_game(&g[n], league, p, e)) n++;
    return n;
}
// One game's own answer. 0, or -1.
static int parse_game(const char *j, int league, struct game *g) {
    while (js_space(*j)) j++;
    const char *end = *j == '{' ? json_skip(j) : NULL;
    return end ? read_game(g, league, j, end) : -1;
}

// ---- the teams
static const struct team *team_by_id(int group, int id) { for (int i = 0; i < TEAMS_N; i++) if (TEAMS[i].id == id && TEAMS[i].group == group) return &TEAMS[i]; return NULL; }
// What was typed, as the table's words are: small letters without accents, one space between words.
static void fold(char *out, size_t cap, const char *in) {
    static const char L1[] = "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";   // U+00C0..U+00FF
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && n + 1 < cap; p++) {
        int c = *p;
        if (c >= 'A' && c <= 'Z') c += 32;
        else if (c == 0xC3 && p[1] >= 0x80 && p[1] < 0xC0) c = L1[*++p - 0x80];
        else if (c == '\'' || c == '.') continue;
        else if (c == 0xE2 && p[1] == 0x80 && p[2] == 0x99) { p += 2; continue; }
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out[n++] = (char)c; else if (n && out[n - 1] != ' ') out[n++] = ' ';
    }
    while (n && out[n - 1] == ' ') n--;
    out[n] = 0;
}
static int has_word(const char *words, const char *w, size_t n, int whole) {
    for (const char *p = words; *p; ) { if (!strncmp(p, w, n) && (!whole || p[n] == ' ' || !p[n])) return 1; p += strcspn(p, " "); while (*p == ' ') p++; }
    return 0;
}
// Teams every typed word of which starts one of their words; those with each word whole first, then in the table's
// order (the big leagues before college). How many there are in all; the first max of them in out.
static int team_search(const char *typed, int *out, int max) {
    char q[96]; fold(q, sizeof q, typed); int n = 0; if (!q[0]) return 0;
    for (int whole = 1; whole >= 0; whole--) for (int i = 0; i < TEAMS_N; i++) {
        int all = 1, exact = 1;
        for (const char *p = q; *p; ) {
            size_t k = strcspn(p, " ");
            if (!has_word(TEAMS[i].words, p, k, 0)) { all = 0; break; }
            if (!has_word(TEAMS[i].words, p, k, 1)) exact = 0;
            p += k; while (*p == ' ') p++;
        }
        if (all && exact == whole) { if (n < max) out[n] = i; n++; }
    }
    return n;
}
// "Premier League, Champions League"
static void team_leagues(char *out, size_t cap, const struct team *t) { out[0] = 0; for (int i = 0; i < LEAGUES_N; i++) if (t->leagues >> i & 1) add_text(out, cap, ", ", LEAGUES[i].name); }
