/* AESBuilder: C from forms -- each Form1.xfm gives, at each build, gen\Form1.h (the form's struct: its components)
 * and gen\Form1_xfm.c (Form1_Create: the controls made, their properties set, the handlers connected); the
 * handlers are the program's, in Form1.c, named Form1_<the .xfm's handler> (Form1_Button1Click: as C++Builder's
 * TForm1::Button1Click).  gen\forms.h and gen\forms_xfm.c: Application_CreateForms, every form made in the
 * project's order (the first is the main form).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef XFMGEN_H
#define XFMGEN_H

#include <stddef.h>
#include "xfm.h"

/* base: the .xfm's name without its folder and extension ("Form1"); header and source malloc'd; 0 done */
int xfmgen(const XfmObj *root, const char *base, char **header, char **source, char *err, size_t nerr);
/* every form's file base (Form1) and form name (its root's), in order: forms.h and forms_xfm.c */
void xfmgen_forms(char **bases, char **forms, int n, char **header, char **source);

/* a handler's C: its function's name, its parameters by its event ("OnClick"), its registration ("ax_on_click") */
void xfmgen_handler_name(const char *form, const char *handler, char *out, size_t n);
const char *xfmgen_params(const char *event);
void xfmgen_register(const char *event, char *out, size_t n);

#endif
