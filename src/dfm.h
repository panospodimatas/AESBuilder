/* AESBuilder: forms as Delphi's text .dfm files -- objects, their properties as written, their children.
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
#ifndef DFM_H
#define DFM_H

#include <stddef.h>

typedef struct DfmProp {
    char *name;
    char *value;                    /* its text; lines after the first without their indent */
} DfmProp;

typedef struct DfmObj {
    char name[64];
    char cls[64];
    int inherited;                  /* "inherited" (an inherited form's), else "object" */
    DfmProp *props;
    int nprops;
    struct DfmObj **kids;
    int nkids;
    struct DfmObj *parent;
} DfmObj;

DfmObj *dfm_read(const char *text, char *err, size_t nerr);    /* NULL: err says where */
char *dfm_write(const DfmObj *o);           /* malloc'd, CR LF lines */
DfmObj *dfm_load(const char *path, char *err, size_t nerr);
int dfm_save(const DfmObj *o, const char *path);

DfmObj *dfm_new(const char *cls, const char *name);
void dfm_free(DfmObj *o);
DfmObj *dfm_clone(const DfmObj *o);
void dfm_add(DfmObj *parent, DfmObj *kid, int at);     /* at -1: last */
void dfm_detach(DfmObj *o);
int dfm_index(const DfmObj *o);             /* among its parent's */
DfmObj *dfm_find(DfmObj *root, const char *name);
void dfm_unique_name(DfmObj *root, const char *cls, char *out, size_t n);  /* TButton -> Button1, Button2 ... */

const char *dfm_get(const DfmObj *o, const char *name);       /* the value's text; NULL not there */
void dfm_set(DfmObj *o, const char *name, const char *value);  /* NULL: removed */
int dfm_int(const DfmObj *o, const char *name, int def);
int dfm_bool(const DfmObj *o, const char *name, int def);
char *dfm_string(const DfmObj *o, const char *name);           /* a string's text, decoded (UTF-8), malloc'd; NULL none */
void dfm_set_int(DfmObj *o, const char *name, int v);
void dfm_set_string(DfmObj *o, const char *name, const char *utf8);
char *dfm_strings(const DfmObj *o, const char *name);          /* a list of strings ("Items.Strings"): lines, malloc'd */
void dfm_set_strings(DfmObj *o, const char *name, const char *lines);   /* "" or NULL: removed */

char *dfm_quote(const char *utf8);          /* 'text' as Delphi writes it (#nnn for the rest), malloc'd */
char *dfm_unquote(const char *value);       /* 'a''b' + #13#10 + 'c' -> UTF-8, malloc'd; NULL not a string */

#endif
