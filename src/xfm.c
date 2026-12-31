/* AESBuilder: .xfm forms (Delphi's text form format) -- read, written, their values (xfm.h).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "xfm.h"

/* ---- objects ---------------------------------------------------------------------------------------------- */

XfmObj *xfm_new(const char *cls, const char *name)
{
    XfmObj *o = calloc(1, sizeof(*o));
    snprintf(o->cls, sizeof(o->cls), "%s", cls ? cls : "");
    snprintf(o->name, sizeof(o->name), "%s", name ? name : "");
    o->place = -1;
    return o;
}

void xfm_free(XfmObj *o)
{
    if (!o)
        return;
    for (int i = 0; i < o->nprops; i++) {
        free(o->props[i].name);
        free(o->props[i].value);
    }
    free(o->props);
    for (int i = 0; i < o->nkids; i++)
        xfm_free(o->kids[i]);
    free(o->kids);
    free(o);
}

XfmObj *xfm_clone(const XfmObj *o)
{
    XfmObj *c = xfm_new(o->cls, o->name);
    c->inherited = o->inherited;
    c->place = o->place;
    for (int i = 0; i < o->nprops; i++)
        xfm_set(c, o->props[i].name, o->props[i].value);
    for (int i = 0; i < o->nkids; i++)
        xfm_add(c, xfm_clone(o->kids[i]), -1);
    return c;
}

void xfm_add(XfmObj *parent, XfmObj *kid, int at)
{
    parent->kids = realloc(parent->kids, (size_t)(parent->nkids + 1) * sizeof(*parent->kids));
    if (at < 0 || at > parent->nkids)
        at = parent->nkids;
    memmove(parent->kids + at + 1, parent->kids + at, (size_t)(parent->nkids - at) * sizeof(*parent->kids));
    parent->kids[at] = kid;
    parent->nkids++;
    kid->parent = parent;
}

int xfm_index(const XfmObj *o)
{
    if (o->parent)
        for (int i = 0; i < o->parent->nkids; i++)
            if (o->parent->kids[i] == o)
                return i;
    return -1;
}

void xfm_detach(XfmObj *o)
{
    int i = xfm_index(o);
    if (i < 0)
        return;
    XfmObj *p = o->parent;
    memmove(p->kids + i, p->kids + i + 1, (size_t)(p->nkids - i - 1) * sizeof(*p->kids));
    p->nkids--;
    o->parent = NULL;
}

XfmObj *xfm_find(XfmObj *root, const char *name)
{
    if (!root)
        return NULL;
    if (!_stricmp(root->name, name))
        return root;
    for (int i = 0; i < root->nkids; i++) {
        XfmObj *f = xfm_find(root->kids[i], name);
        if (f)
            return f;
    }
    return NULL;
}

int xfm_of_frame(const XfmObj *o)
{
    if (o->inherited == 1)
        for (const XfmObj *p = o->parent; p; p = p->parent)
            if (p->inherited == 2)
                return 1;
    return 0;
}

int xfm_from_base(const XfmObj *o)
{
    return o->inherited == 1 && o->parent != NULL;
}

XfmObj *xfm_find_own(XfmObj *root, const char *name)
{
    if (!root)
        return NULL;
    if (!_stricmp(root->name, name) && !xfm_of_frame(root))
        return root;
    for (int i = 0; i < root->nkids; i++) {
        XfmObj *f = xfm_find_own(root->kids[i], name);
        if (f)
            return f;
    }
    return NULL;
}

void xfm_unique_name(XfmObj *root, const char *cls, char *out, size_t n)
{
    const char *base = cls[0] == 'T' && cls[1] ? cls + 1 : cls;
    for (int i = 1;; i++) {
        snprintf(out, n, "%s%d", base, i);
        if (!xfm_find(root, out))
            return;
    }
}

/* ---- properties ------------------------------------------------------------------------------------------- */

static XfmProp *prop(const XfmObj *o, const char *name)
{
    for (int i = 0; i < o->nprops; i++)
        if (!_stricmp(o->props[i].name, name))
            return &o->props[i];
    return NULL;
}

const char *xfm_get(const XfmObj *o, const char *name)
{
    XfmProp *p = prop(o, name);
    return p ? p->value : NULL;
}

void xfm_set(XfmObj *o, const char *name, const char *value)
{
    XfmProp *p = prop(o, name);
    if (!value) {
        if (p) {
            int i = (int)(p - o->props);
            free(p->name);
            free(p->value);
            memmove(o->props + i, o->props + i + 1, (size_t)(o->nprops - i - 1) * sizeof(*o->props));
            o->nprops--;
        }
        return;
    }
    if (p) {
        char *v = _strdup(value);
        free(p->value);
        p->value = v;
        return;
    }
    o->props = realloc(o->props, (size_t)(o->nprops + 1) * sizeof(*o->props));
    o->props[o->nprops].name = _strdup(name);
    o->props[o->nprops].value = _strdup(value);
    o->nprops++;
}

int xfm_int(const XfmObj *o, const char *name, int def)
{
    const char *v = xfm_get(o, name);
    if (!v)
        return def;
    char *e;
    long n = strtol(v, &e, 10);
    return e == v ? def : (int)n;
}

int xfm_bool(const XfmObj *o, const char *name, int def)
{
    const char *v = xfm_get(o, name);
    return !v ? def : !_stricmp(v, "True");
}

void xfm_set_int(XfmObj *o, const char *name, int v)
{
    char t[32];
    snprintf(t, sizeof(t), "%d", v);
    xfm_set(o, name, t);
}

/* ---- strings: 'a''b' #13#10 'c' (+ between pieces on separate lines) --------------------------------------- */

static size_t put_utf8(char *out, unsigned cp)
{
    if (cp < 0x80) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp < 0x800) {
        out[0] = (char)(0xC0 | cp >> 6), out[1] = (char)(0x80 | (cp & 63));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | cp >> 12), out[1] = (char)(0x80 | ((cp >> 6) & 63)), out[2] = (char)(0x80 | (cp & 63));
        return 3;
    }
    out[0] = (char)(0xF0 | cp >> 18), out[1] = (char)(0x80 | ((cp >> 12) & 63));
    out[2] = (char)(0x80 | ((cp >> 6) & 63)), out[3] = (char)(0x80 | (cp & 63));
    return 4;
}

/* one string expression from *pp: its UTF-8 appended to out (room: strlen(value) * 4 + 1); 0 none there */
static int string_expr(const char **pp, char *out, size_t *k)
{
    const char *p = *pp;
    int any = 0;
    unsigned hi = 0;                        /* a UTF-16 high surrogate waiting */
    for (;;) {
        /* pieces join when next to each other ('a'#13'b') or with a '+' between ('a' + 'b', on two lines) */
        const char *q = p;
        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
            q++;
        if (!any || *q == '+') {
            if (*q == '+')
                q++;
            while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n')
                q++;
            p = q;
        } else if (q != p) {
            break;                          /* whitespace and no '+': the next item's */
        }
        if (*p == '\'') {
            p++;
            for (;;) {
                if (!*p)
                    break;
                if (*p == '\'') {
                    if (p[1] == '\'') {
                        out[(*k)++] = '\'';
                        p += 2;
                        continue;
                    }
                    p++;
                    break;
                }
                out[(*k)++] = *p++;
            }
            any = 1;
        } else if (*p == '#') {
            p++;
            unsigned cp = 0;
            if (*p == '$')
                cp = (unsigned)strtoul(p + 1, (char **)&p, 16);
            else
                cp = (unsigned)strtoul(p, (char **)&p, 10);
            if (cp >= 0xD800 && cp < 0xDC00) {
                hi = cp;
            } else {
                if (cp >= 0xDC00 && cp < 0xE000 && hi)
                    cp = 0x10000 + ((hi - 0xD800) << 10) + (cp - 0xDC00);
                hi = 0;
                *k += put_utf8(out + *k, cp);
            }
            any = 1;
        } else {
            break;
        }
    }
    *pp = p;
    return any;
}

char *xfm_unquote(const char *value)
{
    if (!value)
        return NULL;
    const char *p = value;
    while (*p == ' ')
        p++;
    if (*p != '\'' && *p != '#')
        return NULL;
    char *out = malloc(strlen(value) * 4 + 1);
    size_t k = 0;
    string_expr(&p, out, &k);
    out[k] = 0;
    return out;
}

char *xfm_string(const XfmObj *o, const char *name)
{
    return xfm_unquote(xfm_get(o, name));
}

/* the next code point of UTF-8 text */
static unsigned next_cp(const unsigned char **pp)
{
    const unsigned char *p = *pp;
    unsigned c = *p++;
    if (c >= 0xF0 && p[0] && p[1] && p[2])
        c = (c & 7) << 18 | (p[0] & 63u) << 12 | (p[1] & 63u) << 6 | (p[2] & 63u), p += 3;
    else if (c >= 0xE0 && p[0] && p[1])
        c = (c & 15) << 12 | (p[0] & 63u) << 6 | (p[1] & 63u), p += 2;
    else if (c >= 0xC0 && p[0])
        c = (c & 31) << 6 | (p[0] & 63u), p += 1;
    *pp = p;
    return c;
}

char *xfm_quote(const char *utf8)
{
    size_t n = strlen(utf8 ? utf8 : "");
    char *out = malloc(n * 16 + 3), *w = out;
    int in = 0;                             /* inside '...' */
    const unsigned char *p = (const unsigned char *)(utf8 ? utf8 : "");
    if (!*p) {
        strcpy(out, "''");
        return out;
    }
    while (*p) {
        unsigned cp = next_cp(&p);
        if (cp >= 32 && cp < 127) {
            if (!in)
                *w++ = '\'', in = 1;
            if (cp == '\'')
                *w++ = '\'';
            *w++ = (char)cp;
        } else {
            if (in)
                *w++ = '\'', in = 0;
            if (cp >= 0x10000) {            /* as UTF-16's two halves, as Delphi writes it */
                cp -= 0x10000;
                w += sprintf(w, "#%u#%u", 0xD800 + (cp >> 10), 0xDC00 + (cp & 0x3FF));
            } else {
                w += sprintf(w, "#%u", cp);
            }
        }
    }
    if (in)
        *w++ = '\'';
    *w = 0;
    return out;
}

void xfm_set_string(XfmObj *o, const char *name, const char *utf8)
{
    char *q = xfm_quote(utf8);
    xfm_set(o, name, q);
    free(q);
}

char *xfm_strings(const XfmObj *o, const char *name)
{
    const char *v = xfm_get(o, name);
    if (!v)
        return NULL;
    const char *p = strchr(v, '(');
    if (!p)
        return NULL;
    p++;
    char *out = malloc(strlen(v) * 4 + 2);
    size_t k = 0;
    for (int first = 1;; first = 0) {
        size_t at = k + !first;             /* each string on a line of its own */
        size_t end = at;
        if (!string_expr(&p, out, &end))
            break;
        if (!first)
            out[k] = '\n';
        k = end;
    }
    out[k] = 0;
    return out;
}

void xfm_set_strings(XfmObj *o, const char *name, const char *lines)
{
    if (!lines || !*lines) {
        xfm_set(o, name, NULL);
        return;
    }
    size_t cap = strlen(lines) * 16 + 16, k = 0;
    char *v = malloc(cap);
    k += (size_t)sprintf(v, "(");
    const char *p = lines;
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        if (n && p[n - 1] == '\r')
            n--;
        char *line = malloc(n + 1);
        memcpy(line, p, n);
        line[n] = 0;
        char *q = xfm_quote(line);
        k += (size_t)snprintf(v + k, cap - k, "\n%s", q);
        free(q);
        free(line);
        if (!e)
            break;
        p = e + 1;
        if (!*p)
            break;
    }
    snprintf(v + k, cap - k, ")");
    xfm_set(o, name, v);
    free(v);
}

/* ---- reading ------------------------------------------------------------------------------------------------ */

/* the line's open brackets after it, strings skipped: ( { < count up, ) } > down; *plus: it ends with '+' */
static int depth_change(const char *s, int *plus)
{
    int d = 0, in = 0;
    const char *last = NULL;
    for (const char *p = s; *p; p++) {
        if (in) {
            if (*p == '\'')
                in = 0;
            continue;
        }
        if (*p == '\'') {
            in = 1;
            continue;
        }
        if (*p == '(' || *p == '{' || *p == '<')
            d++;
        else if (*p == ')' || *p == '}' || *p == '>')
            d--;
        if (*p != ' ' && *p != '\t' && *p != '\r')
            last = p;
    }
    *plus = last && *last == '+';
    return d;
}

static int indent_of(const char *s)
{
    int n = 0;
    while (s[n] == ' ')
        n++;
    return n;
}

static void rtrim(char *s)
{
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '\t' || s[n - 1] == '\r'))
        s[--n] = 0;
}

XfmObj *xfm_read(const char *text, char *err, size_t nerr)
{
    XfmObj *root = NULL, *cur = NULL;
    const char *p = text;
    int lineno = 0;
    if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF)
        p += 3;                             /* (a UTF-8 BOM) */
    char *line = malloc(strlen(text) + 1);
#define FAIL(...) do { snprintf(err, nerr, __VA_ARGS__); xfm_free(root); free(line); return NULL; } while (0)
    while (*p) {
        const char *e = strchr(p, '\n');
        size_t n = e ? (size_t)(e - p) : strlen(p);
        memcpy(line, p, n);
        line[n] = 0;
        p = e ? e + 1 : p + n;
        lineno++;
        rtrim(line);
        char *s = line + indent_of(line);
        if (!*s)
            continue;
        if (!strncmp(s, "object ", 7) || !strncmp(s, "inherited ", 10) || !strncmp(s, "inline ", 7)) {
            int inh = s[0] != 'i' ? 0 : s[2] == 'h' ? 1 : 2, place = -1;
            char *nm = strchr(s, ' ') + 1;
            while (*nm == ' ')
                nm++;
            char *colon = strchr(nm, ':');
            char name[64] = "", cls[64] = "";
            if (colon) {
                snprintf(name, sizeof(name), "%.*s", (int)(colon - nm), nm);
                char *c = colon + 1;
                while (*c == ' ')
                    c++;
                snprintf(cls, sizeof(cls), "%s", c);
            } else {
                snprintf(cls, sizeof(cls), "%s", nm);   /* (an unnamed object: "object TClass") */
            }
            char *br = strchr(cls, ' ');            /* ("[2]": an inherited child's place) */
            if (br) {
                char *sq = strchr(br, '[');
                if (sq && isdigit((unsigned char)sq[1]))
                    place = atoi(sq + 1);
                *br = 0;
            }
            char *nsp = strchr(name, ' ');
            if (nsp)
                *nsp = 0;
            XfmObj *o = xfm_new(cls, name);
            o->inherited = inh;
            o->place = place;
            if (!cur) {
                if (root)
                    FAIL("line %d: a second form", lineno);
                root = o;
            } else {
                xfm_add(cur, o, -1);
            }
            cur = o;
            continue;
        }
        if (!strcmp(s, "end")) {
            if (!cur)
                FAIL("line %d: \"end\" with no object open", lineno);
            cur = cur->parent;
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq || !cur)
            FAIL("line %d: \"%s\" is not a property", lineno, s);
        char name[128];
        char *ne = eq;
        while (ne > s && ne[-1] == ' ')
            ne--;
        snprintf(name, sizeof(name), "%.*s", (int)(ne - s), s);
        char *v = eq + 1;
        while (*v == ' ')
            v++;
        /* the value, and the lines it goes on to */
        size_t cap = strlen(v) + 64, k = strlen(v);
        char *val = malloc(cap);
        strcpy(val, v);
        int base = indent_of(line) + 2, plus = 0;
        int depth = depth_change(v, &plus);
        while ((depth > 0 || plus) && *p) {
            e = strchr(p, '\n');
            n = e ? (size_t)(e - p) : strlen(p);
            memcpy(line, p, n);
            line[n] = 0;
            p = e ? e + 1 : p + n;
            lineno++;
            rtrim(line);
            int ind = indent_of(line);
            char *c = line + (ind < base ? ind : base);
            int pl;
            depth += depth_change(c, &pl);
            plus = pl;
            size_t cn = strlen(c);
            if (k + cn + 2 > cap) {
                cap = (k + cn + 2) * 2;
                val = realloc(val, cap);
            }
            val[k++] = '\n';
            memcpy(val + k, c, cn + 1);
            k += cn;
        }
        xfm_set(cur, name, val);
        free(val);
    }
    if (cur)
        FAIL("the end of the text: \"%s\" has no \"end\"", cur->name);
    if (!root)
        FAIL("no \"object\" in the text");
    free(line);
    return root;
#undef FAIL
}

XfmObj *xfm_load(const char *path, char *err, size_t nerr)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        snprintf(err, nerr, "%s could not be read", path);
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *t = malloc((size_t)(n > 0 ? n : 0) + 1);
    size_t got = fread(t, 1, (size_t)(n > 0 ? n : 0), f);
    fclose(f);
    t[got] = 0;
    if (got >= 2 && (unsigned char)t[0] == 0xFF && t[1] == 0x0A) {    /* (a binary form: Delphi's .dfm default) */
        free(t);
        snprintf(err, nerr, "%s is a binary form: save it as text in Delphi first", path);
        return NULL;
    }
    XfmObj *o = xfm_read(t, err, nerr);
    free(t);
    return o;
}

/* ---- writing ------------------------------------------------------------------------------------------------ */

struct buf {
    char *s;
    size_t n, cap;
};

static void put(struct buf *b, const char *s, size_t n)
{
    if (b->n + n + 1 > b->cap) {
        b->cap = (b->n + n + 1) * 2;
        b->s = realloc(b->s, b->cap);
    }
    memcpy(b->s + b->n, s, n);
    b->n += n;
    b->s[b->n] = 0;
}

static void puts_(struct buf *b, const char *s) { put(b, s, strlen(s)); }

static void spaces(struct buf *b, int n)
{
    for (int i = 0; i < n; i++)
        put(b, " ", 1);
}

static void write_obj(struct buf *b, const XfmObj *o, int ind)
{
    spaces(b, ind);
    puts_(b, o->inherited == 1 ? "inherited " : o->inherited ? "inline " : "object ");
    if (o->name[0]) {
        puts_(b, o->name);
        puts_(b, ": ");
    }
    puts_(b, o->cls);
    if (o->place >= 0) {
        char t[24];
        snprintf(t, sizeof(t), " [%d]", o->place);
        puts_(b, t);
    }
    puts_(b, "\r\n");
    for (int i = 0; i < o->nprops; i++) {
        spaces(b, ind + 2);
        puts_(b, o->props[i].name);
        puts_(b, " = ");
        const char *v = o->props[i].value;
        for (;;) {
            const char *e = strchr(v, '\n');
            put(b, v, e ? (size_t)(e - v) : strlen(v));
            puts_(b, "\r\n");
            if (!e)
                break;
            v = e + 1;
            spaces(b, ind + 4);
        }
    }
    for (int i = 0; i < o->nkids; i++)
        write_obj(b, o->kids[i], ind + 2);
    spaces(b, ind);
    puts_(b, "end\r\n");
}

char *xfm_write(const XfmObj *o)
{
    struct buf b = { NULL, 0, 0 };
    put(&b, "", 0);
    write_obj(&b, o, 0);
    return b.s;
}

int xfm_save(const XfmObj *o, const char *path)
{
    char *t = xfm_write(o);
    FILE *f = fopen(path, "wb");
    if (!f) {
        free(t);
        return -1;
    }
    size_t n = strlen(t);
    int ok = fwrite(t, 1, n, f) == n;
    ok &= fclose(f) == 0;
    free(t);
    return ok ? 0 : -1;
}
