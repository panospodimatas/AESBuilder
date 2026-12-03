/* AESBuilder: the form designer's panes -- the Structure view (the form's components as a tree), the Object
 * Inspector (Properties and Events: a list of "name = value", the chosen one's value below it to change) and the
 * Tool Palette (the components by page: a click chooses the one to drop, a double click drops it).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab.h"
#include "designer.h"

static AxControl *Structure, *InspTitle, *InspPages, *PropList, *EventList, *ValueBox, *ValueMore, *Palette;
static Designer *g_dz;
static XfmObj **g_nodes;            /* the Structure's lines' objects */
static int g_nnodes;
static const PropDef *g_props[96];  /* the Properties' lines */
static int g_nprops;
static char g_events[48][40];       /* the Events' lines */
static int g_nevents;
static const char *g_pal[64];       /* the Palette's lines' classes (NULL: a page's title) */
static int g_npal;

/* ---- the Structure view ------------------------------------------------------------------------------------ */

static void structure_add(XfmObj *o, int depth)
{
    char t[200];
    snprintf(t, sizeof(t), "%*s%s: %s", depth * 3, "", o->name, o->cls);
    g_nodes = realloc(g_nodes, (size_t)(g_nnodes + 1) * sizeof(*g_nodes));
    g_nodes[g_nnodes++] = o;
    ax_items_add(Structure, t);
    for (int i = 0; i < o->nkids; i++)
        structure_add(o->kids[i], depth + 1);
}

static void structure_fill(void)
{
    ax_items_clear(Structure);
    g_nnodes = 0;
    if (g_dz)
        structure_add(designer_root(g_dz), 0);
}

static void structure_mark(void)
{
    int at = -1;
    if (g_dz && designer_sel_count(g_dz) == 1)
        for (int i = 0; i < g_nnodes; i++)
            if (g_nodes[i] == designer_sel(g_dz, 0))
                at = i;
    if (ax_item_index(Structure) != at)
        ax_set_item_index(Structure, at);
}

static void StructureClick(AxControl *s, void *d)
{
    (void)d;
    int i = ax_item_index(s);
    if (g_dz && i >= 0 && i < g_nnodes)
        designer_select(g_dz, g_nodes[i], 0);
}

/* ---- the Object Inspector ---------------------------------------------------------------------------------- */

/* a property's value as the Inspector shows it */
static void shown_value(const XfmObj *o, const PropDef *p, char *out, size_t n)
{
    const char *v = xfm_get(o, p->name);
    if (!v)
        v = p->def ? p->def : "";
    if (p->type == PT_STRINGS) {
        snprintf(out, n, "(TStrings)");
    } else if (p->type == PT_STR || p->type == PT_CHAR) {
        char *s = xfm_unquote(v);
        snprintf(out, n, "%s", s ? s : "");
        free(s);
    } else {
        snprintf(out, n, "%s", v);
    }
}

struct fill_ctx {
    const XfmObj *o;
};

static void prop_line(const PropDef *p, void *data)
{
    struct fill_ctx *f = data;
    if (g_nprops >= 96)
        return;
    char v[200], t[300];
    shown_value(f->o, p, v, sizeof(v));
    snprintf(t, sizeof(t), "%s = %s", p->name, v);
    g_props[g_nprops++] = p;
    ax_items_add(PropList, t);
}

static int current_prop(void)
{
    return ax_tab_index(InspPages) == 0 ? ax_item_index(PropList) : -1;
}

static void value_show(void)
{
    ax_items_clear(ValueBox);
    ax_set_enabled(ValueMore, 0);
    ax_set_text(ValueBox, "");
    if (!g_dz || !designer_sel_count(g_dz))
        return;
    XfmObj *o = designer_sel(g_dz, 0);
    if (ax_tab_index(InspPages) == 1) {
        int i = ax_item_index(EventList);
        if (i > 0) {
            const char *h = xfm_get(o, g_events[i]);
            ax_set_text(ValueBox, h ? h : "");
        }
        return;
    }
    int i = current_prop();
    if (i == 0) {                           /* Name */
        ax_set_text(ValueBox, designer_sel_count(g_dz) == 1 ? o->name : "");
        return;
    }
    if (i < 1 || i > g_nprops)
        return;
    const PropDef *p = g_props[i - 1];
    char v[400];
    shown_value(o, p, v, sizeof(v));
    if (p->type == PT_ENUM) {
        char e[64];
        for (int k = 0; *dc_enum_name(p, k, e, sizeof(e)) || k == 0; k++)
            if (e[0] && strcmp(e, "-"))
                ax_items_add(ValueBox, e);
    } else if (p->type == PT_BOOL) {
        ax_items_add(ValueBox, "False");
        ax_items_add(ValueBox, "True");
    }
    ax_set_enabled(ValueMore, p->type == PT_STRINGS);
    ax_set_text(ValueBox, v);
}

static void inspector_fill(void)
{
    int pi = ax_item_index(PropList), ei = ax_item_index(EventList);
    ax_items_clear(PropList);
    ax_items_clear(EventList);
    g_nprops = g_nevents = 0;
    if (!g_dz) {
        ax_set_caption(InspTitle, " (no form)");
        value_show();
        return;
    }
    XfmObj *o = designer_sel(g_dz, 0);
    const ClassDef *cd = designer_class(o);
    char t[200];
    if (designer_sel_count(g_dz) > 1)
        snprintf(t, sizeof(t), " %d components", designer_sel_count(g_dz));
    else
        snprintf(t, sizeof(t), " %s: %s", o->name, o->cls);
    ax_set_caption(InspTitle, t);
    snprintf(t, sizeof(t), "Name = %s", designer_sel_count(g_dz) == 1 ? o->name : "");
    ax_items_add(PropList, t);
    if (cd) {
        struct fill_ctx f = { o };
        dc_props(cd, prop_line, &f);
        ax_items_add(EventList, "(the default event: double click the control)");
        g_events[g_nevents++][0] = 0;
        for (const char *s = cd->events; s && *s && g_nevents < 48;) {
            size_t k = strcspn(s, " ");
            snprintf(g_events[g_nevents], sizeof(g_events[0]), "%.*s", (int)k, s);
            const char *h = xfm_get(o, g_events[g_nevents]);
            snprintf(t, sizeof(t), "%s = %s", g_events[g_nevents], h ? h : "");
            ax_items_add(EventList, t);
            g_nevents++;
            s += k;
            while (*s == ' ')
                s++;
        }
    }
    if (pi >= 0 && pi < ax_items_count(PropList))
        ax_set_item_index(PropList, pi);
    if (ei >= 0 && ei < ax_items_count(EventList))
        ax_set_item_index(EventList, ei);
    value_show();
}

/* the value typed or chosen, set: as the .xfm writes it */
static void apply_value(void)
{
    if (!g_dz)
        return;
    const char *v = ax_text(ValueBox);
    char err[200] = "", *raw = NULL;
    int r;
    if (ax_tab_index(InspPages) == 1) {
        int i = ax_item_index(EventList);
        if (i < 1)
            return;
        r = designer_set_prop(g_dz, g_events[i], *v ? v : NULL, err, sizeof(err));
    } else {
        int i = current_prop();
        if (i < 0)
            return;
        if (i == 0) {
            r = designer_set_prop(g_dz, "Name", v, err, sizeof(err));
        } else {
            const PropDef *p = g_props[i - 1];
            if (p->type == PT_STRINGS)
                return;
            if (p->type == PT_STR)
                raw = xfm_quote(v);
            else if (p->type == PT_CHAR)
                raw = *v ? xfm_quote(v) : _strdup("#0");    /* (its first character; xfm_quote keeps all) */
            else if (*v)
                raw = _strdup(v);
            r = designer_set_prop(g_dz, p->name, raw, err, sizeof(err));
            free(raw);
        }
    }
    if (r) {
        ab_status(err);
        ab_trace("inspector: %s", err);
    }
}

static void ValueKey(AxControl *s, uint32_t *ch, void *d)
{
    (void)s, (void)d;
    if (*ch == 13) {
        apply_value();
        *ch = 0;
    }
}

static void ValueSelect(AxControl *s, void *d)
{
    (void)s, (void)d;
    apply_value();
}

static void ListClick(AxControl *s, void *d)
{
    (void)s, (void)d;
    value_show();
}

static void EventDbl(AxControl *s, void *d)
{
    (void)d;
    int i = ax_item_index(s);
    if (!g_dz || i < 1 || designer_sel_count(g_dz) != 1)
        return;
    XfmObj *o = designer_sel(g_dz, 0);
    if (xfm_get(o, g_events[i]))
        return;
    char h[160], err[200];
    snprintf(h, sizeof(h), "%s%s", o->parent ? o->name : "Form", g_events[i] + 2);
    designer_set_prop(g_dz, g_events[i], h, err, sizeof(err));
}

static void MoreClick(AxControl *s, void *d)
{
    (void)s, (void)d;
    int i = current_prop();
    if (!g_dz || i < 1 || g_props[i - 1]->type != PT_STRINGS)
        return;
    const PropDef *p = g_props[i - 1];
    char *lines = xfm_strings(designer_sel(g_dz, 0), p->name);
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

/* ---- the Tool Palette -------------------------------------------------------------------------------------- */

static void palette_fill(void)
{
    static const char *pages[] = { "Standard", "Additional", "Win32", "System", "Dialogs", "AESXCL" };
    ax_items_clear(Palette);
    g_npal = 0;
    for (size_t p = 0; p < sizeof(pages) / sizeof(pages[0]); p++) {
        char t[64];
        snprintf(t, sizeof(t), "%s", pages[p]);
        ax_items_add(Palette, t);
        g_pal[g_npal++] = NULL;
        for (int i = 0; i < dc_count && g_npal < 64; i++)
            if (dc_classes[i].page && !strcmp(dc_classes[i].page, pages[p])) {
                snprintf(t, sizeof(t), "      %s", dc_classes[i].cls);
                ax_items_add(Palette, t);
                g_pal[g_npal++] = dc_classes[i].cls;
            }
    }
}

static void PaletteClick(AxControl *s, void *d)
{
    (void)d;
    int i = ax_item_index(s);
    const char *cls = i >= 0 && i < g_npal ? g_pal[i] : NULL;
    designer_set_tool(cls && designer_tool() && !strcmp(cls, designer_tool()) ? NULL : cls);
}

static void PaletteDbl(AxControl *s, void *d)
{
    (void)d;
    int i = ax_item_index(s);
    const char *cls = i >= 0 && i < g_npal ? g_pal[i] : NULL;
    if (!g_dz || !cls)
        return;
    designer_set_tool(NULL);
    XfmObj *into = designer_sel(g_dz, 0);
    const ClassDef *cd = into ? designer_class(into) : NULL;
    if (!cd || !cd->container)
        into = into && into->parent ? into->parent : designer_root(g_dz);
    static int step;
    step = (step + 1) % 8;
    designer_drop(g_dz, cls, into, 8 + step * 8, 8 + step * 8, 0, 0);
}

/* ---- the panes ----------------------------------------------------------------------------------------------- */

void panes_tool_changed(void)
{
    const char *t = designer_tool();
    int at = -1;
    for (int i = 0; t && i < g_npal; i++)
        if (g_pal[i] && !strcmp(g_pal[i], t))
            at = i;
    if (ax_item_index(Palette) != at)
        ax_set_item_index(Palette, at);
}

void panes_show(Designer *dz, int what)
{
    ax_begin_update(ab_form);               /* the lists filled, painted once */
    if (dz != g_dz) {
        g_dz = dz;
        what = DZ_MODEL | DZ_SELECTION;
    }
    if (what & DZ_MODEL)
        structure_fill();
    if (what & (DZ_MODEL | DZ_SELECTION)) {
        structure_mark();
        inspector_fill();
    }
    ax_end_update(ab_form);
}

static AxControl *label(AxControl *parent, const char *name, const char *caption)
{
    AxControl *l = ax_create(AX_LABEL, parent, name);
    ax_set_align(l, AX_ALTOP);
    ax_set_auto_size(l, 0);
    ax_set_height(l, 22);
    ax_set_caption(l, caption);
    return l;
}

void panes_init(AxControl *left, AxControl *right_bottom)
{
    /* the left: the Structure over the Object Inspector */
    label(left, "StructureLabel", " Structure");
    Structure = ax_create(AX_LISTBOX, left, "Structure");
    ax_set_align(Structure, AX_ALTOP);
    ax_set_bounds(Structure, 0, 30, 100, 150);
    ax_on_click(Structure, StructureClick, NULL);
    AxControl *sp = ax_create(AX_SPLITTER, left, "StructureSplitter");
    ax_set_align(sp, AX_ALTOP);
    ax_set_bounds(sp, 0, 200, 100, 5);
    InspTitle = label(left, "InspTitle", " (no form)");
    ax_set_top(InspTitle, 210);
    AxControl *bottom = ax_create(AX_PANEL, left, "InspValuePanel");
    ax_set_bounds(bottom, 0, 0, ax_width(left), 34);     /* (its width first: the anchors below measure from it) */
    ax_set_align(bottom, AX_ALBOTTOM);
    ax_set_bevel_outer(bottom, AX_BVNONE);
    ValueBox = ax_create(AX_COMBOBOX, bottom, "InspValue");
    ax_set_bounds(ValueBox, 2, 5, ax_width(left) - 38, 24);
    ax_set_anchors(ValueBox, AX_AKLEFT | AX_AKTOP | AX_AKRIGHT);
    ax_on_key_press(ValueBox, ValueKey, NULL);
    ax_on_select(ValueBox, ValueSelect, NULL);
    ValueMore = ax_create(AX_BUTTON, bottom, "InspMore");
    ax_set_caption(ValueMore, "...");
    ax_set_bounds(ValueMore, ax_width(left) - 32, 5, 30, 24);
    ax_set_anchors(ValueMore, AX_AKTOP | AX_AKRIGHT);
    ax_on_click(ValueMore, MoreClick, NULL);
    InspPages = ax_create(AX_PAGECONTROL, left, "InspPages");
    ax_set_align(InspPages, AX_ALCLIENT);
    AxControl *ps = ax_create(AX_TABSHEET, InspPages, "InspProperties");
    ax_set_caption(ps, "Properties");
    PropList = ax_create(AX_LISTBOX, ps, "PropList");
    ax_set_align(PropList, AX_ALCLIENT);
    ax_on_click(PropList, ListClick, NULL);
    AxControl *es = ax_create(AX_TABSHEET, InspPages, "InspEvents");
    ax_set_caption(es, "Events");
    EventList = ax_create(AX_LISTBOX, es, "EventList");
    ax_set_align(EventList, AX_ALCLIENT);
    ax_on_click(EventList, ListClick, NULL);
    ax_on_dbl_click(EventList, EventDbl, NULL);
    ax_on_change(InspPages, ListClick, NULL);
    /* the right's lower part: the Tool Palette */
    label(right_bottom, "PaletteLabel", " Tool Palette");
    Palette = ax_create(AX_LISTBOX, right_bottom, "Palette");
    ax_set_align(Palette, AX_ALCLIENT);
    ax_on_click(Palette, PaletteClick, NULL);
    ax_on_dbl_click(Palette, PaletteDbl, NULL);
    palette_fill();
    inspector_fill();
}

/* for the tests: a property chosen in the Inspector and a value typed (as a user does) */
int panes_inspect(const char *prop, const char *value)
{
    int events = !strncmp(prop, "On", 2);
    ax_set_tab_index(InspPages, events);
    AxControl *list = events ? EventList : PropList;
    for (int i = 0; i < ax_items_count(list); i++) {
        const char *t = ax_item(list, i);
        size_t n = strlen(prop);
        if (!strncmp(t, prop, n) && t[n] == ' ') {
            ax_set_item_index(list, i);
            value_show();
            ax_set_text(ValueBox, value);
            apply_value();
            return 0;
        }
    }
    return -1;
}

int panes_palette(const char *cls, int dbl)
{
    for (int i = 0; i < g_npal; i++)
        if (g_pal[i] && !strcmp(g_pal[i], cls)) {
            ax_set_item_index(Palette, i);
            if (dbl)
                PaletteDbl(Palette, NULL);
            else
                PaletteClick(Palette, NULL);
            return 0;
        }
    return -1;
}

const char *panes_inspector_line(const char *prop)
{
    AxControl *list = !strncmp(prop, "On", 2) ? EventList : PropList;
    for (int i = 0; i < ax_items_count(list); i++) {
        const char *t = ax_item(list, i);
        size_t n = strlen(prop);
        if (!strncmp(t, prop, n) && t[n] == ' ')
            return t;
    }
    return "";
}
