/* AESBuilder: code intelligence (intel.h).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include "intel.h"
#include "lsp.h"
#include <Scintilla.h>
#include <SciLexer.h>

#define IND_ERROR   INDICATOR_CONTAINER
#define IND_WARNING (INDICATOR_CONTAINER + 1)

struct diag {
    intptr_t from, to;
    int severity;                   /* 1 error, 2 warning, 3 information, 4 hint */
    char *msg;
};

struct doc {
    AxControl *code;
    char path[AB_PATH];
    char *uri;
    int version, dirty, answered;   /* answered: its diagnostics have come since its last change */
    int again;                      /* (Ada) to be sent as it is: a file it uses has changed */
    char *sent;                     /* the text the server has; NULL another (completion_ask) */
    long long due;                  /* its change sent then */
    struct diag *d;
    int nd;
};

static Lsp *g_lsp;
static int g_lang;                  /* the server's language: 0 C and C++ (clangd), 1 Pascal, 2 Basic (gxlsp), 3 Ada (AdaCore's) */
static AxControl *g_timer;
static struct doc *D;
static int nd, capd;
static int g_comp, g_sig, g_def, g_fmt;     /* the requests waiting: their ids */
static int g_fmt_version;           /* the text that was asked to be formatted */
static int g_comp_plain;            /* (Ada) the completion asked for the text as it is */
static AxControl *g_comp_code;
static intptr_t g_comp_start, g_comp_word;  /* where the completion was asked: the caret, its word's start */

static long long now_ms(void)
{
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

#define S(c, m, w, l) ax_code_send((c), (m), (uintptr_t)(w), (intptr_t)(l))

static struct doc *doc_of(const AxControl *code)
{
    for (int i = 0; i < nd; i++)
        if (D[i].code == code)
            return &D[i];
    return NULL;
}

static struct doc *shown_doc(void)
{
    return g_lsp && lsp_ready(g_lsp) ? doc_of(editor_current()) : NULL;
}

static struct doc *doc_of_uri(const char *uri)
{
    char *p = lsp_path(uri);
    struct doc *found = NULL;
    for (int i = 0; i < nd && !found; i++)
        if (path_same(D[i].path, p))
            found = &D[i];
    free(p);
    return found;
}

/* the server's name, for the status bar and the trace */
static const char *server(void)
{
    return g_lang == 3 ? "Ada Language Server" : g_lang ? "gxlsp" : "clangd";
}

/* a file the server reads: the project's language's code */
static int is_code(const char *path)
{
    const char *e = strrchr(path_name(path), '.');
    if (!e)
        return 0;
    if (g_lang == 1)
        return !_stricmp(e, ".pas") || !_stricmp(e, ".dpr") || !_stricmp(e, ".pp") || !_stricmp(e, ".inc");
    if (g_lang == 2)
        return !_stricmp(e, ".bas") || !_stricmp(e, ".frm") || !_stricmp(e, ".cls");
    if (g_lang == 3)
        return !_stricmp(e, ".adb") || !_stricmp(e, ".ads");
    return !_stricmp(e, ".c") || !_stricmp(e, ".h") || !_stricmp(e, ".cpp") || !_stricmp(e, ".hpp") ||
           !_stricmp(e, ".cc") || !_stricmp(e, ".cxx");
}

static const char *lang_id(const char *path)
{
    if (g_lang)
        return g_lang == 1 ? "pascal" : g_lang == 2 ? "vb" : "ada";
    const char *e = strrchr(path_name(path), '.');
    return e && (!_stricmp(e, ".c") || !_stricmp(e, ".h")) && !project_is_cpp(ab_project) ? "c" : "cpp";
}

/* ---- positions: UTF-8 bytes, as the server was asked; Ada's knows only UTF-16 units --------------------------------- */

static void pos_json(JBuf *b, AxControl *c, intptr_t pos)
{
    intptr_t line = S(c, SCI_LINEFROMPOSITION, pos, 0);
    intptr_t start = S(c, SCI_POSITIONFROMLINE, line, 0);
    jb_add(b, "{\"line\":%d,\"character\":%d}", (int)line,
           (int)(g_lang == 3 ? S(c, SCI_COUNTCODEUNITS, start, pos) : pos - start));
}

static intptr_t pos_of(AxControl *c, const Json *p)
{
    int line = (int)json_num(json_get(p, "line"), 0), ch = (int)json_num(json_get(p, "character"), 0);
    intptr_t start = S(c, SCI_POSITIONFROMLINE, line, 0), end = S(c, SCI_GETLINEENDPOSITION, line, 0);
    if (start < 0)
        return S(c, SCI_GETLENGTH, 0, 0);
    if (g_lang == 3) {
        intptr_t at = ch ? S(c, SCI_POSITIONRELATIVECODEUNITS, start, ch) : start;
        return at > end || (ch && !at) ? end : at;      /* (0: past the text's end) */
    }
    return start + ch > end ? end : start + ch;
}

static char *text_doc_pos(struct doc *d, intptr_t pos)
{
    JBuf b = { 0 };
    jb_add(&b, "{\"textDocument\":{\"uri\":");
    jb_str(&b, d->uri);
    jb_add(&b, "},\"position\":");
    pos_json(&b, d->code, pos);
    jb_add(&b, "}");
    return b.s;
}

/* ---- the documents ------------------------------------------------------------------------------------------- */

static void send_text(struct doc *d, const char *text)
{
    JBuf b = { 0 };
    d->version++;
    jb_add(&b, "{\"textDocument\":{\"uri\":");
    jb_str(&b, d->uri);
    jb_add(&b, ",\"version\":%d},\"contentChanges\":[{\"text\":", d->version);
    jb_str(&b, text);
    jb_add(&b, "}]}");
    lsp_notify(g_lsp, "textDocument/didChange", b.s);
    jb_free(&b);
    d->answered = 0;
}

static void send_change(struct doc *d)
{
    const char *text = ax_text(d->code);
    int same = d->sent && !strcmp(d->sent, text), again = d->again;     /* (again: see Tick) */
    d->dirty = d->again = 0;
    if (same && !again)
        return;                             /* (the same text: the server says nothing new about it) */
    if (!same) {
        free(d->sent);
        d->sent = _strdup(text);
    }
    int asked = same && g_fmt && g_fmt_version == d->version;
    send_text(d, text);
    if (asked)
        g_fmt_version = d->version;         /* (the text to be formatted, sent once more: its answer still fits) */
}

/* the server has this text of the editor's */
static void send_now(struct doc *d)
{
    if (d->dirty || !d->sent)
        send_change(d);
}

static void CodeChange(AxControl *s, void *data)
{
    (void)data;
    struct doc *d = doc_of(s);
    if (d && g_lsp) {
        d->dirty = 1;
        d->due = now_ms() + 300;
    }
}

static int in_comment_or_string(AxControl *c, intptr_t pos)
{
    int st = (int)S(c, SCI_GETSTYLEAT, pos > 0 ? pos - 1 : 0, 0) & 63;
    if (g_lang == 1)                        /* (Lexilla's pascal lexer) */
        return st == SCE_PAS_COMMENT || st == SCE_PAS_COMMENT2 || st == SCE_PAS_COMMENTLINE || st == SCE_PAS_STRING ||
               st == SCE_PAS_STRINGEOL || st == SCE_PAS_CHARACTER;
    if (g_lang == 2)                        /* (its vb lexer) */
        return st == SCE_B_COMMENT || st == SCE_B_STRING || st == SCE_B_STRINGEOL || st == SCE_B_COMMENTBLOCK ||
               st == SCE_B_DOCLINE || st == SCE_B_DOCBLOCK;
    if (g_lang == 3)
        return st == SCE_ADA_COMMENTLINE || st == SCE_ADA_STRING || st == SCE_ADA_STRINGEOL ||
               st == SCE_ADA_CHARACTER || st == SCE_ADA_CHARACTEREOL;
    return st == SCE_C_COMMENT || st == SCE_C_COMMENTLINE || st == SCE_C_COMMENTDOC || st == SCE_C_STRING ||
           st == SCE_C_CHARACTER || st == SCE_C_COMMENTLINEDOC || st == SCE_C_STRINGEOL;
}

/* Ada's server completes a name of its own (not A.B's B) only where it sees an expression: none at a statement's start
 * or after ":=".  So it is asked with the name in brackets, "AESB (Form)", in a text that the editor does not show; the
 * true text goes back to it with the answer (send_now).  -> the caret there */
#define ASK 6                               /* "AESB (" */
static int completion_ask(struct doc *d, intptr_t word_start, intptr_t pos, JBuf *at)
{
    const char *text = ax_text(d->code);
    char before = word_start > 0 ? text[word_start - 1] : 0;
    if (g_lang != 3 || g_comp_plain || pos <= word_start || before == '.' || before == '\'')
        return 0;
    size_t n = strlen(text);
    char *t = malloc(n + ASK + 2);
    memcpy(t, text, (size_t)word_start);
    memcpy(t + word_start, "AESB (", ASK);
    memcpy(t + word_start + ASK, text + word_start, (size_t)(pos - word_start));
    t[pos + ASK] = ')';
    memcpy(t + pos + ASK + 1, text + pos, n - (size_t)pos + 1);
    free(d->sent);
    d->sent = NULL;
    send_text(d, t);
    free(t);
    intptr_t line = S(d->code, SCI_LINEFROMPOSITION, pos, 0);
    jb_add(at, "{\"textDocument\":{\"uri\":");
    jb_str(at, d->uri);
    jb_add(at, "},\"position\":{\"line\":%d,\"character\":%d}}", (int)line,
           (int)S(d->code, SCI_COUNTCODEUNITS, S(d->code, SCI_POSITIONFROMLINE, line, 0), pos) + ASK);
    return 1;
}

static void request_completion(struct doc *d, intptr_t word_start)
{
    send_now(d);
    intptr_t pos = S(d->code, SCI_GETCURRENTPOS, 0, 0);
    JBuf at = { 0 };
    char *p = completion_ask(d, word_start, pos, &at) ? at.s : text_doc_pos(d, pos);
    g_comp = lsp_request(g_lsp, "textDocument/completion", p);
    free(p);
    g_comp_code = d->code, g_comp_start = pos, g_comp_word = word_start;
}

static void request_signature(struct doc *d)
{
    send_now(d);
    char *p = text_doc_pos(d, S(d->code, SCI_GETCURRENTPOS, 0, 0));
    g_sig = lsp_request(g_lsp, "textDocument/signatureHelp", p);
    free(p);
}

/* what the editor says: a character typed (completions, the call's parameters), the mouse resting (a message) */
void intel_notify(AxControl *c, int code, intptr_t a, intptr_t b)
{
    (void)b;
    struct doc *d = doc_of(c);
    if (!d || !lsp_ready(g_lsp))
        return;
    if (code == SCN_CHARADDED) {
        intptr_t pos = S(c, SCI_GETCURRENTPOS, 0, 0);
        if (in_comment_or_string(c, pos))
            return;
        int ch = (int)a;
        if (isalnum(ch) || ch == '_') {
            intptr_t ws = S(c, SCI_WORDSTARTPOSITION, pos, 1);
            if (pos - ws >= 2 && !S(c, SCI_AUTOCACTIVE, 0, 0) && !(g_comp && g_comp_word == ws))
                request_completion(d, ws);
        } else if (ch == '.' || (g_lang == 3 && ch == '\'') || (!g_lang && ch == '>' && pos >= 2 && S(c, SCI_GETCHARAT, pos - 2, 0) == '-')) {
            request_completion(d, pos);
        } else if (ch == '(' || (ch == ',' && S(c, SCI_CALLTIPACTIVE, 0, 0))) {
            request_signature(d);
        } else if (ch == ')') {
            S(c, SCI_CALLTIPCANCEL, 0, 0);
        }
    } else if (code == SCN_DWELLSTART && a >= 0) {
        for (int i = 0; i < d->nd; i++)
            if (a >= d->d[i].from && a <= d->d[i].to && d->d[i].msg) {
                S(c, SCI_CALLTIPSHOW, a, d->d[i].msg);
                break;
            }
    } else if (code == SCN_DWELLEND) {
        if (!g_sig)
            S(c, SCI_CALLTIPCANCEL, 0, 0);
    }
}

static void indicators(AxControl *c)
{
    S(c, SCI_INDICSETSTYLE, IND_ERROR, INDIC_SQUIGGLE);
    S(c, SCI_INDICSETFORE, IND_ERROR, 0x2020E0);    /* (BGR: red) */
    S(c, SCI_INDICSETSTYLE, IND_WARNING, INDIC_SQUIGGLE);
    S(c, SCI_INDICSETFORE, IND_WARNING, 0x0090C0);  /* (amber) */
}

void intel_open(AxControl *code, const char *path)
{
    if (!g_lsp || !is_code(path) || doc_of(code))
        return;
    if (nd == capd) {
        capd = capd ? capd * 2 : 8;
        D = realloc(D, (size_t)capd * sizeof(*D));
    }
    struct doc *d = &D[nd++];
    memset(d, 0, sizeof(*d));
    d->code = code;
    snprintf(d->path, sizeof(d->path), "%s", path);
    d->uri = lsp_uri(path);
    d->version = 1;
    indicators(code);
    ax_on_change(code, CodeChange, NULL);
    JBuf b = { 0 };
    jb_add(&b, "{\"textDocument\":{\"uri\":");
    jb_str(&b, d->uri);
    jb_add(&b, ",\"languageId\":\"%s\",\"version\":1,\"text\":", lang_id(path));
    d->sent = _strdup(ax_text(code));
    jb_str(&b, d->sent);
    jb_add(&b, "}}");
    lsp_notify(g_lsp, "textDocument/didOpen", b.s);
    jb_free(&b);
}

static void free_diags(struct doc *d)
{
    for (int i = 0; i < d->nd; i++)
        free(d->d[i].msg);
    free(d->d);
    d->d = NULL;
    d->nd = 0;
}

void intel_close(AxControl *code)
{
    struct doc *d = doc_of(code);
    if (!d)
        return;
    if (g_lsp) {
        JBuf b = { 0 };
        jb_add(&b, "{\"textDocument\":{\"uri\":");
        jb_str(&b, d->uri);
        jb_add(&b, "}}");
        lsp_notify(g_lsp, "textDocument/didClose", b.s);
        jb_free(&b);
    }
    if (g_comp_code == code)
        g_comp_code = NULL;
    free_diags(d);
    free(d->uri);
    free(d->sent);
    *d = D[--nd];
}

void intel_saved(AxControl *code)
{
    struct doc *d = doc_of(code);
    if (!d || !g_lsp)
        return;
    send_now(d);
    JBuf b = { 0 };
    jb_add(&b, "{\"textDocument\":{\"uri\":");
    jb_str(&b, d->uri);
    jb_add(&b, "}}");
    lsp_notify(g_lsp, "textDocument/didSave", b.s);
    jb_free(&b);
}

/* ---- what the server says ------------------------------------------------------------------------------------ */

static void on_diagnostics(const Json *params)
{
    struct doc *d = doc_of_uri(json_str(json_get(params, "uri")));
    if (!d)
        return;
    if (json_num(json_get(params, "version"), d->version) != d->version)
        return;                             /* (about an older text) */
    if (!d->sent)
        return;                             /* (about completion_ask's) */
    AxControl *c = d->code;
    const Json *given = json_get(params, "diagnostics");
    for (int i = 0; g_lang == 3 && i < json_count(given); i++) {
        const char *m = json_str(json_get(json_at(given, i), "message"));
        if (m && strstr(m, "'AESB'"))
            return;                         /* (completion_ask's too, come late) */
    }
    free_diags(d);
    intptr_t len = S(c, SCI_GETLENGTH, 0, 0);
    S(c, SCI_SETINDICATORCURRENT, IND_ERROR, 0);
    S(c, SCI_INDICATORCLEARRANGE, 0, len);
    S(c, SCI_SETINDICATORCURRENT, IND_WARNING, 0);
    S(c, SCI_INDICATORCLEARRANGE, 0, len);
    const Json *list = json_get(params, "diagnostics");
    int errors = 0, warnings = 0;
    char first[300] = "";
    d->d = calloc((size_t)json_count(list) + 1, sizeof(*d->d));
    for (int i = 0; i < json_count(list); i++) {
        const Json *g = json_at(list, i);
        struct diag *x = &d->d[d->nd++];
        x->from = pos_of(c, json_path(g, "range.start"));
        x->to = pos_of(c, json_path(g, "range.end"));
        if (x->to <= x->from)
            x->to = S(c, SCI_WORDENDPOSITION, x->from, 1) > x->from ? S(c, SCI_WORDENDPOSITION, x->from, 1) : x->from + 1;
        x->severity = (int)json_num(json_get(g, "severity"), 1);
        const char *m = json_str(json_get(g, "message"));
        x->msg = _strdup(m ? m : "");
        if (x->severity <= 2) {
            S(c, SCI_SETINDICATORCURRENT, x->severity == 1 ? IND_ERROR : IND_WARNING, 0);
            S(c, SCI_INDICATORFILLRANGE, x->from, x->to - x->from);
        }
        if (x->severity == 1 && !errors++)
            snprintf(first, sizeof(first), ": %d:%d %.*s", (int)S(c, SCI_LINEFROMPOSITION, x->from, 0) + 1,
                     (int)S(c, SCI_GETCOLUMN, x->from, 0) + 1, (int)strcspn(x->msg, "\r\n"), x->msg);
        warnings += x->severity == 2;
    }
    d->answered = 1;
    ab_trace("diagnostics: %s %d errors, %d warnings%s", path_name(d->path), errors, warnings, first);
}

static int by_sort(const void *a, const void *b)
{
    const Json *x = *(const Json *const *)a, *y = *(const Json *const *)b;
    const char *sx = json_str(json_get(x, "sortText")), *sy = json_str(json_get(y, "sortText"));
    return strcmp(sx ? sx : "", sy ? sy : "");
}

static const char *item_word(const Json *it)
{
    const char *w = json_str(json_path(it, "textEdit.newText"));
    if (!w)
        w = json_str(json_get(it, "insertText"));
    if (!w)
        w = json_str(json_get(it, "filterText"));
    if (!w)
        w = json_str(json_get(it, "label"));
    while (w && *w == ' ')
        w++;
    return w;
}

static void on_completion(const Json *result)
{
    AxControl *c = g_comp_code;
    struct doc *d = c ? doc_of(c) : NULL;
    if (!d)
        return;
    intptr_t pos = S(c, SCI_GETCURRENTPOS, 0, 0);
    if (pos < g_comp_word || S(c, SCI_LINEFROMPOSITION, pos, 0) != S(c, SCI_LINEFROMPOSITION, g_comp_start, 0))
        return;                             /* (the caret has gone from that word) */
    const Json *items = result && result->type == JS_OBJECT ? json_get(result, "items") : result;
    int n = json_count(items);
    const Json **list = malloc((size_t)(n + 1) * sizeof(*list));
    for (int i = 0; i < n; i++)
        list[i] = json_at(items, i);
    qsort(list, (size_t)n, sizeof(*list), by_sort);
    JBuf words = { 0 };
    int shown = 0;
    char firsts[200] = "";
    for (int i = 0; i < n && shown < 400; i++) {
        const char *w = item_word(list[i]), *lab = json_str(json_get(list[i], "label"));
        if (!w || !*w || (g_lang == 3 && lab && strstr(lab, " (invisible)")))   /* (Ada's: one that needs a "with") */
            continue;
        size_t wl = strcspn(w, "\n(");
        int dup = 0;                        /* (overloads: one name once) */
        for (const char *p = words.s; p && *p && !dup;) {
            const char *e = strchr(p, '\n');
            size_t k = e ? (size_t)(e - p) : strlen(p);
            dup = k == wl && !strncmp(p, w, wl);
            p = e ? e + 1 : p + k;
        }
        if (dup)
            continue;
        jb_add(&words, "%s%.*s", shown ? "\n" : "", (int)wl, w);
        if (shown < 5)
            snprintf(firsts + strlen(firsts), sizeof(firsts) - strlen(firsts), "%s%.*s", shown ? " " : "", (int)wl, w);
        shown++;
    }
    free(list);
    if (g_lang == 3 && !g_comp_plain) {
        int asked_other = !d->sent;
        send_now(d);
        if (asked_other && !shown && pos > g_comp_word) {   /* (none in brackets: "with Ad") */
            g_comp_plain = 1;
            request_completion(d, g_comp_word);
            g_comp_plain = 0;
            jb_free(&words);
            return;
        }
    }
    ab_trace("completion: %d items: %s", shown, firsts);
    if (shown) {
        S(c, SCI_AUTOCSETSEPARATOR, '\n', 0);
        S(c, SCI_AUTOCSETIGNORECASE, 1, 0);
        S(c, SCI_AUTOCSETORDER, SC_ORDER_CUSTOM, 0);
        S(c, SCI_AUTOCSETMAXHEIGHT, 12, 0);
        S(c, SCI_AUTOCSHOW, pos - g_comp_word, words.s);
    }
    jb_free(&words);
}

static void on_signature(const Json *result)
{
    struct doc *d = NULL;
    for (int i = 0; i < nd && !d; i++)
        if (D[i].code == editor_current())
            d = &D[i];
    const Json *sigs = json_get(result, "signatures");
    if (!d || !json_count(sigs)) {
        if (d)
            S(d->code, SCI_CALLTIPCANCEL, 0, 0);
        return;
    }
    int as = (int)json_num(json_get(result, "activeSignature"), 0);
    const Json *sig = json_at(sigs, as < json_count(sigs) ? as : 0);
    const char *label = json_str(json_get(sig, "label"));
    int ap = (int)json_num(json_get(result, "activeParameter"), json_num(json_get(sig, "activeParameter"), 0));
    const Json *par = json_at(json_get(sig, "parameters"), ap);
    const Json *lab = json_get(par, "label");
    int hs = -1, he = -1;
    if (lab && lab->type == JS_ARRAY)
        hs = (int)json_num(json_at(lab, 0), -1), he = (int)json_num(json_at(lab, 1), -1);
    else if (json_str(lab) && label && strstr(label, json_str(lab)))
        hs = (int)(strstr(label, json_str(lab)) - label), he = hs + (int)strlen(json_str(lab));
    intptr_t pos = S(d->code, SCI_GETCURRENTPOS, 0, 0);
    S(d->code, SCI_CALLTIPSHOW, pos, label ? label : "");
    if (hs >= 0)
        S(d->code, SCI_CALLTIPSETHLT, hs, he);
    ab_trace("signature: %s, parameter %d", label ? label : "", ap + 1);
}

static void on_definition(const Json *result)
{
    const Json *loc = result && result->type == JS_ARRAY ? json_at(result, 0) : result;
    if (!loc || loc->type != JS_OBJECT) {
        ab_status("No definition found");
        ab_trace("definition: none");
        return;
    }
    const char *uri = json_str(json_get(loc, "uri"));
    const Json *range = json_get(loc, "range");
    if (!uri) {                             /* (a LocationLink) */
        uri = json_str(json_get(loc, "targetUri"));
        range = json_get(loc, "targetSelectionRange");
    }
    if (!uri)
        return;
    char *path = lsp_path(uri);
    int line = (int)json_num(json_path(range, "start.line"), 0) + 1;
    int col = (int)json_num(json_path(range, "start.character"), 0) + 1;
    ab_trace("definition: %s:%d", path_name(path), line);
    editor_goto(path, line, col);
    free(path);
}

/* the text formatted by the server: its edits put in, the last first, as one step to undo */
static void on_format(const Json *answer)
{
    struct doc *d = shown_doc();
    const Json *list = json_get(answer, "result");
    if (!d || d->dirty || d->version != g_fmt_version) {
        ab_trace("format: the text has changed");
        return;
    }
    if (!list || list->type != JS_ARRAY) {
        const char *m = json_str(json_path(answer, "error.message"));
        ab_status("Not formatted: correct the errors first");
        ab_trace("format: refused, %s", m ? m : "no answer");
        return;
    }
    AxControl *c = d->code;
    int n = json_count(list), crlf = S(c, SCI_GETEOLMODE, 0, 0) == SC_EOL_CRLF;
    struct edit { intptr_t from, to; char *text; } *e = calloc((size_t)n + 1, sizeof(*e));
    for (int i = 0; i < n; i++) {
        const Json *x = json_at(list, i);
        const char *t = json_str(json_get(x, "newText"));
        char *w = e[i].text = malloc((t ? strlen(t) : 0) * 2 + 1);
        for (; t && *t; t++) {
            if (*t == '\r')
                continue;
            if (*t == '\n' && crlf)
                *w++ = '\r';
            *w++ = *t;
        }
        *w = 0;
        e[i].from = pos_of(c, json_path(x, "range.start"));
        e[i].to = pos_of(c, json_path(x, "range.end"));
    }
    intptr_t line = S(c, SCI_LINEFROMPOSITION, S(c, SCI_GETCURRENTPOS, 0, 0), 0);
    S(c, SCI_BEGINUNDOACTION, 0, 0);
    for (int i = n - 1; i >= 0; i--) {      /* (the server gives them in the text's order, none over another) */
        S(c, SCI_SETTARGETRANGE, e[i].from, e[i].to);
        S(c, SCI_REPLACETARGET, strlen(e[i].text), e[i].text);
        free(e[i].text);
    }
    S(c, SCI_ENDUNDOACTION, 0, 0);
    free(e);
    S(c, SCI_GOTOLINE, line, 0);
    ab_status(n ? "Formatted" : "Formatted: nothing to change");
    ab_trace("format: %s, %d changes", path_name(d->path), n);
}

static void Tick(AxControl *s, void *data)
{
    (void)s, (void)data;
    if (!g_lsp)
        return;
    long long now = now_ms();
    static const AxControl *front;
    if (g_lang == 3 && editor_current() != front) {     /* (its server looks at a text only when it is sent, one at a */
        front = editor_current();                       /* time: a file shown again, for what others have changed) */
        struct doc *d = doc_of(front);
        if (d)
            d->again = 1, d->due = now + 200;
    }
    if (lsp_ready(g_lsp))
        for (int i = 0; i < nd; i++)
            if ((D[i].dirty || D[i].again) && now >= D[i].due && D[i].sent)
                send_change(&D[i]);
    Json *m;
    for (int k = 0; k < 32 && (m = lsp_next(g_lsp)) != NULL; k++) {
        const char *method = json_str(json_get(m, "method"));
        int id = (int)json_num(json_get(m, "id"), -1);
        if (method && !strcmp(method, "textDocument/publishDiagnostics")) {
            on_diagnostics(json_get(m, "params"));
        } else if (method && id >= 0) {     /* a request of the server's (none expected): answered, empty */
            lsp_respond(g_lsp, id, NULL);
        } else if (id >= 0 && id == g_comp) {
            g_comp = 0;
            on_completion(json_get(m, "result"));
        } else if (id >= 0 && id == g_sig) {
            g_sig = 0;
            on_signature(json_get(m, "result"));
        } else if (id >= 0 && id == g_def) {
            g_def = 0;
            on_definition(json_get(m, "result"));
        } else if (id >= 0 && id == g_fmt) {
            g_fmt = 0;
            on_format(m);
        }
        json_free(m);
    }
    static int was_ready;
    if (lsp_ready(g_lsp) && !was_ready) {
        was_ready = 1;
        ab_trace("intel: %s ready", server());
        char t[60];
        snprintf(t, sizeof(t), "%s ready", server());
        ab_status(t);
    }
    if (lsp_ended(g_lsp)) {
        ab_trace("intel: %s ended", server());
        char t[60];
        snprintf(t, sizeof(t), "%s ended", server());
        ab_status(t);
        lsp_stop(g_lsp);
        g_lsp = NULL;
        was_ready = 0;
    }
}

/* ---- the project ------------------------------------------------------------------------------------------- */

static void arg(JBuf *b, int *first, const char *s)
{
    jb_add(b, *first ? "" : ",");
    jb_str(b, s);
    *first = 0;
}

/* a target's flags (the ini's, ${...} made) as arguments: split at spaces, "..." kept whole, the quotes dropped */
static void target_args(JBuf *b, int *first, const AbTarget *t, const char *key)
{
    char v[AB_PATH * 4], one[AB_PATH * 2];
    target_get(t, key, v, sizeof(v));
    for (const char *s = v; *s;) {
        while (*s == ' ' || *s == '\t')
            s++;
        if (!*s)
            break;
        size_t k = 0;
        int q = 0;
        for (; *s && (q || (*s != ' ' && *s != '\t')); s++)
            if (*s == '"')
                q = !q;
            else if (k + 1 < sizeof(one))
                one[k++] = *s;
        one[k] = 0;
        arg(b, first, one);
    }
}

/* the project's active target if clangd should read its code as that target's (B9d): a cross one -- an ELF, or a PE
 * built from GemX (B10e) -- installed */
static const AbTarget *code_target(const AbProject *p)
{
    const AbTarget *t = p->active[0] ? target_find(p->active) : NULL;
    if (!t || (strcmp(t->kind, "elf") && strcmp(t->kind, "pe")) || !target_installed(t, NULL, 0))
        return NULL;
    return t;
}

/* compile_commands.json in the project's gen folder: each source as aesxcl-cc compiles it -- or, for another
 * platform (the project's active target, B9d), as that target's compiler does: its headers, its macros */
static int write_commands(const AbProject *p)
{
    const AbTarget *tg = code_target(p);
    char gen[AB_PATH], file[AB_PATH], clang[AB_PATH], sdkinc[AB_PATH], incgen[AB_PATH], out[AB_PATH];
    snprintf(gen, sizeof(gen), "%s" AB_SEP "gen", p->dir);
    _mkdir(gen);
    char clangxx[AB_PATH];
    snprintf(clang, sizeof(clang), "%s" AB_SEP "bin" AB_SEP "clang" AB_EXE, ab_llvm());
    snprintf(clangxx, sizeof(clangxx), "%s" AB_SEP "bin" AB_SEP "clang++" AB_EXE, ab_llvm());
    snprintf(sdkinc, sizeof(sdkinc), "-I%s" AB_SEP "include", build_sdk());
    snprintf(incgen, sizeof(incgen), "-I%s", gen);
    JBuf b = { 0 };
    jb_add(&b, "[");
    int any = 0;
    for (int i = 0; i < p->nfiles + 64; i++) {
        if (i < p->nfiles) {
            project_file(p, i, file, sizeof(file));
        } else {                            /* the forms' made sources (C: C++ reads its forms at run time) */
            int k = i - p->nfiles, n = 0;
            file[0] = 0;
            if (project_is_cpp(p))
                break;
            for (int j = 0; j < p->nfiles; j++) {
                const char *e = strrchr(p->files[j], '.');
                if (e && (!_stricmp(e, ".xfm") || !_stricmp(e, ".dfm")) && n++ == k) {
                    char base[128];
                    snprintf(base, sizeof(base), "%s", path_name(p->files[j]));
                    *strrchr(base, '.') = 0;
                    snprintf(file, sizeof(file), "%s" AB_SEP "%s_xfm.c", gen, base);
                }
            }
            if (!file[0])
                break;
        }
        const char *e = strrchr(path_name(file), '.');
        if (!e || (_stricmp(e, ".c") && _stricmp(e, ".cpp") && _stricmp(e, ".cc") && _stricmp(e, ".cxx")))
            continue;
        jb_add(&b, "%s\n  {\"directory\":", any ? "," : "");
        jb_str(&b, p->dir);
        jb_add(&b, ",\"file\":");
        jb_str(&b, file);
        jb_add(&b, ",\"arguments\":[");
        int first = 1;
        int cxx = _stricmp(e, ".c") || project_is_cpp(p);     /* (aesxcl-c++ compiles a C++ project's .c as C++) */
        if (tg) {                           /* (as build.c's cross_command: cc or cxx, cflags, cxxflags, guicflags) */
            arg(&b, &first, cxx ? clangxx : clang);
            target_args(&b, &first, tg, "cflags");
            if (cxx) {
                arg(&b, &first, "-x");
                arg(&b, &first, "c++");
                target_args(&b, &first, tg, "cxxflags");
            }
            int forms = p->gui;             /* (AESXCL's headers: gui = 1, or forms in it -- as build.c's uses_aesxcl) */
            for (int j = 0; j < p->nfiles && !forms; j++) {
                const char *x = strrchr(p->files[j], '.');
                forms = x && (!_stricmp(x, ".xfm") || !_stricmp(x, ".dfm"));
            }
            if (forms)
                target_args(&b, &first, tg, "guicflags");
        } else {
            arg(&b, &first, cxx ? clangxx : clang);
            arg(&b, &first, "--target=x86_64-w64-mingw32");
            arg(&b, &first, cxx ? "-std=c++17" : "-std=gnu11");
            if (cxx)                        /* (as aesxcl-c++: __declspec(property)) */
                arg(&b, &first, "-fdeclspec");
            arg(&b, &first, sdkinc);
        }
        arg(&b, &first, incgen);
        char flags[512];
        snprintf(flags, sizeof(flags), "%s", p->cflags);
        char *save = NULL;
        for (char *t = strtok_s(flags, " ", &save); t; t = strtok_s(NULL, " ", &save))
            arg(&b, &first, t);
        if (cxx)                            /* (C++Builder's pragmas; after the project's -Wall) */
            arg(&b, &first, "-Wno-unknown-pragmas");
        arg(&b, &first, "-c");
        arg(&b, &first, file);
        jb_add(&b, "]}");
        any = 1;
    }
    jb_add(&b, "\n]\n");
    snprintf(out, sizeof(out), "%s" AB_SEP "compile_commands.json", gen);
    FILE *f = fopen(out, "wb");
    int ok = f && fputs(b.s, f) >= 0;
    if (f)
        ok &= fclose(f) == 0;
    jb_free(&b);
    return ok ? 0 : -1;
}

/* Pascal's and Basic's server (2026-12-12): the SDK's gxlsp, on gxPascal's and gxBasic's own checker -- for Pascal
 * the program (.dpr) with the paths gxpascal is given (its units, and their forms, are found beside it), for Basic
 * the .frm, .bas and .cls files in build order (build.c's lang_command) and the forms' .xfm (Form1.Button1
 * completed); -T NAME for a target other than this machine's own (its #If and {$IFDEF} names) */
static void start_gxlsp(const AbProject *p)
{
    char tool[AB_PATH], file[AB_PATH];
    const char *sdk = build_sdk();
    snprintf(tool, sizeof(tool), "%s" AB_SEP "bin" AB_SEP "gxlsp" AB_EXE, sdk);
    struct stat st;
    if (stat(tool, &st)) {
        ab_trace("intel: no gxlsp at %s", tool);
        ab_status("No gxlsp: code completion is off");
        return;
    }
    size_t n = AB_PATH * 16, k = 0;
    char *cmd = malloc(n);
    k += (size_t)snprintf(cmd + k, n - k, "\"%s\" %s", tool, g_lang == 1 ? "--pascal" : "--basic");
    const AbTarget *t = p->active[0] ? target_find(p->active) : NULL;
    if (t && strcmp(t->kind, "windows"))
        k += (size_t)snprintf(cmd + k, n - k, " -T %s", t->name);
    if (g_lang == 1)
        k += (size_t)snprintf(cmd + k, n - k, " -I \"%s" AB_SEP "pascal" AB_SEP "rtl\" -F \"%s" AB_SEP "pascal" AB_SEP "fpc"
                              AB_SEP "objects\" -F \"%s" AB_SEP "pascal" AB_SEP "fpc" AB_SEP "fv\" -I \"%s" AB_SEP "pascal"
                              AB_SEP "fpc" AB_SEP "rtl-console\"", sdk, sdk, sdk, sdk);
    int nsrc = 0;
    for (int i = 0; i < p->nfiles && k < n; i++) {
        project_file(p, i, file, sizeof(file));
        const char *e = strrchr(path_name(file), '.');
        int take = e && (g_lang == 1 ? !_stricmp(e, ".dpr") && !nsrc
                                     : !_stricmp(e, ".frm") || !_stricmp(e, ".bas") || !_stricmp(e, ".cls"));
        if (take)
            nsrc++;
        if (take || (g_lang == 2 && e && !_stricmp(e, ".xfm")))   /* (Pascal: its units' {$R} find theirs) */
            k += (size_t)snprintf(cmd + k, n - k, " \"%s\"", file);
    }
    if (!nsrc || k >= n) {
        ab_trace("intel: gxlsp not started, %s", nsrc ? "too many files" : "no code in the project");
        free(cmd);
        return;
    }
    g_lsp = lsp_start(cmd, p->dir);
    free(cmd);
    if (g_lsp)
        ab_trace("intel: gxlsp started, %s, for %s", g_lang == 1 ? "Pascal" : "Basic", t ? t->name : AB_NATIVE_NAME);
    else
        ab_trace("intel: gxlsp could not be started");
}

static int ascii(const char *s)
{
    for (; *s; s++)
        if ((unsigned char)*s > 126)
            return 0;
    return 1;
}

static int write_file(const char *path, const char *text)
{
    FILE *f = fopen(path, "wb");
    int ok = f && fputs(text, f) >= 0;
    if (f)
        ok &= fclose(f) == 0;
    return ok ? 0 : -1;
}

/* a path in a GNAT project file */
static void gpr_dir(JBuf *b, const char *path)
{
    jb_add(b, ", \"");
    for (; *path; path++)
        jb_add(b, "%c", *path == '\\' ? '/' : *path);
    jb_add(b, "\"");
}

/* Ada's server: AdaCore's Ada Language Server, in gxAda's folder (lsp\).  It reads GNAT project files, so gen\ada gets
 * one (code.gpr: where the program's sources, its forms' Layout packages and AESXCL's units are), the description of
 * gxAda for it (code.cgpr: the target's run-time library) and its settings (als.json); its own files (.als) go there too */
static void start_ada(const AbProject *p)
{
    char gen[AB_PATH], file[AB_PATH], tool[AB_PATH], dir[AB_PATH], cmd[AB_PATH * 2];
    const char *home = build_gxada();
    snprintf(tool, sizeof(tool), "%s" AB_SEP "lsp" AB_SEP "ada_language_server" AB_EXE, home);
    struct stat st;
    if (!*home || stat(tool, &st)) {
        ab_trace("intel: no Ada Language Server at %s", tool);
        ab_status("No Ada Language Server: code completion is off");
        return;
    }
    if (!ascii(p->dir) || !ascii(home)) {   /* (it cannot open them) */
        ab_trace("intel: none, the folder's name has letters other than English ones");
        ab_status("Code completion for Ada needs a folder with only English letters in its name");
        return;
    }
    if (build_gen_dir(gen, sizeof(gen)))
        return;
    const AbTarget *t = p->active[0] ? target_find(p->active) : NULL;
    const char *target = t ? t->name : AB_NATIVE_NAME;
    snprintf(file, sizeof(file), "%s" AB_SEP "rts" AB_SEP "%s", home, target);
    if (stat(file, &st))                    /* (gxAda does not build for it: its code is read as this PC's) */
        target = AB_NATIVE_NAME;

    JBuf b = { 0 };
    jb_add(&b, "project Code is\n   for Languages use (\"Ada\");\n   for Object_Dir use \".\";\n   for Source_Dirs use (\".\"");
    gpr_dir(&b, p->dir);
    for (int i = 0; i < p->nfiles; i++) {
        project_file(p, i, file, sizeof(file));
        char *log = NULL;
        const char *e = strrchr(path_name(file), '.');
        if (e && (!_stricmp(e, ".xfm") || !_stricmp(e, ".dfm")))
            ada_layout(file, gen, &log);    /* (the program names the form's Layout package) */
        free(log);
        if (!is_code(file))
            continue;
        snprintf(dir, sizeof(dir), "%.*s", (int)(path_name(file) - file > 0 ? path_name(file) - file - 1 : 0), file);
        if (*dir && !path_same(dir, p->dir) && ascii(dir))
            gpr_dir(&b, dir);
    }
    snprintf(dir, sizeof(dir), "%s/aesxcl/ada", home);
    gpr_dir(&b, dir);
    snprintf(dir, sizeof(dir), "%s/aesxcl/%s/ada", home, target);
    if (!stat(dir, &st))
        gpr_dir(&b, dir);
    jb_add(&b, ");\nend Code;\n");
    snprintf(file, sizeof(file), "%s" AB_SEP "code.gpr", gen);
    int bad = write_file(file, b.s);
    jb_free(&b);

    memset(&b, 0, sizeof(b));
    jb_add(&b, "configuration project Default is\n   for Target use \"%s\";\n   for Canonical_Target use \"%s\";\n"
           "   for Default_Language use \"Ada\";\n   for Toolchain_Version (\"Ada\") use \"GNAT 17\";\n", target, target);
    jb_add(&b, "   for Runtime_Dir (\"Ada\") use \"");
    for (const char *s = home; *s; s++)
        jb_add(&b, "%c", *s == '\\' ? '/' : *s);
    jb_add(&b, "/rts/%s\";\n   package Compiler is\n      for Language_Kind (\"Ada\") use \"unit_based\";\n"
           "      for Dependency_Kind (\"Ada\") use \"ALI_File\";\n      for Driver (\"Ada\") use \"gxada\";\n   end Compiler;\n"
           "   package Naming is\n      for Spec_Suffix (\"Ada\") use \".ads\";\n      for Body_Suffix (\"Ada\") use \".adb\";\n"
           "      for Casing use \"lowercase\";\n      for Dot_Replacement use \"-\";\n   end Naming;\nend Default;\n", target);
    snprintf(file, sizeof(file), "%s" AB_SEP "code.cgpr", gen);
    bad |= write_file(file, b.s);
    jb_free(&b);

    memset(&b, 0, sizeof(b));
    jb_add(&b, "{\"projectFile\":");
    snprintf(file, sizeof(file), "%s" AB_SEP "code.gpr", gen);
    jb_str(&b, file);
    jb_add(&b, ",\"gprConfigurationFile\":");
    snprintf(file, sizeof(file), "%s" AB_SEP "code.cgpr", gen);
    jb_str(&b, file);
    jb_add(&b, ",\"defaultCharset\":\"UTF-8\"}\n");
    snprintf(file, sizeof(file), "%s" AB_SEP "als.json", gen);
    bad |= write_file(file, b.s);
    jb_free(&b);
    if (bad) {
        ab_trace("intel: gen" AB_SEP "ada could not be written");
        return;
    }
    _putenv_s("ALS_HOME", gen);             /* (else it writes its .als folder in the user's own) */
    snprintf(cmd, sizeof(cmd), "\"%s\" --config gen" AB_SEP "ada" AB_SEP "als.json", tool);
    g_lsp = lsp_start(cmd, p->dir);
    if (g_lsp)
        ab_trace("intel: Ada Language Server started, for %s", target);
    else
        ab_trace("intel: Ada Language Server could not be started");
}

void intel_project(const AbProject *p)
{
    if (g_lsp) {
        while (nd)
            intel_close(D[nd - 1].code);
        lsp_stop(g_lsp);
        g_lsp = NULL;
        g_comp = g_sig = g_def = g_fmt = 0;
    }
    if (!p)
        return;
    g_lang = project_is_ada(p) ? 3 : project_is_pascal(p) ? 1 : project_is_basic(p) ? 2 : 0;
    if (!g_timer) {
        g_timer = ax_create(AX_TIMER, ab_form, "IntelTimer");
        ax_set_interval(g_timer, 30);
        ax_on_timer(g_timer, Tick, NULL);
    }
    if (g_lang == 3) {
        start_ada(p);
        return;
    }
    if (g_lang) {                           /* Pascal or Basic: AES-X's gxlsp */
        start_gxlsp(p);
        return;
    }
    build_gen();                            /* the forms' headers, for clangd to read */
    if (write_commands(p)) {
        ab_trace("intel: compile_commands.json could not be written");
        return;
    }
    char clangd[AB_PATH], cmd[AB_PATH * 3];
    snprintf(clangd, sizeof(clangd), "%s" AB_SEP "bin" AB_SEP "clangd" AB_EXE, ab_llvm());
    struct stat st;
    if (stat(clangd, &st)) {
        ab_trace("intel: no clangd at %s", clangd);
        ab_status("No clangd: code completion is off");
        return;
    }
    snprintf(cmd, sizeof(cmd), "\"%s\" --compile-commands-dir=\"%s" AB_SEP "gen\" --header-insertion=never "
             "--background-index=false --log=error --pch-storage=memory", clangd, p->dir);
    g_lsp = lsp_start(cmd, p->dir);
    const AbTarget *tg = code_target(p);
    if (g_lsp)
        ab_trace("intel: clangd started, for %s", tg ? tg->name : AB_NATIVE_NAME);
    else
        ab_trace("intel: clangd could not be started");
}

/* another platform chosen (B9d): the server again with that target's flags, the files open in it given back */
void intel_retarget(const AbProject *p)
{
    if (!g_lsp || !p)
        return;
    int n = nd;
    struct { AxControl *code; char path[AB_PATH]; } *open = malloc((size_t)(n ? n : 1) * sizeof(*open));
    for (int i = 0; i < n; i++) {
        open[i].code = D[i].code;
        snprintf(open[i].path, sizeof(open[i].path), "%s", D[i].path);
    }
    intel_project(p);
    for (int i = 0; i < n; i++)
        intel_open(open[i].code, open[i].path);
    free(open);
}

/* the project's files changed: gxlsp, which was given them, again (clangd reads compile_commands.json's) */
void intel_files(const AbProject *p)
{
    if (g_lsp && g_lang)
        intel_retarget(p);
}

/* (Ada) a file has been written that is not open: its server reads it again, then the one shown */
void intel_written(const char *path)
{
    if (!g_lsp || g_lang != 3 || !is_code(path))
        return;
    char *uri = lsp_uri(path);
    JBuf b = { 0 };
    jb_add(&b, "{\"changes\":[{\"uri\":");
    jb_str(&b, uri);
    jb_add(&b, ",\"type\":2}]}");
    lsp_notify(g_lsp, "workspace/didChangeWatchedFiles", b.s);
    jb_free(&b);
    free(uri);
    struct doc *d = doc_of(editor_current());
    if (d)
        d->again = 1, d->due = now_ms() + 300;
}

int intel_running(void) { return g_lsp != NULL; }

int intel_busy(void)
{
    if (!g_lsp)
        return 0;
    if (!lsp_ready(g_lsp) || g_comp || g_sig || g_def || g_fmt)
        return 1;
    for (int i = 0; i < nd; i++)
        if (D[i].dirty || D[i].again || !D[i].answered)
            return 1;
    return 0;
}

void intel_complete(void)
{
    struct doc *d = shown_doc();
    if (d)
        request_completion(d, S(d->code, SCI_WORDSTARTPOSITION, S(d->code, SCI_GETCURRENTPOS, 0, 0), 1));
}

void intel_signature(void)
{
    struct doc *d = shown_doc();
    if (d)
        request_signature(d);
}

void intel_definition(void)
{
    struct doc *d = shown_doc();
    if (!d)
        return;
    send_now(d);
    char *p = text_doc_pos(d, S(d->code, SCI_GETCURRENTPOS, 0, 0));
    g_def = lsp_request(g_lsp, "textDocument/definition", p);
    free(p);
}

/* the file shown, in Ada's usual layout (the server's gnatformat) */
void intel_format(void)
{
    struct doc *d = g_lang == 3 ? shown_doc() : NULL;
    if (!d) {
        ab_status("Format Source is for Ada, with its language server");
        ab_trace("format: not for this file");
        return;
    }
    send_now(d);
    JBuf b = { 0 };
    jb_add(&b, "{\"textDocument\":{\"uri\":");
    jb_str(&b, d->uri);
    jb_add(&b, "},\"options\":{\"tabSize\":3,\"insertSpaces\":true}}");
    g_fmt = lsp_request(g_lsp, "textDocument/formatting", b.s);
    g_fmt_version = d->version;
    jb_free(&b);
}
