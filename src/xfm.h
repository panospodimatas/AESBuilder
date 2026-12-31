/* AESBuilder: forms as .xfm files, in Delphi's text form format (its .dfm files' text, which AESBuilder also
 * opens) -- objects, their properties as written, their children.
 *     object Form1: TForm1
 *       Caption = 'Form1'
 *       ClientWidth = 400
 *       object Button1: TButton
 *         Left = 8
 *         Items.Strings = (
 *           'One'
 *           'Two')
 *       end
 *     end
 * A property's value is kept as its text (a number, a string, an identifier, a set, a list, binary data, a
 * collection), so what AESBuilder does not know comes back as it was read.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef XFM_H
#define XFM_H

#include <stddef.h>

typedef struct XfmProp {
    char *name;
    char *value;                    /* its text; lines after the first without their indent */
} XfmProp;

typedef struct XfmObj {
    char name[64];
    char cls[64];
    int inherited;                  /* 1 "inherited" (an inherited form's, a frame's own control), 2 "inline" (a frame on a
                                     * form), 0 "object" */
    int place;                      /* an inherited one's place among its parent's ("inherited Edit1: TEdit [2]"), -1 none */
    XfmProp *props;
    int nprops;
    struct XfmObj **kids;
    int nkids;
    struct XfmObj *parent;
} XfmObj;

XfmObj *xfm_read(const char *text, char *err, size_t nerr);    /* NULL: err says where */
char *xfm_write(const XfmObj *o);           /* malloc'd, CR LF lines */
XfmObj *xfm_load(const char *path, char *err, size_t nerr);
int xfm_save(const XfmObj *o, const char *path);

XfmObj *xfm_new(const char *cls, const char *name);
void xfm_free(XfmObj *o);
XfmObj *xfm_clone(const XfmObj *o);
void xfm_add(XfmObj *parent, XfmObj *kid, int at);     /* at -1: last */
void xfm_detach(XfmObj *o);
int xfm_index(const XfmObj *o);             /* among its parent's */
XfmObj *xfm_find(XfmObj *root, const char *name);
int xfm_of_frame(const XfmObj *o);          /* a control of a frame on the form (inherited, in an inline one): its name is the
                                             * frame's, and so is whether it is there */
int xfm_from_base(const XfmObj *o);         /* a control the form has from elsewhere: a frame's, or the form's this one comes
                                             * from ("inherited"): not renamed, not deleted, no field of this form's */
XfmObj *xfm_find_own(XfmObj *root, const char *name);  /* the form's own of that name, no frame's */
void xfm_unique_name(XfmObj *root, const char *cls, char *out, size_t n);  /* TButton -> Button1, Button2 ... */

const char *xfm_get(const XfmObj *o, const char *name);       /* the value's text; NULL not there */
void xfm_set(XfmObj *o, const char *name, const char *value);  /* NULL: removed */
int xfm_int(const XfmObj *o, const char *name, int def);
int xfm_bool(const XfmObj *o, const char *name, int def);
char *xfm_string(const XfmObj *o, const char *name);           /* a string's text, decoded (UTF-8), malloc'd; NULL none */
void xfm_set_int(XfmObj *o, const char *name, int v);
void xfm_set_string(XfmObj *o, const char *name, const char *utf8);
char *xfm_strings(const XfmObj *o, const char *name);          /* a list of strings ("Items.Strings"): lines, malloc'd */
void xfm_set_strings(XfmObj *o, const char *name, const char *lines);   /* "" or NULL: removed */

char *xfm_quote(const char *utf8);          /* 'text' as Delphi writes it (#nnn for the rest), malloc'd */
char *xfm_unquote(const char *value);       /* 'a''b' + #13#10 + 'c' -> UTF-8, malloc'd; NULL not a string */

#endif
