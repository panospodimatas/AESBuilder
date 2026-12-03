/* AESBuilder: the form designer (designer.h).
 *
 * On the page: a back panel; on it the form's frame (a raised panel) with its title (a panel with the Caption)
 * and its client (a panel ClientWidth x ClientHeight).  In the client, two children of the same size: the
 * surface, on which the form's controls are built as real AESXCL controls from the .dfm (built again after each
 * change), and over it the overlay, a TPaintBox that takes the mouse and the keys and draws the grips.  The
 * overlay is never freed while the designer lives (it may be in its own mouse handler), the surface's children
 * are.  Coordinates are the form's client's (the overlay's).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "ab.h"
#include "designer.h"

#define GRID    8
#define GRIP    6
#define MAXSEL  128
#define TITLE_H 26

struct live {
    DfmObj *o;
    AxControl *c;
};

enum { M_NONE, M_MOVE, M_RESIZE, M_DROP };

struct Designer {
    AxControl *sheet, *back, *frame, *title, *client, *surface, *overlay;
    DfmObj *root;
    char path[AB_PATH];
    char *saved;                    /* the text as loaded or last saved */
    DfmObj *sel[MAXSEL];
    int nsel;
    struct live *live;
    int nlive, caplive, serial;
    char **undo, **redo;
    int nundo, nredo;
    /* the mouse */
    int mode, moved, grip, x0, y0;
    DfmObj *drop_parent;
    struct { int l, t, w, h; } orig[MAXSEL];
    int cw, ch;                     /* the client's size while it is being sized */
};

static char *g_tool;
static char *g_clip;                /* copied objects, as .dfm text */
static void (*g_listen)(Designer *dz, int what);

void designer_listen(void (*fn)(Designer *dz, int what)) { g_listen = fn; }

static void tell(Designer *dz, int what)
{
    if (g_listen)
        g_listen(dz, what);
}

const char *designer_tool(void) { return g_tool; }

void designer_set_tool(const char *cls)
{
    free(g_tool);
    g_tool = cls && *cls ? _strdup(cls) : NULL;
    ab_trace("tool: %s", g_tool ? g_tool : "arrow");
    if (g_listen)
        g_listen(NULL, DZ_TOOL);
}

const ClassDef *designer_class(const DfmObj *o)
{
    return !o->parent ? dc_find("TForm") : dc_find(o->cls);
}

DfmObj *designer_root(const Designer *dz) { return dz->root; }
int designer_sel_count(const Designer *dz) { return dz->nsel; }
DfmObj *designer_sel(const Designer *dz, int i) { return i >= 0 && i < dz->nsel ? dz->sel[i] : NULL; }
int designer_can_undo(const Designer *dz) { return dz->nundo > 0; }
int designer_can_redo(const Designer *dz) { return dz->nredo > 0; }
char *designer_text(const Designer *dz) { return dfm_write(dz->root); }

int designer_modified(const Designer *dz)
{
    char *t = dfm_write(dz->root);
    int m = strcmp(t, dz->saved) != 0;
    free(t);
    return m;
}

/* ---- the live controls ------------------------------------------------------------------------------------- */

static AxControl *live_of(const Designer *dz, const DfmObj *o)
{
    if (o == dz->root)
        return dz->surface;
    for (int i = 0; i < dz->nlive; i++)
        if (dz->live[i].o == o)
            return dz->live[i].c;
    return NULL;
}

static int client_w(const Designer *dz) { return dfm_int(dz->root, "ClientWidth", 400); }
static int client_h(const Designer *dz) { return dfm_int(dz->root, "ClientHeight", 300); }

/* where an object is, in the client's coordinates */
static int obj_rect(const Designer *dz, const DfmObj *o, int *x, int *y, int *w, int *h)
{
    if (o == dz->root) {
        *x = *y = 0, *w = dz->cw, *h = dz->ch;
        return 1;
    }
    AxControl *c = live_of(dz, o);
    if (!c || !ax_visible(c))
        return 0;
    int ox, oy, ow, oh;
    ax_client_rect(dz->overlay, &ox, &oy, &ow, &oh);
    ax_client_rect(c, x, y, w, h);
    *x -= ox, *y -= oy;
    return 1;
}

struct apply_ctx {
    DfmObj *o;
    AxControl *c;
};

static unsigned first_cp(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    if (!p || !*p)
        return 0;
    if (*p < 0x80)
        return *p;
    if (*p >= 0xE0 && p[1] && p[2])
        return (*p & 15u) << 12 | (p[1] & 63u) << 6 | (p[2] & 63u);
    if (p[1])
        return (*p & 31u) << 6 | (p[1] & 63u);
    return 0;
}

static void apply_one(const PropDef *p, void *data)
{
    struct apply_ctx *a = data;
    if (!p->set_int && !p->set_str)
        return;
    const char *v = dfm_get(a->o, p->name);
    if (!v)
        v = p->def;
    if (!v || !*v)
        return;
    switch (p->type) {
    case PT_INT:
        p->set_int(a->c, atoi(v));
        break;
    case PT_BOOL:
        p->set_int(a->c, !_stricmp(v, "True"));
        break;
    case PT_ENUM: {
        int e = dc_enum_value(p, v);
        if (e >= 0)
            p->set_int(a->c, e);
        break;
    }
    case PT_SET:
        p->set_int(a->c, dc_set_value(p, v));
        break;
    case PT_CHAR: {
        char *s = dfm_unquote(v);
        p->set_int(a->c, (int)first_cp(s));
        free(s);
        break;
    }
    case PT_STR: {
        char *s = dfm_unquote(v);
        if (s)
            p->set_str(a->c, s);
        free(s);
        break;
    }
    case PT_STRINGS: {
        char *s = dfm_strings(a->o, p->name);
        if (s)
            p->set_str(a->c, s);
        free(s);
        break;
    }
    }
}

static void add_live(Designer *dz, DfmObj *o, AxControl *c)
{
    if (dz->nlive == dz->caplive) {
        dz->caplive = dz->caplive ? dz->caplive * 2 : 32;
        dz->live = realloc(dz->live, (size_t)dz->caplive * sizeof(*dz->live));
    }
    dz->live[dz->nlive].o = o;
    dz->live[dz->nlive].c = c;
    dz->nlive++;
}

static void build(Designer *dz, DfmObj *o, AxControl *parent)
{
    for (int i = 0; i < o->nkids; i++) {
        DfmObj *k = o->kids[i];
        const ClassDef *cd = dc_find(k->cls);
        char lname[32];
        snprintf(lname, sizeof(lname), "dz%d", ++dz->serial);
        AxControl *c;
        int l = dfm_int(k, "Left", 0), t = dfm_int(k, "Top", 0);
        if (cd && cd->nonvisual) {          /* a component: a small box where it is */
            c = ax_create(AX_PANEL, parent, lname);
            ax_set_bounds(c, l, t, 32, 32);
            char cap[4];
            snprintf(cap, sizeof(cap), "%.3s", k->cls + (k->cls[0] == 'T'));
            ax_set_caption(c, cap);
            add_live(dz, k, c);
            continue;
        }
        if (!cd || cd->kind == AX_CODEEDIT || (cd->kind == AX_TABSHEET && ax_kind(parent) != AX_PAGECONTROL)) {
            c = ax_create(AX_PANEL, parent, lname);     /* not drawn here: its class's name in a box */
            ax_set_bevel_outer(c, AX_BVLOWERED);
            ax_set_caption(c, k->cls);
        } else {
            c = ax_create(cd->kind, parent, lname);
        }
        if (!c)
            continue;
        if (!cd || cd->kind != AX_TABSHEET)
            ax_set_bounds(c, l, t, dfm_int(k, "Width", cd ? cd->w : 65), dfm_int(k, "Height", cd ? cd->h : 65));
        if (cd) {
            struct apply_ctx a = { k, c };
            dc_props(cd, apply_one, &a);
        }
        ax_set_tab_stop(c, 0);
        add_live(dz, k, c);
        if (cd && cd->container)
            build(dz, k, c);
    }
}

/* the frame's size: the client ClientWidth x ClientHeight (the panels' borders measured) */
static void frame_size(Designer *dz, int cw, int ch)
{
    dz->cw = cw, dz->ch = ch;
    ax_set_bounds(dz->frame, 12, 12, cw + 4, ch + TITLE_H + 4);
    ax_repaint(dz->frame);
    int dw = cw - ax_width(dz->client), dh = ch - ax_height(dz->client);
    if (dw || dh)
        ax_set_bounds(dz->frame, 12, 12, ax_width(dz->frame) + dw, ax_height(dz->frame) + dh);
    ax_set_bounds(dz->surface, 0, 0, cw, ch);
    ax_set_bounds(dz->overlay, 0, 0, cw, ch);
}

static void rebuild(Designer *dz)
{
    while (ax_count(dz->surface))
        ax_free(ax_control(dz->surface, ax_count(dz->surface) - 1));
    dz->nlive = 0;
    char *cap = dfm_string(dz->root, "Caption");
    char t[300];
    snprintf(t, sizeof(t), "  %s", cap ? cap : dz->root->name);
    free(cap);
    ax_set_caption(dz->title, t);
    frame_size(dz, client_w(dz), client_h(dz));
    build(dz, dz->root, dz->surface);
    /* the selection: only what is still there */
    int k = 0;
    for (int i = 0; i < dz->nsel; i++)
        if (dz->sel[i] == dz->root || live_of(dz, dz->sel[i]))
            dz->sel[k++] = dz->sel[i];
    dz->nsel = k;
    if (!dz->nsel)
        dz->sel[dz->nsel++] = dz->root;
    ax_repaint(dz->client);
}

/* ---- the overlay: grips, the mouse, the keys --------------------------------------------------------------- */

static void grip_rects(const Designer *dz, const DfmObj *o, int r[8][4], int *n)
{
    int x, y, w, h;
    *n = 0;
    if (!obj_rect(dz, o, &x, &y, &w, &h))
        return;
    if (o == dz->root) {                    /* the form: its right, its bottom, the corner */
        int g[8][2] = { { -1, -1 }, { -1, -1 }, { -1, -1 }, { w - GRIP, h / 2 - GRIP / 2 }, { w - GRIP, h - GRIP },
                        { w / 2 - GRIP / 2, h - GRIP }, { -1, -1 }, { -1, -1 } };
        for (int i = 0; i < 8; i++)
            r[i][0] = g[i][0], r[i][1] = g[i][1], r[i][2] = r[i][3] = g[i][0] < 0 ? 0 : GRIP;
    } else {
        int xs[3] = { x - GRIP / 2, x + w / 2 - GRIP / 2, x + w - GRIP / 2 };
        int ys[3] = { y - GRIP / 2, y + h / 2 - GRIP / 2, y + h - GRIP / 2 };
        int at[8][2] = { { 0, 0 }, { 1, 0 }, { 2, 0 }, { 2, 1 }, { 2, 2 }, { 1, 2 }, { 0, 2 }, { 0, 1 } };
        for (int i = 0; i < 8; i++)
            r[i][0] = xs[at[i][0]], r[i][1] = ys[at[i][1]], r[i][2] = r[i][3] = GRIP;
    }
    *n = 8;
}

static void OverlayPaint(AxControl *s, void *data)
{
    Designer *dz = data;
    for (int i = 0; i < dz->nsel; i++) {
        int r[8][4], n;
        grip_rects(dz, dz->sel[i], r, &n);
        for (int g = 0; g < n; g++) {
            if (!r[g][2])
                continue;
            if (dz->nsel == 1) {
                ax_canvas_fill_rect(s, r[g][0], r[g][1], r[g][2], r[g][3], 0x000000);
            } else {
                ax_canvas_fill_rect(s, r[g][0], r[g][1], r[g][2], r[g][3], 0xA0A0A0);
                ax_canvas_frame_rect(s, r[g][0], r[g][1], r[g][2], r[g][3], 0x404040);
            }
        }
    }
}

static int grip_at(const Designer *dz, int x, int y)
{
    if (dz->nsel != 1)
        return -1;
    int r[8][4], n;
    grip_rects(dz, dz->sel[0], r, &n);
    for (int g = 0; g < n; g++)
        if (r[g][2] && x >= r[g][0] - 1 && x < r[g][0] + r[g][2] + 1 && y >= r[g][1] - 1 && y < r[g][1] + r[g][3] + 1)
            return g;
    return -1;
}

/* the deepest object at x, y (the last drawn first); containers_only: the one a drop goes into */
static DfmObj *hit(const Designer *dz, DfmObj *o, int x, int y, int containers_only)
{
    for (int i = o->nkids - 1; i >= 0; i--) {
        DfmObj *k = o->kids[i];
        int kx, ky, kw, kh;
        if (!obj_rect(dz, k, &kx, &ky, &kw, &kh) || x < kx || y < ky || x >= kx + kw || y >= ky + kh)
            continue;
        const ClassDef *cd = dc_find(k->cls);
        if (cd && cd->container) {
            DfmObj *in = hit(dz, k, x, y, containers_only);
            if (in)
                return in;
            if (cd->kind == AX_PAGECONTROL) {   /* into its page shown */
                AxControl *pc = live_of(dz, k), *sheet = ax_active_page(pc);
                for (int j = 0; j < k->nkids; j++)
                    if (live_of(dz, k->kids[j]) == sheet) {
                        DfmObj *deeper = hit(dz, k->kids[j], x, y, containers_only);
                        return deeper ? deeper : containers_only ? k->kids[j] : k;
                    }
            }
            return k;
        }
        if (!containers_only)
            return k;
    }
    return NULL;
}

static int is_selected(const Designer *dz, const DfmObj *o)
{
    for (int i = 0; i < dz->nsel; i++)
        if (dz->sel[i] == o)
            return 1;
    return 0;
}

void designer_select(Designer *dz, DfmObj *o, int add)
{
    if (!o)
        o = dz->root;
    if (add && o != dz->root) {
        if (dz->nsel == 1 && dz->sel[0] == dz->root)
            dz->nsel = 0;
        if (is_selected(dz, o)) {           /* Shift: in, or out again */
            int k = 0;
            for (int i = 0; i < dz->nsel; i++)
                if (dz->sel[i] != o)
                    dz->sel[k++] = dz->sel[i];
            dz->nsel = k;
            if (!dz->nsel)
                dz->sel[dz->nsel++] = dz->root;
        } else if (dz->nsel < MAXSEL) {
            dz->sel[dz->nsel++] = o;
        }
    } else {
        dz->nsel = 1;
        dz->sel[0] = o;
        /* a page shown when it or what is on it is chosen */
        for (DfmObj *p = o; p && p->parent; p = p->parent)
            if (!strcmp(p->cls, "TTabSheet")) {
                AxControl *pc = live_of(dz, p->parent), *sh = live_of(dz, p);
                if (pc && sh && ax_kind(pc) == AX_PAGECONTROL)
                    ax_set_active_page(pc, sh);
            }
    }
    ax_repaint(dz->client);
    tell(dz, DZ_SELECTION);
}

static int snap(int v)
{
    return v >= 0 ? (v + GRID / 2) / GRID * GRID : -((-v + GRID / 2) / GRID * GRID);
}

static void snapshot(Designer *dz)
{
    if (dz->nundo == 100) {
        free(dz->undo[0]);
        memmove(dz->undo, dz->undo + 1, 99 * sizeof(char *));
        dz->nundo--;
    }
    dz->undo = realloc(dz->undo, (size_t)(dz->nundo + 1) * sizeof(char *));
    dz->undo[dz->nundo++] = dfm_write(dz->root);
    for (int i = 0; i < dz->nredo; i++)
        free(dz->redo[i]);
    dz->nredo = 0;
}

static void changed(Designer *dz)
{
    rebuild(dz);
    tell(dz, DZ_MODEL | DZ_SELECTION);
}

/* the selected controls' rectangles, as the .dfm has them */
static void keep_orig(Designer *dz)
{
    for (int i = 0; i < dz->nsel; i++) {
        AxControl *c = live_of(dz, dz->sel[i]);
        dz->orig[i].l = c ? ax_left(c) : 0, dz->orig[i].t = c ? ax_top(c) : 0;
        dz->orig[i].w = c ? ax_width(c) : 0, dz->orig[i].h = c ? ax_height(c) : 0;
    }
}

static int aligned(const DfmObj *o)
{
    const char *a = dfm_get(o, "Align");
    return a && strcmp(a, "alNone");
}

static void resized_rect(const Designer *dz, int dx, int dy, int *l, int *t, int *w, int *h)
{
    int g = dz->grip;
    *l = dz->orig[0].l, *t = dz->orig[0].t, *w = dz->orig[0].w, *h = dz->orig[0].h;
    int r = *l + *w, b = *t + *h;
    if (g == 0 || g == 6 || g == 7)
        *l = snap(*l + dx);
    if (g == 0 || g == 1 || g == 2)
        *t = snap(*t + dy);
    if (g == 2 || g == 3 || g == 4)
        r = snap(r + dx);
    if (g == 4 || g == 5 || g == 6)
        b = snap(b + dy);
    if (r - *l < 4)
        r = *l + 4;
    if (b - *t < 4)
        b = *t + 4;
    *w = r - *l, *h = b - *t;
}

void designer_mouse(Designer *dz, int ev, int x, int y, unsigned shift)
{
    if (ev == DZM_DOWN) {
        dz->x0 = x, dz->y0 = y, dz->moved = 0, dz->mode = M_NONE;
        if (g_tool) {
            dz->mode = M_DROP;
            dz->drop_parent = hit(dz, dz->root, x, y, 1);
            if (!dz->drop_parent)
                dz->drop_parent = dz->root;
            return;
        }
        int g = grip_at(dz, x, y);
        if (g >= 0) {
            dz->mode = M_RESIZE, dz->grip = g;
            if (dz->sel[0] == dz->root)
                dz->orig[0].l = dz->orig[0].t = 0, dz->orig[0].w = dz->cw, dz->orig[0].h = dz->ch;
            else
                keep_orig(dz);
            return;
        }
        DfmObj *o = hit(dz, dz->root, x, y, 0);
        if (!o)
            o = dz->root;
        if (shift & AX_SSSHIFT) {
            designer_select(dz, o, 1);
            return;
        }
        if (!is_selected(dz, o))
            designer_select(dz, o, 0);
        if (o != dz->root) {
            dz->mode = M_MOVE;
            keep_orig(dz);
        }
        return;
    }
    int dx = x - dz->x0, dy = y - dz->y0;
    if (ev == DZM_MOVE) {
        if (!dz->moved && dx > -3 && dx < 3 && dy > -3 && dy < 3)
            return;
        dz->moved = 1;
        if (dz->mode == M_MOVE) {
            for (int i = 0; i < dz->nsel; i++) {
                AxControl *c = live_of(dz, dz->sel[i]);
                if (c && dz->sel[i] != dz->root && !aligned(dz->sel[i]))
                    ax_set_bounds(c, snap(dz->orig[i].l + dx), snap(dz->orig[i].t + dy), dz->orig[i].w,
                                  dz->orig[i].h);
            }
            ax_repaint(dz->client);
        } else if (dz->mode == M_RESIZE) {
            int l, t, w, h;
            resized_rect(dz, dx, dy, &l, &t, &w, &h);
            if (dz->sel[0] == dz->root)
                frame_size(dz, w, h);
            else
                ax_set_bounds(live_of(dz, dz->sel[0]), l, t, w, h);
            ax_repaint(dz->client);
        }
        return;
    }
    /* DZM_UP */
    int mode = dz->mode;
    dz->mode = M_NONE;
    if (mode == M_DROP) {
        DfmObj *p = dz->drop_parent;
        int px = 0, py = 0, pw, ph;
        if (p != dz->root)
            obj_rect(dz, p, &px, &py, &pw, &ph);
        int l = dz->x0 < x ? dz->x0 : x, t = dz->y0 < y ? dz->y0 : y;
        int w = dz->moved ? abs(dx) : 0, h = dz->moved ? abs(dy) : 0;
        if (w < 8 || h < 8)
            w = h = 0, l = dz->x0, t = dz->y0;
        char *cls = _strdup(g_tool);
        designer_set_tool(NULL);
        designer_drop(dz, cls, p, l - px, t - py, w, h);
        free(cls);
        return;
    }
    if (!dz->moved)
        return;
    if (mode == M_MOVE) {
        snapshot(dz);
        for (int i = 0; i < dz->nsel; i++) {
            AxControl *c = live_of(dz, dz->sel[i]);
            if (c && dz->sel[i] != dz->root && !aligned(dz->sel[i])) {
                dfm_set_int(dz->sel[i], "Left", ax_left(c));
                dfm_set_int(dz->sel[i], "Top", ax_top(c));
            }
        }
        ab_trace("moved: %s to %d,%d", dz->sel[0]->name, dfm_int(dz->sel[0], "Left", 0), dfm_int(dz->sel[0], "Top", 0));
        changed(dz);
    } else if (mode == M_RESIZE) {
        int l, t, w, h;
        resized_rect(dz, dx, dy, &l, &t, &w, &h);
        snapshot(dz);
        DfmObj *o = dz->sel[0];
        if (o == dz->root) {
            dfm_set_int(o, "ClientWidth", w);
            dfm_set_int(o, "ClientHeight", h);
        } else {
            dfm_set_int(o, "Left", l), dfm_set_int(o, "Top", t);
            dfm_set_int(o, "Width", w), dfm_set_int(o, "Height", h);
        }
        ab_trace("sized: %s to %d,%d %dx%d", o->name, o == dz->root ? 0 : l, o == dz->root ? 0 : t, w, h);
        changed(dz);
    }
}

static void OverlayDown(AxControl *s, int b, unsigned shift, int x, int y, void *data)
{
    (void)s, (void)b;
    designer_mouse(data, DZM_DOWN, x, y, shift);
}

static void OverlayMove(AxControl *s, int b, unsigned shift, int x, int y, void *data)
{
    (void)s, (void)b;
    designer_mouse(data, DZM_MOVE, x, y, shift);
}

static void OverlayUp(AxControl *s, int b, unsigned shift, int x, int y, void *data)
{
    (void)s, (void)b;
    designer_mouse(data, DZM_UP, x, y, shift);
}

static void OverlayDbl(AxControl *s, void *data)
{
    (void)s;
    designer_dbl_click(data);
}

static void OverlayKey(AxControl *s, uint16_t *key, unsigned shift, void *data)
{
    (void)s;
    if (designer_key(data, *key >> 8, shift))
        *key = 0;
}

int designer_key(Designer *dz, unsigned scan, unsigned shift)
{
    int dx = scan == 0x4B ? -1 : scan == 0x4D ? 1 : 0, dy = scan == 0x48 ? -1 : scan == 0x50 ? 1 : 0;
    if (scan == 0x53) {                     /* Delete */
        designer_delete(dz);
        return 1;
    }
    if (scan == 0x01) {                     /* Escape: the parent chosen */
        DfmObj *o = dz->sel[0];
        designer_select(dz, o->parent ? o->parent : dz->root, 0);
        return 1;
    }
    if ((dx || dy) && (shift & (AX_SSCTRL | AX_SSSHIFT)) && !(dz->nsel == 1 && dz->sel[0] == dz->root)) {
        snapshot(dz);                       /* Ctrl+arrows move by a pixel, Shift+arrows size */
        for (int i = 0; i < dz->nsel; i++) {
            DfmObj *o = dz->sel[i];
            if (o == dz->root || aligned(o))
                continue;
            AxControl *c = live_of(dz, o);
            if (shift & AX_SSCTRL) {
                dfm_set_int(o, "Left", (c ? ax_left(c) : 0) + dx);
                dfm_set_int(o, "Top", (c ? ax_top(c) : 0) + dy);
            } else if (c) {
                dfm_set_int(o, "Width", ax_width(c) + dx > 1 ? ax_width(c) + dx : 1);
                dfm_set_int(o, "Height", ax_height(c) + dy > 1 ? ax_height(c) + dy : 1);
            }
        }
        changed(dz);
        return 1;
    }
    return 0;
}

/* ---- changes ------------------------------------------------------------------------------------------------- */

static int count_focusable(const DfmObj *p)
{
    int n = 0;
    for (int i = 0; i < p->nkids; i++) {
        const ClassDef *cd = dc_find(p->kids[i]->cls);
        n += cd && cd->focusable;
    }
    return n;
}

DfmObj *designer_drop(Designer *dz, const char *cls, DfmObj *parent, int x, int y, int w, int h)
{
    const ClassDef *cd = dc_find(cls);
    if (!cd || cd->kind == 0)
        return NULL;
    if (!parent)
        parent = dz->root;
    const ClassDef *pcd = designer_class(parent);
    if (!pcd || !pcd->container || pcd->kind == AX_PAGECONTROL) {
        if (pcd && pcd->kind == AX_PAGECONTROL && parent->nkids)
            parent = parent->kids[0];       /* (onto its first page) */
        else
            parent = dz->root;
    }
    snapshot(dz);
    char name[64];
    dfm_unique_name(dz->root, cls, name, sizeof(name));
    DfmObj *o = dfm_new(cls, name);
    dfm_set_int(o, "Left", snap(x));
    dfm_set_int(o, "Top", snap(y));
    if (!cd->nonvisual) {
        if (!strcmp(cls, "TStatusBar")) {
            dfm_set(o, "Align", "alBottom");
        } else if (!strcmp(cls, "TSplitter")) {
            dfm_set(o, "Align", "alLeft");
        }
        dfm_set_int(o, "Width", w > 0 ? w : cd->w ? cd->w : 100);
        dfm_set_int(o, "Height", h > 0 ? h : cd->h);
        if (cd->text_prop)
            dfm_set_string(o, cd->text_prop, name);
        if (cd->focusable)
            dfm_set_int(o, "TabOrder", count_focusable(parent));
    }
    dfm_add(parent, o, -1);
    ab_trace("drop: %s at %d,%d in %s", name, dfm_int(o, "Left", 0), dfm_int(o, "Top", 0), parent->name);
    rebuild(dz);
    designer_select(dz, o, 0);
    tell(dz, DZ_MODEL);
    return o;
}

static int has_selected_ancestor(const Designer *dz, const DfmObj *o)
{
    for (DfmObj *p = o->parent; p; p = p->parent)
        if (is_selected(dz, p))
            return 1;
    return 0;
}

void designer_delete(Designer *dz)
{
    if (dz->nsel == 1 && dz->sel[0] == dz->root)
        return;
    snapshot(dz);
    DfmObj *gone[MAXSEL];
    int n = 0;
    for (int i = 0; i < dz->nsel; i++)
        if (dz->sel[i] != dz->root && !has_selected_ancestor(dz, dz->sel[i]))
            gone[n++] = dz->sel[i];
    DfmObj *parent = n ? gone[0]->parent : dz->root;
    for (int i = 0; i < n; i++) {
        ab_trace("deleted: %s", gone[i]->name);
        dfm_detach(gone[i]);
        dfm_free(gone[i]);
    }
    dz->nsel = 1;
    dz->sel[0] = parent ? parent : dz->root;
    changed(dz);
}

static void restore(Designer *dz, const char *text)
{
    char names[MAXSEL][64];
    int n = dz->nsel;
    for (int i = 0; i < n; i++)
        snprintf(names[i], sizeof(names[i]), "%s", dz->sel[i]->name);
    char err[200];
    DfmObj *r = dfm_read(text, err, sizeof(err));
    if (!r)
        return;
    dfm_free(dz->root);
    dz->root = r;
    dz->nsel = 0;
    for (int i = 0; i < n; i++) {
        DfmObj *o = dfm_find(r, names[i]);
        if (o)
            dz->sel[dz->nsel++] = o;
    }
    if (!dz->nsel)
        dz->sel[dz->nsel++] = r;
    changed(dz);
}

void designer_undo(Designer *dz)
{
    if (!dz->nundo)
        return;
    dz->redo = realloc(dz->redo, (size_t)(dz->nredo + 1) * sizeof(char *));
    dz->redo[dz->nredo++] = dfm_write(dz->root);
    char *t = dz->undo[--dz->nundo];
    restore(dz, t);
    free(t);
    ab_trace("undo: %d left", dz->nundo);
}

void designer_redo(Designer *dz)
{
    if (!dz->nredo)
        return;
    dz->undo = realloc(dz->undo, (size_t)(dz->nundo + 1) * sizeof(char *));
    dz->undo[dz->nundo++] = dfm_write(dz->root);
    char *t = dz->redo[--dz->nredo];
    restore(dz, t);
    free(t);
    ab_trace("redo: %d left", dz->nredo);
}

static int ident(const char *s)
{
    if (!s || !(isalpha((unsigned char)*s) || *s == '_'))
        return 0;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '_')
            return 0;
    return 1;
}

int designer_set_prop(Designer *dz, const char *name, const char *value, char *err, size_t nerr)
{
    err[0] = 0;
    if (!_stricmp(name, "Name")) {
        DfmObj *o = dz->sel[0];
        if (dz->nsel != 1 || !ident(value)) {
            snprintf(err, nerr, "'%s' is not a valid component name", value ? value : "");
            return -1;
        }
        DfmObj *same = dfm_find(dz->root, value);
        if (same && same != o) {
            snprintf(err, nerr, "A component named %s already exists", value);
            return -1;
        }
        snapshot(dz);
        /* a caption that was its name follows it, as Delphi's does */
        const ClassDef *cd = designer_class(o);
        if (cd && cd->text_prop) {
            char *t = dfm_string(o, cd->text_prop);
            if (t && !strcmp(t, o->name))
                dfm_set_string(o, cd->text_prop, value);
            free(t);
        }
        snprintf(o->name, sizeof(o->name), "%s", value);
        ab_trace("renamed: %s", value);
        changed(dz);
        return 0;
    }
    snapshot(dz);
    for (int i = 0; i < dz->nsel; i++) {
        DfmObj *o = dz->sel[i];
        const ClassDef *cd = designer_class(o);
        const PropDef *p = cd ? dc_prop(cd, name) : NULL;
        if (p && p->type == PT_ENUM && value && dc_enum_value(p, value) < 0) {
            snprintf(err, nerr, "'%s' is not a value of %s", value, name);
            dz->nundo--;
            free(dz->undo[dz->nundo]);
            return -1;
        }
        if (p && p->type == PT_INT && value) {
            char *e;
            strtol(value, &e, 10);
            if (e == value || *e) {
                snprintf(err, nerr, "'%s' is not a number", value);
                dz->nundo--;
                free(dz->undo[dz->nundo]);
                return -1;
            }
        }
        if (value && p && p->def && *p->def && !strcmp(value, p->def) && p->type != PT_STR)
            value = NULL;                   /* the default: not written */
        dfm_set(o, name, value);
    }
    ab_trace("set: %s = %s", name, value ? value : "(default)");
    changed(dz);
    return 0;
}

void designer_select_all(Designer *dz)
{
    dz->nsel = 0;
    DfmObj *p = dz->sel[0] && dz->sel[0] != dz->root && dz->sel[0]->parent ? dz->sel[0]->parent : dz->root;
    for (int i = 0; i < p->nkids && dz->nsel < MAXSEL; i++)
        dz->sel[dz->nsel++] = p->kids[i];
    if (!dz->nsel)
        dz->sel[dz->nsel++] = dz->root;
    ax_repaint(dz->client);
    tell(dz, DZ_SELECTION);
}

void designer_copy(Designer *dz)
{
    size_t cap = 1024, n = 0;
    char *t = malloc(cap);
    t[0] = 0;
    for (int i = 0; i < dz->nsel; i++) {
        if (dz->sel[i] == dz->root || has_selected_ancestor(dz, dz->sel[i]))
            continue;
        char *w = dfm_write(dz->sel[i]);
        size_t k = strlen(w);
        if (n + k + 1 > cap)
            t = realloc(t, cap = (n + k + 1) * 2);
        memcpy(t + n, w, k + 1);
        n += k;
        free(w);
    }
    free(g_clip);
    g_clip = n ? t : NULL;
    if (!n)
        free(t);
    ab_trace("copied: %d bytes", (int)n);
}

void designer_cut(Designer *dz)
{
    designer_copy(dz);
    if (g_clip)
        designer_delete(dz);
}

static void rename_all(Designer *dz, DfmObj *o)
{
    if (dfm_find(dz->root, o->name)) {
        char name[64];
        dfm_unique_name(dz->root, o->cls, name, sizeof(name));
        snprintf(o->name, sizeof(o->name), "%s", name);
    }
    for (int i = 0; i < o->nkids; i++)
        rename_all(dz, o->kids[i]);
}

void designer_paste(Designer *dz)
{
    if (!g_clip)
        return;
    size_t n = strlen(g_clip) + 64;
    char *t = malloc(n), err[200];
    snprintf(t, n, "object Clip: TClip\r\n%send\r\n", g_clip);
    DfmObj *clip = dfm_read(t, err, sizeof(err));
    free(t);
    if (!clip)
        return;
    DfmObj *target = dz->root;
    if (dz->nsel == 1) {
        const ClassDef *cd = designer_class(dz->sel[0]);
        if (cd && cd->container && cd->kind != AX_PAGECONTROL)
            target = dz->sel[0];
    }
    snapshot(dz);
    dz->nsel = 0;
    while (clip->nkids) {
        DfmObj *o = clip->kids[0];
        dfm_detach(o);
        rename_all(dz, o);
        for (int i = 0; i < target->nkids; i++)     /* not right over a control already there */
            if (dfm_int(target->kids[i], "Left", -1) == dfm_int(o, "Left", 0) &&
                dfm_int(target->kids[i], "Top", -1) == dfm_int(o, "Top", 0)) {
                dfm_set_int(o, "Left", dfm_int(o, "Left", 0) + GRID);
                dfm_set_int(o, "Top", dfm_int(o, "Top", 0) + GRID);
                i = -1;
            }
        dfm_add(target, o, -1);
        if (dz->nsel < MAXSEL)
            dz->sel[dz->nsel++] = o;
        ab_trace("pasted: %s in %s", o->name, target->name);
    }
    dfm_free(clip);
    if (!dz->nsel)
        dz->sel[dz->nsel++] = dz->root;
    changed(dz);
}

void designer_new_page(Designer *dz)
{
    DfmObj *pc = dz->sel[0];
    while (pc && strcmp(pc->cls, "TPageControl"))
        pc = pc->parent;
    if (!pc)
        return;
    snapshot(dz);
    char name[64];
    dfm_unique_name(dz->root, "TTabSheet", name, sizeof(name));
    DfmObj *o = dfm_new("TTabSheet", name);
    dfm_set_string(o, "Caption", name);
    dfm_add(pc, o, -1);
    ab_trace("page: %s in %s", name, pc->name);
    rebuild(dz);
    designer_select(dz, o, 0);
    tell(dz, DZ_MODEL);
}

void designer_dbl_click(Designer *dz)
{
    if (dz->nsel != 1)
        return;
    DfmObj *o = dz->sel[0];
    const ClassDef *cd = designer_class(o);
    if (!cd || !cd->events || !*cd->events)
        return;
    char ev[64];
    snprintf(ev, sizeof(ev), "%.*s", (int)strcspn(cd->events, " "), cd->events);
    const char *have = dfm_get(o, ev);
    char handler[160];
    if (have) {
        snprintf(handler, sizeof(handler), "%s", have);
    } else {
        snprintf(handler, sizeof(handler), "%s%s", o == dz->root ? "Form" : o->name, ev + 2);
        char err[200];
        designer_set_prop(dz, ev, handler, err, sizeof(err));
    }
    ab_trace("handler: %s.%s = %s", o->name, ev, handler);
}

void designer_overlay_pos(const Designer *dz, int *x, int *y)
{
    int w, h;
    ax_client_rect(dz->overlay, x, y, &w, &h);
}

/* ---- the designer itself ----------------------------------------------------------------------------------- */

Designer *designer_create(AxControl *sheet, const char *path, char *err, size_t nerr)
{
    DfmObj *root = dfm_load(path, err, nerr);
    if (!root)
        return NULL;
    Designer *dz = calloc(1, sizeof(*dz));
    dz->root = root;
    dz->saved = dfm_write(root);
    snprintf(dz->path, sizeof(dz->path), "%s", path);
    dz->sheet = sheet;
    static int n;
    char name[32];
    n++;
#define NAME(s) (snprintf(name, sizeof(name), "%s%d", (s), n), name)
    dz->back = ax_create(AX_PANEL, sheet, NAME("DesignBack"));
    ax_set_align(dz->back, AX_ALCLIENT);
    ax_set_bevel_outer(dz->back, AX_BVNONE);
    dz->frame = ax_create(AX_PANEL, dz->back, NAME("DesignFrame"));
    ax_set_bevel_outer(dz->frame, AX_BVRAISED);
    dz->title = ax_create(AX_PANEL, dz->frame, NAME("DesignTitle"));
    ax_set_align(dz->title, AX_ALTOP);
    ax_set_height(dz->title, TITLE_H);
    ax_set_bevel_outer(dz->title, AX_BVNONE);
    ax_set_alignment(dz->title, AX_TALEFTJUSTIFY);
    AxControl *line = ax_create(AX_BEVEL, dz->title, NAME("DesignTitleLine"));
    ax_set_align(line, AX_ALBOTTOM);
    ax_set_height(line, 2);
    ax_set_shape(line, AX_SHBOTTOMLINE);
    dz->client = ax_create(AX_PANEL, dz->frame, NAME("DesignClient"));
    ax_set_align(dz->client, AX_ALCLIENT);
    ax_set_bevel_outer(dz->client, AX_BVNONE);
    dz->surface = ax_create(AX_PANEL, dz->client, NAME("DesignSurface"));
    ax_set_bevel_outer(dz->surface, AX_BVNONE);
    dz->overlay = ax_create(AX_PAINTBOX, dz->client, NAME("DesignOverlay"));
    ax_set_tab_stop(dz->overlay, 1);
    ax_on_paint(dz->overlay, OverlayPaint, dz);
    ax_on_mouse_down(dz->overlay, OverlayDown, dz);
    ax_on_mouse_move(dz->overlay, OverlayMove, dz);
    ax_on_mouse_up(dz->overlay, OverlayUp, dz);
    ax_on_dbl_click(dz->overlay, OverlayDbl, dz);
    ax_on_key_down(dz->overlay, OverlayKey, dz);
#undef NAME
    dz->sel[dz->nsel++] = root;
    rebuild(dz);
    return dz;
}

void designer_free(Designer *dz)
{
    if (!dz)
        return;
    dfm_free(dz->root);
    free(dz->saved);
    free(dz->live);
    for (int i = 0; i < dz->nundo; i++)
        free(dz->undo[i]);
    for (int i = 0; i < dz->nredo; i++)
        free(dz->redo[i]);
    free(dz->undo);
    free(dz->redo);
    free(dz);                               /* (its controls go with its page) */
}

int designer_save(Designer *dz, const char *path)
{
    if (dfm_save(dz->root, path))
        return -1;
    free(dz->saved);
    dz->saved = dfm_write(dz->root);
    snprintf(dz->path, sizeof(dz->path), "%s", path);
    tell(dz, DZ_MODEL);
    return 0;
}
