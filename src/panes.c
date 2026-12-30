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
#include "icons.h"

static AxControl *Structure, *Palette, *PaletteFind;
static Designer *g_dz;
static XfmObj **g_nodes;            /* the Structure's nodes' objects (each node's data: its index) */
static AxNode *g_tnodes;
static int g_marking;                /* (the Structure's selection set by the designer: not given back) */
static int g_nnodes;
static const char *g_pal[96];       /* the Palette's nodes' classes, by each node's data - 1 (0: a page) */
static int g_npal, g_pal_pascal;     /* (g_pal_pascal: with gxPascal's units' classes) */

/* ---- the Structure view: the form's components as a tree, each with its class's icon --------------------- */

static void structure_add(XfmObj *o, AxNode parent)
{
    AxNode n = ax_node_add(Structure, parent, o->name);
    ax_set_item_image(Structure, n, o->parent ? icon_of_class(o->cls) : IC_FORM);
    g_nodes = realloc(g_nodes, (size_t)(g_nnodes + 1) * sizeof(*g_nodes));
    g_tnodes = realloc(g_tnodes, (size_t)(g_nnodes + 1) * sizeof(*g_tnodes));
    ax_node_set_data(Structure, n, g_nnodes);
    g_nodes[g_nnodes] = o, g_tnodes[g_nnodes] = n;
    g_nnodes++;
    for (int i = 0; i < o->nkids; i++)
        structure_add(o->kids[i], n);
    if (o->nkids)
        ax_node_expand(Structure, n, 1);
}

static void structure_fill(void)
{
    g_marking = 1;
    ax_nodes_clear(Structure);
    g_nnodes = 0;
    if (g_dz)
        structure_add(designer_root(g_dz), -1);
    g_marking = 0;
}

static void structure_mark(void)
{
    AxNode at = -1;
    if (g_dz && designer_sel_count(g_dz) == 1)
        for (int i = 0; i < g_nnodes; i++)
            if (g_nodes[i] == designer_sel(g_dz, 0))
                at = g_tnodes[i];
    if (ax_selected_node(Structure) != at) {
        g_marking = 1;
        ax_node_select(Structure, at);
        g_marking = 0;
    }
}

static void StructureChange(AxControl *s, void *d)
{
    (void)d;
    AxNode n = ax_selected_node(s);
    int i = n >= 0 ? (int)ax_node_data(s, n) : -1;
    if (!g_marking && g_dz && i >= 0 && i < g_nnodes)
        designer_select(g_dz, g_nodes[i], 0);
}
/* ---- the Palette: the components by category, a tree with their icons; the search box keeps those whose
 * name has what is typed ------------------------------------------------------------------------------------ */

/* s has what, its case aside */
static int has_ci(const char *s, const char *what)
{
    size_t n = strlen(what);
    for (; *s; s++)
        if (!_strnicmp(s, what, n))
            return 1;
    return 0;
}

static void palette_fill(void)
{
    static const char *pages[] = { "Standard", "Additional", "Win32", "System", "Dialogs", "Data Controls", "AESXCL" };
    const char *want = PaletteFind ? ax_text(PaletteFind) : "";
    g_marking = 1;
    ax_nodes_clear(Palette);
    g_npal = 0;
    for (size_t p = 0; p < sizeof(pages) / sizeof(pages[0]); p++) {
        AxNode page = -1;
        for (int i = 0; i < dc_count && g_npal < 96; i++) {
            const char *cls = dc_classes[i].cls;
            if (!dc_classes[i].page || strcmp(dc_classes[i].page, pages[p]))
                continue;
            if (dc_classes[i].pascal && !g_pal_pascal)
                continue;                   /* (the form's language has it not) */
            if (*want && !has_ci(cls, want))
                continue;
            if (page < 0) {
                page = ax_node_add(Palette, -1, pages[p]);
                ax_set_item_image(Palette, page, IC_FOLDER);
                ax_node_set_data(Palette, page, 0);
            }
            AxNode n = ax_node_add(Palette, page, cls);
            ax_set_item_image(Palette, n, icon_of_class(cls));
            g_pal[g_npal] = cls;
            ax_node_set_data(Palette, n, ++g_npal);
        }
        if (page >= 0)
            ax_node_expand(Palette, page, 1);
    }
    g_marking = 0;
}

static const char *palette_class(void)
{
    AxNode n = ax_selected_node(Palette);
    int k = n >= 0 ? (int)ax_node_data(Palette, n) : 0;
    return k > 0 && k <= g_npal ? g_pal[k - 1] : NULL;
}

static void PaletteChange(AxControl *s, void *d)
{
    (void)s, (void)d;
    if (!g_marking)
        designer_set_tool(palette_class());
}

static void PaletteDbl(AxControl *s, void *d)
{
    (void)s, (void)d;
    const char *cls = palette_class();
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

static void PaletteFindChange(AxControl *s, void *d)
{
    (void)s, (void)d;
    ax_begin_update(ab_form);
    palette_fill();
    ax_end_update(ab_form);
}
/* ---- the panes ----------------------------------------------------------------------------------------------- */

void panes_tool_changed(void)
{
    const char *t = designer_tool();
    if (t || !palette_class())
        return;
    g_marking = 1;                          /* (the arrow again: no component chosen) */
    ax_node_select(Palette, -1);
    g_marking = 0;
}
void panes_show(Designer *dz, int what)
{
    ax_begin_update(ab_form);               /* the lists filled, painted once */
    if (dz != g_dz) {
        g_dz = dz;
        what = DZ_MODEL | DZ_SELECTION;
    }
    int pascal = g_dz ? pas_unit(designer_path(g_dz)) : project_is_pascal(ab_project);
    if (pascal != g_pal_pascal) {
        g_pal_pascal = pascal;
        palette_fill();
    }
    if (what & DZ_MODEL)
        structure_fill();
    if (what & (DZ_MODEL | DZ_SELECTION)) {
        structure_mark();
        inspector_show(g_dz, what);
    }
    ax_end_update(ab_form);
}

void panes_init(AxControl *structure, AxControl *inspector, AxControl *palette)
{
    Structure = ax_create(AX_TREEVIEW, structure, "Structure");
    ax_set_align(Structure, AX_ALCLIENT);
    ax_set_images(Structure, icons_list(ab_form));
    ax_on_change(Structure, StructureChange, NULL);
    inspector_init(inspector);
    /* the Palette: a search box over the tree */
    AxControl *row = ax_create(AX_PANEL, palette, "PaletteFindRow");
    ax_set_bounds(row, 0, 0, ax_width(palette), 24);
    ax_set_align(row, AX_ALTOP);
    ax_set_bevel_outer(row, AX_BVNONE);
    search_glyph(row, "PaletteFindIcon");
    PaletteFind = ax_create(AX_EDIT, row, "PaletteFind");
    ax_set_align(PaletteFind, AX_ALCLIENT);
    ax_on_change(PaletteFind, PaletteFindChange, NULL);
    Palette = ax_create(AX_TREEVIEW, palette, "Palette");
    ax_set_align(Palette, AX_ALCLIENT);
    ax_set_images(Palette, icons_list(ab_form));
    ax_on_change(Palette, PaletteChange, NULL);
    ax_on_dbl_click(Palette, PaletteDbl, NULL);
    palette_fill();
}
/* for the tests: a property chosen in the Inspector and a value typed (as a user does) */
int panes_inspect(const char *prop, const char *value) { return inspector_set(prop, value); }

int panes_palette(const char *cls, int dbl)
{
    for (int i = 0; i < ax_node_count(Palette, -1); i++) {
        AxNode page = ax_node_child(Palette, -1, i);
        for (int k = 0; k < ax_node_count(Palette, page); k++) {
            AxNode n = ax_node_child(Palette, page, k);
            if (strcmp(ax_node_text(Palette, n), cls))
                continue;
            ax_node_select(Palette, n);     /* (its OnChange chooses the tool) */
            designer_set_tool(cls);
            if (dbl)
                PaletteDbl(Palette, NULL);
            return 0;
        }
    }
    return -1;
}
const char *panes_inspector_line(const char *prop) { return inspector_line(prop); }
