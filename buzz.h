// buzz.h - shakes the controller through the game's own SET_CONTROL_SHAKE native, as FruityMusic's bass rumble does.
#pragma once
enum { BUZZ_SHORT, BUZZ_DOUBLE, BUZZ_LONG };
enum { BUZZ_OK, BUZZ_NOGAME, BUZZ_OTHER_GAME, BUZZ_UNKNOWN, BUZZ_CHANGED, BUZZ_FAILED };   // buzz()'s answers
// On a worker thread only: it waits for the game. strength: 1..256. Nothing is called unless the running game is the
// build the address is from and the code there is what was noted on this console (buzz_learn).
int buzz(int pattern, int strength, char *why, unsigned why_n);
int buzz_learn(char *why, unsigned why_n);   // reads the code at the address and notes it ("shake.sig"): reads only
int buzz_known(void);                        // 1: noted
