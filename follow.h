// follow.h - the followed teams and their line in the settings file: "0:1 7:359" (team group:team id); and the picked
// games, told about whoever plays: "0:401873124:1797556500" (league:game id:start).
#pragma once
#include "alerts.h"
#define MAX_FOLLOW 20
struct follow { int n; struct { int group, id; } t[MAX_FOLLOW]; };
static int follow_at(const struct follow *f, int group, int id) { for (int i = 0; i < f->n; i++) if (f->t[i].group == group && f->t[i].id == id) return i; return -1; }
static int follow_add(struct follow *f, int group, int id) {   // 0, or -1: full
    if (follow_at(f, group, id) >= 0) return 0;
    if (f->n == MAX_FOLLOW) return -1;
    f->t[f->n].group = group; f->t[f->n++].id = id; return 0;
}
static void follow_drop(struct follow *f, int group, int id) { int i = follow_at(f, group, id); if (i >= 0) { f->n--; memmove(&f->t[i], &f->t[i + 1], sizeof f->t[0] * (size_t)(f->n - i)); } }
static void follow_text(char *out, size_t cap, const struct follow *f) {
    size_t n = 0; out[0] = 0;
    for (int i = 0; i < f->n && n + 16 < cap; i++) n += (size_t)snprintf(out + n, cap - n, "%s%d:%d", i ? " " : "", f->t[i].group, f->t[i].id);
}
static void follow_read(struct follow *f, const char *s) {
    int g, id, k; f->n = 0;
    while (sscanf(s, " %d:%d%n", &g, &id, &k) == 2) { if (team_by_id(g, id)) follow_add(f, g, id); s += k; }   // (a team the table lost is left out)
}
static int follow_bits(const struct follow *f, const struct game *g) {
    int gr = LEAGUES[g->league].group; return (follow_at(f, gr, g->away.id) >= 0 ? F_AWAY : 0) | (follow_at(f, gr, g->home.id) >= 0 ? F_HOME : 0);
}
static unsigned follow_leagues(const struct follow *f) { unsigned m = 0; for (int i = 0; i < f->n; i++) { const struct team *t = team_by_id(f->t[i].group, f->t[i].id); if (t) m |= t->leagues; } return m; }

#define MAX_PINS 10            // (their line must fit a setting: 255 characters)
#define PIN_KEEP_S 86400       // a picked game is forgotten this long after its start
struct pins { int n; struct { int league; char id[12]; long long start; double due; } p[MAX_PINS]; };
static int pin_at(const struct pins *p, int league, const char *id) { for (int i = 0; i < p->n; i++) if (p->p[i].league == league && !strcmp(p->p[i].id, id)) return i; return -1; }
static int pin_add(struct pins *p, int league, const char *id, long long start) {   // 0; -1: full, or an id that doesn't fit
    if (pin_at(p, league, id) >= 0) return 0;
    if (p->n == MAX_PINS || strlen(id) >= sizeof p->p[0].id || !id[0]) return -1;
    memset(&p->p[p->n], 0, sizeof p->p[0]); p->p[p->n].league = league; snprintf(p->p[p->n].id, sizeof p->p[0].id, "%s", id); p->p[p->n++].start = start; return 0;
}
static void pin_drop(struct pins *p, int i) { p->n--; memmove(&p->p[i], &p->p[i + 1], sizeof p->p[0] * (size_t)(p->n - i)); }
static void pin_text(char *out, size_t cap, const struct pins *p) {
    size_t n = 0; out[0] = 0;
    for (int i = 0; i < p->n && n + 30 < cap; i++) n += (size_t)snprintf(out + n, cap - n, "%s%d:%s:%lld", i ? " " : "", p->p[i].league, p->p[i].id, p->p[i].start);
}
static void pin_read(struct pins *p, const char *s, long long now) {
    int l, k; char id[12]; long long t; p->n = 0;
    while (sscanf(s, " %d:%11[0-9]:%lld%n", &l, id, &t, &k) == 3) { if (l >= 0 && l < LEAGUES_N && (!t || now < t + PIN_KEEP_S)) pin_add(p, l, id, t); s += k; }
}
