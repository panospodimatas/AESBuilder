/* AESBuilder: the IDE's panes, as C++Builder docks them -- each a title bar (its name, a close button) over its
 * client; closed, it hides with its splitter, and the View menu shows it again.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <string.h>
#include "ab.h"
#include "icons.h"

struct pane {
    char name[32];
    AxControl *outer, *splitter, *title;
    int align;
};

static AxControl *g_floor;          /* what bottom panes go above (the status bar) */

void dock_set_floor(AxControl *c) { g_floor = c; }

static struct pane P[12];
static int np;

static struct pane *find(const char *name)
{
    for (int i = 0; i < np; i++)
        if (!strcmp(P[i].name, name))
            return &P[i];
    return NULL;
}

void dock_show(const char *name, int on)
{
    struct pane *p = find(name);
    if (!p || ax_visible(p->outer) == (on != 0))
        return;
    ax_begin_update(ab_form);
    if (on && p->align == AX_ALBOTTOM && g_floor) {
        /* (bottom ones are laid out by their tops: just above the floor, whose top is now its real place) */
        ax_set_top(p->outer, ax_top(g_floor) - 1);
        if (p->splitter)
            ax_set_top(p->splitter, ax_top(g_floor) - 2);
    }
    ax_set_visible(p->outer, on);
    if (p->splitter)
        ax_set_visible(p->splitter, on);
    ax_end_update(ab_form);
    ab_trace("pane: %s %s", name, on ? "shown" : "closed");
}

int dock_shown(const char *name)
{
    struct pane *p = find(name);
    return p && ax_visible(p->outer);
}

void dock_set_title(const char *name, const char *title)
{
    struct pane *p = find(name);
    if (p && strcmp(ax_caption(p->title), title))
        ax_set_caption(p->title, title);
}

static void CloseClick(AxControl *s, void *data)
{
    (void)s;
    dock_show(((struct pane *)data)->name, 0);
}

/* a pane: its outer panel aligned in parent (size: its width or height), a splitter beside it when asked; its
 * client returned (what the pane holds goes there) */
AxControl *dock_pane(AxControl *parent, const char *name, const char *title, int align, int size, int splitter)
{
    struct pane *p = &P[np++];
    snprintf(p->name, sizeof(p->name), "%s", name);
    p->align = align;
    char n[64];
    snprintf(n, sizeof(n), "%sPane", name);
    p->outer = ax_create(AX_PANEL, parent, n);
    ax_set_bevel_outer(p->outer, AX_BVNONE);
    /* (the place among its neighbours: aligned ones are laid out by their left or top) */
    if (align == AX_ALTOP || align == AX_ALBOTTOM)
        ax_set_bounds(p->outer, 0, align == AX_ALBOTTOM ? 20000 + np : np * 10, 100, size);
    else
        ax_set_bounds(p->outer, align == AX_ALRIGHT ? 20000 + np : np * 10, 0, size, 100);
    ax_set_align(p->outer, align);
    snprintf(n, sizeof(n), "%sHead", name);
    AxControl *head = ax_create(AX_PANEL, p->outer, n);
    ax_set_bounds(head, 0, 0, size, 26);
    ax_set_align(head, AX_ALTOP);
    ax_set_bevel_outer(head, AX_BVNONE);
    snprintf(n, sizeof(n), "%sClose", name);
    AxControl *close = ax_create(AX_SPEEDBUTTON, head, n);
    ax_set_bounds(close, size - 24, 3, 20, 20);
    ax_set_align(close, AX_ALRIGHT);
    ax_set_flat(close, 1);
    uint32_t px[256];
    icon_pixels(IC_CLOSE, px);
    ax_set_glyph_rgba(close, px, 16, 16);
    ax_on_click(close, CloseClick, p);
    snprintf(n, sizeof(n), "%sTitle", name);
    p->title = ax_create(AX_LABEL, head, n);
    ax_set_auto_size(p->title, 0);
    ax_set_bounds(p->title, 0, 0, size - 24, 26);
    ax_set_align(p->title, AX_ALCLIENT);
    ax_set_caption(p->title, title);
    if (splitter) {
        snprintf(n, sizeof(n), "%sSplitter", name);
        p->splitter = ax_create(AX_SPLITTER, parent, n);
        if (align == AX_ALTOP || align == AX_ALBOTTOM)
            ax_set_bounds(p->splitter, 0, align == AX_ALBOTTOM ? 19999 + np : np * 10 + 5, 100, 5);
        else
            ax_set_bounds(p->splitter, align == AX_ALRIGHT ? 19999 + np : np * 10 + 5, 0, 5, 100);
        ax_set_align(p->splitter, align);
    }
    snprintf(n, sizeof(n), "%sClient", name);
    AxControl *client = ax_create(AX_PANEL, p->outer, n);
    ax_set_bevel_outer(client, AX_BVNONE);
    ax_set_align(client, AX_ALCLIENT);
    return client;
}
