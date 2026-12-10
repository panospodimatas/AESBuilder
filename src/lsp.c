/* AESBuilder: the LSP client (lsp.h).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#ifdef _WIN32
#include <process.h>
#endif
#include "ab.h"
#include "lsp.h"

struct Lsp {
    AbProcIo *proc;
    int ready, ended, next_id, init_id;
    char *in;                       /* what clangd wrote, not yet a whole message */
    size_t nin, capin;
    char **waiting;                 /* written before it was ready */
    int nwaiting;
};

static void frame(Lsp *l, const char *body)
{
    char head[64];
    size_t n = strlen(body);
    int k = snprintf(head, sizeof(head), "Content-Length: %u\r\n\r\n", (unsigned)n);
    if (proc_io_write(l->proc, head, (size_t)k) || proc_io_write(l->proc, body, n))
        l->ended = 1;
}

static void send_body(Lsp *l, char *body, int always)
{
    if (l->ready || always) {
        frame(l, body);
        free(body);
        return;
    }
    l->waiting = realloc(l->waiting, (size_t)(l->nwaiting + 1) * sizeof(char *));
    l->waiting[l->nwaiting++] = body;
}

int lsp_request(Lsp *l, const char *method, const char *params)
{
    JBuf b = { 0 };
    int id = ++l->next_id;
    jb_add(&b, "{\"jsonrpc\":\"2.0\",\"id\":%d,\"method\":", id);
    jb_str(&b, method);
    jb_add(&b, ",\"params\":%s}", params ? params : "{}");
    send_body(l, b.s, 0);
    return id;
}

void lsp_notify(Lsp *l, const char *method, const char *params)
{
    JBuf b = { 0 };
    jb_add(&b, "{\"jsonrpc\":\"2.0\",\"method\":");
    jb_str(&b, method);
    jb_add(&b, ",\"params\":%s}", params ? params : "{}");
    send_body(l, b.s, 0);
}

void lsp_respond(Lsp *l, int id, const char *result)
{
    JBuf b = { 0 };
    jb_add(&b, "{\"jsonrpc\":\"2.0\",\"id\":%d,\"result\":%s}", id, result ? result : "null");
    send_body(l, b.s, 0);
}

char *lsp_uri(const char *path)
{
    JBuf b = { 0 };
    jb_add(&b, path[0] == '/' ? "file://" : "file:///");     /* (/home/...; C:\\...) */
    for (const unsigned char *p = (const unsigned char *)path; *p; p++) {
        if (*p == '\\')
            jb_add(&b, "/");
        else if (isalnum(*p) || strchr("-._~/:", *p))
            jb_add(&b, "%c", *p);
        else
            jb_add(&b, "%%%02X", *p);
    }
    return b.s;
}

char *lsp_path(const char *uri)
{
    const char *p = uri;
    if (!strncmp(p, "file://", 7))
        p += 7;
    if (p[0] == '/' && isalpha((unsigned char)p[1]) && (p[2] == ':' || (p[2] == '%' && p[3] == '3')))
        p++;                                /* /C:/... -> C:/... */
    char *out = malloc(strlen(p) + 1), *w = out;
    for (; *p; p++) {
        if (*p == '%' && isxdigit((unsigned char)p[1]) && isxdigit((unsigned char)p[2])) {
            char h[3] = { p[1], p[2], 0 };
            *w++ = (char)strtol(h, NULL, 16);
            p += 2;
        } else {
            *w++ = *p == '/' ? AB_SEPC : *p;
        }
    }
    *w = 0;
    return out;
}

Lsp *lsp_start(const char *cmdline, const char *root)
{
    AbProcIo *p = proc_start_io(cmdline, root);
    if (!p)
        return NULL;
    Lsp *l = calloc(1, sizeof(*l));
    l->proc = p;
    char *uri = lsp_uri(root);
    JBuf b = { 0 };
    jb_add(&b, "{\"processId\":%d,\"rootUri\":", _getpid());
    jb_str(&b, uri);
    jb_add(&b, ",\"capabilities\":{"
               "\"general\":{\"positionEncodings\":[\"utf-8\"]},"
               "\"textDocument\":{"
               "\"synchronization\":{\"didSave\":true},"
               "\"completion\":{\"completionItem\":{\"snippetSupport\":false}},"
               "\"signatureHelp\":{\"signatureInformation\":{\"parameterInformation\":{\"labelOffsetSupport\":true}}},"
               "\"publishDiagnostics\":{}}},"
               "\"offsetEncoding\":[\"utf-8\"]}");
    free(uri);
    l->init_id = ++l->next_id;
    JBuf m = { 0 };
    jb_add(&m, "{\"jsonrpc\":\"2.0\",\"id\":%d,\"method\":\"initialize\",\"params\":%s}", l->init_id, b.s);
    jb_free(&b);
    send_body(l, m.s, 1);
    return l;
}

void lsp_stop(Lsp *l)
{
    if (!l)
        return;
    if (l->ready && !l->ended) {
        lsp_request(l, "shutdown", NULL);
        lsp_notify(l, "exit", NULL);
    }
    proc_io_free(l->proc, 1);
    for (int i = 0; i < l->nwaiting; i++)
        free(l->waiting[i]);
    free(l->waiting);
    free(l->in);
    free(l);
}

int lsp_ready(const Lsp *l) { return l && l->ready; }
int lsp_ended(const Lsp *l) { return !l || l->ended; }

/* a whole message in what was read: its body parsed, taken out */
static Json *take(Lsp *l)
{
    char *hdr_end = NULL;
    for (size_t i = 0; i + 3 < l->nin; i++)
        if (!memcmp(l->in + i, "\r\n\r\n", 4)) {
            hdr_end = l->in + i;
            break;
        }
    if (!hdr_end)
        return NULL;
    size_t len = 0;
    for (char *p = l->in; p < hdr_end; p++)
        if (!_strnicmp(p, "Content-Length:", 15)) {
            len = (size_t)strtoul(p + 15, NULL, 10);
            break;
        }
    size_t body = (size_t)(hdr_end + 4 - l->in);
    if (l->nin < body + len)
        return NULL;
    Json *j = json_parse(l->in + body, len);
    memmove(l->in, l->in + body + len, l->nin - body - len);
    l->nin -= body + len;
    return j ? j : json_parse("{}", 2);
}

Json *lsp_next(Lsp *l)
{
    if (!l || l->ended)
        return NULL;
    for (;;) {
        Json *j = take(l);
        if (j) {
            if (!l->ready && json_num(json_get(j, "id"), -1) == l->init_id) {
                l->ready = 1;               /* initialized: what waited goes */
                frame(l, "{\"jsonrpc\":\"2.0\",\"method\":\"initialized\",\"params\":{}}");
                for (int i = 0; i < l->nwaiting; i++) {
                    frame(l, l->waiting[i]);
                    free(l->waiting[i]);
                }
                l->nwaiting = 0;
            }
            return j;
        }
        if (l->capin - l->nin < 65536) {
            l->capin = l->capin * 2 + 65536;
            l->in = realloc(l->in, l->capin);
        }
        int n = proc_io_read(l->proc, l->in + l->nin, (int)(l->capin - l->nin));
        if (n < 0) {
            l->ended = 1;
            return NULL;
        }
        if (!n)
            return NULL;
        l->nin += (size_t)n;
    }
}
