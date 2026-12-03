/* AESBuilder: the DAP client (dap.h).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab.h"
#include "dap.h"

struct Dap {
    AbProcIo *proc;
    int seq, ended;
    char *in;
    size_t nin, capin;
};

Dap *dap_start(const char *cmdline, const char *dir)
{
    AbProcIo *p = proc_start_io(cmdline, dir);
    if (!p)
        return NULL;
    Dap *d = calloc(1, sizeof(*d));
    d->proc = p;
    return d;
}

void dap_stop(Dap *d)
{
    if (!d)
        return;
    proc_io_free(d->proc, 1);
    free(d->in);
    free(d);
}

int dap_ended(const Dap *d) { return !d || d->ended; }

int dap_request(Dap *d, const char *command, const char *arguments)
{
    JBuf b = { 0 };
    int seq = ++d->seq;
    jb_add(&b, "{\"seq\":%d,\"type\":\"request\",\"command\":", seq);
    jb_str(&b, command);
    if (arguments)
        jb_add(&b, ",\"arguments\":%s", arguments);
    jb_add(&b, "}");
    char head[64];
    int k = snprintf(head, sizeof(head), "Content-Length: %u\r\n\r\n", (unsigned)b.n);
    if (proc_io_write(d->proc, head, (size_t)k) || proc_io_write(d->proc, b.s, b.n))
        d->ended = 1;
    if (getenv("AESB_DAP_LOG"))
        ab_trace("dap> %s", b.s);
    jb_free(&b);
    return seq;
}

static Json *take(Dap *d)
{
    char *hdr_end = NULL;
    for (size_t i = 0; i + 3 < d->nin; i++)
        if (!memcmp(d->in + i, "\r\n\r\n", 4)) {
            hdr_end = d->in + i;
            break;
        }
    if (!hdr_end)
        return NULL;
    size_t len = 0;
    for (char *p = d->in; p < hdr_end; p++)
        if (!_strnicmp(p, "Content-Length:", 15)) {
            len = (size_t)strtoul(p + 15, NULL, 10);
            break;
        }
    size_t body = (size_t)(hdr_end + 4 - d->in);
    if (d->nin < body + len)
        return NULL;
    if (getenv("AESB_DAP_LOG"))
        ab_trace("dap< %.*s", (int)(len < 400 ? len : 400), d->in + body);
    Json *j = json_parse(d->in + body, len);
    memmove(d->in, d->in + body + len, d->nin - body - len);
    d->nin -= body + len;
    return j ? j : json_parse("{}", 2);
}

Json *dap_next(Dap *d)
{
    if (!d || d->ended)
        return NULL;
    for (;;) {
        Json *j = take(d);
        if (j)
            return j;
        if (d->capin - d->nin < 65536) {
            d->capin = d->capin * 2 + 65536;
            d->in = realloc(d->in, d->capin);
        }
        int n = proc_io_read(d->proc, d->in + d->nin, (int)(d->capin - d->nin));
        if (n < 0) {
            d->ended = 1;
            return NULL;
        }
        if (!n)
            return NULL;
        d->nin += (size_t)n;
    }
}
