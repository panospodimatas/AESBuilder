/* AESBuilder: the Object Inspector, as C++Builder's -- the component chosen (a drop-down of the form's), the
 * Properties and the Events tabs with a search box, and the grid: a name column and a value column (a check box for
 * a boolean, a drop-down for an enum or an event, "..." for a list of strings), the chosen row's value edited in
 * place.  The grid is a paint box; its editors are real fields put over the value's cell.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab.h"
#include "designer.h"
#include "icons.h"

#define RH 20                               /* a row's height */

struct row {
    const PropDef *p;                       /* NULL: Name, or an event */
    char name[48];
    int is_name, event;
};

static AxControl *Instance, *Tabs, *Find, *Grid, *Scroll, *GridPanel, *EdText, *EdList, *EdMore, *Status, *FindIcon;
static Designer *g_dz;
static struct row R[160];
static int nr, g_sel = -1, g_top, g_div = 120, g_drag, g_filling;
static int g_events;                        /* the Events tab shown */

/* ---- the rows ---------------------------------------------------------------------------------------------- */

static XfmObj *obj(void) { return g_dz ? designer_sel(g_dz, 0) : NULL; }

static void shown_value(const struct row *r, char *out, size_t n)
{
    XfmObj *o = obj();
    out[0] = 0;
    if (!o)
        return;
    if (r->is_name) {
        snprintf(out, n, "%s", designer_sel_count(g_dz) == 1 ? o->name : "");
        return;
    }
    const char *v = xfm_get(o, r->name);
    if (r->event) {
        snprintf(out, n, "%s", v ? v : "");
        return;
    }
    if (!v)
        v = r->p->def ? r->p->def : "";
    if (r->p->type == PT_STRINGS) {
        snprintf(out, n, "(TStrings)");
    } else if (r->p->type == PT_ICON) {
        snprintf(out, n, "%s", *v ? "(TIcon)" : "(None)");
    } else if (r->p->type == PT_STR || r->p->type == PT_CHAR) {
        char *s = xfm_unquote(v);
        snprintf(out, n, "%s", s ? s : "");
        free(s);
    } else {
        snprintf(out, n, "%s", v);
    }
}

static int has_ci(const char *s, const char *what)
{
    size_t k = strlen(what);
    for (; *s; s++)
        if (!_strnicmp(s, what, k))
            return 1;
    return !k;
}

static void add_prop(const PropDef *p, void *data)
{
    (void)data;
    if (nr < 160 && has_ci(p->name, ax_text(Find))) {
        memset(&R[nr], 0, sizeof(R[nr]));
        R[nr].p = p;
        snprintf(R[nr].name, sizeof(R[nr].name), "%s", p->name);
        nr++;
    }
}

static int by_name(const void *a, const void *b)
{
    return _stricmp(((const struct row *)a)->name, ((const struct row *)b)->name);
}

static void rows(void)
{
    nr = 0;
    XfmObj *o = obj();
    const ClassDef *cd = o ? designer_class(o) : NULL;
    if (!cd)
        return;
    if (!g_events) {
        if (has_ci("Name", ax_text(Find))) {
            memset(&R[nr], 0, sizeof(R[nr]));
            snprintf(R[nr].name, sizeof(R[nr].name), "Name");
            R[nr++].is_name = 1;
        }
        dc_props(cd, add_prop, NULL);
    } else {
        for (const char *s = cd->events; s && *s && nr < 160;) {
            size_t k = strcspn(s, " ");
            memset(&R[nr], 0, sizeof(R[nr]));
            snprintf(R[nr].name, sizeof(R[nr].name), "%.*s", (int)k, s);
            R[nr].event = 1;
            if (has_ci(R[nr].name, ax_text(Find)))
                nr++;
            s += k;
            while (*s == ' ')
                s++;
        }
    }
    qsort(R, (size_t)nr, sizeof(R[0]), by_name);
}

/* ---- the grid ---------------------------------------------------------------------------------------------- */

static int visible_rows(void) { return ax_height(Grid) / RH; }

static int is_bool(const struct row *r) { return r->p && r->p->type == PT_BOOL; }

static void place_editors(void);

static void GridPaint(AxControl *s, void *d)
{
    (void)d;
    int w = ax_width(s), h = ax_height(s);
    ax_canvas_fill_rect(s, 0, 0, w, h, AX_CLWINDOW);
    for (int i = g_top; i < nr && (i - g_top) * RH < h; i++) {
        int y = (i - g_top) * RH;
        if (i == g_sel)
            ax_canvas_fill_rect(s, 0, y, g_div, RH, 0xCCE4F7);
        ax_canvas_text_out(s, 6, y + (RH - ax_canvas_text_height()) / 2, R[i].name, AX_CLWINDOWTEXT);
        ax_canvas_fill_rect(s, g_div, y, w - g_div, RH, AX_CLWINDOW);   /* (a long name ends at the values) */
        char v[400];
        shown_value(&R[i], v, sizeof(v));
        int vx = g_div + 4, ty = y + (RH - ax_canvas_text_height()) / 2;
        if (is_bool(&R[i])) {               /* a check box, then True or False */
            int on = !_stricmp(v, "True"), bx = vx, by = y + (RH - 13) / 2;
            ax_canvas_fill_rect(s, bx, by, 13, 13, AX_CLWINDOW);
            ax_canvas_frame_rect(s, bx, by, 13, 13, 0x7A7A7A);
            if (on) {
                ax_canvas_line(s, bx + 3, by + 6, bx + 5, by + 9, 0x202020);
                ax_canvas_line(s, bx + 3, by + 7, bx + 5, by + 10, 0x202020);
                ax_canvas_line(s, bx + 5, by + 9, bx + 10, by + 3, 0x202020);
                ax_canvas_line(s, bx + 5, by + 10, bx + 10, by + 4, 0x202020);
            }
            vx += 18;
        }
        int def = R[i].p && !xfm_get(obj(), R[i].name);     /* a default value: the VCL's blue, else ink */
        ax_canvas_text_out(s, vx, ty, v, def ? 0x1F5CA8 : AX_CLWINDOWTEXT);
        ax_canvas_line(s, 0, y + RH - 1, w, y + RH - 1, 0xE6E6E6);
    }
    ax_canvas_line(s, g_div, 0, g_div, h, 0xD0D0D0);
}

static void scroll_set(void)
{
    int vis = visible_rows(), max = nr > vis ? nr - vis : 0;
    if (g_top > max)
        g_top = max;
    if (g_top < 0)
        g_top = 0;
    ax_set_max(Scroll, max > 0 ? nr - 1 : 0);   /* (the VCL's range: the last position is Max - PageSize + 1) */
    ax_set_page_size(Scroll, vis > 0 ? vis : 1);
    ax_set_position(Scroll, g_top);
    ax_set_enabled(Scroll, max > 0);
}

static void show_row(int i)
{
    if (i < g_top)
        g_top = i;
    else if (i >= g_top + visible_rows())
        g_top = i - visible_rows() + 1;
}

/* ---- the value: shown in the editor, set from it ----------------------------------------------------------- */

/* an icon file's bytes as the .xfm has them, 32 a line in braces; NULL: not one */
static char *icon_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    enum { MOST = 1 << 20 };
    unsigned char *b = malloc(MOST);
    size_t n = fread(b, 1, MOST, f);
    int more = fgetc(f) != EOF;
    fclose(f);
    char *t = NULL;
    if (!more && n > 22 && !b[0] && !b[1] && b[2] == 1 && !b[3] && (b[4] || b[5])) {
        char *w = t = malloc(n * 2 + n / 32 + 8);
        *w++ = '{';
        for (size_t i = 0; i < n; i++) {
            if (i % 32 == 0)
                *w++ = '\n';
            w += sprintf(w, "%02X", b[i]);
        }
        strcpy(w, "}");
    }
    free(b);
    return t;
}

static void apply(const char *v)
{
    if (!g_dz || g_sel < 0 || g_sel >= nr)
        return;
    struct row r = R[g_sel];
    char err[200] = "", *raw = NULL;
    int res;
    if (r.is_name) {
        res = designer_set_prop(g_dz, "Name", v, err, sizeof(err));
    } else if (r.event) {
        res = designer_set_prop(g_dz, r.name, *v ? v : NULL, err, sizeof(err));
    } else {
        if (r.p->type == PT_STRINGS)
            return;
        if (r.p->type == PT_ICON) {         /* (an icon file's name, "" for none) */
            if (*v && !(raw = icon_file(v))) {
                dlg_error("%s is not an icon file (.ico).", v);
                return;
            }
        } else
        if (r.p->type == PT_STR)
            raw = xfm_quote(v);
        else if (r.p->type == PT_CHAR)
            raw = *v ? xfm_quote(v) : _strdup("#0");
        else if (*v)
            raw = _strdup(v);
        res = designer_set_prop(g_dz, r.name, raw, err, sizeof(err));
        free(raw);
    }
    if (res) {                              /* (C++Builder's: said in an alert, the value put back) */
        ab_status(err);
        ab_trace("inspector: %s", err);
        dlg_error("%s.", err);
        place_editors();
    }
}

static int editing_text(void) { return ax_visible(EdText); }

/* the form's components of these classes, for the drop-down of a property that names one */
static void components(const XfmObj *o, const char *classes, AxControl *list)
{
    if (o->parent && o->name[0] && dc_is(classes, o->cls) && !xfm_of_frame(o))
        ax_items_add(list, o->name);
    for (int i = 0; i < o->nkids; i++)
        components(o->kids[i], classes, list);
}

static void hide_editors(void)
{
    ax_set_visible(EdText, 0);
    ax_set_visible(EdList, 0);
    ax_set_visible(EdMore, 0);
}

/* the handlers the form has, for an event's drop-down */
static void handlers(XfmObj *o, AxControl *list)
{
    for (int i = 0; i < o->nprops; i++)
        if (dc_is_event(o->props[i].name)) {
            const char *h = o->props[i].value;
            if (ax_items_index_of(list, h) < 0)
                ax_items_add(list, h);
        }
    for (int i = 0; i < o->nkids; i++)
        handlers(o->kids[i], list);
}

static void place_editors(void)
{
    g_filling = 1;
    hide_editors();
    if (g_sel < 0 || g_sel >= nr || g_sel < g_top || g_sel >= g_top + visible_rows() || !obj()) {
        g_filling = 0;
        return;
    }
    struct row *r = &R[g_sel];
    int y = ax_top(Grid) + (g_sel - g_top) * RH, x = ax_left(Grid) + g_div + 1, w = ax_width(Grid) - g_div - 1;
    char v[400];
    shown_value(r, v, sizeof(v));
    int list = r->event || (r->p && (r->p->type == PT_ENUM || r->p->type == PT_BOOL || r->p->type == PT_COLOR ||
                                  r->p->type == PT_REF));
    int typed = r->event || (r->p && (r->p->type == PT_COLOR || r->p->type == PT_REF));     /* (a list that takes
                                             * typing too: $00BBGGRR, DataModule1.DataSource1) */
    if (r->p && (r->p->type == PT_STRINGS || r->p->type == PT_ICON)) {
        ax_set_bounds(EdMore, x + w - 22, y + 1, 21, RH - 2);
        ax_set_visible(EdMore, 1);
    } else if (list) {
        ax_items_clear(EdList);
        if (r->event) {
            handlers(designer_root(g_dz), EdList);
        } else if (r->p->type == PT_REF) {
            components(designer_root(g_dz), r->p->values, EdList);
        } else if (r->p->type == PT_BOOL) {
            ax_items_add(EdList, "False");
            ax_items_add(EdList, "True");
        } else {
            char e[64];
            for (int k = 0; *dc_enum_name(r->p, k, e, sizeof(e)) || k == 0; k++)
                if (e[0] && strcmp(e, "-"))
                    ax_items_add(EdList, e);
        }
        ax_set_style(EdList, typed ? AX_CSDROPDOWN : AX_CSDROPDOWNLIST);
        ax_set_bounds(EdList, x + (is_bool(r) ? 18 : 0), y, w - (is_bool(r) ? 18 : 0), RH + 2);
        ax_set_text(EdList, v);
        ax_set_item_index(EdList, ax_items_index_of(EdList, v));
        ax_set_visible(EdList, 1);
    } else {
        ax_set_bounds(EdText, x, y, w, RH);
        ax_set_text(EdText, v);
        ax_set_visible(EdText, 1);
    }
    g_filling = 0;
}

static void choose(int i)
{
    if (i < 0 || i >= nr)
        return;
    g_sel = i;
    show_row(i);
    scroll_set();
    place_editors();
    ax_repaint(Grid);
}

static void toggle_bool(void)
{
    char v[400];
    shown_value(&R[g_sel], v, sizeof(v));
    apply(!_stricmp(v, "True") ? "False" : "True");
}

static void GridDown(AxControl *s, int b, unsigned shift, int x, int y, void *d)
{
    (void)s, (void)b, (void)shift, (void)d;
    if (x >= g_div - 3 && x <= g_div + 3) {
        g_drag = 1;
        return;
    }
    int i = g_top + y / RH;
    if (i >= nr)
        return;
    choose(i);
    if (is_bool(&R[i]) && x >= g_div + 4 && x < g_div + 18)
        toggle_bool();                      /* the check box itself */
}

static void GridMove(AxControl *s, int b, unsigned shift, int x, int y, void *d)
{
    (void)b, (void)shift, (void)y, (void)d;
    if (!g_drag)
        return;
    g_div = x < 40 ? 40 : x > ax_width(s) - 40 ? ax_width(s) - 40 : x;
    place_editors();
    ax_repaint(s);
}

static void GridUp(AxControl *s, int b, unsigned shift, int x, int y, void *d)
{
    (void)s, (void)b, (void)shift, (void)x, (void)y, (void)d;
    g_drag = 0;
}

/* a double click: an event's handler named (and its code shown), a boolean turned, an enum's next value */
static void GridDbl(AxControl *s, void *d)
{
    (void)s, (void)d;
    if (g_sel < 0 || g_sel >= nr || !obj())
        return;
    struct row *r = &R[g_sel];
    if (r->event) {
        XfmObj *o = obj();
        const char *have = xfm_get(o, r->name);
        char h[160], err[200];
        if (have)
            snprintf(h, sizeof(h), "%s", have);
        else
            designer_handler_name(g_dz, o, r->name, h, sizeof(h));
        designer_set_prop(g_dz, r->name, h, err, sizeof(err));   /* (the code shown, the stub made if new) */
    } else if (is_bool(r)) {
        toggle_bool();
    } else if (r->p && r->p->type == PT_ENUM) {
        char v[64], e[64];
        shown_value(r, v, sizeof(v));
        int k = dc_enum_value(r->p, v) + 1;
        if (!*dc_enum_name(r->p, k, e, sizeof(e)))
            k = !strcmp(dc_enum_name(r->p, 0, e, sizeof(e)), "-") ? 1 : 0;
        apply(dc_enum_name(r->p, k, e, sizeof(e)));
    }
}

static void ScrollChange(AxControl *s, void *d)
{
    (void)d;
    g_top = ax_position(s);
    place_editors();
    ax_repaint(Grid);
}

/* the mouse wheel over the grid: three rows a notch */
static void GridWheel(AxControl *s, unsigned shift, int lines, int x, int y, int *handled, void *d)
{
    (void)s, (void)x, (void)y, (void)d;
    if (shift & AX_SSHWHEEL)
        return;
    g_top += lines * 3;
    scroll_set();
    place_editors();
    ax_repaint(Grid);
    *handled = 1;
}

static void GridResize(AxControl *s, void *d)
{
    (void)s, (void)d;
    AxControl *e = ax_visible(EdText) ? EdText : ax_visible(EdList) ? EdList : NULL;
    int focus = e && ax_focused(e);
    char *typed = e ? _strdup(ax_text(e)) : NULL;   /* (what is typed and not set yet stays, and the focus) */
    scroll_set();
    place_editors();
    if (typed && ax_visible(e)) {
        g_filling = 1;
        if (strcmp(ax_text(e), typed))
            ax_set_text(e, typed);
        g_filling = 0;
        if (focus)
            ax_set_focus(e);
    }
    free(typed);
}

/* the editors' keys: Return sets, Escape puts the value back, Up and Down go to the row above or below */
static void EdKey(AxControl *s, uint16_t *key, unsigned shift, void *d)
{
    (void)shift, (void)d;
    int scan = *key >> 8;
    if (scan == 0x1C || scan == 0x72) {
        apply(ax_text(s));
        *key = 0;
    } else if (scan == 0x01) {
        place_editors();
        *key = 0;
    } else if ((scan == 0x48 || scan == 0x50) && s == EdText) {
        if (strcmp(ax_text(s), "") || 1)
            apply(ax_text(s));
        choose(g_sel + (scan == 0x48 ? -1 : 1));
        *key = 0;
    }
}

static void EdListSelect(AxControl *s, void *d)
{
    (void)d;
    if (!g_filling)
        apply(ax_text(s));
}

static void EdMoreClick(AxControl *s, void *d)
{
    (void)s, (void)d;
    if (g_sel >= 0 && R[g_sel].p && R[g_sel].p->type == PT_ICON) {
        AxControl *dlg = ax_create(AX_OPENDIALOG, ab_form, "IconDialog");
        ax_set_title(dlg, "Icon");
        ax_set_filter(dlg, "Icons (*.ico)|*.ico");
        char path[AB_PATH] = "";
        if (ax_execute(dlg))
            snprintf(path, sizeof(path), "%s", ax_file_name(dlg));
        ax_free(dlg);
        if (path[0])
            apply(path);
        return;
    }
    if (g_sel < 0 || !R[g_sel].p || R[g_sel].p->type != PT_STRINGS)
        return;
    const PropDef *p = R[g_sel].p;
    char *lines = xfm_strings(obj(), p->name);
    char *edited = dlg_strings(p->name, lines ? lines : "");
    free(lines);
    if (!edited)
        return;
    XfmObj tmp;
    memset(&tmp, 0, sizeof(tmp));
    xfm_set_strings(&tmp, p->name, edited);
    char err[200];
    designer_set_prop(g_dz, p->name, xfm_get(&tmp, p->name), err, sizeof(err));
    xfm_set(&tmp, p->name, NULL);
    free(tmp.props);
    free(edited);
}

/* ---- the component chosen, the tabs, the search -------------------------------------------------------- */

static void instances(XfmObj *o)
{
    char t[160];
    snprintf(t, sizeof(t), "%s: %s", o->name, o->cls);
    ax_items_add(Instance, t);
    for (int i = 0; i < o->nkids; i++)
        instances(o->kids[i]);
}

void inspector_show(Designer *dz, int what)
{
    (void)what;
    g_dz = dz;
    char keep[48] = "";
    if (g_sel >= 0 && g_sel < nr)
        snprintf(keep, sizeof(keep), "%s", R[g_sel].name);
    rows();
    g_filling = 1;
    ax_items_clear(Instance);
    XfmObj *o = obj();
    if (o) {
        instances(designer_root(dz));
        char t[160];
        if (designer_sel_count(dz) == 1)
            snprintf(t, sizeof(t), "%s: %s", o->name, o->cls);
        else
            snprintf(t, sizeof(t), "%d components", designer_sel_count(dz));
        ax_set_item_index(Instance, ax_items_index_of(Instance, t));
    }
    g_filling = 0;
    g_sel = -1;
    for (int i = 0; i < nr && keep[0]; i++)
        if (!strcmp(R[i].name, keep))
            g_sel = i;
    if (g_sel >= 0)
        show_row(g_sel);
    scroll_set();
    place_editors();
    char st[64];
    snprintf(st, sizeof(st), " %s", *ax_text(Find) ? "Filtered" : o ? "All shown" : "");
    ax_set_caption(Status, st);
    ax_repaint(Grid);
}

/* the one that is *at-th in the drop-down's order */
static XfmObj *nth(XfmObj *o, int *at)
{
    if (!(*at)--)
        return o;
    for (int i = 0; i < o->nkids; i++) {
        XfmObj *f = nth(o->kids[i], at);
        if (f)
            return f;
    }
    return NULL;
}

static void InstanceSelect(AxControl *s, void *d)
{
    (void)d;
    if (g_filling || !g_dz)
        return;
    char name[160];
    snprintf(name, sizeof(name), "%s", ax_text(s));
    char *colon = strchr(name, ':');
    if (colon)
        *colon = 0;
    int at = ax_item_index(s);              /* (by its place: a frame's control may have another's name) */
    XfmObj *o = at >= 0 ? nth(designer_root(g_dz), &at) : xfm_find(designer_root(g_dz), name);
    if (o)
        designer_select(g_dz, o, 0);
}

static void TabsChange(AxControl *s, void *d)
{
    (void)d;
    g_events = ax_tab_index(s) == 1;
    g_sel = -1, g_top = 0;
    inspector_show(g_dz, 0);
}

static void FindChange(AxControl *s, void *d)
{
    (void)s, (void)d;
    g_top = 0;
    inspector_show(g_dz, 0);
}

/* a magnifier at the right of a search box's row (the box made after it, also aligned right: left of it) */
AxControl *search_glyph(AxControl *parent, const char *name)
{
    AxControl *img = ax_create(AX_IMAGE, parent, name);
    ax_set_bounds(img, 10000, 0, 20, 22);
    ax_set_align(img, AX_ALRIGHT);
    uint32_t px[256];
    icon_pixels(IC_SEARCH, px);
    ax_set_picture_rgba(img, px, 16, 16);
    ax_set_center(img, 1);
    return img;
}

/* the width both tabs want (AESXCL's: a tab is its text and 16 pixels, 40 at least, the first at 2; and a few to
 * spare, the chosen one standing out) */
static int tabs_want(void)
{
    static const char *const tab[] = { "Properties", "Events" };
    int w = 2 + 6;
    for (int i = 0; i < 2; i++) {
        int t = ax_canvas_text_width(tab[i]) + 16;
        w += t < 40 ? 40 : t;
    }
    return w;
}

enum { FIND_LEAST = 36 };                   /* the search box, at its narrowest */

/* the least width that shows both tabs whole, the search box at its narrowest beside them */
int inspector_least_width(void)
{
    return tabs_want() + FIND_LEAST;
}

/* the Inspector is width wide now (main.c tells: a narrow screen, or the splitter moved; AESXCL has OnResize for
 * forms only): the search box as wide as the tabs leave it, 108 at most; no room for a useful one: its magnifier
 * goes too */
void inspector_width(int width)
{
    int room = width - tabs_want(), icon = room >= 20 + FIND_LEAST, w = room - (icon ? 20 : 0);
    w = w > 108 ? 108 : w < FIND_LEAST ? FIND_LEAST : w;
    if (ax_visible(FindIcon) != icon)
        ax_set_visible(FindIcon, icon);
    if (ax_width(Find) != w)
        ax_set_width(Find, w);
}

/* for the tests: whether the tabs' row shows both tabs whole */
void inspector_trace_tabs(void)
{
    ab_trace("inspector tabs: %s, the search %s", ax_width(Tabs) >= tabs_want() ? "both shown" : "cut off",
             ax_width(Find) == 108 ? "full" : "narrower");
}

void inspector_init(AxControl *client)
{
    Instance = ax_create(AX_COMBOBOX, client, "InspInstance");
    ax_set_style(Instance, AX_CSDROPDOWNLIST);
    ax_set_bounds(Instance, 0, 0, ax_width(client), 24);
    ax_set_align(Instance, AX_ALTOP);
    ax_on_select(Instance, InstanceSelect, NULL);
    AxControl *bar = ax_create(AX_PANEL, client, "InspBar");
    ax_set_bounds(bar, 0, 30, ax_width(client), 26);
    ax_set_align(bar, AX_ALTOP);
    ax_set_bevel_outer(bar, AX_BVNONE);
    FindIcon = search_glyph(bar, "InspFindIcon");
    Find = ax_create(AX_EDIT, bar, "InspFind");
    ax_set_bounds(Find, ax_width(client) - 130, 2, 108, 22);
    ax_set_align(Find, AX_ALRIGHT);
    ax_on_change(Find, FindChange, NULL);
    Tabs = ax_create(AX_TABCONTROL, bar, "InspTabs");
    ax_set_align(Tabs, AX_ALCLIENT);
    ax_set_items_text(Tabs, "Properties\nEvents");
    ax_on_change(Tabs, TabsChange, NULL);
    Status = ax_create(AX_LABEL, client, "InspStatus");
    ax_set_auto_size(Status, 0);
    ax_set_bounds(Status, 0, 20000, ax_width(client), 22);
    ax_set_align(Status, AX_ALBOTTOM);
    GridPanel = ax_create(AX_PANEL, client, "InspGridPanel");
    ax_set_bevel_outer(GridPanel, AX_BVLOWERED);
    ax_set_align(GridPanel, AX_ALCLIENT);
    Scroll = ax_create(AX_SCROLLBAR, GridPanel, "InspScroll");
    ax_set_sb_kind(Scroll, AX_SBVERTICAL);
    ax_set_bounds(Scroll, 1000, 0, 17, 100);
    ax_set_align(Scroll, AX_ALRIGHT);
    ax_on_scroll(Scroll, ScrollChange, NULL);         /* (OnScroll: the user's moves) */
    Grid = ax_create(AX_PAINTBOX, GridPanel, "InspGrid");
    ax_set_align(Grid, AX_ALCLIENT);
    ax_on_paint(Grid, GridPaint, NULL);
    ax_on_mouse_down(Grid, GridDown, NULL);
    ax_on_mouse_move(Grid, GridMove, NULL);
    ax_on_mouse_up(Grid, GridUp, NULL);
    ax_on_dbl_click(Grid, GridDbl, NULL);
    ax_on_mouse_wheel(GridPanel, GridWheel, NULL);     /* (the editors over the grid pass it to their parent) */
    ax_on_resize(GridPanel, GridResize, NULL);
    /* the editors, over the grid (made after it: on top) */
    EdText = ax_create(AX_EDIT, GridPanel, "InspEdit");
    ax_on_key_down(EdText, EdKey, NULL);
    EdList = ax_create(AX_COMBOBOX, GridPanel, "InspList");
    ax_on_key_down(EdList, EdKey, NULL);
    ax_on_select(EdList, EdListSelect, NULL);
    EdMore = ax_create(AX_BUTTON, GridPanel, "InspMore");
    ax_set_caption(EdMore, "...");
    ax_on_click(EdMore, EdMoreClick, NULL);
    hide_editors();
    inspector_show(NULL, 0);
}

/* ---- for the tests: a row chosen and a value typed into its editor, as a user does; a row as text ----------- */

int inspector_set(const char *prop, const char *value)
{
    int ev = dc_is_event(prop);
    if (g_events != ev) {
        ax_set_tab_index(Tabs, ev);
        g_events = ev;
        g_sel = -1;
        inspector_show(g_dz, 0);
    }
    for (int i = 0; i < nr; i++)
        if (!strcmp(R[i].name, prop)) {
            choose(i);
            apply(value);
            return 0;
        }
    return -1;
}

const char *inspector_line(const char *prop)
{
    static char t[500];
    int ev = dc_is_event(prop);
    if (g_events != ev) {
        ax_set_tab_index(Tabs, ev);
        g_events = ev;
        inspector_show(g_dz, 0);
    }
    for (int i = 0; i < nr; i++)
        if (!strcmp(R[i].name, prop)) {
            char v[400];
            shown_value(&R[i], v, sizeof(v));
            snprintf(t, sizeof(t), "%s = %s", prop, v);
            return t;
        }
    return "";
}
