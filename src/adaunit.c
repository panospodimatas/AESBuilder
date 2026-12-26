/* AESBuilder: Ada forms -- Unit1.xfm's unit is the package Unit1, unit1.ads and unit1.adb (GNAT's file names: lower
 * case).  Between two comment lines of the specification the package's form is the IDE's, made again when the form is
 * saved or a handler is named: the form's type (a field a component), the form and its handlers' declarations; the
 * handlers' bodies are the program's, in unit1.adb.  At each build gen\ada\unit1-layout.ads and .adb are made, the
 * child package Unit1.Layout: the form's text and, by AESXCL.Forms, its names bound to the package's.  So the program
 * needs no .xfm beside it.  The program is the project's own procedure, hello.adb: Unit1.Layout.Load; Run.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif
#include "ab.h"
#include "xfm.h"
#include "intel.h"
#include <Scintilla.h>

#define MARK_BEGIN "--  AESBuilder: made from the form; changes here are lost"
#define MARK_END "--  AESBuilder: end"

static int exists(const char *p)
{
    struct stat st;
    return !stat(p, &st);
}

/* ---- names ----------------------------------------------------------------------------------------------- */

/* the word s is one of list's (blanks between; no case) */
static int listed(const char *list, const char *s)
{
    size_t k = strlen(s);
    for (const char *p = list; *p;) {
        size_t n = strcspn(p, " ");
        if (n == k && !_strnicmp(p, s, k))
            return 1;
        p += n + (p[n] == ' ');
    }
    return 0;
}

/* a name as Ada takes it: letters, digits and single underscores, no reserved word, none of the packages a form's
 * unit uses (a field Controls would hide AESXCL.Controls); "Exit" -> "Exit_Item" */
void ada_name(const char *name, char *out, size_t n)
{
    size_t k = 0;
    for (const char *p = name; *p && k + 8 < n; p++) {
        int c = (unsigned char)*p;
        if (c < 128 && isalnum(c)) {
            if (!k && isdigit(c))
                out[k++] = 'N';
            out[k++] = (char)c;
        } else if (k && out[k - 1] != '_') {
            out[k++] = '_';
        }
    }
    while (k && out[k - 1] == '_')
        k--;
    out[k] = 0;
    if (!k)
        snprintf(out, n, "Item");
    else if (listed("abort abs abstract accept access aliased all and array at begin body case constant declare delay "
                    "delta digits do else elsif end entry exception exit for function generic goto if in interface is "
                    "limited loop mod new not null of or others out overriding package parallel pragma private procedure "
                    "protected raise range record rem renames requeue return reverse select separate some subtype "
                    "synchronized tagged task terminate then type until use when while with xor "
                    "ada aesxcl controls dialogs forms gnat interfaces layout menus standard system", out))
        snprintf(out + k, n - k, "_Item");
}

/* the file a form's (or a program's) unit is in: its folder, its name as Ada's in lower case, ext */
static void unit_file(const char *path, const char *ext, char *out, size_t n)
{
    char base[128], name[140];
    snprintf(base, sizeof(base), "%s", path_name(path));
    char *dot = strrchr(base, '.');
    if (dot)
        *dot = 0;
    ada_name(base, name, sizeof(name));
    for (char *p = name; *p; p++)
        *p = (char)tolower((unsigned char)*p);
    snprintf(out, n, "%.*s%s%s", (int)(path_name(path) - path), path, name, ext);
}

/* the package's name: the .xfm's own, "Unit1" */
static void package_name(const char *form_path, char *out, size_t n)
{
    char base[128];
    snprintf(base, sizeof(base), "%s", path_name(form_path));
    char *dot = strrchr(base, '.');
    if (dot)
        *dot = 0;
    ada_name(base, out, n);
}

void ada_unit_path(const char *form_path, int spec, char *out, size_t n)
{
    unit_file(form_path, spec ? ".ads" : ".adb", out, n);
}

/* the form a unit (unit1.adb or .ads) belongs to: the project's Unit1.xfm; 0 none */
int ada_form_of(const char *unit, char *out, size_t n)
{
    char f[AB_PATH], u[AB_PATH], b[AB_PATH];
    snprintf(b, sizeof(b), "%s", unit);
    char *dot = strrchr(b, '.');
    if (!dot || dot < path_name(b))
        return 0;
    snprintf(dot, sizeof(b) - (size_t)(dot - b), ".adb");
    for (int i = 0; ab_project && i < ab_project->nfiles; i++) {
        project_file(ab_project, i, f, sizeof(f));
        const char *e = strrchr(path_name(f), '.');
        if (!e || (_stricmp(e, ".xfm") && _stricmp(e, ".dfm")))
            continue;
        unit_file(f, ".adb", u, sizeof(u));
        if (path_same(u, b)) {
            snprintf(out, n, "%s", f);
            return 1;
        }
    }
    snprintf(dot, sizeof(b) - (size_t)(dot - b), ".xfm");
    if (!exists(b))
        return 0;
    snprintf(out, n, "%s", b);
    return 1;
}

/* a form's unit is Ada: its .adb is there, or the project is Ada and the form has no other unit */
int ada_unit(const char *form_path)
{
    char p[AB_PATH];
    unit_file(form_path, ".adb", p, sizeof(p));
    if (exists(p))
        return 1;
    static const char *other[] = { ".c", ".cpp", ".frm", ".pas" };
    for (int i = 0; i < 4; i++) {
        snprintf(p, sizeof(p), "%s", form_path);
        char *dot = strrchr(p, '.');
        if (dot && dot > path_name(p))
            snprintf(dot, sizeof(p) - (size_t)(dot - p), "%s", other[i]);
        if (exists(p))
            return 0;
    }
    return project_is_ada(ab_project);
}

/* the events a form's text can bind in AESXCL for Ada (aesxcl.adb's names and forms' Bind).  Not among them: OnDestroy and
 * OnStatusChange, which the designer has, and others' forms' (OnMouseWheel: On_Mouse_Wheel sets it); said, left out */
static int has_event(const char *event)
{
    return listed("OnCreate OnClick OnDblClick OnChange OnEnter OnExit OnResize OnShow OnHide OnTimer OnSelect OnDropDown "
                  "OnCloseUp OnClickCheck OnScroll OnPopup OnMoved OnColumnClick OnSectionResize OnExpanded OnCollapsed "
                  "OnFind OnReplace OnExecute OnUpdate OnPaint OnLanguageChange OnActivate OnDeactivate OnKeyPress OnKeyDown "
                  "OnKeyUp OnMouseDown OnMouseMove OnMouseUp OnMouseOver OnClose OnCloseQuery OnDrawCell", event);
}

/* an event's parameters: AESXCL's handler types */
const char *ada_params(const char *event)
{
    static const char *const T[][2] = {
        { "OnKeyPress", "(Sender : in out Component'Class; Key : in out Wide_Wide_Character)" },
        { "OnKeyDown", "(Sender : in out Component'Class; Key : in out Key_Code; Shift : Shift_State)" },
        { "OnKeyUp", "(Sender : in out Component'Class; Key : in out Key_Code; Shift : Shift_State)" },
        { "OnMouseDown", "(Sender : in out Component'Class; Button : Mouse_Button; Shift : Shift_State; X, Y : Integer)" },
        { "OnMouseUp", "(Sender : in out Component'Class; Button : Mouse_Button; Shift : Shift_State; X, Y : Integer)" },
        { "OnMouseMove", "(Sender : in out Component'Class; Button : Mouse_Button; Shift : Shift_State; X, Y : Integer)" },
        { "OnMouseOver", "(Sender : in out Component'Class; Button : Mouse_Button; Shift : Shift_State; X, Y : Integer)" },
        { "OnClose", "(Sender : in out Component'Class; Action : in out Close_Action)" },
        { "OnCloseQuery", "(Sender : in out Component'Class; Can_Close : in out Boolean)" },
        { "OnDrawCell", "(Sender : in out Component'Class; Col, Row : Integer; Area : Rectangle; State : Cell_State)" },
    };
    for (size_t i = 0; i < sizeof(T) / sizeof(T[0]); i++)
        if (!strcmp(T[i][0], event))
            return T[i][1];
    return "(Sender : in out Component'Class)";
}

/* a class's events (dclass.c's) and AESXCL's newer ones, which the Inspector offers for Ada: a key's OnKeyUp where there
 * is OnKeyDown, a form's OnActivate and OnDeactivate */
const char *ada_events(const char *events)
{
    static char out[400];
    if (!events)
        return NULL;
    snprintf(out, sizeof(out), "%s%s%s", events, strstr(events, "OnKeyDown") ? " OnKeyUp" : "",
             strstr(events, "OnCloseQuery") ? " OnActivate OnDeactivate" : "");
    return out;
}

/* a component's Ada type ("Controls.Check_Box"); NULL none: the form has it, the program does not reach it */
static const char *ada_type(const char *cls)
{
    static const char *const ODD[][2] = {   /* (the rest: TCheckBox -> Check_Box) */
        { "TBitBtn", "Controls.Bitmap_Button" }, { "TShape", "Controls.Shape_Control" },
        { "THLine", "Controls.Horizontal_Line" }, { "TVLine", "Controls.Vertical_Line" },
        { "TSelectDirectoryDialog", "Dialogs.Folder_Dialog" },
    };
    for (size_t i = 0; i < sizeof(ODD) / sizeof(ODD[0]); i++)
        if (!strcmp(ODD[i][0], cls))
            return ODD[i][1];
    static const char MENUS[] = "TMenuItem TPopupMenu TMainMenu";
    static const char DIALOGS[] = "TOpenDialog TSaveDialog TColorDialog TFontDialog TFindDialog TReplaceDialog";
    static const char CONTROLS[] =
        "TImageList TTabSheet TLabel TButton TCheckBox TRadioButton TEdit TMaskEdit TComboBox TDropDownList TListBox "
        "TCheckListBox TDriveComboBox TDirectoryListBox TFileListBox TTrackBar TUpDown TRichEdit TMemo TProgressBar "
        "TImage TPictureBox TListView TWebBrowser TPaintBox TTimer TActionList TPanel TGroupBox TScrollBox TToolBar "
        "TRadioGroup TTabControl TPageControl TSplitter TBevel THeaderControl TStringGrid TDrawGrid TTreeView "
        "TValueListEditor TMonthCalendar TColorBox TDateTimePicker TSpeedButton TLabeledEdit TStaticText TStatusBar "
        "TLayout TScrollBar TToolButton TAction";
    const char *pack = listed(MENUS, cls) ? "Menus" : listed(DIALOGS, cls) ? "Dialogs" : listed(CONTROLS, cls) ? "Controls" : NULL;
    if (!pack)
        return NULL;
    static char out[80];
    size_t k = (size_t)snprintf(out, sizeof(out), "%s.", pack);
    for (const char *p = cls + 1; *p && k + 2 < sizeof(out); p++) {
        if (p > cls + 1 && isupper((unsigned char)*p))
            out[k++] = '_';
        out[k++] = *p;
    }
    out[k] = 0;
    return out;
}

/* ---- text ------------------------------------------------------------------------------------------------ */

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

/* the new text: into its editor (one undo step, the caret kept) when open, else the file, if it is new */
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
    int bad = fclose(f) != 0;
    intel_written(path);
    return bad ? -1 : 0;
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

/* the word at p is w (no case, as Ada), a word's end after it */
static int word_is(const char *p, const char *w)
{
    size_t k = strlen(w);
    return !_strnicmp(p, w, k) && !isalnum((unsigned char)p[k]) && p[k] != '_';
}

/* the first line that starts with a, then b (NULL: a alone); NULL none */
static const char *find_line(const char *text, const char *a, const char *b)
{
    for (const char *l = text; *l; l = line_end(l)) {
        const char *s = skip_ws(l);
        if (word_is(s, a) && (!b || word_is(skip_ws(s + strlen(a)), b)))
            return l;
    }
    return NULL;
}

static const char *find_mark(const char *text, const char *mark)
{
    for (const char *l = text; *l; l = line_end(l))
        if (!strncmp(skip_ws(l), mark, strlen(mark)))
            return l;
    return NULL;
}

/* ---- what the form has ------------------------------------------------------------------------------------ */

struct handler {
    char name[128];                         /* the .xfm's; ada_name's is the procedure's */
    const char *event;                      /* its first */
};

static void handlers(const XfmObj *o, struct handler *h, int *n)
{
    for (int i = 0; i < o->nprops; i++) {
        const char *ev = o->props[i].name, *v = o->props[i].value;
        if (strncmp(ev, "On", 2) || !isupper((unsigned char)ev[2]) || !v || !isalpha((unsigned char)*v) || !has_event(ev))
            continue;
        int seen = 0;
        for (int k = 0; k < *n; k++)
            seen |= !_stricmp(h[k].name, v);
        if (!seen && *n < 256) {
            snprintf(h[*n].name, sizeof(h[*n].name), "%s", v);
            h[(*n)++].event = ev;
        }
    }
    for (int i = 0; i < o->nkids; i++)
        handlers(o->kids[i], h, n);
}

static int widest(const XfmObj *o)
{
    int w = 0;
    for (int i = 0; i < o->nkids; i++) {
        char name[80];
        ada_name(o->kids[i]->name, name, sizeof(name));
        int k = ada_type(o->kids[i]->cls) ? (int)strlen(name) : 0, sub = widest(o->kids[i]);
        w = k > w ? k : w;
        w = sub > w ? sub : w;
    }
    return w;
}

static void fields(const XfmObj *o, int w, struct buf *b, int *n)
{
    for (int i = 0; i < o->nkids; i++) {
        const char *type = ada_type(o->kids[i]->cls);
        char name[80], t[240];
        ada_name(o->kids[i]->name, name, sizeof(name));
        if (type)
            snprintf(t, sizeof(t), "      %-*s : %s;\r\n", w, name, type), ++*n;
        else
            snprintf(t, sizeof(t), "      --  %s: %s has no Ada type\r\n", o->kids[i]->name, o->kids[i]->cls);
        puts_(b, t);
        fields(o->kids[i], w, b, n);
    }
}

static int uses(const XfmObj *o, const char *pack)
{
    for (int i = 0; i < o->nkids; i++) {
        const char *type = ada_type(o->kids[i]->cls);
        if ((type && !strncmp(type, pack, strlen(pack)) && type[strlen(pack)] == '.') || uses(o->kids[i], pack))
            return 1;
    }
    return 0;
}

/* a new handler's name, as Ada writes names: Button1_Click, Form_Create */
int ada_handler_name(const XfmObj *o, const char *event, char *out, size_t n)
{
    char base[80] = "Form";
    if (o->parent)
        ada_name(o->name, base, sizeof(base));
    size_t k = (size_t)snprintf(out, n, "%s", base);
    for (const char *p = event + 2; *p && k + 2 < n; p++) {
        if (isupper((unsigned char)*p))
            out[k++] = '_';
        out[k++] = *p;
    }
    out[k] = 0;
    return 1;
}

/* "procedure NAME", then its parameters: on the next line when they are long */
static void declaration(struct buf *b, const char *name, const char *event)
{
    const char *params = ada_params(event);
    char t[500];
    snprintf(t, sizeof(t), "   procedure %s%s%s", name, strlen(name) + strlen(params) > 95 ? "\r\n     " : " ", params);
    puts_(b, t);
}

/* ---- the specification made again: the form's part, the with clauses it needs ------------------------------ */

int ada_sync_unit(const char *form_path, const XfmObj *root)
{
    char ads[AB_PATH], form[80], t[400], pack[140];
    ada_unit_path(form_path, 1, ads, sizeof(ads));
    package_name(form_path, pack, sizeof(pack));
    ada_name(root->name, form, sizeof(form));
    char *text = read_text(ads);
    if (!text)
        return -1;
    const char *p = text, *package = find_line(text, "package", NULL);
    struct buf b = { 0 };
    if (!package) {
        free(text);
        ab_trace("unit: %s has no package", path_name(ads));
        return -1;
    }
    static const char *const PACKS[] = { "Controls", "Dialogs", "Forms", "Menus" };
    char missing[200] = "";
    for (int i = 0; i < 4; i++) {
        char want[40];
        int have = 0;
        snprintf(want, sizeof(want), "AESXCL.%s", PACKS[i]);
        for (const char *s = text; s < package && !have; s++)
            have = !_strnicmp(s, want, strlen(want)) && !isalnum((unsigned char)s[strlen(want)]) && s[strlen(want)] != '_';
        if (!have && (!strcmp(PACKS[i], "Forms") || uses(root, PACKS[i])))
            snprintf(missing + strlen(missing), sizeof(missing) - strlen(missing), "with %s;\r\n", want);
    }
    if (missing[0]) {                       /* beside the unit's own, or before the package */
        const char *w = find_line(text, "with", NULL);
        const char *at = w && w < package ? w : package;
        put(&b, p, (size_t)(at - p));
        puts_(&b, missing);
        if (at == package)
            puts_(&b, "\r\n");
        p = at;
    }
    const char *from = find_mark(text, MARK_BEGIN), *to = from ? find_mark(from, MARK_END) : NULL;
    if (!to) {                              /* (its lines are gone: put after "package Unit1 is") */
        from = package;
        while (*from && !(word_is(from, "is") && (from == text || isspace((unsigned char)from[-1]))))
            from++;
        from = line_end(from);
        to = from;
        put(&b, p, (size_t)(from - p));
        puts_(&b, "\r\n   use AESXCL;\r\n\r\n");
    } else {
        put(&b, p, (size_t)(from - p));
        to = line_end(to);
    }
    struct handler hs[256];
    int nh = 0, nf = 0;
    handlers(root, hs, &nh);
    struct buf fs = { 0 };
    fields(root, widest(root), &fs, &nf);
    puts_(&b, "   " MARK_BEGIN "\r\n");
    snprintf(t, sizeof(t), "   type %s_Type is new Forms.Form with record\r\n", form);
    puts_(&b, t);
    if (fs.s)
        puts_(&b, fs.s);
    if (!nf)
        puts_(&b, "      null;\r\n");
    snprintf(t, sizeof(t), "   end record;\r\n\r\n   %s : %s_Type;\r\n", form, form);
    puts_(&b, t);
    for (int i = 0; i < nh; i++) {
        char name[140];
        ada_name(hs[i].name, name, sizeof(name));
        puts_(&b, i ? "" : "\r\n");
        declaration(&b, name, hs[i].event);
        puts_(&b, ";\r\n");
    }
    puts_(&b, "   " MARK_END "\r\n");
    puts_(&b, to);
    int r = write_text(ads, b.s);
    ab_trace("unit: %s, %d handlers", path_name(ads), nh);
    free(fs.s);
    free(b.s);
    free(text);
    return r;
}

/* ---- a handler's body -------------------------------------------------------------------------------------- */

static void body_of(struct buf *b, const char *name, const char *event, const char *statement)
{
    char t[600];
    declaration(b, name, event);
    snprintf(t, sizeof(t), " is\r\n   begin\r\n      %s\r\n   end %s;\r\n\r\n", statement, name);
    puts_(b, t);
}

/* where a new body goes: before the package body's own statements (a "begin" as far left as "package"), or its end */
static const char *bodies_end(const char *text)
{
    const char *last = NULL, *package = find_line(text, "package", "body");
    size_t in = package ? (size_t)(skip_ws(package) - package) : 0;
    for (const char *l = package; l && *l; l = line_end(l)) {
        const char *s = skip_ws(l);
        if ((size_t)(s - l) == in && word_is(s, "begin"))
            return l;
        if (word_is(s, "end"))
            last = l;
    }
    return last;
}

int ada_add_handler(const char *form_path, const XfmObj *root, const char *event, const char *handler)
{
    char adb[AB_PATH], name[140];
    ada_unit_path(form_path, 0, adb, sizeof(adb));
    if (!has_event(event)) {
        char t[200];
        snprintf(t, sizeof(t), "%s: a form in Ada does not have this event; the handler is not called", event);
        build_message(t);
        ab_trace("stub: no %s in Ada", event);
        return -1;
    }
    if (!exists(adb) && ada_new_unit(form_path, root->name))
        return -1;
    ada_sync_unit(form_path, root);
    ada_name(handler, name, sizeof(name));
    AxControl *code = editor_open(adb);
    if (!code || ax_kind(code) != AX_CODEEDIT)
        return -1;
    const char *text = ax_text(code);
    int made = 0;
    if (!find_line(text, "procedure", name)) {
        const char *at = bodies_end(text);
        struct buf b = { 0 };
        body_of(&b, name, event, "null;");
        if (!strstr(text, "\r\n")) {        /* (the file's own line ends) */
            char *w = b.s;
            for (const char *r = b.s; *r; r++)
                if (*r != '\r')
                    *w++ = *r;
            *w = 0;
        }
        ax_code_send(code, SCI_INSERTTEXT, (uintptr_t)(at ? at - text : (intptr_t)strlen(text)), (intptr_t)b.s);
        free(b.s);
        made = 1;
        text = ax_text(code);
    }
    /* the caret on the body's first statement */
    const char *at = find_line(text, "procedure", name), *go = at;
    while (go && *go && !word_is(skip_ws(go), "begin"))
        go = line_end(go);
    int line = 1, body = 2;
    for (const char *p = text; at && p < at; p++)
        line += *p == '\n';
    for (const char *p = text; go && p < go; p++)
        body += *p == '\n';
    editor_goto(adb, body, 7);
    ab_trace("stub: %s %s in %s, line %d", name, made ? "made" : "there", path_name(adb), line);
    return 0;
}

/* ---- new files: a unit for a form, a project ---------------------------------------------------------------- */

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

/* a form's unit made: its handlers' bodies are there from the start (statement: what each does) */
static int new_unit(const char *form_path, const char *form, const char *statement)
{
    char path[AB_PATH], pack[140], t[1024], err[300];
    struct buf b = { 0 };
    package_name(form_path, pack, sizeof(pack));
    ada_unit_path(form_path, 1, path, sizeof(path));
    snprintf(t, sizeof(t),
             "with AESXCL.Forms;\r\n\r\npackage %s is\r\n\r\n   use AESXCL;\r\n\r\n   " MARK_BEGIN "\r\n   " MARK_END
             "\r\n\r\n   --  The unit's own declarations\r\n\r\nend %s;\r\n", pack, pack);
    int fresh = !exists(path), bad = write_new(path, t);
    XfmObj *root = exists(form_path) ? xfm_load(form_path, err, sizeof(err)) : xfm_new("TForm", form);
    if (fresh && !bad && root)              /* (the form's part) */
        ada_sync_unit(form_path, root);
    snprintf(t, sizeof(t), "package body %s is\r\n\r\n", pack);
    puts_(&b, t);
    struct handler hs[256];
    int nh = 0;
    if (root)
        handlers(root, hs, &nh);
    for (int i = 0; i < nh; i++) {
        char name[140];
        ada_name(hs[i].name, name, sizeof(name));
        body_of(&b, name, hs[i].event, statement);
    }
    snprintf(t, sizeof(t), "end %s;\r\n", pack);
    puts_(&b, t);
    ada_unit_path(form_path, 0, path, sizeof(path));
    bad |= write_new(path, b.s);
    free(b.s);
    xfm_free(root);
    return bad ? -1 : 0;
}

int ada_new_unit(const char *form_path, const char *form)
{
    return new_unit(form_path, form, "null;");
}

/* the project's program: the .adb named as the project, else the first without a specification */
int ada_main(const AbProject *p, char *out, size_t n)
{
    char f[AB_PATH], s[AB_PATH], own[AB_PATH], t[AB_PATH];
    int found = 0;
    snprintf(t, sizeof(t), "%s" AB_SEP "%s.x", p->dir, p->name);
    unit_file(t, ".adb", own, sizeof(own));
    for (int i = 0; i < p->nfiles; i++) {
        project_file(p, i, f, sizeof(f));
        char *e = strrchr((char *)path_name(f), '.');
        if (!e || _stricmp(e, ".adb"))
            continue;
        snprintf(s, sizeof(s), "%.*s.ads", (int)(e - f), f);
        if (exists(s))
            continue;
        if (!found || path_same(f, own))
            snprintf(out, n, "%s", f);
        found = 1;
    }
    return found;
}

/* a new form in an Ada project: the program's "with Unit2.Layout;" and "Unit2.Layout.Load;" */
void ada_add_form_to_main(const char *form_path, const char *form)
{
    char main_file[AB_PATH], pack[140], t[300];
    if (!ab_project || !ada_main(ab_project, main_file, sizeof(main_file)))
        return;
    char *text = read_text(main_file);
    if (!text)
        return;
    package_name(form_path, pack, sizeof(pack));
    const char *with = NULL, *load = NULL, *begin = find_line(text, "begin", NULL), *proc = find_line(text, "procedure", NULL);
    for (const char *l = text; *l; l = line_end(l)) {
        const char *e = line_end(l), *at = strstr(l, ".Layout.Load");
        if (proc && l < proc && word_is(skip_ws(l), "with"))
            with = e;
        if (at && at < e)
            load = e;
    }
    if (!load && begin)
        load = line_end(begin);
    if (!proc || !load || load < proc) {
        ab_trace("program: %s kept as it is", path_name(main_file));
        free(text);
        return;
    }
    struct buf b = { 0 };
    const char *at = with ? with : text;
    put(&b, text, (size_t)(at - text));
    snprintf(t, sizeof(t), "with %s.Layout;\r\n", pack);
    puts_(&b, t);
    put(&b, at, (size_t)(load - at));
    snprintf(t, sizeof(t), "   %s.Layout.Load;\r\n", pack);
    puts_(&b, t);
    puts_(&b, load);
    write_text(main_file, b.s);
    free(b.s);
    free(text);
    ab_trace("program: %s makes %s", path_name(main_file), form);
}

static const char FORM1_XFM[] =
    "object Form1: TForm1\r\n  Left = 0\r\n  Top = 0\r\n  Caption = '%s'\r\n  ClientHeight = 140\r\n  ClientWidth = 320\r\n"
    "  Position = poScreenCenter\r\n  object Label1: TLabel\r\n    Left = 24\r\n    Top = 24\r\n    Width = 272\r\n"
    "    Height = 20\r\n    AutoSize = False\r\n    Caption = 'Press the button.'\r\n  end\r\n  object Button1: TButton\r\n"
    "    Left = 112\r\n    Top = 80\r\n    Width = 96\r\n    Height = 28\r\n    Caption = '&Hello'\r\n    Default = True\r\n"
    "    TabOrder = 0\r\n    OnClick = Button1_Click\r\n  end\r\nend\r\n";

static const char PROJECT_ADB[] =
    "with AESXCL.Application;\r\nwith Unit1.Layout;\r\n\r\nprocedure %s is\r\nbegin\r\n   Unit1.Layout.Load;\r\n"
    "   AESXCL.Application.Run (Unit1.Form1);\r\nend %s;\r\n";

/* a string's text as an Ada string literal's: its quotes doubled */
static void ada_string(const char *s, char *out, size_t n)
{
    size_t k = 0;
    for (; *s && k + 3 < n; s++) {
        if (*s == '"')
            out[k++] = '"';
        out[k++] = *s;
    }
    out[k] = 0;
}

/* a new Ada project in dir: hello.adb (the program), unit1.ads, unit1.adb, Unit1.xfm (Form1: a label, a button, its
 * OnClick) and Name.axproj; its path written to out */
int ada_new_project(const char *dir, const char *name, char *out, size_t n)
{
    AbProject *p = project_create_empty(dir, name);
    if (!p)
        return -1;
    snprintf(p->cflags, sizeof(p->cflags), "-O1");       /* (gxada's own options) */
    char path[AB_PATH], main_file[AB_PATH], proc[140], t[2048], q[300];
    ada_name(name, proc, sizeof(proc));
    if (!_stricmp(proc, "Unit1"))           /* (the form's package has that name) */
        strcat(proc, "_Main");
    snprintf(path, sizeof(path), "%s" AB_SEP "%s.x", p->dir, proc);
    unit_file(path, ".adb", main_file, sizeof(main_file));
    snprintf(t, sizeof(t), PROJECT_ADB, proc, proc);
    int bad = write_new(main_file, t);
    snprintf(path, sizeof(path), "%s" AB_SEP "Unit1.xfm", p->dir);
    snprintf(t, sizeof(t), FORM1_XFM, name);
    bad |= write_new(path, t);
    ada_string(name, q, sizeof(q));         /* (the button's handler, ready) */
    snprintf(t, sizeof(t), "Form1.Label1.Set_Caption (\"Hello from %s\");", q);
    bad |= new_unit(path, "Form1", t);
    project_add(p, main_file);
    project_add(p, "unit1.adb");
    project_add(p, "unit1.ads");
    project_add(p, "Unit1.xfm");
    bad |= project_save(p);
    snprintf(out, n, "%s", p->path);
    project_free(p);
    return bad ? -1 : 0;
}

/* ---- at a build: each form's Layout --------------------------------------------------------------------------- */

/* events Ada has not, taken out of the form (o is a copy); each said in log, a warning at the form's file */
static void drop_events(XfmObj *o, const char *file, struct buf *log)
{
    for (int i = o->nprops - 1; i >= 0; i--) {
        char t[AB_PATH + 300], ev[80];
        snprintf(ev, sizeof(ev), "%s", o->props[i].name);
        if (strncmp(ev, "On", 2) || !isupper((unsigned char)ev[2]) || has_event(ev))
            continue;
        snprintf(t, sizeof(t), "%s:1:1: warning: %s.%s: a form in Ada does not have this event\n", file, o->name, ev);
        puts_(log, t);
        xfm_set(o, ev, NULL);
    }
    for (int i = 0; i < o->nkids; i++)
        drop_events(o->kids[i], file, log);
}

static void binds(const XfmObj *o, const char *pack, const char *form, struct buf *b)
{
    for (int i = 0; i < o->nkids; i++) {
        if (ada_type(o->kids[i]->cls)) {
            char name[80], t[500];
            ada_name(o->kids[i]->name, name, sizeof(name));
            snprintf(t, sizeof(t), "%s\r\n         Forms.Bind (\"%s\", %s.%s.%s)", b->s ? "," : "", o->kids[i]->name, pack, form, name);
            puts_(b, t);
        }
        binds(o->kids[i], pack, form, b);
    }
}

#define CHUNK 100                           /* the form's lines a constant has: the compiler folds each */

int ada_layout(const char *form_path, const char *gen, char **log)
{
    char err[300], pack[140], form[80], t[1200], path[AB_PATH];
    struct buf lg = { 0 }, b = { 0 }, bd = { 0 };
    *log = NULL;
    XfmObj *root = xfm_load(form_path, err, sizeof(err));
    if (!root) {
        snprintf(t, sizeof(t), "%s:%d:1: error: %s\n", form_path, !strncmp(err, "line ", 5) ? atoi(err + 5) : 1, err);
        *log = _strdup(t);
        return -1;
    }
    drop_events(root, form_path, &lg);
    package_name(form_path, pack, sizeof(pack));
    ada_name(root->name, form, sizeof(form));
    char *text = xfm_write(root);
    snprintf(t, sizeof(t), "--  Made by AESBuilder from %s at each build\r\n\r\nwith AESXCL.Forms;\r\n\r\npackage body %s.Layout is\r\n\r\n"
             "   use AESXCL;\r\n\r\n   LF : constant Character := ASCII.LF;\r\n", path_name(form_path), pack);
    puts_(&b, t);
    int n = 0;
    for (const char *l = text; *l; l = line_end(l), n++) {
        const char *e = line_end(l);
        if (n % CHUNK == 0) {
            snprintf(t, sizeof(t), "%s\r\n   Text_%d : constant String :=\r\n     \"", n ? ";\r\n" : "", n / CHUNK + 1);
            puts_(&b, t);
        } else {
            puts_(&b, " &\r\n     \"");
        }
        for (const char *p = l; p < e; p++) {
            if (*p == '"')
                puts_(&b, "\"\"");
            else if (*p == '\t')
                puts_(&b, "\" & ASCII.HT & \"");
            else if (*p != '\r' && *p != '\n')
                put(&b, p, 1);
        }
        puts_(&b, "\" & LF");
    }
    free(text);
    puts_(&b, ";\r\n\r\n   procedure Load is\r\n   begin\r\n");
    snprintf(t, sizeof(t), "      %s.%s.Load_Text\r\n        (", pack, form);
    puts_(&b, t);
    for (int i = 0; i * CHUNK < n; i++) {
        snprintf(t, sizeof(t), "%sText_%d", i ? " & " : "", i + 1);
        puts_(&b, t);
    }
    binds(root, pack, form, &bd);
    struct handler hs[256];
    int nh = 0;
    handlers(root, hs, &nh);
    for (int i = 0; i < nh; i++) {
        char name[140];
        ada_name(hs[i].name, name, sizeof(name));
        snprintf(t, sizeof(t), "%s\r\n         Forms.Bind (\"%s\", %s.%s'Access)", bd.s ? "," : "", hs[i].name, pack, name);
        puts_(&bd, t);
    }
    puts_(&b, ",\r\n        [");
    puts_(&b, bd.s ? bd.s + 11 : "");       /* (after the first's line end and blanks) */
    snprintf(t, sizeof(t), "]);\r\n   end Load;\r\n\r\nend %s.Layout;\r\n", pack);
    puts_(&b, t);
    char base[140];
    snprintf(base, sizeof(base), "%s", pack);
    for (char *p = base; *p; p++)
        *p = (char)tolower((unsigned char)*p);
    snprintf(path, sizeof(path), "%s" AB_SEP "%s-layout.adb", gen, base);
    int bad = write_text(path, b.s);
    snprintf(t, sizeof(t), "--  Made by AESBuilder from %s at each build\r\n\r\npackage %s.Layout is\r\n\r\n   procedure Load;\r\n"
             "   --  Make the form as it was designed, its components and handlers %s's\r\n\r\nend %s.Layout;\r\n",
             path_name(form_path), pack, pack, pack);
    snprintf(path, sizeof(path), "%s" AB_SEP "%s-layout.ads", gen, base);
    bad |= write_text(path, t);
    if (bad)
        puts_(&lg, "AESBuilder: error: the gen folder could not be written\n");
    *log = lg.s;
    free(b.s);
    free(bd.s);
    xfm_free(root);
    return bad ? -1 : 0;
}
