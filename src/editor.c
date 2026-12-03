/* AESBuilder: the editor's pages -- a page control, one TTabSheet a file: a TCodeEdit on it, or for a form (.xfm; Delphi's text .dfm too)
 * the form designer (Alt+F12 shows a form's text instead, and back).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab.h"
#include "designer.h"
#include "intel.h"

struct page {
    AxControl *sheet, *code;        /* code: NULL on a designer's page */
    Designer *dz;
    char path[AB_PATH];
    int modified;                   /* as the tab shows it */
};

static AxControl *g_pages;
static struct page *P;
static int np, cap, serial, g_as_text;

static struct page *page_of(const AxControl *code)
{
    for (int i = 0; i < np; i++)
        if (P[i].code == code)
            return &P[i];
    return NULL;
}

static struct page *page_of_dz(const Designer *dz)
{
    for (int i = 0; i < np; i++)
        if (P[i].dz == dz)
            return &P[i];
    return NULL;
}

static struct page *shown(void)
{
    AxControl *sheet = g_pages ? ax_active_page(g_pages) : NULL;
    for (int i = 0; i < np; i++)
        if (P[i].sheet == sheet)
            return &P[i];
    return NULL;
}

static int page_modified(const struct page *p)
{
    return p->dz ? designer_modified(p->dz) : ax_code_modified(p->code);
}

static void caption(struct page *p)
{
    char t[300];
    p->modified = page_modified(p);
    snprintf(t, sizeof(t), "%s%s", path_name(p->path), p->modified ? " *" : "");
    ax_set_caption(p->sheet, t);
}

static void CodeStatus(AxControl *s, void *d)
{
    (void)d;
    struct page *p = page_of(s);
    if (p && p->modified != ax_code_modified(s))
        caption(p);
    ab_update();
}

/* the form designer's news: the tab's mark, the panes */
static void designer_news(Designer *dz, int what)
{
    if (what & DZ_TOOL) {
        panes_tool_changed();
        return;
    }
    struct page *p = page_of_dz(dz);
    if (p && (what & DZ_MODEL) && p->modified != designer_modified(dz))
        caption(p);
    if (p && p == shown())
        panes_show(dz, what);
    ab_update();
}

static void PagesChange(AxControl *s, void *d)
{
    (void)s, (void)d;
    struct page *p = shown();
    if (p)
        ab_trace("page: %s", path_name(p->path));
    panes_show(p ? p->dz : NULL, DZ_MODEL | DZ_SELECTION);
    ab_update();
}

void editor_init(AxControl *pages)
{
    g_pages = pages;
    ax_on_change(pages, PagesChange, NULL);
    designer_listen(designer_news);
}

static struct page *find_page(const char *path)
{
    for (int i = 0; i < np; i++)
        if (path_same(P[i].path, path))
            return &P[i];
    return NULL;
}

AxControl *editor_find(const char *path)
{
    struct page *p = find_page(path);
    return p ? p->code : NULL;
}

static void show(struct page *p)
{
    ax_set_active_page(g_pages, p->sheet);
    if (p->code)
        ax_set_focus(p->code);
    panes_show(p->dz, DZ_MODEL | DZ_SELECTION);
}

static int is_form(const char *path)
{
    const char *e = strrchr(path_name(path), '.');
    return e && (!_stricmp(e, ".xfm") || !_stricmp(e, ".dfm"));    /* (Delphi's text forms open as ours) */
}

static AxControl *open_held(const char *path);

AxControl *editor_open(const char *path)
{
    ax_begin_update(ab_form);
    AxControl *c = open_held(path);
    ax_end_update(ab_form);
    return c;
}

static AxControl *open_held(const char *path)
{
    struct page *have = find_page(path);
    if (have) {
        show(have);
        ab_update();
        return have->code ? have->code : have->sheet;
    }
    char name[32];
    serial++;
    snprintf(name, sizeof(name), "Sheet%d", serial);
    AxControl *sheet = ax_create(AX_TABSHEET, g_pages, name);
    AxControl *code = NULL;
    Designer *dz = NULL;
    if (is_form(path) && !g_as_text) {
        char err[300];
        dz = designer_create(sheet, path, err, sizeof(err));
        if (!dz) {
            ax_free(sheet);
            dlg_error("%s", err);
            return NULL;
        }
    } else {
        snprintf(name, sizeof(name), "Code%d", serial);
        code = ax_create(AX_CODEEDIT, sheet, name);
        ax_set_align(code, AX_ALCLIENT);
        if (ax_code_load_file(code, path)) {
            ax_free(sheet);
            return NULL;
        }
        if (is_form(path))                  /* a form's text: coloured as Delphi's forms are */
            ax_code_set_language(code, AX_LANG_DFM);
    }
    if (np == cap) {
        cap = cap ? cap * 2 : 8;
        P = realloc(P, (size_t)cap * sizeof(*P));
    }
    struct page *p = &P[np++];
    memset(p, 0, sizeof(*p));
    p->sheet = sheet, p->code = code, p->dz = dz;
    path_full(path, p->path, sizeof(p->path));
    caption(p);
    if (code) {
        ax_on_status_change(code, CodeStatus, NULL);
        intel_open(code, p->path);
        ab_trace("open: %s, %d lines", path_name(p->path), ax_code_line_count(code));
    } else {
        int x, y;
        designer_overlay_pos(dz, &x, &y);
        ab_trace("open: %s, the form %s with %d components, its client at %d,%d", path_name(p->path),
                 designer_root(dz)->name, designer_root(dz)->nkids, x, y);
    }
    show(p);
    ab_update();
    return code ? code : sheet;
}

AxControl *editor_current(void)
{
    struct page *p = shown();
    return p ? p->code : NULL;
}

Designer *editor_designer(void)
{
    struct page *p = shown();
    return p ? p->dz : NULL;
}

const char *editor_page_path(void)
{
    struct page *p = shown();
    return p ? p->path : "";
}

const char *editor_path(const AxControl *code)
{
    struct page *p = page_of(code);
    return p ? p->path : "";
}

int editor_count(void) { return np; }
AxControl *editor_code(int i) { return i >= 0 && i < np ? P[i].code : NULL; }

static int save_page(struct page *p)
{
    int bad = p->dz ? designer_save(p->dz, p->path) : ax_code_save_file(p->code, p->path);
    if (bad) {
        dlg_error("%s could not be saved.", p->path);
        return -1;
    }
    caption(p);
    if (p->code)
        intel_saved(p->code);
    else if (ab_project)
        build_gen();                        /* a form's header made again: clangd reads it */
    ab_trace("saved: %s", path_name(p->path));
    ab_update();
    return 0;
}

int editor_save(AxControl *code)
{
    struct page *p = code ? page_of(code) : shown();
    if (!p && code)                         /* (a designer's page: its sheet) */
        for (int i = 0; i < np; i++)
            if (P[i].sheet == code)
                p = &P[i];
    return p ? save_page(p) : -1;
}

int editor_save_all(void)
{
    int bad = 0;
    for (int i = 0; i < np; i++)
        if (page_modified(&P[i]))
            bad |= save_page(&P[i]) != 0;
    return bad ? -1 : 0;
}

int editor_modified_count(void)
{
    int n = 0;
    for (int i = 0; i < np; i++)
        n += page_modified(&P[i]) != 0;
    return n;
}

static int close_page(struct page *p, int ask)
{
    if (ask && page_modified(p)) {
        ax_set_active_page(g_pages, p->sheet);
        int a = dlg_ask_save(path_name(p->path));
        if (a == 0 || (a == 1 && save_page(p)))
            return 0;
    }
    int at = ax_tab_index(g_pages);
    ab_trace("close: %s", path_name(p->path));
    AxControl *sheet = p->sheet;
    Designer *dz = p->dz;
    AxControl *code = p->code;
    *p = P[--np];
    if (dz)
        panes_show(NULL, DZ_MODEL);
    if (code)
        intel_close(code);
    ax_free(sheet);
    designer_free(dz);
    if (ax_page_count(g_pages)) {
        if (at >= ax_page_count(g_pages))
            at = ax_page_count(g_pages) - 1;
        ax_set_tab_index(g_pages, at < 0 ? 0 : at);
    }
    struct page *s = shown();
    panes_show(s ? s->dz : NULL, DZ_MODEL | DZ_SELECTION);
    ax_repaint(g_pages);
    ab_update();
    return 1;
}

int editor_close(AxControl *code, int ask)
{
    struct page *p = code ? page_of(code) : shown();
    return p ? close_page(p, ask) : 1;
}

int editor_close_all(int ask)
{
    while (np)
        if (!close_page(&P[np - 1], ask))
            return 0;
    return 1;
}

int editor_toggle_text(void)
{
    struct page *p = shown();
    if (!p || !is_form(p->path))
        return -1;
    if (page_modified(p) && save_page(p))
        return -1;
    char path[AB_PATH];
    snprintf(path, sizeof(path), "%s", p->path);
    int to_text = p->dz != NULL;
    if (!close_page(p, 0))
        return -1;
    g_as_text = to_text;
    AxControl *got = editor_open(path);
    g_as_text = 0;
    ab_trace("view: %s as %s", path_name(path), to_text ? "text" : "form");
    return got ? 0 : -1;
}

void editor_goto(const char *path, int line, int column)
{
    AxControl *code = editor_open(path);
    if (!code || ax_kind(code) != AX_CODEEDIT)
        return;
    ax_code_goto(code, line, column);
    ax_set_focus(code);
    ab_trace("goto: %s %d:%d", path_name(editor_path(code)), ax_code_line(code), ax_code_column(code));
}

void editor_mark_clear(void)
{
    for (int i = 0; i < np; i++)
        if (P[i].code) {
            ax_code_mark(P[i].code, 0, AX_MARK_ERROR);
            ax_code_mark(P[i].code, 0, AX_MARK_WARNING);
        }
}
