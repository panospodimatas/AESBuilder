/* AESBuilder: C from forms (xfmgen.h).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>
#include "xfmgen.h"
#include "dclass.h"
#include "axcode.h"

/* ---- text ------------------------------------------------------------------------------------------------- */

struct out {
    char *s;
    size_t n, cap;
};

static void say(struct out *o, const char *fmt, ...)
{
    va_list ap;
    for (;;) {
        size_t room = o->cap - o->n;
        va_start(ap, fmt);
        int k = vsnprintf(o->s ? o->s + o->n : NULL, o->s ? room : 0, fmt, ap);
        va_end(ap);
        if (k < 0)
            return;
        if (o->s && (size_t)k < room) {
            o->n += (size_t)k;
            return;
        }
        o->cap = (o->n + (size_t)k + 1) * 2;
        o->s = realloc(o->s, o->cap);
        o->s[o->n] = 0;
    }
}

/* a C string literal of UTF-8 text */
static void c_string(struct out *o, const char *s)
{
    say(o, "\"");
    for (const unsigned char *p = (const unsigned char *)(s ? s : ""); *p; p++) {
        if (*p == '"' || *p == '\\')
            say(o, "\\%c", *p);
        else if (*p == '\n')
            say(o, "\\n");
        else if (*p == '\t')
            say(o, "\\t");
        else if (*p < 32)
            say(o, "\\%03o", *p);
        else
            say(o, "%c", *p);
    }
    say(o, "\"");
}

/* ---- names -------------------------------------------------------------------------------------------------- */

/* the live setters' names, for the code (a property's c_set says otherwise) */
#define F(fn) { (void (*)(void))fn, #fn }
static const struct { void (*fn)(void); const char *name; } setters[] = {
    F(ax_set_align), F(ax_set_anchors), F(ax_set_enabled), F(ax_set_caption), F(ax_set_alignment),
    F(ax_set_auto_size), F(ax_set_text), F(ax_set_read_only), F(ax_set_max_length), F(ax_set_checked),
    F(ax_set_allow_grayed), F(ax_set_state), F(ax_set_bevel_outer), F(ax_set_items_text), F(ax_set_item_index),
    F(ax_set_sorted), F(ax_set_multi_select), F(ax_set_style), F(ax_set_drop_down_count), F(ax_set_scroll_bars),
    F(ax_set_want_returns), F(ax_set_want_tabs), F(ax_set_sb_kind), F(ax_set_min), F(ax_set_max),
    F(ax_set_position), F(ax_set_page_size), F(ax_set_small_change), F(ax_set_large_change), F(ax_set_orientation),
    F(ax_set_frequency), F(ax_set_step), F(ax_set_increment), F(ax_set_wrap), F(ax_set_shape),
    F(ax_set_simple_panel), F(ax_set_simple_text), F(ax_set_col_count), F(ax_set_row_count), F(ax_set_fixed_cols),
    F(ax_set_fixed_rows), F(ax_set_default_col_width), F(ax_set_default_row_height),
};

static const char *setter_name(const PropDef *p)
{
    if (p->c_set)
        return p->c_set;
    void (*fn)(void) = p->set_int ? (void (*)(void))p->set_int : (void (*)(void))p->set_str;
    for (size_t i = 0; fn && i < sizeof(setters) / sizeof(setters[0]); i++)
        if (setters[i].fn == fn)
            return setters[i].name;
    return NULL;
}

/* TCheckListBox -> AX_CHECKLISTBOX */
static void kind_name(const char *cls, char *out, size_t n)
{
    size_t k = (size_t)snprintf(out, n, "AX_");
    for (const char *p = cls + (cls[0] == 'T'); *p && k + 1 < n; p++)
        out[k++] = (char)toupper((unsigned char)*p);
    out[k] = 0;
}

/* an enum's value as AESXCL's constant: csDropDownList -> AX_CSDROPDOWNLIST (the lower-case start is its
 * family); a TBevel's Style is AX_BV*, its Shape AX_SH*, an Orientation AX_HORIZONTAL or AX_VERTICAL */
static void enum_const(const PropDef *p, const char *v, char *out, size_t n)
{
    const char *rest = v;
    while (*rest && islower((unsigned char)*rest))
        rest++;
    char fam[16] = "";
    if (!strcmp(p->name, "Shape"))
        snprintf(fam, sizeof(fam), "SH");
    else if (p->values && !strncmp(p->values, "- bs", 4))
        snprintf(fam, sizeof(fam), "BV");
    else if (strcmp(p->name, "Orientation"))
        for (size_t i = 0; i < (size_t)(rest - v) && i + 1 < sizeof(fam); i++)
            fam[i] = (char)toupper((unsigned char)v[i]), fam[i + 1] = 0;
    size_t k = (size_t)snprintf(out, n, "AX_%s", fam);
    for (const char *s = rest; *s && k + 1 < n; s++)
        out[k++] = (char)toupper((unsigned char)*s);
    out[k] = 0;
}

void xfmgen_handler_name(const char *form, const char *handler, char *out, size_t n)
{
    snprintf(out, n, "%s_%s", form, handler);
}

/* OnKeyPress -> ax_on_key_press */
void xfmgen_register(const char *event, char *out, size_t n)
{
    size_t k = (size_t)snprintf(out, n, "ax_on");
    for (const char *p = event + 2; *p && k + 2 < n; p++) {
        if (isupper((unsigned char)*p))
            out[k++] = '_';
        out[k++] = (char)tolower((unsigned char)*p);
    }
    out[k] = 0;
}

const char *xfmgen_params(const char *event)
{
    if (!strcmp(event, "OnKeyPress"))
        return "(AxControl *Sender, uint32_t *Key, void *data)";
    if (!strcmp(event, "OnKeyDown"))
        return "(AxControl *Sender, uint16_t *Key, unsigned Shift, void *data)";
    if (!strcmp(event, "OnClose"))
        return "(AxControl *Sender, int *Action, void *data)";
    if (!strcmp(event, "OnCloseQuery"))
        return "(AxControl *Sender, int *CanClose, void *data)";
    if (!strcmp(event, "OnMouseDown") || !strcmp(event, "OnMouseMove") || !strcmp(event, "OnMouseUp"))
        return "(AxControl *Sender, int Button, unsigned Shift, int X, int Y, void *data)";
    return "(AxControl *Sender, void *data)";
}

/* ---- a form ------------------------------------------------------------------------------------------------ */

struct handler {
    char name[160];
    const char *event;
};

struct gen {
    const XfmObj *root;
    char form[64];
    struct out h, c;
    struct handler hs[256];
    int nh, codeedit;
    char *err;
    size_t nerr;
};

static void add_handler(struct gen *g, const char *name, const char *event)
{
    for (int i = 0; i < g->nh; i++)
        if (!strcmp(g->hs[i].name, name))
            return;
    if (g->nh < 256) {
        snprintf(g->hs[g->nh].name, sizeof(g->hs[0].name), "%s", name);
        g->hs[g->nh++].event = event;
    }
}

static int ident(const char *s)
{
    if (!s || !(isalpha((unsigned char)*s) || *s == '_'))
        return 0;
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '_')
            return 0;
    return 1;
}

/* a property's call on c; 0 none (no setter: a comment) */
static void prop_call(struct gen *g, const XfmObj *o, const PropDef *p, const char *who)
{
    const char *v = xfm_get(o, p->name);
    if (!v)
        return;
    if (p->member) {                        /* (A6b: by its name, as the designer sets it) */
        AxValue mv;
        char buf[512];
        if (dc_member_value(p, v, &mv, buf, sizeof(buf)))
            return;
        say(&g->c, "    { AxValue v = { %s, %lldLL, 0, ", mv.type == AXV_STR ? "AXV_STR" : mv.type == AXV_BOOL ? "AXV_BOOL" : "AXV_INT",
            mv.type == AXV_STR ? 0LL : mv.i);
        if (mv.type == AXV_STR)
            c_string(&g->c, mv.s);
        else
            say(&g->c, "NULL");
        say(&g->c, " }; ax_member_set(%s, \"%s\", NULL, 0, &v); }\n", who, p->name);
        return;
    }
    const char *fn = setter_name(p);
    if (!fn) {
        say(&g->c, "    /* %s = %s: not in AESXCL yet */\n", p->name, strchr(v, '\n') ? "(...)" : v);
        return;
    }
    say(&g->c, "    %s(%s, ", fn, who);
    char k[96];
    switch (p->type) {
    case PT_INT:
        say(&g->c, "%d", atoi(v));
        break;
    case PT_BOOL:
        say(&g->c, "%d", !_stricmp(v, "True"));
        break;
    case PT_ENUM:
        enum_const(p, v, k, sizeof(k));
        say(&g->c, "%s", k);
        break;
    case PT_SET: {
        int any = 0;
        char name[64];
        for (const char *s = v; *s;) {
            while (*s == '[' || *s == ' ' || *s == ',' || *s == ']')
                s++;
            size_t len = strcspn(s, " ,]");
            if (!len)
                break;
            snprintf(name, sizeof(name), "%.*s", (int)len, s);
            enum_const(p, name, k, sizeof(k));
            say(&g->c, "%s%s", any ? " | " : "", k);
            any = 1;
            s += len;
        }
        if (!any)
            say(&g->c, "0");
        break;
    }
    case PT_CHAR: {
        char *s = xfm_unquote(v);
        unsigned cp = s ? (unsigned char)s[0] : 0;
        say(&g->c, "%u", cp);
        free(s);
        break;
    }
    case PT_STR: {
        char *s = xfm_unquote(v);
        c_string(&g->c, s);
        free(s);
        break;
    }
    case PT_STRINGS: {
        char *s = xfm_strings(o, p->name);
        c_string(&g->c, s);
        free(s);
        break;
    }
    }
    say(&g->c, ");\n");
}

struct each_ctx {
    struct gen *g;
    const XfmObj *o;
    const char *who;
};

/* the class's own properties, in its table's order (Items before ItemIndex), bounds and form sizes apart */
static void props_in_order(struct gen *g, const XfmObj *o, const ClassDef *cd, const char *who)
{
    const PropDef *lists[3] = { NULL, NULL, NULL };
    if (!o->parent) {
        lists[0] = dc_form;
    } else {
        if (!cd->nonvisual && !cd->line)
            lists[0] = dc_common;
        if (cd->focusable)
            lists[1] = dc_focus;
        lists[2] = cd->props;
    }
    const char *done[96];
    int nd = 0;
    for (int l = 0; l < 3; l++)
        for (const PropDef *p = lists[l]; p && p->name; p++) {
            if (!strcmp(p->name, "Left") || !strcmp(p->name, "Top") || !strcmp(p->name, "Width") ||
                !strcmp(p->name, "Height") || !strcmp(p->name, "ClientWidth") || !strcmp(p->name, "ClientHeight"))
                if (o->parent || (strcmp(p->name, "Left") && strcmp(p->name, "Top")))   /* (a form's own Left, Top kept) */
                    continue;
            int dup = 0;
            for (int i = 0; i < nd; i++)
                dup |= !strcmp(done[i], p->name);
            if (dup)
                continue;
            if (nd < 96)
                done[nd++] = p->name;
            if (!o->parent && !strcmp(p->name, "Position") && !xfm_get(o, "Position")) {
                char k[64];                 /* the VCL's default, said: AESXCL's may differ */
                enum_const(p, p->def, k, sizeof(k));
                say(&g->c, "    ax_set_form_position(%s, %s);\n", who, k);
                continue;
            }
            prop_call(g, o, p, who);
        }
}

static void events(struct gen *g, const XfmObj *o, const ClassDef *cd, const char *who)
{
    for (int i = 0; i < o->nprops; i++) {
        const char *ev = o->props[i].name;
        if (strncmp(ev, "On", 2) || !isupper((unsigned char)ev[2]))
            continue;
        const char *h = o->props[i].value;
        if (!ident(h))
            continue;
        if (!cd->events || !strstr(cd->events, ev)) {
            say(&g->c, "    /* %s = %s: not an event AESXCL has for %s */\n", ev, h, o->cls);
            continue;
        }
        char fn[200];
        xfmgen_handler_name(g->form, h, fn, sizeof(fn));
        add_handler(g, fn, ev);
        if (!strcmp(ev, "OnCreate") || !strcmp(ev, "OnDestroy"))
            continue;                       /* (called by Form1_Create; OnDestroy not yet) */
        char reg[64];
        xfmgen_register(ev, reg, sizeof(reg));
        say(&g->c, "    %s(%s, %s, NULL);\n", reg, who, fn);
    }
}

static void component(struct gen *g, const XfmObj *o)
{
    const ClassDef *cd = dc_find(o->cls);
    char who[160], parent[160];
    snprintf(who, sizeof(who), "%s.%s", g->form, o->name);
    if (o->parent && o->parent->parent)
        snprintf(parent, sizeof(parent), "%s.%s", g->form, o->parent->name);
    else
        snprintf(parent, sizeof(parent), "%s.Self", g->form);
    if (!cd || cd->pascal) {
        say(&g->c, "    /* %s: %s is %s */\n", o->name, o->cls,
            cd ? "a class of gxPascal's, which C has not" : "not a component AESBuilder knows");
        return;
    }
    char kind[64];
    kind_name(o->cls, kind, sizeof(kind));
    g->codeedit |= cd->kind == AX_CODEEDIT;
    if (cd->line)                           /* (no kind of its own; its place: its ends, among its properties) */
        say(&g->c, "\n    %s = ax_create_component(\"%s\", %s, \"%s\");\n", who, o->cls, parent, o->name);
    else
        say(&g->c, "\n    %s = ax_create(%s, %s, \"%s\");\n", who, kind, parent, o->name);
    if (!cd->nonvisual && !cd->line && cd->kind != AX_TABSHEET)
        say(&g->c, "    ax_set_bounds(%s, %d, %d, %d, %d);\n", who, xfm_int(o, "Left", 0), xfm_int(o, "Top", 0),
            xfm_int(o, "Width", cd->w), xfm_int(o, "Height", cd->h));
    props_in_order(g, o, cd, who);
    events(g, o, cd, who);
    for (int i = 0; i < o->nkids; i++)
        component(g, o->kids[i]);
}

static void fields(struct gen *g, const XfmObj *o)
{
    for (int i = 0; i < o->nkids; i++) {
        say(&g->h, "    AxControl *%s;%*s/* %s */\n", o->kids[i]->name,
            (int)(24 - strlen(o->kids[i]->name) > 0 ? 24 - strlen(o->kids[i]->name) : 1), "", o->kids[i]->cls);
        fields(g, o->kids[i]);
    }
}

static int check_names(struct gen *g, const XfmObj *o)
{
    if (!ident(o->name)) {
        snprintf(g->err, g->nerr, "\"%s\" (%s) is not a C name", o->name, o->cls);
        return -1;
    }
    for (int i = 0; i < o->nkids; i++)
        if (check_names(g, o->kids[i]))
            return -1;
    return 0;
}

int xfmgen(const XfmObj *root, const char *base, char **header, char **source, char *err, size_t nerr)
{
    struct gen *g = calloc(1, sizeof(*g));
    g->root = root, g->err = err, g->nerr = nerr;
    snprintf(g->form, sizeof(g->form), "%s", root->name);
    if (check_names(g, root)) {
        free(g);
        return -1;
    }
    const char *type = root->cls;
    const ClassDef *fcd = dc_find("TForm");
    /* the source first: it finds the handlers the header declares */
    say(&g->c, "/* %s_xfm.c -- made by AESBuilder from %s.xfm at each build: change the form, not this. */\n", base, base);
    say(&g->c, "#include \"%s.h\"\n\n%s %s;\n\n", base, type, g->form);
    say(&g->c, "void %s_Create(void)\n{\n", g->form);
    say(&g->c, "    %s.Self = ax_create(AX_FORM, NULL, \"%s\");\n", g->form, g->form);
    char self[96];
    snprintf(self, sizeof(self), "%s.Self", g->form);
    if (xfm_get(root, "ClientWidth") || xfm_get(root, "ClientHeight"))
        say(&g->c, "    ax_set_client_size(%s, %d, %d);\n", self, xfm_int(root, "ClientWidth", 400),
            xfm_int(root, "ClientHeight", 300));
    props_in_order(g, root, fcd, self);
    events(g, root, fcd, self);
    for (int i = 0; i < root->nkids; i++)
        component(g, root->kids[i]);
    for (int i = 0; i < root->nprops; i++)
        if (!strcmp(root->props[i].name, "OnCreate") && ident(root->props[i].value)) {
            char fn[200];
            xfmgen_handler_name(g->form, root->props[i].value, fn, sizeof(fn));
            say(&g->c, "\n    %s(%s, NULL);                   /* OnCreate */\n", fn, self);
        }
    say(&g->c, "}\n");

    char guard[96];
    size_t k = (size_t)snprintf(guard, sizeof(guard), "AB_");
    for (const char *p = base; *p && k + 8 < sizeof(guard); p++)
        guard[k++] = isalnum((unsigned char)*p) ? (char)toupper((unsigned char)*p) : '_';
    snprintf(guard + k, sizeof(guard) - k, "_XFM_H");
    say(&g->h, "/* %s.h -- made by AESBuilder from %s.xfm at each build: change the form, not this. */\n", base, base);
    say(&g->h, "#ifndef %s\n#define %s\n\n#include <stddef.h>\n#include <stdint.h>\n#include \"aesxcl.h\"\n", guard,
        guard);                             /* (stddef.h: NULL, which not every system's aesxcl.h brings) */
    if (g->codeedit)
        say(&g->h, "#include \"axcode.h\"\n");
    say(&g->h, "\n/* the form %s: its components */\ntypedef struct %s {\n    AxControl *Self;%*s/* the form */\n",
        g->form, type, 20, "");
    fields(g, root);
    say(&g->h, "} %s;\n\nextern %s %s;\n\n", type, type, g->form);
    say(&g->h, "/* the form made: its controls, their properties, its handlers connected */\nvoid %s_Create(void);\n",
        g->form);
    if (g->nh) {
        say(&g->h, "\n/* its handlers (%s.c) */\n", base);
        for (int i = 0; i < g->nh; i++)
            say(&g->h, "void %s%s;%*s/* %s */\n", g->hs[i].name, xfmgen_params(g->hs[i].event), 1, "", g->hs[i].event);
    }
    say(&g->h, "\n#endif\n");
    *header = g->h.s;
    *source = g->c.s;
    free(g);
    return 0;
}

void xfmgen_forms(char **bases, char **forms, int n, char **header, char **source)
{
    struct out h = { 0 }, c = { 0 };
    say(&h, "/* forms.h -- made by AESBuilder from the project's forms at each build. */\n"
            "#ifndef AB_FORMS_H\n#define AB_FORMS_H\n\n#include <stddef.h>\n#include \"aesxcl.h\"\n");
    for (int i = 0; i < n; i++)
        say(&h, "#include \"%s.h\"\n", bases[i]);
    say(&h, "\n/* every form made, in the project's order: the first is the main form */\n"
            "void Application_CreateForms(void);\n\n#endif\n");
    say(&c, "/* forms_xfm.c -- made by AESBuilder from the project's forms at each build. */\n"
            "#include \"forms.h\"\n\nvoid Application_CreateForms(void)\n{\n");
    for (int i = 0; i < n; i++)
        say(&c, "    %s_Create();\n", forms[i]);
    say(&c, "}\n");
    *header = h.s;
    *source = c.s;
}
