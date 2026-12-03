/* AESBuilder: the editor's pages -- a page control, one TTabSheet a file, a TCodeEdit on each.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab.h"

struct page {
    AxControl *sheet, *code;
    char path[AB_PATH];
    int modified;                   /* as the tab shows it */
};

static AxControl *g_pages;
static struct page *P;
static int np, cap, serial;

static struct page *page_of(const AxControl *code)
{
    for (int i = 0; i < np; i++)
        if (P[i].code == code)
            return &P[i];
    return NULL;
}

static void caption(struct page *p)
{
    char t[300];
    p->modified = ax_code_modified(p->code);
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

static void PagesChange(AxControl *s, void *d)
{
    (void)s, (void)d;
    AxControl *c = editor_current();
    if (c)
        ab_trace("page: %s", path_name(editor_path(c)));
    ab_update();
}

void editor_init(AxControl *pages)
{
    g_pages = pages;
    ax_on_change(pages, PagesChange, NULL);
}

AxControl *editor_find(const char *path)
{
    for (int i = 0; i < np; i++)
        if (path_same(P[i].path, path))
            return P[i].code;
    return NULL;
}

static void show(struct page *p)
{
    ax_set_active_page(g_pages, p->sheet);
    ax_set_focus(p->code);
}

AxControl *editor_open(const char *path)
{
    AxControl *have = editor_find(path);
    if (have) {
        show(page_of(have));
        ab_update();
        return have;
    }
    char name[32];
    serial++;
    snprintf(name, sizeof(name), "Sheet%d", serial);
    AxControl *sheet = ax_create(AX_TABSHEET, g_pages, name);
    snprintf(name, sizeof(name), "Code%d", serial);
    AxControl *code = ax_create(AX_CODEEDIT, sheet, name);
    ax_set_align(code, AX_ALCLIENT);
    if (ax_code_load_file(code, path)) {
        ax_free(sheet);
        return NULL;
    }
    if (np == cap) {
        cap = cap ? cap * 2 : 8;
        P = realloc(P, (size_t)cap * sizeof(*P));
    }
    struct page *p = &P[np++];
    memset(p, 0, sizeof(*p));
    p->sheet = sheet, p->code = code;
    path_full(path, p->path, sizeof(p->path));
    caption(p);
    ax_on_status_change(code, CodeStatus, NULL);
    show(p);
    ab_trace("open: %s, %d lines", path_name(p->path), ax_code_line_count(code));
    ab_update();
    return code;
}

AxControl *editor_current(void)
{
    AxControl *sheet = g_pages ? ax_active_page(g_pages) : NULL;
    for (int i = 0; i < np; i++)
        if (P[i].sheet == sheet)
            return P[i].code;
    return NULL;
}

const char *editor_path(const AxControl *code)
{
    struct page *p = page_of(code);
    return p ? p->path : "";
}

int editor_count(void) { return np; }
AxControl *editor_code(int i) { return i >= 0 && i < np ? P[i].code : NULL; }

int editor_save(AxControl *code)
{
    struct page *p = page_of(code);
    if (!p)
        return -1;
    if (ax_code_save_file(code, p->path)) {
        dlg_error("%s could not be saved.", p->path);
        return -1;
    }
    caption(p);
    ab_trace("saved: %s", path_name(p->path));
    ab_update();
    return 0;
}

int editor_save_all(void)
{
    int bad = 0;
    for (int i = 0; i < np; i++)
        if (ax_code_modified(P[i].code))
            bad |= editor_save(P[i].code) != 0;
    return bad ? -1 : 0;
}

int editor_modified_count(void)
{
    int n = 0;
    for (int i = 0; i < np; i++)
        n += ax_code_modified(P[i].code) != 0;
    return n;
}

int editor_close(AxControl *code, int ask)
{
    struct page *p = page_of(code);
    if (!p)
        return 1;
    if (ask && ax_code_modified(code)) {
        ax_set_active_page(g_pages, p->sheet);
        int a = dlg_ask_save(path_name(p->path));
        if (a == 0 || (a == 1 && editor_save(code)))
            return 0;
    }
    int at = ax_tab_index(g_pages);
    ab_trace("close: %s", path_name(p->path));
    AxControl *sheet = p->sheet;
    *p = P[--np];
    ax_free(sheet);
    if (ax_page_count(g_pages)) {
        if (at >= ax_page_count(g_pages))
            at = ax_page_count(g_pages) - 1;
        ax_set_tab_index(g_pages, at < 0 ? 0 : at);
    }
    ax_repaint(g_pages);
    ab_update();
    return 1;
}

int editor_close_all(int ask)
{
    while (np)
        if (!editor_close(P[np - 1].code, ask))
            return 0;
    return 1;
}

void editor_goto(const char *path, int line, int column)
{
    AxControl *code = editor_open(path);
    if (!code)
        return;
    ax_code_goto(code, line, column);
    ax_set_focus(code);
    ab_trace("goto: %s %d:%d", path_name(editor_path(code)), ax_code_line(code), ax_code_column(code));
}

void editor_mark_clear(void)
{
    for (int i = 0; i < np; i++) {
        ax_code_mark(P[i].code, 0, AX_MARK_ERROR);
        ax_code_mark(P[i].code, 0, AX_MARK_WARNING);
    }
}
