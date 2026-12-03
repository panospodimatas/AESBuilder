/* AESBuilder: the form designer -- a .dfm's form shown as the real AESXCL controls on a page, a paint box over
 * them taking the mouse and the keys (select, move, size, drop, delete) and drawing the selection's grips.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef DESIGNER_H
#define DESIGNER_H

#include "aesxcl.h"
#include "dfm.h"
#include "dclass.h"

typedef struct Designer Designer;

/* what changed, for the Object Inspector and the Structure view */
enum { DZ_SELECTION = 1, DZ_MODEL = 2, DZ_TOOL = 4 };
void designer_listen(void (*fn)(Designer *dz, int what));

Designer *designer_create(AxControl *sheet, const char *path, char *err, size_t nerr);
void designer_free(Designer *dz);
int designer_save(Designer *dz, const char *path);     /* 0 done */
int designer_modified(const Designer *dz);
char *designer_text(const Designer *dz);               /* the .dfm's text, malloc'd */
DfmObj *designer_root(const Designer *dz);

int designer_sel_count(const Designer *dz);
DfmObj *designer_sel(const Designer *dz, int i);
void designer_select(Designer *dz, DfmObj *o, int add);         /* NULL: the form */
const ClassDef *designer_class(const DfmObj *o);       /* the root: TForm's; NULL a class not known */

/* the palette's tool: the class the next click drops (NULL: the arrow) */
void designer_set_tool(const char *cls);
const char *designer_tool(void);

/* the selected objects' property: text as the .dfm writes it (NULL: its default); "Name" renames (one) */
int designer_set_prop(Designer *dz, const char *name, const char *value, char *err, size_t nerr);
DfmObj *designer_drop(Designer *dz, const char *cls, DfmObj *parent, int x, int y, int w, int h);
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
