// live.c - `make live`: one request per league to the real server (certificate checked), read by the app's own code.
#include <time.h>
#include <unistd.h>
#include "../source.h"
#include "../fetch.h"
int main(void) {
    static struct game g[240]; int bad = 0;
    for (int l = 0; l < LEAGUES_N; l++) {
        char path[200], why[200], *b; size_t n; int st; board_path(path, sizeof path, l); int e = fetch(path, &b, &n, &st, why, sizeof why);
        if (e || st != 200) { printf("%-11s FAILED: net %d, HTTP %d, %s\n", LEAGUES[l].key, e, st, why); if (!e) free(b); bad++; sleep(2); continue; }
        int k = parse_board(b, l, g, 240), live = 0, known = 0; for (int i = 0; i < k; i++) { live += g[i].state == G_LIVE; known += team_by_id(LEAGUES[l].group, g[i].home.id) && team_by_id(LEAGUES[l].group, g[i].away.id); }
        printf("%-11s %7zu bytes, %3d games, %d live, both teams known in %d%s%s%s%s%s\n", LEAGUES[l].key, n, k, live, known, k > 0 ? ": " : "", k > 0 ? g[0].away.name : "", k > 0 ? " / " : "", k > 0 ? g[0].home.name : "", k > 0 ? g[0].state == G_PRE ? " (to come)" : "" : "");
        if (k < 0) bad++;
        free(b); sleep(1);
    }
    puts(bad ? "live: some failed" : "live: ok"); return bad != 0;
}
