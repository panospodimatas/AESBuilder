/* AESBuilder: the editor's pages, as C++Builder's -- one tab a unit: its code (Form1.c, a TCodeEdit) and, when it
 * has one, its form (Form1.xfm, or Delphi's text .dfm: the form designer), the two switched by the tabs at the
 * bottom ("Form1.c | Design", F12; a C++ unit's "Unit1.cpp | Unit1.h | Design"), the caret's place and the modified
 * mark beside them.  Other files (main.c, a
 * header, a form shown as its text with Alt+F12) are pages of code alone.  Each part is loaded when first shown.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "ab.h"
#include "designer.h"
#include "intel.h"
#include <Scintilla.h>

struct page {
    AxControl *sheet, *body, *tabs, *status;
    AxControl *code;                /* NULL: not loaded yet (or none) */
    AxControl *hcode;               /* a C++ unit's header (Unit1.h); NULL not loaded yet (or none) */
    Designer *dz;
    char code_path[AB_PATH];        /* the unit, or the file shown ("" none) */
    char h_path[AB_PATH];           /* a C++ form's header ("" none) */
    char form_path[AB_PATH];        /* its form ("" none) */
    int view;                       /* 0 the code, 1 the design, 2 the header */
    int modified;                   /* as the tab shows it */
};

static AxControl *g_pages;
static struct page *P;
static int np, cap, serial, g_as_text, g_switching;

static struct page *page_of(const AxControl *code)
{
    for (int i = 0; i < np; i++)
        if (code && (P[i].code == code || P[i].hcode == code))
            return &P[i];
    return NULL;
}

/* the TCodeEdit of the part shown (NULL the design) */
static AxControl *view_code(const struct page *p)
{
    return p->view == 0 ? p->code : p->view == 2 ? p->hcode : NULL;
}

/* the tabs at the bottom: the unit, its header, the design -- a view's tab, a tab's view */
static int view_tab(const struct page *p, int v)
{
    return v == 0 ? 0 : v == 2 ? 1 : p->h_path[0] ? 2 : 1;
}

static int tab_view(const struct page *p, int t)
{
    return t == 0 ? 0 : p->h_path[0] && t == 1 ? 2 : 1;
}

static struct page *page_of_dz(const Designer *dz)
{
    for (int i = 0; i < np; i++)
        if (dz && P[i].dz == dz)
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

static int is_form(const char *path)
{
    const char *e = strrchr(path_name(path), '.');
    return e && (!_stricmp(e, ".xfm") || !_stricmp(e, ".dfm"));    /* (Delphi's text forms open as ours) */
}

static int exists(const char *p)
{
    struct stat st;
    return *p && !stat(p, &st);
}

static void with_ext(const char *path, const char *ext, char *out, size_t n)
{
    snprintf(out, n, "%s", path);
    char *dot = strrchr(out, '.');
    if (dot && dot > path_name(out))
        snprintf(dot, n - (size_t)(dot - out), "%s", ext);
}

static int page_modified(const struct page *p)
{
    return (p->code && ax_code_modified(p->code)) || (p->hcode && ax_code_modified(p->hcode)) ||
           (p->dz && designer_modified(p->dz));
}

static const char *page_file(const struct page *p)   /* the file of the part shown */
{
    if (p->view == 2)
        return p->h_path;
    return p->view && p->form_path[0] ? p->form_path : p->code_path[0] ? p->code_path : p->form_path;
}

static void caption(struct page *p)
{
    char t[300];
    p->modified = page_modified(p);
    snprintf(t, sizeof(t), "%s%s", path_name(p->code_path[0] ? p->code_path : p->form_path),
             p->modified ? " \xE2\x97\x8F" : "");     /* (C++Builder's dot) */
    if (strcmp(ax_caption(p->sheet), t))
        ax_set_caption(p->sheet, t);
}

/* the strip under the page: the caret's place and the state, then the parts' tabs */
static void status(struct page *p)
{
    char t[120];
    AxControl *c = view_code(p);
    if (c)
        snprintf(t, sizeof(t), "  %d: %d      Insert      %s", ax_code_line(c), ax_code_column(c),
                 ax_code_modified(c) ? "Modified" : "");
    else if (p->dz)
        snprintf(t, sizeof(t), "  %s", designer_modified(p->dz) ? "Modified" : "");
    else
        t[0] = 0;
    if (strcmp(ax_caption(p->status), t))
        ax_set_caption(p->status, t);
}

/* the editor's notifications: clangd's (typed characters, the mouse resting), the debugger's (the gutter) */
static void CodeNotify(AxControl *c, int code, intptr_t a, intptr_t b, void *data)
{
    (void)data;
    if (code == SCN_MARGINCLICK)
        debug_margin_click(c, a);
    else
        intel_notify(c, code, a, b);
}

static void CodeStatus(AxControl *s, void *d)
{
    (void)d;
    struct page *p = page_of(s);
    if (p) {
        if (p->modified != page_modified(p))
            caption(p);
        status(p);
    }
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
    if (p && (what & DZ_MODEL)) {
        if (p->modified != page_modified(p))
            caption(p);
        status(p);
    }
    if (p && p == shown() && p->view == 1)
        panes_show(dz, what);
    ab_update();
}

static void PagesChange(AxControl *s, void *d)
{
    (void)s, (void)d;
    struct page *p = shown();
    if (p)
        ab_trace("page: %s", path_name(page_file(p)));
    panes_show(p && p->view == 1 ? p->dz : NULL, DZ_MODEL | DZ_SELECTION);
    ab_update();
}

void editor_init(AxControl *pages)
{
    g_pages = pages;
    ax_on_change(pages, PagesChange, NULL);
    designer_listen(designer_news);
}

/* ---- a page's parts --------------------------------------------------------------------------------------- */

/* a code part loaded: the unit (hdr 0) or its header (hdr 1) */
static int load_text(struct page *p, int hdr)
{
    AxControl **slot = hdr ? &p->hcode : &p->code;
    const char *path = hdr ? p->h_path : p->code_path;
    if (*slot || !path[0])
        return *slot ? 0 : -1;
    if (!exists(path) && p->form_path[0] && p->dz)
        code_new_unit(p->form_path, designer_root(p->dz)->name);   /* (a form's unit, made as it is wanted) */
    char name[32];
    snprintf(name, sizeof(name), "Code%d", ++serial);
    AxControl *code = ax_create(AX_CODEEDIT, p->body, name);
    ax_set_align(code, AX_ALCLIENT);
    if (ax_code_load_file(code, path)) {
        ax_free(code);
        return -1;
    }
    const char *ext = strrchr(path_name(path), '.');
    if (is_form(path))                      /* a form's text: coloured as Delphi's forms are */
        ax_code_set_language(code, AX_LANG_DFM);
    else if (ext && (!_stricmp(ext, ".frm") || !_stricmp(ext, ".bas") || !_stricmp(ext, ".cls")))
        ax_code_set_language(code, AX_LANG_BASIC);    /* VB6's code */
    else if (ext && (!_stricmp(ext, ".pas") || !_stricmp(ext, ".dpr") || !_stricmp(ext, ".pp")))
        ax_code_set_language(code, AX_LANG_PASCAL);   /* Delphi's */
#ifdef AX_CODE_ADA
    else if (ext && (!_stricmp(ext, ".adb") || !_stricmp(ext, ".ads")))
        ax_code_set_language(code, AX_LANG_ADA);
#endif
    if (ext && (!_stricmp(ext, ".adb") || !_stricmp(ext, ".ads"))) {   /* (GNAT's layout) */
        ax_code_send(code, SCI_SETTABWIDTH, 3, 0);
        ax_code_send(code, SCI_SETINDENT, 3, 0);
    }
    editor_style(code);
    *slot = code;
    ax_set_visible(code, p->view == (hdr ? 2 : 0));
    ax_on_status_change(code, CodeStatus, NULL);
    ax_code_on_notify(code, CodeNotify, NULL);
    intel_open(code, path);
    debug_code_opened(code, path);
    ab_trace("open: %s, %d lines", path_name(path), ax_code_line_count(code));
    return 0;
}

static int load_code(struct page *p) { return load_text(p, 0); }

/* B14c: a TCodeEdit's font and colour scheme, as AESBuilder's settings say (none chosen: the theme's) -- the font
 * by AESXCL's Font (TCodeEdit honours it from AES-X's B14a), the scheme by ax_code_set_colors (B14a's: a name, as
 * ax_colors_list gives them, "night"; NULL the theme's) */
void editor_style(AxControl *code)
{
    int size;
    const char *font = settings_font(&size);
    ax_set_font(code, font, size, -1);
#ifdef AX_FDFIXEDPITCHONLY                  /* (AES-X B14a's mark) */
    ax_code_set_colors(code, settings_colors());
#endif
}

void editor_restyle(void)
{
    for (int i = 0; i < np; i++) {
        if (P[i].code)
            editor_style(P[i].code);
        if (P[i].hcode)
            editor_style(P[i].hcode);
    }
}

static int load_form(struct page *p)
{
    if (p->dz || !p->form_path[0])
        return p->dz ? 0 : -1;
    char err[300];
    p->dz = designer_create(p->body, p->form_path, err, sizeof(err));
    if (!p->dz) {
        dlg_error("%s", err);
        return -1;
    }
    designer_set_shown(p->dz, p->view == 1);
    int x, y;
    designer_overlay_pos(p->dz, &x, &y);
    ab_trace("open: %s, the form %s with %d components, its client at %d,%d", path_name(p->form_path),
             designer_root(p->dz)->name, designer_root(p->dz)->nkids, x, y);
    return 0;
}

/* the code (0), the design (1) or the header (2) shown */
static int set_view(struct page *p, int v)
{
    if (v == 1 && load_form(p))
        return -1;
    if (v != 1 && load_text(p, v == 2))
        return -1;
    p->view = v;
    if (p->code)
        ax_set_visible(p->code, v == 0);
    if (p->hcode)
        ax_set_visible(p->hcode, v == 2);
    if (p->dz)
        designer_set_shown(p->dz, v == 1);
    if ((p->form_path[0] || p->h_path[0]) && ax_tab_index(p->tabs) != view_tab(p, v)) {
        g_switching = 1;
        ax_set_tab_index(p->tabs, view_tab(p, v));
        g_switching = 0;
    }
    status(p);
    if (p == shown()) {
        panes_show(v == 1 ? p->dz : NULL, DZ_MODEL | DZ_SELECTION);
        if (v != 1)
            ax_set_focus(view_code(p));
    }
    return 0;
}

static const char *view_name(const struct page *p)
{
    return p->view == 1 ? "Design" : path_name(p->view == 2 ? p->h_path : p->code_path);
}

static void TabsChange(AxControl *s, void *d)
{
    (void)d;
    if (g_switching)
        return;
    for (int i = 0; i < np; i++)
        if (P[i].tabs == s) {
            ax_begin_update(ab_form);
            if (set_view(&P[i], tab_view(&P[i], ax_tab_index(s))) == 0)
                ab_trace("view: %s", view_name(&P[i]));
            ax_end_update(ab_form);
        }
}

static struct page *new_page(const char *code_path, const char *form_path, const char *h_path)
{
    char name[32];
    snprintf(name, sizeof(name), "Sheet%d", ++serial);
    AxControl *sheet = ax_create(AX_TABSHEET, g_pages, name);
    if (np == cap) {
        cap = cap ? cap * 2 : 8;
        P = realloc(P, (size_t)cap * sizeof(*P));
    }
    struct page *p = &P[np++];
    memset(p, 0, sizeof(*p));
    p->sheet = sheet;
    if (code_path[0])
        path_full(code_path, p->code_path, sizeof(p->code_path));
    if (form_path[0])
        path_full(form_path, p->form_path, sizeof(p->form_path));
    if (h_path[0])
        path_full(h_path, p->h_path, sizeof(p->h_path));
    /* the strip at the bottom: the state, then the tabs */
    snprintf(name, sizeof(name), "Strip%d", serial);
    AxControl *strip = ax_create(AX_PANEL, sheet, name);
    ax_set_bounds(strip, 0, 20000, 400, 24);
    ax_set_align(strip, AX_ALBOTTOM);
    ax_set_bevel_outer(strip, AX_BVNONE);
    snprintf(name, sizeof(name), "Tabs%d", serial);
    p->tabs = ax_create(AX_TABCONTROL, strip, name);
    char items[400];
    snprintf(items, sizeof(items), "%s%s%s%s", path_name(p->code_path[0] ? p->code_path : p->form_path),
             p->h_path[0] ? "\n" : "", p->h_path[0] ? path_name(p->h_path) : "",
             p->form_path[0] && p->code_path[0] ? "\nDesign" : "");
    ax_set_items_text(p->tabs, items);
    ax_set_bounds(p->tabs, 10000, 0, (p->h_path[0] ? 100 : 0) + (p->form_path[0] && p->code_path[0] ? 170 : 110), 24);
    ax_set_align(p->tabs, AX_ALRIGHT);
    ax_on_change(p->tabs, TabsChange, NULL);
    snprintf(name, sizeof(name), "Status%d", serial);
    p->status = ax_create(AX_LABEL, strip, name);
    ax_set_auto_size(p->status, 0);
    ax_set_align(p->status, AX_ALCLIENT);
    snprintf(name, sizeof(name), "Body%d", serial);
    p->body = ax_create(AX_PANEL, sheet, name);
    ax_set_bevel_outer(p->body, AX_BVNONE);
    ax_set_align(p->body, AX_ALCLIENT);
    caption(p);
    return p;
}

static void free_page(struct page *p)
{
    AxControl *sheet = p->sheet;
    Designer *dz = p->dz;
    AxControl *codes[2] = { p->code, p->hcode };
    *p = P[--np];
    if (dz)
        panes_show(NULL, DZ_MODEL);
    for (int i = 0; i < 2; i++)
        if (codes[i]) {
            intel_close(codes[i]);
            debug_code_closed(codes[i]);
        }
    ax_free(sheet);
    designer_free(dz);
}

static struct page *find_page(const char *path)
{
    for (int i = 0; i < np; i++)
        if ((P[i].code_path[0] && path_same(P[i].code_path, path)) ||
            (P[i].h_path[0] && path_same(P[i].h_path, path)) ||
            (P[i].form_path[0] && path_same(P[i].form_path, path)))
            return &P[i];
    return NULL;
}

/* ---- opening -------------------------------------------------------------------------------------------- */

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
    char unit[AB_PATH] = "", form[AB_PATH] = "", h[AB_PATH] = "";
    int want = 0;                           /* the part wanted: 0 the code, 1 the design, 2 the header */
    const char *e = strrchr(path_name(path), '.');
    if (g_as_text) {
        snprintf(unit, sizeof(unit), "%s", path);
    } else if (is_form(path)) {
        snprintf(form, sizeof(form), "%s", path);
        code_unit_path(path, unit, sizeof(unit));   /* Form1.c, or a C++ form's Unit1.cpp */
        want = 1;
    } else if (e && (!_stricmp(e, ".adb") || !_stricmp(e, ".ads"))) {
        snprintf(unit, sizeof(unit), "%s", path);
        if (ada_form_of(path, form, sizeof(form)) && !_stricmp(e, ".ads")) {    /* a part of its unit's page */
            ada_unit_path(form, 0, unit, sizeof(unit));
            want = 2;
        }
    } else {
        snprintf(unit, sizeof(unit), "%s", path);
        if (e && (!_stricmp(e, ".c") || !_stricmp(e, ".cpp") || !_stricmp(e, ".h") || !_stricmp(e, ".frm") ||
                  !_stricmp(e, ".pas"))) {
            with_ext(path, ".xfm", form, sizeof(form));     /* a unit: its form, if it has one */
            if (!exists(form))
                with_ext(path, ".dfm", form, sizeof(form));
            if (!exists(form))
                form[0] = 0;
        }
        if (form[0] && !_stricmp(e, ".h")) {        /* a C++ form's header: a part of its unit's page */
            with_ext(path, ".cpp", unit, sizeof(unit));
            if (exists(unit))
                want = 2;
            else
                snprintf(unit, sizeof(unit), "%s", path), form[0] = 0;
        }
    }
    if (form[0] && !g_as_text) {
        const char *ue = strrchr(path_name(unit), '.');
        if (ue && !_stricmp(ue, ".cpp"))
            with_ext(unit, ".h", h, sizeof(h));
        if (ue && !_stricmp(ue, ".adb"))
            with_ext(unit, ".ads", h, sizeof(h));   /* (an Ada form's: its specification) */
    }
    struct page *p = g_as_text ? NULL : find_page(path);
    if (!p && !g_as_text && want != 1 && form[0])
        p = find_page(form);
    int fresh = !p;
    if (!p)
        p = new_page(unit, form, h);
    if (fresh && want == 1 && exists(unit) && load_code(p))
        ;                                   /* (the unit loaded with its form, as C++Builder does) */
    if (set_view(p, want)) {
        if (fresh) {
            ax_free(p->sheet);
            np--;
        }
        return NULL;
    }
    ax_set_active_page(g_pages, p->sheet);
    if (view_code(p))
        ax_set_focus(view_code(p));
    panes_show(p->view == 1 ? p->dz : NULL, DZ_MODEL | DZ_SELECTION);
    caption(p);
    ab_update();
    return p->view == 1 ? p->sheet : view_code(p);
}

/* ---- what the others ask --------------------------------------------------------------------------------- */

AxControl *editor_find(const char *path)
{
    for (int i = 0; i < np; i++) {
        if (P[i].code_path[0] && path_same(P[i].code_path, path))
            return P[i].code;
        if (P[i].h_path[0] && path_same(P[i].h_path, path))
            return P[i].hcode;
    }
    return NULL;
}

AxControl *editor_current(void)
{
    struct page *p = shown();
    return p ? view_code(p) : NULL;
}

Designer *editor_designer(void)
{
    struct page *p = shown();
    return p && p->view == 1 ? p->dz : NULL;
}

const char *editor_page_path(void)
{
    struct page *p = shown();
    return p ? page_file(p) : "";
}

const char *editor_path(const AxControl *code)
{
    struct page *p = page_of(code);
    return p ? (code == p->hcode ? p->h_path : p->code_path) : "";
}

int editor_count(void) { return np; }
AxControl *editor_code(int i) { return i >= 0 && i < np ? P[i].code : NULL; }

/* ---- saving, closing -------------------------------------------------------------------------------------- */

static int save_page(struct page *p)
{
    int bad = 0;
    if (p->dz && designer_modified(p->dz)) {
        if (designer_save(p->dz, p->form_path)) {
            dlg_error("%s could not be saved.", p->form_path);
            bad = 1;
        } else {
            if (ada_unit(p->form_path))
                ada_sync_unit(p->form_path, designer_root(p->dz));     /* unit1.ads's form made again */
            else if (p->h_path[0])
                cpp_sync_header(p->form_path, designer_root(p->dz));   /* Unit1.h's __published made again */
            else if (pas_unit(p->form_path))
                pas_sync_unit(p->form_path, designer_root(p->dz));     /* Unit1.pas's class and uses */
            else if (ab_project)
                build_gen();                /* a form's header made again: clangd reads it */
            ab_trace("saved: %s", path_name(p->form_path));
        }
    }
    for (int k = 0; k < 2; k++) {
        AxControl *c = k ? p->hcode : p->code;
        const char *path = k ? p->h_path : p->code_path;
        if (c && ax_code_modified(c)) {
            if (ax_code_save_file(c, path)) {
                dlg_error("%s could not be saved.", path);
                bad = 1;
            } else {
                intel_saved(c);
                ab_trace("saved: %s", path_name(path));
            }
        }
    }
    caption(p);
    status(p);
    ab_update();
    return bad ? -1 : 0;
}

int editor_save(AxControl *code)
{
    struct page *p = code ? page_of(code) : shown();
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
        n += (P[i].code && ax_code_modified(P[i].code)) + (P[i].hcode && ax_code_modified(P[i].hcode)) +
             (P[i].dz && designer_modified(P[i].dz));
    return n;
}

static int close_page(struct page *p, int ask)
{
    if (ask && page_modified(p)) {
        ax_set_active_page(g_pages, p->sheet);
        int a = dlg_ask_save(path_name(p->code_path[0] ? p->code_path : p->form_path));
        if (a == 0 || (a == 1 && save_page(p)))
            return 0;
    }
    int at = ax_tab_index(g_pages);
    ab_trace("close: %s", path_name(p->code_path[0] ? p->code_path : p->form_path));
    free_page(p);
    if (ax_page_count(g_pages)) {
        if (at >= ax_page_count(g_pages))
            at = ax_page_count(g_pages) - 1;
        ax_set_tab_index(g_pages, at < 0 ? 0 : at);
    }
    struct page *s = shown();
    panes_show(s && s->view == 1 ? s->dz : NULL, DZ_MODEL | DZ_SELECTION);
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

/* F12: a unit's code and its form, in turn */
int editor_toggle_unit(void)
{
    struct page *p = shown();
    if (!p)
        return -1;
    if (!p->form_path[0] || !p->code_path[0]) {
        ab_status("This unit has no form");
        return -1;
    }
    ax_begin_update(ab_form);
    int r = set_view(p, p->view != 1);
    ax_end_update(ab_form);
    ab_trace("toggle: %s", view_name(p));
    return r;
}

/* Alt+F12: the form shown as its text (a page of its own), or that text as the form again */
int editor_toggle_text(void)
{
    struct page *p = shown();
    if (!p)
        return -1;
    int to_text = p->view == 1 && p->dz;
    const char *file = to_text ? p->form_path : p->code_path;
    if (!is_form(file))
        return -1;
    char path[AB_PATH];
    snprintf(path, sizeof(path), "%s", file);
    if (page_modified(p) && save_page(p))
        return -1;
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
        for (int k = 0; k < 2; k++) {
            AxControl *c = k ? P[i].hcode : P[i].code;
            if (c) {
                ax_code_mark(c, 0, AX_MARK_ERROR);
                ax_code_mark(c, 0, AX_MARK_WARNING);
            }
        }
}
