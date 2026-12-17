// fetch.c - HTTPS GETs from the scores' server (fetch.h).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fetch.h"
#include "source.h"

static char g_host[64] = API_HOST; static int g_port = 443, g_tls = 1; static http_client *g_c;
void fetch_endpoint(const char *host, int port, int tls) {
    snprintf(g_host, sizeof g_host, "%s", host ? host : API_HOST); g_port = host ? port : 443; g_tls = host ? tls : 1;
    http_free(g_c); g_c = NULL;
}
int fetch(const char *path, char **body, size_t *len, int *status, char *why, size_t why_n) {
    *body = NULL; *len = 0; *status = 0; if (why_n) why[0] = 0;
    if (path[0] != '/') { snprintf(why, why_n, "not a path"); return NET_EPROTO; }
    for (const char *c = path; *c; c++) if ((unsigned char)*c <= ' ' || (unsigned char)*c >= 0x7f) { snprintf(why, why_n, "not a path"); return NET_EPROTO; }
    if (!g_c && !(g_c = http_new(g_host, g_port, g_tls))) return NET_ENOMEM;
    http_resp r; int e = http_request(g_c, "GET", path, "User-Agent: " FETCH_AGENT "\r\nAccept-Encoding: gzip\r\n", NULL, 0, &r, FETCH_MAX_WIRE);
    if (e) { snprintf(why, why_n, "%s", http_why(g_c)); http_free(g_c); g_c = NULL; return e; }
    char enc[32]; *status = r.status;
    if (http_header(&r, "Content-Encoding", enc, sizeof enc) && strstr(enc, "gzip") && r.len) {
        *body = gunzip(r.body, r.len, FETCH_MAX_BODY, len);
        if (!*body) { snprintf(why, why_n, "the packed answer is damaged (%zu bytes)", r.len); e = NET_EPROTO; }
    } else { *body = r.body; *len = r.len; r.body = NULL; }
    http_resp_free(&r);
    return e;
}
