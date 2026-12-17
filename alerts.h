// alerts.h - when a game is worth a toast and a buzz. One struct watch per game followed; alert_step() gets each new
// look at the game and says what to tell, if anything. No phone, no network, no clock of its own: tests/test_parts.c.
// The first look only notes where the game stands, so nothing that happened before is told. What happened between two
// looks makes one alert. ESPN's servers do not all answer alike: now and then one gives the score of a moment ago, and a
// score can be taken back by the referees. A score that goes down is never told, and going back up to where it already
// was within REGAIN_S isn't either.
#pragma once
#include "source.h"

#define REGAIN_S 90.0
enum { A_START = 1, A_SCORE = 2, A_PERIOD = 4, A_LEAD = 8, A_FINAL = 16 };
enum { F_AWAY = 1, F_HOME = 2 };   // which of its teams are followed
struct alert_opts { int opponent, edges; };   // edges: starts and finals
struct watch {
    int have; enum state state;
    int score[2], peak[2]; double fell[2];   // away, home: the last score, the highest, when it fell below that
    int lead, periods, started, ended;       // lead: who led last (-1 away, 1 home, 0 nobody yet); periods: over so far
};
struct alert { int what; char title[80], body[200]; };

static void score_line(char *out, size_t cap, const struct game *g) {
    int soc = LEAGUES[g->league].group == SOCCER; const struct side *a = soc ? &g->home : &g->away, *b = soc ? &g->away : &g->home;
    int s = strlen(a->name) + strlen(b->name) > 28;   // (both must fit on one line)
    snprintf(out, cap, "%s %d - %d %s", s ? a->abbr : a->name, a->score, b->score, s ? b->abbr : b->name);
}
static const char *period_name(char *out, size_t cap, const struct game *g, int p) {
    static const char *const N[] = {"1st", "2nd", "3rd", "4th"};
    if (p == 5 && LEAGUES[g->league].group == 3 && strstr(g->detail, "SO")) snprintf(out, cap, "SO");   // (hockey's shootout counts as a period)
    else if (p > g->regulation && LEAGUES[g->league].rules != R_RUNS) { if (p == g->regulation + 1) snprintf(out, cap, "OT"); else snprintf(out, cap, "%dOT", p - g->regulation); }
    else if (p >= 1 && p <= 4) snprintf(out, cap, "%s", N[p - 1]);
    else snprintf(out, cap, "%d%s", p, p % 10 == 1 && p % 100 != 11 ? "st" : p % 10 == 2 && p % 100 != 12 ? "nd" : p % 10 == 3 && p % 100 != 13 ? "rd" : "th");
    return out;
}
static int leader(const struct game *g) { return g->away.score > g->home.score ? -1 : g->home.score > g->away.score; }
static int periods_over(const struct game *g) { return g->state != G_LIVE || g->period < 1 ? 0 : g->period_over ? g->period : g->period - 1; }

static void watch_note(struct watch *w, const struct game *g) {   // the game as it stands, told to nobody
    memset(w, 0, sizeof *w); w->have = 1; w->state = g->state;
    w->score[0] = w->peak[0] = g->away.score; w->score[1] = w->peak[1] = g->home.score;
    w->lead = leader(g); w->periods = periods_over(g); w->started = g->state != G_PRE; w->ended = g->state == G_POST;
}
// Returns what to tell (A_* bits, the same in a->what), 0: nothing.
static int alert_step(struct watch *w, const struct game *g, int follow, const struct alert_opts *o, double now, struct alert *a) {
    memset(a, 0, sizeof *a);
    if (!w->have) { watch_note(w, g); return 0; }
    if (g->state == G_OFF || (g->state == G_PRE && w->started)) return 0;   // (called off, or an answer from before the start)
    if (w->ended) return 0;
    int hoops = LEAGUES[g->league].rules == R_HOOPS, s[2] = {g->away.score, g->home.score}, up[2], what = 0;
    for (int i = 0; i < 2; i++) {
        int slip = w->score[i] < w->peak[i] && now - w->fell[i] <= REGAIN_S;   // (it fell a moment ago)
        up[i] = 0;
        if (s[i] < w->score[i]) w->fell[i] = now;
        else if (s[i] > w->score[i] && !(slip && s[i] == w->peak[i])) { up[i] = s[i] - (slip && s[i] > w->peak[i] ? w->peak[i] : w->score[i]); w->peak[i] = s[i]; }
        w->score[i] = s[i];
    }
    int mine = (up[0] && follow & F_AWAY) || (up[1] && follow & F_HOME), theirs = (up[0] && !(follow & F_AWAY)) || (up[1] && !(follow & F_HOME));
    if (g->state == G_LIVE && !w->started) { w->started = 1; if (o->edges) what |= A_START; }
    if (g->state == G_POST) { w->started = w->ended = 1; if (o->edges) what |= A_FINAL; }
    if (!hoops && (mine || (theirs && o->opponent))) what |= A_SCORE;
    int over = periods_over(g), lead = leader(g);
    if (over > w->periods) { w->periods = over; if (hoops) what |= A_PERIOD; }
    if (lead && lead != w->lead) { if (hoops && w->lead && g->state == G_LIVE && g->period >= g->regulation) what |= A_LEAD; w->lead = lead; }
    w->state = g->state;
    if (!(a->what = what)) return 0;

    char line[140], p[12]; score_line(line, sizeof line, g);
    const struct side *one = up[0] && up[1] ? NULL : up[0] ? &g->away : &g->home;
    if (what & A_FINAL) snprintf(a->title, sizeof a->title, "Final");
    else if (what & A_SCORE) {
        if (up[0] && up[1]) snprintf(a->title, sizeof a->title, "Both teams scored");
        else if (LEAGUES[g->league].rules == R_GOALS) snprintf(a->title, sizeof a->title, "Goal: %s", one->name);
        else snprintf(a->title, sizeof a->title, "%s score %d", one->name, up[0] + up[1]);
    }
    else if (what & A_LEAD) snprintf(a->title, sizeof a->title, "%s take the lead", lead < 0 ? g->away.name : g->home.name);
    else if (what & A_PERIOD) {
        if (w->periods * 2 == g->regulation) snprintf(a->title, sizeof a->title, "Halftime");
        else snprintf(a->title, sizeof a->title, "End of %s", period_name(p, sizeof p, g, w->periods));
    }
    else snprintf(a->title, sizeof a->title, "Game on");
    if (what == A_START) {
        int soc = LEAGUES[g->league].group == SOCCER;
        snprintf(a->body, sizeof a->body, "%s %s %s", soc ? g->home.name : g->away.name, soc ? "v" : "at", soc ? g->away.name : g->home.name);
    } else if (what & A_FINAL) snprintf(a->body, sizeof a->body, "%s%s%s%s", line, strcmp(g->detail, "Final") && strcmp(g->detail, "FT") && g->detail[0] ? " (" : "",
                                        strcmp(g->detail, "Final") && strcmp(g->detail, "FT") ? g->detail : "", strcmp(g->detail, "Final") && strcmp(g->detail, "FT") && g->detail[0] ? ")" : "");
    else if (g->detail[0] && !(what & A_PERIOD)) snprintf(a->body, sizeof a->body, "%s (%s)", line, g->detail);
    else snprintf(a->body, sizeof a->body, "%s", line);
    return what;
}
