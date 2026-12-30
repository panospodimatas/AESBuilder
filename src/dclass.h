/* AESBuilder: the components the form designer knows -- each VCL class's AESXCL kind, size when dropped, palette
 * page, properties (type, default, how the live control takes it) and events.  (A3e's descriptors, from
 * ncdesc.c, will replace this table.)
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef DCLASS_H
#define DCLASS_H

#include "aesxcl.h"

enum { PT_INT, PT_STR, PT_BOOL, PT_ENUM, PT_SET, PT_STRINGS, PT_CHAR, PT_EVENT,
       PT_COLOR,                        /* a TColor: clRed, clBtnFace ..., or $00BBGGRR (Delphi's order) */
       PT_REF,                          /* another component's name (DataSource1; DataModule1.DataSource1: another unit's) */
       PT_ICON };                       /* an icon file's bytes: { 0000010001... } */

typedef struct PropDef {
    const char *name;
    int type;
    const char *values;             /* an enum's or a set's names, ' ' between ("-": no value of that number); a
                                     * PT_REF's: the classes it may name */
    const char *def;                /* the default, as the .xfm writes it ("" none: nothing written) */
    void (*set_int)(AxControl *c, int v);           /* the live control's setter: numbers, booleans, enums, sets */
    void (*set_str)(AxControl *c, const char *s);   /* strings, lists of strings ('\n' between) */
    const char *c_set;              /* the generated code's setter when it is not the live one (or there is no live
                                     * one: Default, Visible, TabOrder, a timer's Interval, a form's Caption) */
    int member;                     /* set by its name through AESXCL's ax_member_set (Font.*, Color, ParentFont,
                                     * TextHint, WordWrap: A6b), in the designer and in the generated code */
} PropDef;

typedef struct ClassDef {
    const char *cls;                /* "TButton" */
    AxKind kind;                    /* 0: TForm */
    const char *page;               /* the palette's page */
    int w, h;                       /* when dropped */
    int container;                  /* it holds controls (a panel, a group box) */
    int nonvisual;                  /* a component (TTimer): a small box at Left, Top in the designer */
    int focusable;                  /* TabOrder, TabStop */
    const char *text_prop;          /* "Caption", "Text" or NULL: set to the name when dropped */
    const PropDef *props;           /* its own, after the common ones; ends with a NULL name */
    const char *events;             /* "OnClick OnDblClick" */
    int line;                       /* TLine: from X1, Y1 to X2, Y2, no Left, Top, Width, Height; w its length when
                                     * dropped by a click */
    int pascal;                     /* a class of gxPascal's units (Spin, DBCtrls ...), which the other languages have not */
    const char *base;               /* the AESXCL component the designer shows for it, by its class (NULL: its kind's) */
} ClassDef;

extern const ClassDef dc_classes[];
extern const int dc_count;
extern const PropDef dc_common[];   /* Left, Top, Width, Height, Align, Anchors, Enabled, Visible, Hint, Tag */
extern const PropDef dc_focus[];    /* TabOrder, TabStop */
extern const PropDef dc_form[];     /* TForm's */

const ClassDef *dc_find(const char *cls);   /* NULL: not known (a form's own class, TForm1, is TForm's: the root's) */
int dc_enum_value(const PropDef *p, const char *name);     /* its number; -1 not one */
const char *dc_enum_name(const PropDef *p, int v, char *out, size_t n);
int dc_set_value(const PropDef *p, const char *text);      /* "[akLeft, akTop]" -> flags */
int dc_is_event(const char *name);                         /* an event's name: OnClick, a TDBNavigator's BeforeAction */
int dc_is(const char *classes, const char *cls);           /* cls is one of a list of classes, ' ' between */
int dc_color_ok(const char *text);                         /* a colour's text: a cl name, $hex or a number */
/* a by-name property's .xfm text as AESXCL's value (strings unquoted into buf); 0 done */
int dc_member_value(const PropDef *p, const char *text, AxValue *v, char *buf, size_t n);
void dc_apply_member(AxControl *c, const PropDef *p, const char *text);    /* ax_member_set with it */

/* each property a class has, in the Object Inspector's order (by name); fn called for each */
void dc_props(const ClassDef *cd, void (*fn)(const PropDef *p, void *data), void *data);
const PropDef *dc_prop(const ClassDef *cd, const char *name);

#endif
