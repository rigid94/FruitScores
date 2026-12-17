// fake_fetch.c - fetch() for the PC test: no network; ESPN's answers made from the test's table of games (fake_fetch.h).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "fetch.h"
#include "source.h"
#include "fake_fetch.h"

struct fake_game fake[64]; int fake_n, fake_asked, fake_boards, fake_singles, fake_status, fake_down, fake_junk; char fake_last[300];
const char *net_strerror(int e) { return e == NET_ECONNECT ? "couldn't connect" : e ? "error" : "ok"; }
void fetch_endpoint(const char *host, int port, int tls) { (void)host; (void)port; (void)tls; }

static size_t side(char *o, size_t cap, const char *where, int group, int id, int score) {
    const struct team *t = team_by_id(group, id); if (!t) { fprintf(stderr, "fake_fetch: no team %d:%d\n", group, id); abort(); }
    const char *n = strrchr(t->name, ' '); n = group == SOCCER || !n ? t->name : n + 1;
    return (size_t)snprintf(o, cap, "{\"homeAway\":\"%s\",\"score\":\"%d\",\"team\":{\"id\":\"%d\",\"abbreviation\":\"%s\",\"displayName\":\"%s\",\"shortDisplayName\":\"%s\"},\"linescores\":[{\"value\":%d.0}]}", where, score, id, t->abbr, t->name, n, score);
}
static size_t event(char *o, size_t cap, const struct fake_game *g) {
    char d[40]; time_t s = (time_t)g->start; struct tm tm; gmtime_r(&s, &tm); strftime(d, sizeof d, "%Y-%m-%dT%H:%MZ", &tm); int gr = LEAGUES[g->league].group;
    size_t n = (size_t)snprintf(o, cap, "{\"id\":\"%s\",\"date\":\"%s\",\"competitions\":[{\"timeValid\":true,\"venue\":{\"fullName\":\"The Place\"},\"competitors\":[", g->id, d);
    n += side(o + n, cap - n, "home", gr, g->home, g->hs); o[n++] = ','; n += side(o + n, cap - n, "away", gr, g->away, g->as);
    return n + (size_t)snprintf(o + n, cap - n, "]}],\"status\":{\"period\":%d,\"type\":{\"name\":\"%s\",\"state\":\"%s\",\"shortDetail\":\"%s\"}}}", g->period, g->name, g->state, g->detail);
}
int fetch(const char *path, char **body, size_t *len, int *status, char *why, size_t why_n) {
    *body = NULL; *len = 0; *status = 0; if (why_n) why[0] = 0;
    fake_asked++; snprintf(fake_last, sizeof fake_last, "%s", path);
    if (fake_down) { snprintf(why, why_n, "couldn't connect"); return NET_ECONNECT; }
    if (fake_status || fake_junk) { *status = fake_status ? fake_status : 200; *body = strdup("<html>no</html>"); *len = 15; return 0; }
    int l = -1; size_t k = 0;
    for (int i = 0; i < LEAGUES_N; i++) { char b[200]; k = (size_t)snprintf(b, sizeof b, API_BASE "%s/scoreboard", LEAGUES[i].path); if (!strncmp(path, b, k)) { l = i; break; } }
    if (l < 0) { fprintf(stderr, "fake_fetch: unexpected address %s\n", path); abort(); }
    char *o = malloc(100000); size_t n = 0;
    if (path[k] == '/') {
        fake_singles++;
        for (int i = 0; i < fake_n; i++) if (fake[i].league == l && !strcmp(fake[i].id, path + k + 1)) n = event(o, 100000, &fake[i]);
        if (!n) { free(o); *status = 404; *body = strdup("{}"); *len = 2; return 0; }
    } else {
        fake_boards++; if (strcmp(path + k, LEAGUES[l].query)) { fprintf(stderr, "fake_fetch: unexpected query %s\n", path); abort(); }
        n = (size_t)sprintf(o, "{\"events\":["); int some = 0;
        for (int i = 0; i < fake_n; i++) if (fake[i].league == l) { if (some++) o[n++] = ','; n += event(o + n, 100000 - n, &fake[i]); }
        n += (size_t)sprintf(o + n, "]}");
    }
    *status = 200; *body = o; *len = n; return 0;
}
