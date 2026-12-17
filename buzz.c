// buzz.c - the controller's shake (buzz.h). The address and the arguments {control 0, milliseconds, frequency 0..256} are
// FruityMusic's (src/radio/rumble.c, Copyright (C) 2026 hadobedo, GPL-3.0-or-later). FruitBasket's table of checked
// game addresses doesn't have this one, so the check is made here.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "phone.h"
#include "buzz.h"

#define SHAKE_FN   0x702F3B0ull
#define SHAKE_GAME "01.002.001"
static const uint8_t PROLOGUE[4] = {0x55, 0x48, 0x89, 0xe5};   // how every native in FruitBasket's table starts

static void hex(char *out, const uint8_t *b) { for (int i = 0; i < 16; i++) sprintf(out + 2 * i, "%02x", b[i]); }
static int noted(char *out) {
    char path[300]; snprintf(path, sizeof path, "%s/shake.sig", phone_dir()); out[0] = 0;
    FILE *f = fopen(path, "r"); if (!f) return 0;
    int ok = fscanf(f, "%32s", out) == 1 && strlen(out) == 32; fclose(f); return ok;
}
int buzz_known(void) { char h[33]; return noted(h); }
static int look(char *h, char *why, unsigned why_n) {
    const char *v = phone_game_version(); uint8_t b[16];
    if (!phone_game_pid()) { snprintf(why, why_n, "no game"); return BUZZ_NOGAME; }
    if (strcmp(v, SHAKE_GAME)) { snprintf(why, why_n, "the game is %s, the address is for %s", v[0] ? v : "unknown", SHAKE_GAME); return BUZZ_OTHER_GAME; }
    int e = phone_game_read(SHAKE_FN, b, sizeof b);
    if (e) { snprintf(why, why_n, "the game's code couldn't be read (%d)", e); return BUZZ_FAILED; }
    hex(h, b);
    if (memcmp(b, PROLOGUE, 4)) { snprintf(why, why_n, "not a function's start: %s", h); return BUZZ_CHANGED; }
    return BUZZ_OK;
}
int buzz_learn(char *why, unsigned why_n) {
    char h[33], path[300]; int e = look(h, why, why_n); if (e) return e;
    snprintf(path, sizeof path, "%s/shake.sig", phone_dir());
    FILE *f = fopen(path, "w"); int bad = !f || fprintf(f, "%s\n", h) < 0; if (f) bad |= fclose(f) != 0;
    snprintf(why, why_n, "%s %s", bad ? "couldn't note" : "noted", h); return bad ? BUZZ_FAILED : BUZZ_OK;
}
static int shake(int ms, int strength, char *why, unsigned why_n) {
    uint64_t a[3] = {0, (uint64_t)ms, (uint64_t)(strength < 1 ? 1 : strength > 256 ? 256 : strength)}, r[3];
    int e = phone_native(SHAKE_FN, a, 3, r, PHONE_NATIVE_ANY_TIME | PHONE_NATIVE_WAIT(3));
    if (e) snprintf(why, why_n, "the shake call failed (%d)", e);
    return e ? BUZZ_FAILED : BUZZ_OK;
}
int buzz(int pattern, int strength, char *why, unsigned why_n) {
    char want[33], have[33]; why[0] = 0;
    if (!noted(want)) { snprintf(why, why_n, "not set up (the \"probebuzz\" test)"); return BUZZ_UNKNOWN; }
    int e = look(have, why, why_n); if (e) return e;
    if (strcmp(want, have)) { snprintf(why, why_n, "the code changed: %s", have); return BUZZ_CHANGED; }
    if (pattern == BUZZ_LONG) return shake(500, strength, why, why_n);
    if ((e = shake(150, strength, why, why_n)) || pattern == BUZZ_SHORT) return e;
    usleep(300000); return shake(150, strength, why, why_n);
}
