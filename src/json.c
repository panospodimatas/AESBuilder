/* AESBuilder: JSON (json.h).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "json.h"

struct rd {
    const char *p, *e;
    int depth;
};

static void ws(struct rd *r)
{
    while (r->p < r->e && (*r->p == ' ' || *r->p == '\t' || *r->p == '\r' || *r->p == '\n'))
        r->p++;
}

static size_t put_utf8(char *out, unsigned cp)
{
    if (cp < 0x80) { out[0] = (char)cp; return 1; }
    if (cp < 0x800) { out[0] = (char)(0xC0 | cp >> 6); out[1] = (char)(0x80 | (cp & 63)); return 2; }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | cp >> 12); out[1] = (char)(0x80 | ((cp >> 6) & 63)); out[2] = (char)(0x80 | (cp & 63));
        return 3;
    }
    out[0] = (char)(0xF0 | cp >> 18); out[1] = (char)(0x80 | ((cp >> 12) & 63));
    out[2] = (char)(0x80 | ((cp >> 6) & 63)); out[3] = (char)(0x80 | (cp & 63));
    return 4;
}

static unsigned hex4(const char *p)
{
    unsigned v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        v = v << 4 | (unsigned)(c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 :
                                c >= 'A' && c <= 'F' ? c - 'A' + 10 : 0);
    }
    return v;
}

static char *string(struct rd *r)
{
    if (r->p >= r->e || *r->p != '"')
        return NULL;
    r->p++;
    const char *s = r->p;
    while (r->p < r->e && *r->p != '"')
        r->p += *r->p == '\\' ? 2 : 1;
    if (r->p >= r->e)
        return NULL;
    char *out = malloc((size_t)(r->p - s) + 1), *w = out;
    for (const char *q = s; q < r->p; q++) {
        if (*q != '\\') {
            *w++ = *q;
            continue;
        }
        q++;
        switch (*q) {
        case 'n': *w++ = '\n'; break;
        case 't': *w++ = '\t'; break;
        case 'r': *w++ = '\r'; break;
        case 'b': *w++ = '\b'; break;
        case 'f': *w++ = '\f'; break;
        case 'u': {
            unsigned cp = q + 4 < r->p ? hex4(q + 1) : 0;
            q += 4;
            if (cp >= 0xD800 && cp < 0xDC00 && q + 6 < r->p && q[1] == '\\' && q[2] == 'u') {
                unsigned lo = hex4(q + 3);
                cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                q += 6;
            }
            w += put_utf8(w, cp);
            break;
        }
        default: *w++ = *q; break;
        }
    }
    *w = 0;
    r->p++;
    return out;
}

static Json *value(struct rd *r);

static Json *container(struct rd *r, int obj)
{
    Json *j = calloc(1, sizeof(*j));
    j->type = obj ? JS_OBJECT : JS_ARRAY;
    r->p++;
    int cap = 0;
    ws(r);
    if (r->p < r->e && *r->p == (obj ? '}' : ']')) {
        r->p++;
        return j;
    }
    for (;;) {
        ws(r);
        char *key = NULL;
        if (obj) {
            key = string(r);
            ws(r);
            if (!key || r->p >= r->e || *r->p != ':') {
                free(key);
                json_free(j);
                return NULL;
            }
            r->p++;
        }
        Json *v = value(r);
        if (!v) {
            free(key);
            json_free(j);
            return NULL;
        }
        v->key = key;
        if (j->n == cap) {
            cap = cap ? cap * 2 : 8;
            j->items = realloc(j->items, (size_t)cap * sizeof(*j->items));
        }
        j->items[j->n++] = v;
        ws(r);
        if (r->p < r->e && *r->p == ',') {
            r->p++;
            continue;
        }
        if (r->p < r->e && *r->p == (obj ? '}' : ']')) {
            r->p++;
            return j;
        }
        json_free(j);
        return NULL;
    }
}

static Json *value(struct rd *r)
{
    ws(r);
    if (r->p >= r->e || ++r->depth > 200)
        return NULL;
    Json *j = NULL;
    char c = *r->p;
    if (c == '{' || c == '[') {
        j = container(r, c == '{');
    } else if (c == '"') {
        char *s = string(r);
        if (s) {
            j = calloc(1, sizeof(*j));
            j->type = JS_STRING;
            j->str = s;
        }
    } else if (!strncmp(r->p, "true", 4) || !strncmp(r->p, "false", 5) || !strncmp(r->p, "null", 4)) {
        j = calloc(1, sizeof(*j));
        j->type = c == 'n' ? JS_NULL : JS_BOOL;
        j->num = c == 't';
        r->p += c == 'f' ? 5 : 4;
    } else if (c == '-' || (c >= '0' && c <= '9')) {
        char *end;
        j = calloc(1, sizeof(*j));
        j->type = JS_NUMBER;
        j->num = strtod(r->p, &end);
        r->p = end;
    }
    r->depth--;
    return j;
}

Json *json_parse(const char *text, size_t n)
{
    struct rd r = { text, text + n, 0 };
    return value(&r);
}

void json_free(Json *j)
{
    if (!j)
        return;
    for (int i = 0; i < j->n; i++)
        json_free(j->items[i]);
    free(j->items);
    free(j->str);
    free(j->key);
    free(j);
}

const Json *json_get(const Json *j, const char *key)
{
    if (!j || j->type != JS_OBJECT)
        return NULL;
    for (int i = 0; i < j->n; i++)
        if (!strcmp(j->items[i]->key, key))
            return j->items[i];
    return NULL;
}

const Json *json_path(const Json *j, const char *path)
{
    char part[64];
    while (j && *path) {
        size_t k = strcspn(path, ".");
        snprintf(part, sizeof(part), "%.*s", (int)k, path);
        j = json_get(j, part);
        path += k + (path[k] == '.');
    }
    return j;
}

const Json *json_at(const Json *j, int i)
{
    return j && (j->type == JS_ARRAY || j->type == JS_OBJECT) && i >= 0 && i < j->n ? j->items[i] : NULL;
}

int json_count(const Json *j) { return j && (j->type == JS_ARRAY || j->type == JS_OBJECT) ? j->n : 0; }
const char *json_str(const Json *j) { return j && j->type == JS_STRING ? j->str : NULL; }
double json_num(const Json *j, double def) { return j && (j->type == JS_NUMBER || j->type == JS_BOOL) ? j->num : def; }

/* ---- writing ------------------------------------------------------------------------------------------------ */

void jb_add(JBuf *b, const char *fmt, ...)
{
    va_list ap;
    for (;;) {
        size_t room = b->cap - b->n;
        va_start(ap, fmt);
        int k = vsnprintf(b->s ? b->s + b->n : NULL, b->s ? room : 0, fmt, ap);
        va_end(ap);
        if (k < 0)
            return;
        if (b->s && (size_t)k < room) {
            b->n += (size_t)k;
            return;
        }
        b->cap = (b->n + (size_t)k + 1) * 2;
        b->s = realloc(b->s, b->cap);
        b->s[b->n] = 0;
    }
}

void jb_str(JBuf *b, const char *s)
{
    jb_add(b, "\"");
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
        if (*p == '"' || *p == '\\')
            jb_add(b, "\\%c", *p);
        else if (*p == '\n')
            jb_add(b, "\\n");
        else if (*p == '\r')
            jb_add(b, "\\r");
        else if (*p == '\t')
            jb_add(b, "\\t");
        else if (*p < 32)
            jb_add(b, "\\u%04x", *p);
        else
            jb_add(b, "%c", *p);
    }
    jb_add(b, "\"");
}

void jb_free(JBuf *b)
{
    free(b->s);
    b->s = NULL;
    b->n = b->cap = 0;
}
