/* AESBuilder: the form designer (designer.h).
 *
 * On the page: a back panel; on it the form's frame (a raised panel) with its title (a panel with the Caption)
 * and its client (a panel ClientWidth x ClientHeight).  In the client, two children of the same size: the
 * surface, on which the form's controls are built as real AESXCL controls from the .xfm (built again after each
 * change), and over it the overlay, a TPaintBox that takes the mouse and the keys and draws the grips.  The
 * overlay is never freed while the designer lives (it may be in its own mouse handler), the surface's children
 * are.  Coordinates are the form's client's (the overlay's).
 * A TLine is where its two ends are (X1, Y1, X2, Y2 in the .xfm): a grip at each, taken near the line itself.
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
#define TITLE_H 30
#define NEAR_LINE 4              /* a click this near a line is on it */

struct live {
    XfmObj *o;
    AxControl *c;
};

enum { M_NONE, M_MOVE, M_RESIZE, M_DROP };

struct Designer {
    AxControl *sheet, *back, *frame, *title, *client, *surface, *overlay;
    XfmObj *root;
    char path[AB_PATH];
    char *saved;                    /* the text as loaded or last saved */
    XfmObj *sel[MAXSEL];
    int nsel;
    struct live *live;
    int nlive, caplive, serial;
    char **undo, **redo;
    int nundo, nredo;
    /* the mouse */
    int mode, moved, grip, x0, y0;
    XfmObj *drop_parent;
    struct { int l, t, w, h, e[4]; } orig[MAXSEL];    /* (e: a line's ends) */
    int cw, ch;                     /* the client's size while it is being sized */
};

static char *g_tool;
static char *g_clip;                /* copied objects, as .xfm text */
static void (*g_listen)(Designer *dz, int what);

static void (*g_handler)(Designer *dz, const char *event, const char *handler);

void designer_listen(void (*fn)(Designer *dz, int what)) { g_listen = fn; }
void designer_on_handler(void (*fn)(Designer *dz, const char *event, const char *handler)) { g_handler = fn; }

/* a new handler's name: the language's (VB6's Button1_Click), else Delphi's (Button1Click, FormCreate) */
static int (*g_namer)(Designer *dz, const XfmObj *o, const char *event, char *out, size_t n);
void designer_on_name(int (*fn)(Designer *dz, const XfmObj *o, const char *event, char *out, size_t n)) { g_namer = fn; }

void designer_handler_name(Designer *dz, const XfmObj *o, const char *event, char *out, size_t n)
{
    if (g_namer && g_namer(dz, o, event, out, n))
        return;
    snprintf(out, n, "%s%s", o->parent ? o->name : "Form", event + (strncmp(event, "On", 2) ? 0 : 2));
}
const char *designer_path(const Designer *dz) { return dz->path; }

static void dz_tell(Designer *dz, int what)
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

const ClassDef *designer_class(const XfmObj *o)
{
    return !o->parent ? dc_find("TForm") : dc_find(o->cls);
}

/* ---- a TLine's ends ---- */

static const char *const g_ends[4] = { "X1", "Y1", "X2", "Y2" };

int designer_line_ends(const XfmObj *o, int e[4])
{
    const ClassDef *cd = o ? dc_find(o->cls) : NULL;         /* (o may be in no form yet: pasted) */
    if (!cd || !cd->line)
        return 0;
    for (int i = 0; i < 4; i++)
        e[i] = xfm_int(o, g_ends[i], i == 2 ? 99 : 0);     /* (AESXCL's own: 100 pixels across) */
    return 1;
}

static void set_ends(XfmObj *o, const int e[4])
{
    for (int i = 0; i < 4; i++)
        xfm_set_int(o, g_ends[i], e[i]);
}

/* the live line there; an AESXCL without TLine (a box in its place): the box round its ends */
static void place_line(AxControl *c, const int e[4])
{
    int none = 0;
    for (int i = 0; i < 4; i++) {
        AxValue v = { AXV_INT, e[i], 0, NULL };
        none |= ax_member_set(c, g_ends[i], NULL, 0, &v) == AX_MEMBER_NONE;
    }
    if (none)
        ax_set_bounds(c, e[0] < e[2] ? e[0] : e[2], e[1] < e[3] ? e[1] : e[3], abs(e[2] - e[0]) + 1, abs(e[3] - e[1]) + 1);
}

/* an object's place in its parent (a line's: its first end), and moved from there */
static void obj_pos(const XfmObj *o, int def, int *x, int *y)
{
    int e[4];
    if (designer_line_ends(o, e))
        *x = e[0], *y = e[1];
    else
        *x = xfm_int(o, "Left", def), *y = xfm_int(o, "Top", def);
}

static void obj_shift(XfmObj *o, int dx, int dy)
{
    int e[4];
    if (designer_line_ends(o, e)) {
        e[0] += dx, e[1] += dy, e[2] += dx, e[3] += dy;
        set_ends(o, e);
    } else {
        xfm_set_int(o, "Left", xfm_int(o, "Left", 0) + dx);
        xfm_set_int(o, "Top", xfm_int(o, "Top", 0) + dy);
    }
}

XfmObj *designer_root(const Designer *dz) { return dz->root; }
int designer_sel_count(const Designer *dz) { return dz->nsel; }
XfmObj *designer_sel(const Designer *dz, int i) { return i >= 0 && i < dz->nsel ? dz->sel[i] : NULL; }
int designer_can_undo(const Designer *dz) { return dz->nundo > 0; }
int designer_can_redo(const Designer *dz) { return dz->nredo > 0; }
char *designer_text(const Designer *dz) { return xfm_write(dz->root); }

int designer_modified(const Designer *dz)
{
    char *t = xfm_write(dz->root);
    int m = strcmp(t, dz->saved) != 0;
    free(t);
    return m;
}

/* ---- the live controls ------------------------------------------------------------------------------------- */

static AxControl *live_of(const Designer *dz, const XfmObj *o)
{
    if (o == dz->root)
        return dz->surface;
    for (int i = 0; i < dz->nlive; i++)
        if (dz->live[i].o == o)
            return dz->live[i].c;
    return NULL;
}

AxControl *designer_live(const Designer *dz, const XfmObj *o) { return live_of(dz, o); }

static int client_w(const Designer *dz) { return xfm_int(dz->root, "ClientWidth", 400); }
static int client_h(const Designer *dz) { return xfm_int(dz->root, "ClientHeight", 300); }

/* where an object is, in the client's coordinates */
static int obj_rect(const Designer *dz, const XfmObj *o, int *x, int *y, int *w, int *h)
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

/* a line's ends in the client's coordinates, where it is shown now; 0: no line, or not shown */
static int shown_ends(const Designer *dz, const XfmObj *o, int e[4])
{
    int x, y, w, h;
    if (!designer_line_ends(o, e) || !obj_rect(dz, o, &x, &y, &w, &h))
        return 0;
    AxControl *c = live_of(dz, o);
    for (int i = 0; i < 4; i++) {           /* (while it is dragged: the live one's) */
        AxValue v = { AXV_INT, 0, 0, NULL };
        if (ax_member_get(c, g_ends[i], NULL, 0, &v) == AX_MEMBER_OK)
            e[i] = v.type == AXV_REAL ? (int)v.r : (int)v.i;
        e[i] += i & 1 ? y - ax_top(c) : x - ax_left(c);
    }
    return 1;
}

/* x, y on the line, or this many pixels off its pen */
static int on_line(const XfmObj *o, const int e[4], int x, int y, int off)
{
    double dx = e[2] - e[0], dy = e[3] - e[1], px = x - e[0], py = y - e[1], len = dx * dx + dy * dy;
    double u = len > 0 ? (px * dx + py * dy) / len : 0, near = off + xfm_int(o, "Pen.Width", 1) / 2;
    u = u < 0 ? 0 : u > 1 ? 1 : u;
    px -= u * dx, py -= u * dy;
    return px * px + py * py <= near * near;
}

struct apply_ctx {
    XfmObj *o;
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
    if (p->member) {                        /* (A6b: Font, Color ... by name; only what the .xfm says) */
        const char *m = xfm_get(a->o, p->name);
        if (m)
            dc_apply_member(a->c, p, m);
        return;
    }
    if (!p->set_int && !p->set_str)
        return;
    const char *v = xfm_get(a->o, p->name);
    if (!v && !strcmp(p->name, "State"))    /* (Checked's other name: its default would undo a Checked = True) */
        return;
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
        char *s = xfm_unquote(v);
        p->set_int(a->c, (int)first_cp(s));
        free(s);
        break;
    }
    case PT_STR: {
        char *s = xfm_unquote(v);
        if (s)
            p->set_str(a->c, s);
        free(s);
        break;
    }
    case PT_STRINGS: {
        char *s = xfm_strings(a->o, p->name);
        if (s)
            p->set_str(a->c, s);
        free(s);
        break;
    }
    }
}

static void apply_member(const PropDef *p, void *data)
{
    if (p->member)
        apply_one(p, data);
}

/* how a class of gxPascal's units looks, which its AESXCL component alone does not: buttons in an edit, links, a
 * navigator's buttons; a data control's field (or its name) where the record's text comes */
static void pascal_look(const XfmObj *o, const ClassDef *cd, AxControl *c)
{
#ifdef AX_OFPREVIEW                         /* (AES-X A13's; an older AESXCL: the plain component) */
    if (!strcmp(cd->cls, "TSpinEdit")) {
        ax_set_spin(c, xfm_int(o, "MinValue", 0), xfm_int(o, "MaxValue", 0), xfm_int(o, "Increment", 1));
        ax_set_spin_value(c, xfm_int(o, "Value", 0));
    } else if (!strcmp(cd->cls, "TSearchBox")) {
        ax_set_edit_button(c, AX_EBRIGHT, AX_EBSEARCH);
    } else if (!strcmp(cd->cls, "TButtonedEdit")) {
        if (xfm_bool(o, "LeftButton.Visible", 0))
            ax_set_edit_button(c, AX_EBLEFT, AX_EBDOTS);
        if (xfm_bool(o, "RightButton.Visible", 0))
            ax_set_edit_button(c, AX_EBRIGHT, AX_EBDOTS);
    } else if (!strcmp(cd->cls, "TLinkLabel")) {
        ax_link_label(c);
        if (xfm_bool(o, "AutoSize", 1))
            ax_link_fit(c, 1);
    } else if (!strcmp(cd->cls, "TDBNavigator")) {
        const PropDef *p = dc_prop(cd, "VisibleButtons");
        const char *v = xfm_get(o, "VisibleButtons");
        ax_set_data_buttons(c, dc_set_value(p, v ? v : p->def) << AX_DBFIRST, 0);
    }
#endif
    if (!strcmp(cd->cls, "TDBLookupComboBox"))
        ax_set_style(c, AX_CSDROPDOWNLIST);
    if (dc_prop(cd, "DataField") && (cd->kind == AX_EDIT || cd->kind == AX_LABEL || cd->kind == AX_MEMO || cd->kind == AX_COMBOBOX)) {
        char *f = xfm_string(o, "DataField");
        const char *t = f && *f ? f : o->name;
        if (cd->kind == AX_LABEL)
            ax_set_caption(c, t);
        else if (cd->kind == AX_COMBOBOX && ax_style(c) == AX_CSDROPDOWNLIST)
            ax_set_items_text(c, t), ax_set_item_index(c, 0);
        else
            ax_set_text(c, t);
        free(f);
    }
}

static void add_live(Designer *dz, XfmObj *o, AxControl *c)
{
    if (dz->nlive == dz->caplive) {
        dz->caplive = dz->caplive ? dz->caplive * 2 : 32;
        dz->live = realloc(dz->live, (size_t)dz->caplive * sizeof(*dz->live));
    }
    dz->live[dz->nlive].o = o;
    dz->live[dz->nlive].c = c;
    dz->nlive++;
}

static void build(Designer *dz, XfmObj *o, AxControl *parent)
{
    for (int i = 0; i < o->nkids; i++) {
        XfmObj *k = o->kids[i];
        const ClassDef *cd = dc_find(k->cls);
        char lname[32];
        snprintf(lname, sizeof(lname), "dz%d", ++dz->serial);
        AxControl *c;
        int l = xfm_int(k, "Left", 0), t = xfm_int(k, "Top", 0);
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
        } else if (cd->line || cd->base) {
            c = ax_create_component(cd->base ? cd->base : k->cls, parent, lname);
            if (!c)                         /* an AESXCL older than it: a box there */
                c = ax_create(AX_PANEL, parent, lname);
        } else {
            c = ax_create(cd->kind, parent, lname);
        }
        if (!c)
            continue;
        int e[4];
        if (designer_line_ends(k, e))
            place_line(c, e);
        else if (!cd || cd->kind != AX_TABSHEET)
            ax_set_bounds(c, l, t, xfm_int(k, "Width", cd ? cd->w : 65), xfm_int(k, "Height", cd ? cd->h : 65));
        if (cd) {
            struct apply_ctx a = { k, c };
            dc_props(cd, apply_one, &a);
            if (cd->pascal)
                pascal_look(k, cd, c);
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
    ax_repaint(dz->title);                  /* (its caption: the title bar paints the form's) */
    frame_size(dz, client_w(dz), client_h(dz));
    /* the form's own Color and Font on the surface (its controls take its font, as ParentFont says) */
    ax_set_color(dz->surface, AX_CLNONE);
    ax_set_font_color(dz->surface, AX_CLNONE);
    ax_set_parent_font(dz->surface, 1);
    const ClassDef *fcd = designer_class(dz->root);
    if (fcd) {
        struct apply_ctx a = { dz->root, dz->surface };
        dc_props(fcd, apply_member, &a);
    }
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

static void grip_rects(const Designer *dz, const XfmObj *o, int r[8][4], int *n)
{
    int x, y, w, h, e[4];
    *n = 0;
    if (!obj_rect(dz, o, &x, &y, &w, &h))
        return;
    if (shown_ends(dz, o, e)) {             /* a line: its first end, its second */
        for (int i = 0; i < 2; i++)
            r[i][0] = e[2 * i] - GRIP / 2, r[i][1] = e[2 * i + 1] - GRIP / 2, r[i][2] = r[i][3] = GRIP;
        *n = 2;
        return;
    }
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

/* the form's own controls' boxes (the grid's dots not drawn on them) */
static int covered(const Designer *dz, int x, int y)
{
    for (int i = 0; i < dz->root->nkids; i++) {
        int cx, cy, cw, ch, e[4];
        if (designer_line_ends(dz->root->kids[i], e)) {     /* (nothing of its box but the line) */
            if (shown_ends(dz, dz->root->kids[i], e) && on_line(dz->root->kids[i], e, x, y, 1))
                return 1;
            continue;
        }
        if (obj_rect(dz, dz->root->kids[i], &cx, &cy, &cw, &ch) && x >= cx && y >= cy && x < cx + cw && y < cy + ch)
            return 1;
    }
    return 0;
}

static void OverlayPaint(AxControl *s, void *data)
{
    Designer *dz = data;
    /* the grid: a dot every 8 pixels on the form, as C++Builder's */
    for (int y = GRID; y < dz->ch; y += GRID)
        for (int x = GRID; x < dz->cw; x += GRID)
            if (!covered(dz, x, y))
                ax_canvas_fill_rect(s, x, y, 1, 1, 0x8C8C8C);
    /* the grips: small hollow squares, blue for one control, grey for several */
    for (int i = 0; i < dz->nsel; i++) {
        int r[8][4], n;
        grip_rects(dz, dz->sel[i], r, &n);
        for (int g = 0; g < n; g++) {
            if (!r[g][2])
                continue;
            ax_canvas_fill_rect(s, r[g][0], r[g][1], r[g][2], r[g][3], dz->nsel == 1 ? 0xE4EEF9 : 0xC8C8C8);
            ax_canvas_frame_rect(s, r[g][0], r[g][1], r[g][2], r[g][3], dz->nsel == 1 ? 0x2E5C9E : 0x606060);
        }
    }
}

/* the form's title bar, as Windows draws a window's: its icon, its caption, the minimize, maximize and close
 * glyphs (drawn only: the form is designed, not run) */
static void TitlePaint(AxControl *s, void *data)
{
    Designer *dz = data;
    int w = ax_width(s), h = ax_height(s);
    ax_canvas_fill_rect(s, 0, 0, w, h, AX_CLWINDOW);
    ax_canvas_line(s, 0, h - 1, w, h - 1, 0xDADADA);
    /* the icon: a small window */
    int iy = (h - 14) / 2;
    ax_canvas_fill_rect(s, 8, iy, 16, 14, 0xFFFFFF);
    ax_canvas_frame_rect(s, 8, iy, 16, 14, 0x1F4A8A);
    ax_canvas_fill_rect(s, 9, iy + 1, 14, 3, 0x2F6FC0);
    char *cap = xfm_string(dz->root, "Caption");
    ax_canvas_text_out(s, 32, (h - ax_canvas_text_height()) / 2, cap ? cap : dz->root->name, 0x606060);
    free(cap);
    /* the three glyphs, right to left: close, maximize, minimize */
    int gx = w - 30, gy = h / 2;
    ax_canvas_line(s, gx - 5, gy - 5, gx + 5, gy + 5, 0x404040);
    ax_canvas_line(s, gx + 5, gy - 5, gx - 5, gy + 5, 0x404040);
    gx -= 46;
    ax_canvas_frame_rect(s, gx - 5, gy - 5, 11, 11, 0x404040);
    gx -= 46;
    ax_canvas_line(s, gx - 5, gy, gx + 6, gy, 0x404040);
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
static XfmObj *hit(const Designer *dz, XfmObj *o, int x, int y, int containers_only)
{
    for (int i = o->nkids - 1; i >= 0; i--) {
        XfmObj *k = o->kids[i];
        int kx, ky, kw, kh, e[4];
        if (designer_line_ends(k, e)) {
            if (!containers_only && shown_ends(dz, k, e) && on_line(k, e, x, y, NEAR_LINE))
                return k;
            continue;
        }
        if (!obj_rect(dz, k, &kx, &ky, &kw, &kh) || x < kx || y < ky || x >= kx + kw || y >= ky + kh)
            continue;
        const ClassDef *cd = dc_find(k->cls);
        if (cd && cd->container) {
            XfmObj *in = hit(dz, k, x, y, containers_only);
            if (in)
                return in;
            if (cd->kind == AX_PAGECONTROL) {   /* into its page shown */
                AxControl *pc = live_of(dz, k), *sheet = ax_active_page(pc);
                for (int j = 0; j < k->nkids; j++)
                    if (live_of(dz, k->kids[j]) == sheet) {
                        XfmObj *deeper = hit(dz, k->kids[j], x, y, containers_only);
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

static int is_selected(const Designer *dz, const XfmObj *o)
{
    for (int i = 0; i < dz->nsel; i++)
        if (dz->sel[i] == o)
            return 1;
    return 0;
}

static void designer_select_held(Designer *dz, XfmObj *o, int add)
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
        for (XfmObj *p = o; p && p->parent; p = p->parent)
            if (!strcmp(p->cls, "TTabSheet")) {
                AxControl *pc = live_of(dz, p->parent), *sh = live_of(dz, p);
                if (pc && sh && ax_kind(pc) == AX_PAGECONTROL)
                    ax_set_active_page(pc, sh);
            }
    }
    ax_repaint(dz->client);
    dz_tell(dz, DZ_SELECTION);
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
    dz->undo[dz->nundo++] = xfm_write(dz->root);
    for (int i = 0; i < dz->nredo; i++)
        free(dz->redo[i]);
    dz->nredo = 0;
}

static void changed(Designer *dz)
{
    rebuild(dz);
    dz_tell(dz, DZ_MODEL | DZ_SELECTION);
}

/* the selected controls' rectangles, as the .xfm has them */
static void keep_orig(Designer *dz)
{
    for (int i = 0; i < dz->nsel; i++) {
        AxControl *c = live_of(dz, dz->sel[i]);
        dz->orig[i].l = c ? ax_left(c) : 0, dz->orig[i].t = c ? ax_top(c) : 0;
        dz->orig[i].w = c ? ax_width(c) : 0, dz->orig[i].h = c ? ax_height(c) : 0;
        designer_line_ends(dz->sel[i], dz->orig[i].e);
    }
}

static int aligned(const XfmObj *o)
{
    const char *a = xfm_get(o, "Align");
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

/* the i-th selected line's ends after a drag: moved as it is, its first end on the grid; or the end taken */
static void moved_ends(const Designer *dz, int i, int dx, int dy, int e[4])
{
    const int *o = dz->orig[i].e;
    memcpy(e, o, 4 * sizeof(int));
    if (dz->mode == M_RESIZE) {
        int *p = e + 2 * dz->grip;
        p[0] = snap(p[0] + dx), p[1] = snap(p[1] + dy);
        return;
    }
    dx = snap(o[0] + dx) - o[0], dy = snap(o[1] + dy) - o[1];
    e[0] += dx, e[1] += dy, e[2] += dx, e[3] += dy;
}

static void designer_mouse_held(Designer *dz, int ev, int x, int y, unsigned shift)
{
    int e[4];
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
        XfmObj *o = hit(dz, dz->root, x, y, 0);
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
                if (c && designer_line_ends(dz->sel[i], e))
                    moved_ends(dz, i, dx, dy, e), place_line(c, e);
                else if (c && dz->sel[i] != dz->root && !aligned(dz->sel[i]))
                    ax_set_bounds(c, snap(dz->orig[i].l + dx), snap(dz->orig[i].t + dy), dz->orig[i].w,
                                  dz->orig[i].h);
            }
            ax_repaint(dz->client);
        } else if (dz->mode == M_RESIZE) {
            int l, t, w, h;
            resized_rect(dz, dx, dy, &l, &t, &w, &h);
            if (designer_line_ends(dz->sel[0], e))
                moved_ends(dz, 0, dx, dy, e), place_line(live_of(dz, dz->sel[0]), e);
            else if (dz->sel[0] == dz->root)
                frame_size(dz, w, h);
            else
                ax_set_bounds(live_of(dz, dz->sel[0]), l, t, w, h);
            ax_repaint(dz->client);
        }
        return;
    }
    /* DZM_UP */
    int mode = dz->mode;
    int line = mode == M_RESIZE && designer_line_ends(dz->sel[0], e);
    if (line)
        moved_ends(dz, 0, dx, dy, e);
    dz->mode = M_NONE;
    if (mode == M_DROP) {
        XfmObj *p = dz->drop_parent;
        int px = 0, py = 0, pw, ph;
        if (p != dz->root)
            obj_rect(dz, p, &px, &py, &pw, &ph);
        int l = dz->x0 < x ? dz->x0 : x, t = dz->y0 < y ? dz->y0 : y;
        int w = dz->moved ? abs(dx) : 0, h = dz->moved ? abs(dy) : 0;
        const ClassDef *cd = dc_find(g_tool);
        if (cd && cd->line)                 /* from where the button went down to where it came up */
            l = dz->x0, t = dz->y0, w = dz->moved ? dx : 0, h = dz->moved ? dy : 0;
        else if (w < 8 || h < 8)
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
            if (c && designer_line_ends(dz->sel[i], e)) {
                moved_ends(dz, i, dx, dy, e);
                set_ends(dz->sel[i], e);
            } else if (c && dz->sel[i] != dz->root && !aligned(dz->sel[i])) {
                xfm_set_int(dz->sel[i], "Left", ax_left(c));
                xfm_set_int(dz->sel[i], "Top", ax_top(c));
            }
        }
        int l, t;
        obj_pos(dz->sel[0], 0, &l, &t);
        ab_trace("moved: %s to %d,%d", dz->sel[0]->name, l, t);
        changed(dz);
    } else if (mode == M_RESIZE) {
        int l, t, w, h;
        resized_rect(dz, dx, dy, &l, &t, &w, &h);
        snapshot(dz);
        XfmObj *o = dz->sel[0];
        if (line) {
            set_ends(o, e);
            ab_trace("line: %s from %d,%d to %d,%d", o->name, e[0], e[1], e[2], e[3]);
            changed(dz);
            return;
        }
        if (o == dz->root) {
            xfm_set_int(o, "ClientWidth", w);
            xfm_set_int(o, "ClientHeight", h);
        } else {
            xfm_set_int(o, "Left", l), xfm_set_int(o, "Top", t);
            xfm_set_int(o, "Width", w), xfm_set_int(o, "Height", h);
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

static int designer_key_held(Designer *dz, unsigned scan, unsigned shift)
{
    int dx = scan == 0x4B ? -1 : scan == 0x4D ? 1 : 0, dy = scan == 0x48 ? -1 : scan == 0x50 ? 1 : 0;
    if (scan == 0x53) {                     /* Delete */
        designer_delete(dz);
        return 1;
    }
    if (scan == 0x01) {                     /* Escape: the parent chosen */
        XfmObj *o = dz->sel[0];
        designer_select(dz, o->parent ? o->parent : dz->root, 0);
        return 1;
    }
    if ((dx || dy) && (shift & (AX_SSCTRL | AX_SSSHIFT)) && !(dz->nsel == 1 && dz->sel[0] == dz->root)) {
        snapshot(dz);                       /* Ctrl+arrows move by a pixel, Shift+arrows size */
        for (int i = 0; i < dz->nsel; i++) {
            XfmObj *o = dz->sel[i];
            if (o == dz->root || aligned(o))
                continue;
            AxControl *c = live_of(dz, o);
            int e[4];
            if (designer_line_ends(o, e)) { /* (Shift: its second end) */
                if (shift & AX_SSCTRL)
                    e[0] += dx, e[1] += dy;
                e[2] += dx, e[3] += dy;
                set_ends(o, e);
            } else if (shift & AX_SSCTRL) {
                xfm_set_int(o, "Left", (c ? ax_left(c) : 0) + dx);
                xfm_set_int(o, "Top", (c ? ax_top(c) : 0) + dy);
            } else if (c) {
                xfm_set_int(o, "Width", ax_width(c) + dx > 1 ? ax_width(c) + dx : 1);
                xfm_set_int(o, "Height", ax_height(c) + dy > 1 ? ax_height(c) + dy : 1);
            }
        }
        changed(dz);
        return 1;
    }
    return 0;
}

/* ---- changes ------------------------------------------------------------------------------------------------- */

static int count_focusable(const XfmObj *p)
{
    int n = 0;
    for (int i = 0; i < p->nkids; i++) {
        const ClassDef *cd = dc_find(p->kids[i]->cls);
        n += cd && cd->focusable;
    }
    return n;
}

static XfmObj *designer_drop_held(Designer *dz, const char *cls, XfmObj *parent, int x, int y, int w, int h)
{
    const ClassDef *cd = dc_find(cls);
    if (!cd || cd->props == dc_form)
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
    xfm_unique_name(dz->root, cls, name, sizeof(name));
    XfmObj *o = xfm_new(cls, name);
    if (cd->line) {
        int e[4] = { snap(x), snap(y), snap(x + w), snap(y + h) };
        if (e[0] == e[2] && e[1] == e[3])
            e[2] += cd->w;
        set_ends(o, e);
    } else {
        xfm_set_int(o, "Left", snap(x));
        xfm_set_int(o, "Top", snap(y));
    }
    if (!cd->nonvisual && !cd->line) {
        if (!strcmp(cls, "TStatusBar")) {
            xfm_set(o, "Align", "alBottom");
        } else if (!strcmp(cls, "TSplitter")) {
            xfm_set(o, "Align", "alLeft");
        }
        xfm_set_int(o, "Width", w > 0 ? w : cd->w ? cd->w : 100);
        xfm_set_int(o, "Height", h > 0 ? h : cd->h);
        if (cd->text_prop)
            xfm_set_string(o, cd->text_prop, name);
        if (cd->focusable)
            xfm_set_int(o, "TabOrder", count_focusable(parent));
    }
    xfm_add(parent, o, -1);
    obj_pos(o, 0, &x, &y);
    ab_trace("drop: %s at %d,%d in %s", name, x, y, parent->name);
    rebuild(dz);
    designer_select(dz, o, 0);
    dz_tell(dz, DZ_MODEL);
    return o;
}

static int has_selected_ancestor(const Designer *dz, const XfmObj *o)
{
    for (XfmObj *p = o->parent; p; p = p->parent)
        if (is_selected(dz, p))
            return 1;
    return 0;
}

/* the properties that name another component */
static int names_one(const char *prop)
{
    static const char *const refs[] = { "Action", "ActiveControl", "Associate", "Database", "DataSet", "DataSource",
        "FocusControl", "Icons", "Images", "LeftButton.DropDownMenu", "ListSource", "Menu", "PopupMenu",
        "RightButton.DropDownMenu", "Transaction" };
    for (size_t i = 0; i < sizeof(refs) / sizeof(refs[0]); i++)
        if (!_stricmp(refs[i], prop))
            return 1;
    return 0;
}

/* a component renamed (to NULL: deleted): what names it, under o, follows, as in Delphi */
static void refs_follow(XfmObj *o, const char *was, const char *to)
{
    for (int i = o->nprops - 1; i >= 0; i--)
        if (names_one(o->props[i].name) && !_stricmp(o->props[i].value, was)) {
            char prop[128];
            snprintf(prop, sizeof(prop), "%s", o->props[i].name);     /* (xfm_set frees it) */
            xfm_set(o, prop, to);
        }
    for (int i = 0; i < o->nkids; i++)
        refs_follow(o->kids[i], was, to);
}

static void refs_drop(XfmObj *root, const XfmObj *gone)
{
    if (gone->name[0] && !xfm_of_frame(gone))
        refs_follow(root, gone->name, NULL);
    for (int i = 0; i < gone->nkids; i++)
        refs_drop(root, gone->kids[i]);
}

static void designer_delete_held(Designer *dz)
{
    XfmObj *gone[MAXSEL];
    int n = 0;
    for (int i = 0; i < dz->nsel; i++)      /* (a frame's, a base form's controls stay: they have them) */
        if (dz->sel[i] != dz->root && !has_selected_ancestor(dz, dz->sel[i]) && !xfm_from_base(dz->sel[i]))
            gone[n++] = dz->sel[i];
    if (!n)
        return;
    snapshot(dz);
    XfmObj *parent = gone[0]->parent;
    for (int i = 0; i < n; i++) {
        ab_trace("deleted: %s", gone[i]->name);
        refs_drop(dz->root, gone[i]);
        xfm_detach(gone[i]);
        xfm_free(gone[i]);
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
    XfmObj *r = xfm_read(text, err, sizeof(err));
    if (!r)
        return;
    xfm_free(dz->root);
    dz->root = r;
    dz->nsel = 0;
    for (int i = 0; i < n; i++) {
        XfmObj *o = xfm_find_own(r, names[i]);
        if (o)
            dz->sel[dz->nsel++] = o;
    }
    if (!dz->nsel)
        dz->sel[dz->nsel++] = r;
    changed(dz);
}

static void designer_undo_held(Designer *dz)
{
    if (!dz->nundo)
        return;
    dz->redo = realloc(dz->redo, (size_t)(dz->nredo + 1) * sizeof(char *));
    dz->redo[dz->nredo++] = xfm_write(dz->root);
    char *t = dz->undo[--dz->nundo];
    restore(dz, t);
    free(t);
    ab_trace("undo: %d left", dz->nundo);
}

static void designer_redo_held(Designer *dz)
{
    if (!dz->nredo)
        return;
    dz->undo = realloc(dz->undo, (size_t)(dz->nundo + 1) * sizeof(char *));
    dz->undo[dz->nundo++] = xfm_write(dz->root);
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

/* DataSource1, or another unit's: DataModule1.DataSource1 */
static int component_name(const char *s)
{
    const char *dot = s ? strchr(s, '.') : NULL;
    char first[64];
    if (!dot)
        return ident(s);
    snprintf(first, sizeof(first), "%.*s", (int)(dot - s), s);
    return ident(first) && ident(dot + 1);
}

static int set_prop(Designer *dz, const char *name, const char *value, char *err, size_t nerr);

int designer_set_prop(Designer *dz, const char *name_in, const char *value_in, char *err, size_t nerr)
{
    /* (copies: the caller's may be the Inspector's own text, which the rebuild below changes) */
    char name[128], *vcopy = value_in ? _strdup(value_in) : NULL;
    const char *value = vcopy;
    snprintf(name, sizeof(name), "%s", name_in);
    int r;
    ax_begin_update(ab_form);
    r = set_prop(dz, name, value, err, nerr);
    ax_end_update(ab_form);
    free(vcopy);
    return r;
}

static int set_prop(Designer *dz, const char *name, const char *value, char *err, size_t nerr)
{
    err[0] = 0;
    if (!_stricmp(name, "Name")) {
        XfmObj *o = dz->sel[0];
        if (dz->nsel != 1 || !ident(value)) {
            snprintf(err, nerr, "'%s' is not a valid component name", value ? value : "");
            return -1;
        }
        if (xfm_from_base(o)) {
            snprintf(err, nerr, "%s is a control of the %s, which names it", o->name, xfm_of_frame(o) ? "frame's" : "base form's");
            return -1;
        }
        XfmObj *same = xfm_find_own(dz->root, value);
        if (same && same != o) {
            snprintf(err, nerr, "A component named %s already exists", value);
            return -1;
        }
        snapshot(dz);
        /* a caption that was its name follows it, as Delphi's does */
        const ClassDef *cd = designer_class(o);
        if (cd && cd->text_prop) {
            char *t = xfm_string(o, cd->text_prop);
            if (t && !strcmp(t, o->name))
                xfm_set_string(o, cd->text_prop, value);
            free(t);
        }
        refs_follow(dz->root, o->name, value);
        snprintf(o->name, sizeof(o->name), "%s", value);
        ab_trace("renamed: %s", value);
        changed(dz);
        return 0;
    }
    snapshot(dz);
    for (int i = 0; i < dz->nsel; i++) {
        XfmObj *o = dz->sel[i];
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
        if (p && p->type == PT_COLOR && value && !dc_color_ok(value)) {
            snprintf(err, nerr, "'%s' is not a colour (clRed, clBtnFace ... or $00BBGGRR)", value);
            dz->nundo--;
            free(dz->undo[dz->nundo]);
            return -1;
        }
        if (p && p->type == PT_REF && value && !component_name(value)) {
            snprintf(err, nerr, "'%s' is not a component's name", value);
            dz->nundo--;
            free(dz->undo[dz->nundo]);
            return -1;
        }
        if (value && p && p->def && *p->def && !strcmp(value, p->def) && p->type != PT_STR)
            value = NULL;                   /* the default: not written */
        xfm_set(o, name, value);
        /* as Delphi does: a font or colour of its own is no longer its parent's, and the parent's again drops it */
        if (cd && o->parent && value && !strncmp(name, "Font.", 5) && dc_prop(cd, "ParentFont"))
            xfm_set(o, "ParentFont", "False");
        if (cd && o->parent && value && !strcmp(name, "Color") && dc_prop(cd, "ParentColor"))
            xfm_set(o, "ParentColor", NULL);
        if (!strcmp(name, "ParentFont") && !value) {
            static const char *const fp[] = { "Font.Color", "Font.Height", "Font.Name", "Font.Size", "Font.Style" };
            for (int k = 0; k < 5; k++)
                xfm_set(o, fp[k], NULL);
        }
        if (!strcmp(name, "ParentColor") && value && !_stricmp(value, "True"))
            xfm_set(o, "Color", NULL);
    }
    ab_trace("set: %s = %s", name, value ? value : "(default)");
    changed(dz);
    if (dc_is_event(name) && value && ident(value) && g_handler)
        g_handler(dz, name, value);         /* its code: the stub made, shown */
    return 0;
}

static void designer_select_all_held(Designer *dz)
{
    dz->nsel = 0;
    XfmObj *p = dz->sel[0] && dz->sel[0] != dz->root && dz->sel[0]->parent ? dz->sel[0]->parent : dz->root;
    for (int i = 0; i < p->nkids && dz->nsel < MAXSEL; i++)
        dz->sel[dz->nsel++] = p->kids[i];
    if (!dz->nsel)
        dz->sel[dz->nsel++] = dz->root;
    ax_repaint(dz->client);
    dz_tell(dz, DZ_SELECTION);
}

void designer_copy(Designer *dz)
{
    size_t cap = 1024, n = 0;
    char *t = malloc(cap);
    t[0] = 0;
    for (int i = 0; i < dz->nsel; i++) {
        if (dz->sel[i] == dz->root || has_selected_ancestor(dz, dz->sel[i]) || xfm_from_base(dz->sel[i]))
            continue;                       /* (a frame's, a base form's control is only what the form changes of it) */
        char *w = xfm_write(dz->sel[i]);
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

static void designer_cut_held(Designer *dz)
{
    designer_copy(dz);
    if (g_clip)
        designer_delete(dz);
}

static void rename_all(Designer *dz, XfmObj *o)
{
    if (xfm_of_frame(o)) {                  /* (its name is the frame's) */
    } else if (xfm_find_own(dz->root, o->name)) {
        char name[64];
        xfm_unique_name(dz->root, o->cls, name, sizeof(name));
        snprintf(o->name, sizeof(o->name), "%s", name);
    }
    for (int i = 0; i < o->nkids; i++)
        rename_all(dz, o->kids[i]);
}

static void designer_paste_held(Designer *dz)
{
    if (!g_clip)
        return;
    size_t n = strlen(g_clip) + 64;
    char *t = malloc(n), err[200];
    snprintf(t, n, "object Clip: TClip\r\n%send\r\n", g_clip);
    XfmObj *clip = xfm_read(t, err, sizeof(err));
    free(t);
    if (!clip)
        return;
    XfmObj *target = dz->root;
    if (dz->nsel == 1) {
        const ClassDef *cd = designer_class(dz->sel[0]);
        if (cd && cd->container && cd->kind != AX_PAGECONTROL)
            target = dz->sel[0];
    }
    snapshot(dz);
    dz->nsel = 0;
    while (clip->nkids) {
        XfmObj *o = clip->kids[0];
        xfm_detach(o);
        rename_all(dz, o);
        for (int i = 0; i < target->nkids; i++) {   /* not right over a control already there */
            int kx, ky, x, y;
            obj_pos(target->kids[i], -1, &kx, &ky);
            obj_pos(o, 0, &x, &y);
            if (kx == x && ky == y) {
                obj_shift(o, GRID, GRID);
                i = -1;
            }
        }
        xfm_add(target, o, -1);
        if (dz->nsel < MAXSEL)
            dz->sel[dz->nsel++] = o;
        ab_trace("pasted: %s in %s", o->name, target->name);
    }
    xfm_free(clip);
    if (!dz->nsel)
        dz->sel[dz->nsel++] = dz->root;
    changed(dz);
}

static void designer_new_page_held(Designer *dz)
{
    XfmObj *pc = dz->sel[0];
    while (pc && strcmp(pc->cls, "TPageControl"))
        pc = pc->parent;
    if (!pc)
        return;
    snapshot(dz);
    char name[64];
    xfm_unique_name(dz->root, "TTabSheet", name, sizeof(name));
    XfmObj *o = xfm_new("TTabSheet", name);
    xfm_set_string(o, "Caption", name);
    xfm_add(pc, o, -1);
    ab_trace("page: %s in %s", name, pc->name);
    rebuild(dz);
    designer_select(dz, o, 0);
    dz_tell(dz, DZ_MODEL);
}

static void designer_dbl_click_held(Designer *dz)
{
    if (dz->nsel != 1)
        return;
    XfmObj *o = dz->sel[0];
    const ClassDef *cd = designer_class(o);
    if (!cd || !cd->events || !*cd->events)
        return;
    char ev[64];
    snprintf(ev, sizeof(ev), "%.*s", (int)strcspn(cd->events, " "), cd->events);
    const char *have = xfm_get(o, ev);
    char handler[160];
    if (have) {
        snprintf(handler, sizeof(handler), "%s", have);
        ab_trace("handler: %s.%s = %s", o->name, ev, handler);
        if (g_handler)
            g_handler(dz, ev, handler);     /* its code shown */
        return;
    } else {
        designer_handler_name(dz, o, ev, handler, sizeof(handler));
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
    XfmObj *root = xfm_load(path, err, nerr);
    if (!root)
        return NULL;
    Designer *dz = calloc(1, sizeof(*dz));
    dz->root = root;
    dz->saved = xfm_write(root);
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
    ax_set_bevel_outer(dz->frame, AX_BVLOWERED);   /* (a thin edge round the window, as Windows 11's) */
    dz->title = ax_create(AX_PAINTBOX, dz->frame, NAME("DesignTitle"));
    ax_set_height(dz->title, TITLE_H);
    ax_set_align(dz->title, AX_ALTOP);
    ax_on_paint(dz->title, TitlePaint, dz);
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

void designer_set_shown(Designer *dz, int on)
{
    if (dz && ax_visible(dz->back) != (on != 0))
        ax_set_visible(dz->back, on);
}

void designer_free(Designer *dz)
{
    if (!dz)
        return;
    xfm_free(dz->root);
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
    if (xfm_save(dz->root, path))
        return -1;
    free(dz->saved);
    dz->saved = xfm_write(dz->root);
    snprintf(dz->path, sizeof(dz->path), "%s", path);
    dz_tell(dz, DZ_MODEL);
    return 0;
}

/* ---- each operation painted once: the IDE's form held while it changes (ax_begin_update, counted) ---- */

#define HELD(call) do { ax_begin_update(ab_form); call; ax_end_update(ab_form); } while (0)

void designer_select(Designer *dz, XfmObj *o, int add) { HELD(designer_select_held(dz, o, add)); }
void designer_mouse(Designer *dz, int ev, int x, int y, unsigned shift) { HELD(designer_mouse_held(dz, ev, x, y, shift)); }
int designer_key(Designer *dz, unsigned scan, unsigned shift)
{
    int r;
    HELD(r = designer_key_held(dz, scan, shift));
    return r;
}
XfmObj *designer_drop(Designer *dz, const char *cls, XfmObj *parent, int x, int y, int w, int h)
{
    XfmObj *o;
    HELD(o = designer_drop_held(dz, cls, parent, x, y, w, h));
    return o;
}
void designer_delete(Designer *dz) { HELD(designer_delete_held(dz)); }
void designer_undo(Designer *dz) { HELD(designer_undo_held(dz)); }
void designer_redo(Designer *dz) { HELD(designer_redo_held(dz)); }
void designer_select_all(Designer *dz) { HELD(designer_select_all_held(dz)); }
void designer_cut(Designer *dz) { HELD(designer_cut_held(dz)); }
void designer_paste(Designer *dz) { HELD(designer_paste_held(dz)); }
void designer_new_page(Designer *dz) { HELD(designer_new_page_held(dz)); }
void designer_dbl_click(Designer *dz) { HELD(designer_dbl_click_held(dz)); }