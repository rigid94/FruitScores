// fetch.h - HTTPS GETs from the scores' server, over one kept connection, gzip unpacked (net/: BearSSL, built-in roots).
#pragma once
#include <stddef.h>
#include "net/net.h"

#define FETCH_AGENT "FruitScores/0.4.1 (FruitBasket phone app)"
#define FETCH_MAX_WIRE (2u << 20)
#define FETCH_MAX_BODY (8u << 20)   // a full college football Saturday is about 2 MB unpacked
// One thread at a time (the app's worker). 0: the server answered: *status, *body (malloc'd, 0-terminated, the caller
// frees) and *len. < 0: NET_E*, nothing to free; why: a line for the log.
int fetch(const char *path, char **body, size_t *len, int *status, char *why, size_t why_n);
void fetch_endpoint(const char *host, int port, int tls);   // another server (tests, replay); NULL: the real one
// gz.c: a gzip file -> what is in it (malloc'd, 0-terminated). NULL: damaged, or larger than max.
char *gunzip(const void *gz, size_t n, size_t max, size_t *len);
