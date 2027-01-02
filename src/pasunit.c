/* AESBuilder: Pascal forms, as Delphi keeps them -- Unit1.xfm's unit is Unit1.pas: its form class's first part (the
 * published one: a field a component, the handlers' declarations) and its interface's uses (the units of the
 * components' classes) are the IDE's, made again from the form when it is saved or a handler is named; the handlers'
 * bodies are the program's, in the implementation.  The program is Project1.dpr (Application.CreateForm, Run); the
 * unit's {$R *.xfm} is its form, which gxPascal binds by class and name and AESXCL builds at run time.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include "ab.h"
#include "xfm.h"
#include "dclass.h"
#include <Scintilla.h>

static int exists(const char *p)
{
    struct stat st;
    return !stat(p, &st);
}

static void with_ext(const char *path, const char *ext, char *out, size_t n)
{
    snprintf(out, n, "%s", path);
    char *dot = strrchr(out, '.');
    if (dot && dot > path_name(out))
        snprintf(dot, n - (size_t)(dot - out), "%s", ext);
}

/* a form's unit is Pascal: its .pas is there, or the project is Pascal and the form has no other unit */
int pas_unit(const char *form_path)
{
    char p[AB_PATH];
    with_ext(form_path, ".pas", p, sizeof(p));
    if (exists(p))
        return 1;
    static const char *other[] = { ".c", ".cpp", ".frm" };
    for (int i = 0; i < 3; i++) {
        with_ext(form_path, other[i], p, sizeof(p));
        if (exists(p))
            return 0;
    }
    return project_is_pascal(ab_project);
}

/* an event's parameters, as Delphi declares its handlers */
const char *pas_params(const char *cls, const char *event)
{
    if (!_stricmp(cls, "TDBNavigator") && (!strcmp(event, "OnClick") || !strcmp(event, "BeforeAction")))
        return "(Sender: TObject; Button: TNavigateBtn)";
    static const char *const C[][3] = {     /* (one class's own) */
        { "TUpDown", "OnClick", "(Sender: TObject; Button: TUDBtnType)" },
        { "TTreeView", "OnChange", "(Sender: TObject; Node: TTreeNode)" },
        { "TListView", "OnChange", "(Sender: TObject; Item: TListItem; Change: TItemChange)" },
    };
    for (size_t i = 0; i < sizeof(C) / sizeof(C[0]); i++)
        if (!_stricmp(C[i][0], cls) && !strcmp(C[i][1], event))
            return C[i][2];
    static const char *const T[][2] = {
        { "OnKeyPress", "(Sender: TObject; var Key: Char)" },
        { "OnKeyDown", "(Sender: TObject; var Key: Word; Shift: TShiftState)" },
        { "OnKeyUp", "(Sender: TObject; var Key: Word; Shift: TShiftState)" },
        { "OnMouseDown", "(Sender: TObject; Button: TMouseButton; Shift: TShiftState; X, Y: Integer)" },
        { "OnMouseUp", "(Sender: TObject; Button: TMouseButton; Shift: TShiftState; X, Y: Integer)" },
        { "OnMouseMove", "(Sender: TObject; Shift: TShiftState; X, Y: Integer)" },
        { "OnClose", "(Sender: TObject; var Action: TCloseAction)" },
        { "OnCloseQuery", "(Sender: TObject; var CanClose: Boolean)" },
        { "OnDrawCell", "(Sender: TObject; ACol, ARow: Longint; Rect: TRect; State: TGridDrawState)" },
        { "OnScroll", "(Sender: TObject; ScrollCode: TScrollCode; var ScrollPos: Integer)" },
        { "OnExpanded", "(Sender: TObject; Node: TTreeNode)" },
        { "OnCollapsed", "(Sender: TObject; Node: TTreeNode)" },
        { "OnColumnClick", "(Sender: TObject; Column: TListColumn)" },
        { "OnLinkClick", "(Sender: TObject; const Link: string; LinkType: TSysLinkType)" },
        { "OnDataChange", "(Sender: TObject; Field: TField)" },
        { "OnCellClick", "(Column: TColumn)" },
        { "OnTitleClick", "(Column: TColumn)" },
        { "OnDrawColumnCell", "(Sender: TObject; const Rect: TRect; DataCol: Integer; Column: TColumn; State: TGridDrawState)" },
        { "OnDrawDataCell", "(Sender: TObject; const Rect: TRect; Field: TField; State: TGridDrawState)" },
    };
    for (size_t i = 0; i < sizeof(T) / sizeof(T[0]); i++)
        if (!strcmp(T[i][0], event))
            return T[i][1];
    return "(Sender: TObject)";
}

/* the unit a component's class is in (gxPascal's VCL units, as Delphi's); with those its handlers' parameters need */
static const char *class_unit(const char *cls)
{
    static const char *const U[][2] = {
        { "TLabel", "StdCtrls" }, { "TButton", "StdCtrls" }, { "TCheckBox", "StdCtrls" }, { "TRadioButton", "StdCtrls" },
        { "TEdit", "StdCtrls" }, { "TComboBox", "StdCtrls" }, { "TListBox", "StdCtrls" }, { "TMemo", "StdCtrls" },
        { "TGroupBox", "StdCtrls" }, { "TStaticText", "StdCtrls" }, { "TScrollBar", "StdCtrls" },
        { "TImage", "ExtCtrls" }, { "TPictureBox", "ExtCtrls" }, { "TShape", "ExtCtrls" }, { "TLine", "ExtCtrls" }, { "TPaintBox", "ExtCtrls" },
        { "TTimer", "ExtCtrls" }, { "TPanel", "ExtCtrls" }, { "TRadioGroup", "ExtCtrls" }, { "TSplitter", "ExtCtrls" },
        { "TBevel", "ExtCtrls" }, { "TColorBox", "ExtCtrls" }, { "TLabeledEdit", "ExtCtrls" },
        { "TTrackBar", "ComCtrls" }, { "TUpDown", "ComCtrls" }, { "TRichEdit", "ComCtrls" }, { "TProgressBar", "ComCtrls" },
        { "TListView", "ComCtrls" }, { "TToolBar", "ComCtrls" }, { "TToolButton", "ComCtrls" }, { "TTabControl", "ComCtrls" },
        { "TPageControl", "ComCtrls" }, { "TTabSheet", "ComCtrls" }, { "THeaderControl", "ComCtrls" },
        { "TTreeView", "ComCtrls" }, { "TMonthCalendar", "ComCtrls" }, { "TDateTimePicker", "ComCtrls" },
        { "TStatusBar", "ComCtrls" }, { "TBitBtn", "Buttons" }, { "TSpeedButton", "Buttons" },
        { "TCheckListBox", "CheckLst" }, { "TStringGrid", "Grids" }, { "TDrawGrid", "Grids" }, { "TMaskEdit", "Mask" },
        { "TMainMenu", "Menus" }, { "TPopupMenu", "Menus" }, { "TMenuItem", "Menus" }, { "TActionList", "ActnList" },
        { "TImageList", "Controls" }, { "TOpenDialog", "Dialogs" }, { "TSaveDialog", "Dialogs" },
        { "TColorDialog", "Dialogs" }, { "TFontDialog", "Dialogs" }, { "TFindDialog", "Dialogs" },
        { "TReplaceDialog", "Dialogs" }, { "TValueListEditor", "ValEdit" }, { "TScrollBox", "Forms" },
        { "TWebBrowser", "WebView" }, { "TDriveComboBox", "FileCtrl" }, { "TDirectoryListBox", "FileCtrl" },
        { "TFileListBox", "FileCtrl" },
        { "TPrintDialog", "Dialogs" }, { "TPrinterSetupDialog", "Dialogs" }, { "TOpenPictureDialog", "ExtDlgs" },
        { "TSavePictureDialog", "ExtDlgs" }, { "TSpinEdit", "Spin" }, { "TSearchBox", "WinXCtrls" },
        { "TButtonedEdit", "ExtCtrls" }, { "TLinkLabel", "ExtCtrls" }, { "TTrayIcon", "ExtCtrls" },
        { "TCodeEdit", "CodeEdit" }, { "TTaskDialog", "Dialogs" }, { "TMediaPlayer", "MPlayer" },
        { "TChart", "TeEngine Series TeeProcs Chart" }, { "TClientDataSet", "DB DBClient" }, { "TDataSetProvider", "Provider" },
        { "TDataSource", "DB" }, { "TDBGrid", "DB Grids DBGrids" }, { "TDBNavigator", "DB DBCtrls" },
        { "TDBText", "DB DBCtrls" }, { "TDBEdit", "DB DBCtrls" }, { "TDBMemo", "DB DBCtrls" }, { "TDBImage", "DB DBCtrls" },
        { "TDBListBox", "DB DBCtrls" }, { "TDBComboBox", "DB DBCtrls" }, { "TDBCheckBox", "DB DBCtrls" },
        { "TDBRadioGroup", "DB DBCtrls" }, { "TDBLookupListBox", "DB DBCtrls" }, { "TDBLookupComboBox", "DB DBCtrls" },
    };
    for (size_t i = 0; i < sizeof(U) / sizeof(U[0]); i++)
        if (!_stricmp(U[i][0], cls))
            return U[i][1];
    return NULL;
}

/* ---- text ---------------------------------------------------------------------------------------------------- */

static char *read_text(const char *path)
{
    AxControl *c = editor_find(path);
    if (c)
        return _strdup(ax_text(c));
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *t = malloc((size_t)(n > 0 ? n : 0) + 1);
    size_t got = fread(t, 1, (size_t)(n > 0 ? n : 0), f);
    fclose(f);
    t[got] = 0;
    return t;
}

/* the new text: into its editor (one undo step, the caret kept) when open, else the file */
static int write_text(const char *path, const char *text)
{
    AxControl *c = editor_find(path);
    if (c) {
        if (!strcmp(ax_text(c), text))
            return 0;
        intptr_t caret = ax_code_send(c, SCI_GETCURRENTPOS, 0, 0);
        ax_code_send(c, SCI_SETTARGETRANGE, 0, ax_code_send(c, SCI_GETLENGTH, 0, 0));
        ax_code_send(c, SCI_REPLACETARGET, strlen(text), (intptr_t)text);
        ax_code_send(c, SCI_GOTOPOS, caret, 0);
        return 0;
    }
    char *have = read_text(path);
    int same = have && !strcmp(have, text);
    free(have);
    if (same)
        return 0;
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    fputs(text, f);
    return fclose(f) ? -1 : 0;
}

struct buf {
    char *s;
    size_t n, cap;
};

static void put(struct buf *b, const char *s, size_t n)
{
    if (b->n + n + 1 > b->cap) {
        b->cap = (b->n + n + 1) * 2;
        b->s = realloc(b->s, b->cap);
    }
    memcpy(b->s + b->n, s, n);
    b->n += n;
    b->s[b->n] = 0;
}

static void puts_(struct buf *b, const char *s) { put(b, s, strlen(s)); }

static const char *line_end(const char *p)
{
    const char *e = strchr(p, '\n');
    return e ? e + 1 : p + strlen(p);
}

static const char *skip_ws(const char *p)
{
    while (*p == ' ' || *p == '\t')
        p++;
    return p;
}

/* the word at p is w (case as Pascal has it: none), a word's end after it */
static int word_is(const char *p, const char *w)
{
    size_t k = strlen(w);
    return !_strnicmp(p, w, k) && !isalnum((unsigned char)p[k]) && p[k] != '_';
}

/* ---- what the form has: its components, its handlers (each once, its first event's kind) -------------------- */

struct handler {
    char name[128];
    const char *event, *cls;                /* (its first one's) */
};

static void handlers(const XfmObj *o, struct handler *h, int *n)
{
    for (int i = 0; i < o->nprops; i++) {
        const char *ev = o->props[i].name, *v = o->props[i].value;
        if (!dc_is_event(ev) || !v || !isalpha((unsigned char)*v) || !_stricmp(v, "nil"))
            continue;                       /* ("nil": the base form's handler not called) */
        int seen = 0;
        for (int k = 0; k < *n; k++)
            seen |= !_stricmp(h[k].name, v);
        if (!seen && *n < 256) {
            snprintf(h[*n].name, sizeof(h[*n].name), "%s", v);
            h[*n].cls = o->cls;
            h[(*n)++].event = ev;
        }
    }
    for (int i = 0; i < o->nkids; i++)
        handlers(o->kids[i], h, n);
}

/* o is an element of a control array (opt_1 with Index = 1): its array's name in base, its index */
static int array_of(const XfmObj *o, char *base, size_t n, int *index)
{
    const char *ix = xfm_get(o, "Index"), *us = strrchr(o->name, '_');
    if (!ix || !us || us == o->name || atoi(ix) < 0 || strcmp(us + 1, ix))
        return 0;                           /* (the suffix only when it is the element's Index, as gxPascal reads it) */
    snprintf(base, n, "%.*s", (int)(us - o->name), o->name);
    *index = atoi(ix);
    return 1;
}

/* the highest Index of base's elements under o */
static int array_top(const XfmObj *o, const char *base)
{
    int top = -1;
    for (int i = 0; i < o->nkids; i++) {
        char b[64];
        int k;
        if (array_of(o->kids[i], b, sizeof(b), &k) && !_stricmp(b, base) && k > top)
            top = k;
        int t = array_top(o->kids[i], base);
        if (t > top)
            top = t;
    }
    return top;
}

/* the class's fields: a component one, a control array one array field (opt: array[0..2] of TRadioButton), at
 * its first element */
static void fields_of(const XfmObj *root, const XfmObj *o, struct buf *b, struct buf *done)
{
    for (int i = 0; i < o->nkids; i++) {
        const XfmObj *k = o->kids[i];
        char t[300], base[64];
        int index;
        if (xfm_from_base(k)) {             /* (the frame's class, the base form's has its field) */
        } else if (array_of(k, base, sizeof(base), &index)) {
            char mark[80];
            snprintf(mark, sizeof(mark), "|%s|", base);
            if (!done->s || !strstr(done->s, mark)) {
                snprintf(t, sizeof(t), "    %s: array[0..%d] of %s;\r\n", base, array_top(root, base), k->cls);
                puts_(b, t);
                puts_(done, mark);
            }
        } else {
            snprintf(t, sizeof(t), "    %s: %s;\r\n", k->name, k->cls);
            puts_(b, t);
        }
        fields_of(root, k, b, done);
    }
}

static void fields(const XfmObj *o, struct buf *b)
{
    struct buf done = { 0 };
    fields_of(o, o, b, &done);
    free(done.s);
}

/* the designer's namer for a Pascal form: a control array's elements share one handler (optClick; Delphi's handlers
 * have no Index: Sender tells them apart), a frame's control's is with the frame's name (Part1Button1Click: two frames
 * have a Button1 each); 0 the designer's own name for the rest */
int pas_handler_name(const XfmObj *o, const char *event, char *out, size_t n)
{
    char base[64];
    int index;
    const char *ev = event + (strncmp(event, "On", 2) ? 0 : 2);
    if (xfm_of_frame(o)) {
        const XfmObj *p = o->parent;
        while (xfm_of_frame(p))
            p = p->parent;
        snprintf(out, n, "%s%s%s", p->name, o->name, ev);
        return 1;
    }
    if (!o->parent || !array_of(o, base, sizeof(base), &index))
        return 0;
    snprintf(out, n, "%s%s", base, ev);
    return 1;
}

/* the units the form's classes need, not yet in the uses list (from..to): added to b, comma first */
static void units_wanted(const XfmObj *o, const char *from, const char *to, struct buf *b, struct buf *added)
{
    for (int i = 0; i < o->nkids; i++) {
        const char *us = xfm_of_frame(o->kids[i]) ? NULL : class_unit(o->kids[i]->cls);
        while (us && *us) {
            char u[32];
            size_t k = strcspn(us, " ");
            snprintf(u, sizeof(u), "%.*s", (int)k, us);
            us += k + (us[k] == ' ');
            int have = 0;
            for (const char *p = from; p < to && !have; p++)
                have = (p == from || !isalnum((unsigned char)p[-1])) && word_is(p, u);
            for (const char *p = added->s; p && *p && !have; p++)
                have = (p == added->s || p[-1] == ' ') && word_is(p, u);
            if (!have) {
                puts_(b, ", ");
                puts_(b, u);
                puts_(added, " ");
                puts_(added, u);
            }
        }
        units_wanted(o->kids[i], from, to, b, added);
    }
}

/* "procedure TForm1.Button1Click" in the text: its line's start; NULL none */
static const char *find_method(const char *text, const char *cls, const char *name)
{
    char want[300];
    snprintf(want, sizeof(want), "%s.%s", cls, name);
    for (const char *l = text; *l; l = line_end(l)) {
        const char *s = skip_ws(l);
        if (!word_is(s, "procedure"))
            continue;
        s = skip_ws(s + 9);
        if (!_strnicmp(s, want, strlen(want)) && !isalnum((unsigned char)s[strlen(want)]) && s[strlen(want)] != '_')
            return l;
    }
    return NULL;
}

/* a handler written with (Sender: TObject) alone whose event has more now (a TTreeView's OnChange: gxPascal has Delphi's
 * since 2026-12-31): its body's heading as its declaration.  Another list is the program's own: as it is */
static void params_again(struct buf *b, const char *cls, const char *name, const char *params)
{
    static const char was[] = "(Sender: TObject)";
    const char *m = strcmp(params, was) ? find_method(b->s, cls, name) : NULL, *e = m ? line_end(m) : NULL, *at = m;
    while (at && at < e && *at != '(' && *at != ';')
        at++;
    if (!at || at >= e || strncmp(at, was, sizeof(was) - 1))
        return;
    struct buf n = { 0 };
    put(&n, b->s, (size_t)(at - b->s));
    puts_(&n, params);
    puts_(&n, at + sizeof(was) - 1);
    free(b->s);
    *b = n;
}

/* a method's heading at s ("class function F(...", "procedure TForm1.X"): what comes after its word; NULL none */
static const char *method_word(const char *s)
{
    static const char *const W[] = { "procedure", "function", "constructor", "destructor" };
    if (word_is(s, "class"))
        s = skip_ws(s + 5);
    for (int i = 0; i < 4; i++)
        if (word_is(s, W[i]))
            return skip_ws(s + strlen(W[i]));
    return NULL;
}

/* the implementation has cls's method name (k characters) */
static int has_body(const char *text, const char *cls, const char *name, size_t k)
{
    size_t c = strlen(cls);
    for (const char *l = text; *l; l = line_end(l)) {
        const char *s = method_word(skip_ws(l));
        if (s && !_strnicmp(s, cls, c) && s[c] == '.' && !_strnicmp(s + c + 1, name, k) &&
            !isalnum((unsigned char)s[c + 1 + k]) && s[c + 1 + k] != '_')
            return 1;
    }
    return 0;
}

/* the methods declared in the class's first part (from..to) that are no handlers of the form's file but have a body: the
 * program's own (a helper, an inherited form's FormCreate, which the base form's file names): kept */
static void own_methods(struct buf *b, const char *from, const char *to, const char *text, const char *cls,
                        const struct handler *hs, int nh)
{
    for (const char *l = from; l < to; ) {
        const char *next = line_end(l), *s = method_word(skip_ws(l));
        if (s) {
            int depth = 0;                  /* (its parameters may take more lines) */
            const char *e = s;
            while (e < to && (depth || *e != ';')) {
                depth += (*e == '(') - (*e == ')');
                e++;
            }
            while (next < to && next <= e)
                next = line_end(next);
            size_t k = 0;
            while (isalnum((unsigned char)s[k]) || s[k] == '_')
                k++;
            int form = 0;
            for (int i = 0; i < nh; i++)
                form |= strlen(hs[i].name) == k && !_strnicmp(hs[i].name, s, k);
            if (k && !form && has_body(text, cls, s, k))
                put(b, l, (size_t)(next - l));
        }
        l = next;
    }
}

/* a heading's parameter list, its '(' to its ')', at most to end (a handler's own list may take more lines): its length; 0 none */
static size_t param_list(const char *s, const char **at)
{
    while (isalnum((unsigned char)*s) || *s == '_' || *s == '.')
        s++;
    s = skip_ws(s);
    *at = s;
    if (*s != '(')
        return 0;
    int depth = 0;
    for (const char *e = s; *e; e++) {
        depth += (*e == '(') - (*e == ')');
        if (!depth)
            return (size_t)(e + 1 - s);
    }
    return 0;
}

/* two lists the same but for their white space and case */
static int same_list(const char *a, size_t n, const char *b, size_t m)
{
    const char *ae = a + n, *be = b + m;
    for (;;) {
        while (a < ae && isspace((unsigned char)*a))
            a++;
        while (b < be && isspace((unsigned char)*b))
            b++;
        if (a == ae || b == be)
            return a == ae && b == be;
        if (tolower((unsigned char)*a++) != tolower((unsigned char)*b++))
            return 0;
    }
}

/* a handler's declaration.  Its parameters are its body's: an event this file does not know (pas_params) has its own, and
 * the program does not build with others.  Only (Sender: TObject) becomes the event's list, params_again does so in the
 * body.  A declaration that says the same stays as it is written (from..to: the class's first part) */
static void declare(struct buf *b, const char *from, const char *to, const char *text, const char *cls, const char *name,
                    const char *params)
{
    static const char was[] = "(Sender: TObject)";
    const char *m = find_method(text, cls, name), *body = NULL, *old = NULL, *end = NULL, *have = NULL;
    size_t nb = m ? param_list(skip_ws(skip_ws(m) + 9), &body) : 0, no = 0, k = strlen(name);
    for (const char *l = from; l < to && !old; l = line_end(l)) {
        const char *s = method_word(skip_ws(l));
        if (!s || _strnicmp(s, name, k) || isalnum((unsigned char)s[k]) || s[k] == '_')
            continue;
        old = l;
        no = param_list(s, &have);
        end = strchr(have + no, ';');
        end = end && end < to ? line_end(end) : NULL;
    }
    int known = strcmp(params, was) != 0;
    if (known && ((nb && same_list(body, nb, was, strlen(was))) || (!nb && no && same_list(have, no, was, strlen(was)))))
        nb = no = 0;
    else if (old && end && (!nb || same_list(body, nb, have, no))) {
        put(b, old, (size_t)(end - old));
        return;
    }
    puts_(b, "    procedure ");
    puts_(b, name);
    if (nb)
        put(b, body, nb);
    else
        puts_(b, params);
    puts_(b, ";\r\n");
}

/* ---- the unit made again: the class's published part, the interface's uses -------------------------------- */

int pas_sync_unit(const char *form_path, const XfmObj *root)
{
    char pas[AB_PATH];
    with_ext(form_path, ".pas", pas, sizeof(pas));
    char *text = read_text(pas);
    if (!text)
        return -1;
    struct handler hs[256];
    int nh = 0;
    handlers(root, hs, &nh);
    struct buf b = { 0 };
    const char *p = text;
    /* the interface's uses: the components' units added before its ';' */
    const char *intf = NULL;
    for (const char *l = text; *l; l = line_end(l))
        if (word_is(skip_ws(l), "interface")) {
            intf = l;
            break;
        }
    const char *uses = NULL;
    for (const char *l = intf; l && *l; l = line_end(l)) {
        const char *s = skip_ws(l);
        if (word_is(s, "uses")) {
            uses = s + 4;
            break;
        }
        if (word_is(s, "type") || word_is(s, "implementation"))
            break;
    }
    const char *semi = uses ? strchr(uses, ';') : NULL;
    if (semi) {
        struct buf add = { 0 }, added = { 0 };
        units_wanted(root, uses, semi, &add, &added);
        put(&b, p, (size_t)(semi - p));
        if (add.s)
            puts_(&b, add.s);
        p = semi;
        free(add.s);
        free(added.s);
    }
    /* the class: "TForm1 = class(TForm)", then its fields and methods to the first section word */
    char head[100];
    snprintf(head, sizeof(head), "%s", root->cls);
    const char *cls = NULL;
    for (const char *l = p; *l; l = line_end(l)) {
        const char *s = skip_ws(l);
        if (word_is(s, head)) {
            const char *eq = skip_ws(s + strlen(head));
            if (*eq == '=' && word_is(skip_ws(eq + 1), "class")) {
                cls = l;
                break;
            }
        }
    }
    if (cls) {
        const char *after = line_end(cls), *to = after;
        for (; *to; to = line_end(to)) {
            const char *s = skip_ws(to);
            if (word_is(s, "private") || word_is(s, "public") || word_is(s, "protected") || word_is(s, "published") ||
                word_is(s, "strict") || word_is(s, "end"))
                break;
        }
        put(&b, p, (size_t)(after - p));
        fields(root, &b);
        for (int i = 0; i < nh; i++) {
            if (root->inherited == 1 && !has_body(text, root->cls, hs[i].name, strlen(hs[i].name)))
                continue;                   /* (the base form's method) */
            declare(&b, after, to, text, root->cls, hs[i].name, pas_params(hs[i].cls, hs[i].event));
        }
        own_methods(&b, after, to, text, root->cls, hs, nh);
        p = to;
    }
    puts_(&b, p);
    for (int i = 0; i < nh; i++)
        params_again(&b, root->cls, hs[i].name, pas_params(hs[i].cls, hs[i].event));
    int r = write_text(pas, b.s);
    ab_trace("unit: %s, %d handlers", path_name(pas), nh);
    free(b.s);
    free(text);
    return r;
}

/* ---- a handler's body in the implementation --------------------------------------------------------------- */

int pas_add_handler(const char *form_path, const XfmObj *root, const char *event, const char *handler)
{
    char pas[AB_PATH];
    with_ext(form_path, ".pas", pas, sizeof(pas));
    if (!exists(pas) && pas_new_unit(form_path, root->name))
        return -1;
    pas_sync_unit(form_path, root);
    AxControl *code = editor_open(pas);
    if (!code || ax_kind(code) != AX_CODEEDIT)
        return -1;
    const char *text = ax_text(code), *cls = root->cls;
    int made = 0, nh = 0;
    struct handler hs[256];
    handlers(root, hs, &nh);
    for (int i = 0; i < nh; i++)            /* (whose it is: a TDBNavigator's OnClick has a Button) */
        if (!_stricmp(hs[i].name, handler))
            cls = hs[i].cls;
    if (!find_method(text, root->cls, handler)) {
        /* before the unit's last "end." */
        const char *last = NULL;
        for (const char *l = text; *l; l = line_end(l))
            if (word_is(skip_ws(l), "end") && *skip_ws(skip_ws(l) + 3) == '.')
                last = l;
        const char *nl = strstr(text, "\r\n") ? "\r\n" : "\n";
        char stub[800];
        snprintf(stub, sizeof(stub), "procedure %s.%s%s;%sbegin%s  %send;%s%s", root->cls, handler, pas_params(cls, event), nl,
                 nl, nl, nl, nl);
        intptr_t at = last ? (intptr_t)(last - text) : (intptr_t)strlen(text);
        ax_code_send(code, SCI_INSERTTEXT, (uintptr_t)at, (intptr_t)stub);
        made = 1;
        if (root->inherited == 1)           /* (declared now that it has a body) */
            pas_sync_unit(form_path, root);
        text = ax_text(code);
    }
    const char *at = find_method(text, root->cls, handler);
    int line = 1;
    for (const char *p = text; p < at; p++)
        line += *p == '\n';
    editor_goto(pas, line + 2, 3);
    ab_trace("stub: %s.%s %s in %s, line %d", root->cls, handler, made ? "made" : "there", path_name(pas), line);
    return 0;
}

/* ---- new files: a unit for a form, a project ------------------------------------------------------------- */

static int write_new(const char *path, const char *text)
{
    if (exists(path))
        return 0;                           /* (one there already is kept) */
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    fputs(text, f);
    return fclose(f) ? -1 : 0;
}

/* Unit1.pas for the form in form_path (its name form, its class T+form) */
int pas_new_unit(const char *form_path, const char *form)
{
    char pas[AB_PATH], base[128], t[2048];
    with_ext(form_path, ".pas", pas, sizeof(pas));
    snprintf(base, sizeof(base), "%s", path_name(form_path));
    *strrchr(base, '.') = 0;
    snprintf(t, sizeof(t),
             "unit %s;\r\n\r\ninterface\r\n\r\nuses\r\n  SysUtils, Classes, Graphics, Controls, Forms, Dialogs;\r\n\r\n"
             "type\r\n  T%s = class(TForm)\r\n  private\r\n    { Private declarations }\r\n  public\r\n"
             "    { Public declarations }\r\n  end;\r\n\r\nvar\r\n  %s: T%s;\r\n\r\nimplementation\r\n\r\n{$R *.xfm}\r\n\r\nend.\r\n",
             base, form, form, form);
    return write_new(pas, t);
}

/* a new form in a Pascal project: the program's uses and its Application.CreateForm */
void pas_add_form_to_main(const char *form_path, const char *form)
{
    if (!ab_project)
        return;
    char dpr[AB_PATH] = "", base[128];
    for (int i = 0; i < ab_project->nfiles && !dpr[0]; i++) {
        const char *e = strrchr(path_name(ab_project->files[i]), '.');
        if (e && !_stricmp(e, ".dpr"))
            project_file(ab_project, i, dpr, sizeof(dpr));
    }
    char *text = dpr[0] ? read_text(dpr) : NULL;
    if (!text)
        return;
    snprintf(base, sizeof(base), "%s", path_name(form_path));
    *strrchr(base, '.') = 0;
    struct buf b = { 0 };
    const char *p = text, *uses = NULL, *create = NULL;
    for (const char *l = text; *l; l = line_end(l)) {
        if (!uses && word_is(skip_ws(l), "uses"))
            uses = l;
        if (strstr(l, "Application.CreateForm(") && strstr(l, "Application.CreateForm(") < line_end(l))
            create = l;
    }
    const char *semi = uses ? strchr(uses, ';') : NULL;
    if (semi && (!create || semi < create)) {
        char add[300];
        snprintf(add, sizeof(add), ",\r\n  %s in '%s.pas' {%s}", base, base, form);
        put(&b, p, (size_t)(semi - p));
        puts_(&b, add);
        p = semi;
    }
    if (create) {
        const char *e = line_end(create);
        char add[300];
        snprintf(add, sizeof(add), "  Application.CreateForm(T%s, %s);\r\n", form, form);
        put(&b, p, (size_t)(e - p));
        puts_(&b, add);
        p = e;
    }
    puts_(&b, p);
    write_text(dpr, b.s);
    free(b.s);
    free(text);
    ab_trace("program: %s makes %s", path_name(dpr), form);
}

static const char FORM1_XFM[] =
    "object Form1: TForm1\r\n  Left = 0\r\n  Top = 0\r\n  Caption = '%s'\r\n  ClientHeight = 140\r\n  ClientWidth = 320\r\n"
    "  Position = poScreenCenter\r\n  object Label1: TLabel\r\n    Left = 24\r\n    Top = 24\r\n    Width = 272\r\n"
    "    Height = 20\r\n    AutoSize = False\r\n    Caption = 'Press the button.'\r\n  end\r\n  object Button1: TButton\r\n"
    "    Left = 112\r\n    Top = 80\r\n    Width = 96\r\n    Height = 28\r\n    Caption = '&Hello'\r\n    Default = True\r\n"
    "    TabOrder = 0\r\n    OnClick = Button1Click\r\n  end\r\nend\r\n";

static const char PROJECT_DPR[] =
    "program %s;\r\n\r\nuses\r\n  Forms,\r\n  Unit1 in 'Unit1.pas' {Form1};\r\n\r\nbegin\r\n  Application.Initialize;\r\n"
    "  Application.CreateForm(TForm1, Form1);\r\n  Application.Run;\r\nend.\r\n";

/* a new Pascal project in dir: Name.dpr (the program), Unit1.pas, Unit1.xfm (Form1: a label, a button, its OnClick)
 * and Name.axproj; its path written to out */
int pas_new_project(const char *dir, const char *name, char *out, size_t n)
{
    AbProject *p = project_create_empty(dir, name);
    if (!p)
        return -1;
    char path[AB_PATH], t[2048];
    snprintf(path, sizeof(path), "%s" AB_SEP "%s.dpr", p->dir, name);
    snprintf(t, sizeof(t), PROJECT_DPR, name);
    int bad = write_new(path, t);
    snprintf(path, sizeof(path), "%s" AB_SEP "Unit1.xfm", p->dir);
    snprintf(t, sizeof(t), FORM1_XFM, name);
    bad |= write_new(path, t);
    bad |= pas_new_unit(path, "Form1");
    char pas[AB_PATH];
    snprintf(pas, sizeof(pas), "%s" AB_SEP "Unit1.pas", p->dir);
    char *u = read_text(pas);              /* the button's handler, ready */
    const char *end = u ? strstr(u, "\r\nend.") : NULL;
    if (end && !strstr(u, "Button1Click")) {
        char add[600];
        snprintf(add, sizeof(add), "\r\nprocedure TForm1.Button1Click(Sender: TObject);\r\nbegin\r\n"
                 "  Label1.Caption := 'Hello from %s';\r\nend;\r\n", name);
        struct buf b = { 0 };
        put(&b, u, (size_t)(end - u));
        puts_(&b, add);
        puts_(&b, end);
        write_text(pas, b.s);
        free(b.s);
    }
    free(u);
    char main_file[160];
    snprintf(main_file, sizeof(main_file), "%s.dpr", name);
    project_add(p, main_file);
    project_add(p, "Unit1.pas");
    project_add(p, "Unit1.xfm");
    bad |= project_save(p);
    XfmObj *root = xfm_load(path, t, sizeof(t));
    if (root) {
        pas_sync_unit(path, root);          /* (its components, its units and its handler in the class) */
        xfm_free(root);
    }
    snprintf(out, n, "%s", p->path);
    project_free(p);
    return bad ? -1 : 0;
}
