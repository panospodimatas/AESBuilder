/* AESBuilder: the form designer -- a .xfm's form shown as the real AESXCL controls on a page, a paint box over
 * them taking the mouse and the keys (select, move, size, drop, delete) and drawing the selection's grips.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef DESIGNER_H
#define DESIGNER_H

#include "aesxcl.h"
#include "xfm.h"
#include "dclass.h"

typedef struct Designer Designer;

/* what changed, for the Object Inspector and the Structure view */
enum { DZ_SELECTION = 1, DZ_MODEL = 2, DZ_TOOL = 4 };
void designer_listen(void (*fn)(Designer *dz, int what));
/* a handler named (a double click, the Events): its code wanted (event "OnClick", handler "Button1Click") */
void designer_on_handler(void (*fn)(Designer *dz, const char *event, const char *handler));
/* a new handler's name for o's event; the namer gives the language's (1 named), else Delphi's Button1Click */
AxControl *designer_live(const Designer *dz, const XfmObj *o);    /* (tests) o's control on the surface */
void designer_on_name(int (*fn)(Designer *dz, const XfmObj *o, const char *event, char *out, size_t n));
void designer_handler_name(Designer *dz, const XfmObj *o, const char *event, char *out, size_t n);
const char *designer_path(const Designer *dz);

Designer *designer_create(AxControl *sheet, const char *path, char *err, size_t nerr);
void designer_free(Designer *dz);
void designer_set_shown(Designer *dz, int on);    /* its view on its page (a unit's Design tab) */
int designer_save(Designer *dz, const char *path);     /* 0 done */
int designer_modified(const Designer *dz);
char *designer_text(const Designer *dz);               /* the .xfm's text, malloc'd */
XfmObj *designer_root(const Designer *dz);

int designer_sel_count(const Designer *dz);
XfmObj *designer_sel(const Designer *dz, int i);
void designer_select(Designer *dz, XfmObj *o, int add);         /* NULL: the form */
int designer_line_ends(const XfmObj *o, int e[4]);     /* a TLine's X1, Y1, X2, Y2; 0: o is no line */
const ClassDef *designer_class(const XfmObj *o);       /* the root: TForm's; NULL a class not known */

/* the palette's tool: the class the next click drops (NULL: the arrow) */
void designer_set_tool(const char *cls);
const char *designer_tool(void);

/* the selected objects' property: text as the .xfm writes it (NULL: its default); "Name" renames (one) */
int designer_set_prop(Designer *dz, const char *name, const char *value, char *err, size_t nerr);
/* (w, h 0: the class's own size; a TLine's from its first end to its second, either sign) */
XfmObj *designer_drop(Designer *dz, const char *cls, XfmObj *parent, int x, int y, int w, int h);
void designer_delete(Designer *dz);
void designer_undo(Designer *dz);
void designer_redo(Designer *dz);
int designer_can_undo(const Designer *dz);
int designer_can_redo(const Designer *dz);
void designer_copy(Designer *dz);
void designer_cut(Designer *dz);
void designer_paste(Designer *dz);
void designer_select_all(Designer *dz);
void designer_new_page(Designer *dz);                  /* a TTabSheet on the selected page control */

/* the mouse and the keys, in the form's client coordinates (the tests call these; the paint box does too) */
enum { DZM_DOWN, DZM_MOVE, DZM_UP };
void designer_mouse(Designer *dz, int ev, int x, int y, unsigned shift);
int designer_key(Designer *dz, unsigned scan, unsigned shift);  /* 1 taken */
void designer_dbl_click(Designer *dz);
void designer_overlay_pos(const Designer *dz, int *x, int *y);  /* where the form's client is in the IDE's window */

#endif
