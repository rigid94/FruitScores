// when.h - game times in the player's time zone: the zones offered, their summer time, and "Thu 8:15 PM".
#pragma once
#include "source.h"

enum dst { DST_NONE, DST_US, DST_EU };
struct zone { const char *key, *name; int minutes; enum dst dst; };   // key: what the settings file holds
static const struct zone ZONES[] = {
    {"et", "Eastern", -300, DST_US}, {"ct", "Central", -360, DST_US}, {"mt", "Mountain", -420, DST_US}, {"az", "Arizona", -420, DST_NONE},
    {"pt", "Pacific", -480, DST_US}, {"ak", "Alaska", -540, DST_US}, {"hi", "Hawaii", -600, DST_NONE}, {"utc", "UTC", 0, DST_NONE},
    {"uk", "UK", 0, DST_EU}, {"cet", "Central Europe", 60, DST_EU},
};
#define ZONES_N ((int)(sizeof ZONES / sizeof ZONES[0]))

static int year_of(long long t) {
    long long d = t / 86400; int y = 1970 + (int)(d / 366);
    while (days_civil(y + 1, 1, 1) <= d) y++;
    return y;
}
static int weekday(long long day) { return (int)((day % 7 + 11) % 7); }   // 0: Sunday (day 0 was a Thursday)
static long long nth_sunday(int y, int m, int n) {   // n 1..: the n-th of the month; 0: its last
    if (n) { long long d = days_civil(y, m, 1); return d + (7 - weekday(d)) % 7 + 7 * (n - 1); }
    long long d = days_civil(y, m, 31); return d - weekday(d);   // (March and October, both 31 days long)
}
static long long zone_offset(const struct zone *z, long long t) {   // seconds to add to UTC
    long long off = z->minutes * 60LL, a, b; int y = year_of(t);
    if (z->dst == DST_US) { a = nth_sunday(y, 3, 2) * 86400 + 7200 - off; b = nth_sunday(y, 11, 1) * 86400 + 3600 - off; }        // 2 a.m. here, both
    else if (z->dst == DST_EU) { a = nth_sunday(y, 3, 0) * 86400 + 3600; b = nth_sunday(y, 10, 0) * 86400 + 3600; }                // 1 a.m. UTC, both
    else return off;
    return off + (t >= a && t < b ? 3600 : 0);
}
// "8:15 PM" today, "Thu 8:15 PM" within a week, "Feb 19, 1:05 PM" later; no hour while it isn't set ("Thu, time not set").
static void when_text(char *out, size_t cap, const struct game *g, const struct zone *z, int h24, long long now) {
    static const char *const D[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"}, *const M[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    if (!g->start) { snprintf(out, cap, "Time not set"); return; }
    long long off = zone_offset(g->time_known ? z : &ZONES[0], g->start), t = g->start + off, d = t / 86400, today = (now + zone_offset(z, now)) / 86400;   // (a day without an hour is Eastern's)
    int s = (int)(t % 86400), h = s / 3600, mi = s / 60 % 60, y = year_of(t), m = 1; char day[24] = "", hm[16];
    while (m < 12 && days_civil(y, m + 1, 1) <= d) m++;
    if (d > today - 7 && d < today + 7 && d != today) snprintf(day, sizeof day, "%s", D[weekday(d)]);
    else if (d != today) snprintf(day, sizeof day, "%s %d", M[m - 1], (int)(d - days_civil(y, m, 1)) + 1);
    if (h24) snprintf(hm, sizeof hm, "%02d:%02d", h, mi); else snprintf(hm, sizeof hm, "%d:%02d %s", h % 12 ? h % 12 : 12, mi, h < 12 ? "AM" : "PM");
    if (!g->time_known) snprintf(out, cap, "%s, time not set", day[0] ? day : "Today");
    else snprintf(out, cap, "%s%s%s", day, day[0] ? day[3] ? ", " : " " : "", hm);
}
