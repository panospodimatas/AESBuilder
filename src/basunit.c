/* AESBuilder: Basic forms, as Visual Basic 6 keeps them -- a form's code is Form1.frm (VB6's code: Attribute
 * VB_Name, Option Explicit, its Subs) beside Form1.xfm, the form the designer writes; gxBasic reads the .xfm for the
 * form's controls and binds handlers by VB6's names: Button1_Click, Form_Load, opt_Click(Index As Integer) for a
 * control array (opt_0, opt_1 with Index = 0, 1).  Built with gxbasic (Basic -> C), then clang with gx's run time.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include "ab.h"
#include "xfm.h"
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

/* a form's code is Basic: its .frm is there, or the project is Basic and it has no C or C++ unit */
int bas_unit(const char *form_path)
{
    char p[AB_PATH];
    with_ext(form_path, ".frm", p, sizeof(p));
    if (exists(p))
        return 1;
    with_ext(form_path, ".c", p, sizeof(p));
    if (exists(p))
        return 0;
    with_ext(form_path, ".cpp", p, sizeof(p));
    return !exists(p) && project_is_basic(ab_project);
}

/* ---- VB6's events: the VCL's event, VB6's name, its parameters (a control array's Index comes first) ------- */

static const struct vbev {
    const char *vcl, *vb, *params;
} EV[] = {
    { "OnClick", "Click", "" },
    { "OnDblClick", "DblClick", "" },
    { "OnChange", "Change", "" },
    { "OnTimer", "Timer", "" },
    { "OnEnter", "GotFocus", "" },
    { "OnExit", "LostFocus", "" },
    { "OnKeyPress", "KeyPress", "KeyAscii As Integer" },
    { "OnKeyDown", "KeyDown", "KeyCode As Integer, Shift As Integer" },
    { "OnKeyUp", "KeyUp", "KeyCode As Integer, Shift As Integer" },
    { "OnMouseDown", "MouseDown", "Button As Integer, Shift As Integer, X As Single, Y As Single" },
    { "OnMouseUp", "MouseUp", "Button As Integer, Shift As Integer, X As Single, Y As Single" },
    { "OnMouseMove", "MouseMove", "Button As Integer, Shift As Integer, X As Single, Y As Single" },
    { "OnPaint", "Paint", "" },
    { "OnDrawCell", "DrawCell", "" },
    { "OnExecute", "Execute", "" },
    { "OnFind", "Find", "" },
    { "OnReplace", "Replace", "" },
    /* the form's */
    { "OnCreate", "Load", "" },
    { "OnShow", "Load", "" },
    { "OnResize", "Resize", "" },
    { "OnActivate", "Activate", "" },
    { "OnDeactivate", "Deactivate", "" },
    { "OnCloseQuery", "Unload", "Cancel As Integer" },
    { "OnClose", "Unload", "Cancel As Integer" },
};

static const struct vbev *vb_event(const char *vcl)
{
    for (size_t i = 0; i < sizeof(EV) / sizeof(EV[0]); i++)
        if (!strcmp(EV[i].vcl, vcl))
            return &EV[i];
    return NULL;
}

/* o is an element of a control array (opt_1 with Index = 1): its array's name in base */
static int array_of(const XfmObj *o, char *base, size_t n)
{
    snprintf(base, n, "%s", o->name);
    const char *ix = xfm_get(o, "Index");
    char *us = strrchr(base, '_');
    if (!ix || !us || us == base)
        return 0;
    *us = 0;
    return 1;
}

/* the designer's namer: Button1_Click, Form_Load, opt_Click */
int bas_handler_name(const XfmObj *o, const char *event, char *out, size_t n)
{
    const struct vbev *e = vb_event(event);
    char base[64];
    if (!o->parent)
        snprintf(base, sizeof(base), "Form");
    else
        array_of(o, base, sizeof(base));
    snprintf(out, n, "%s_%s", base, e ? e->vb : event + 2);
    return 1;
}

/* the object (in root's tree) whose event names handler */
static const XfmObj *named_by(const XfmObj *o, const char *event, const char *handler)
{
    const char *v = xfm_get(o, event);
    if (v && !strcmp(v, handler))
        return o;
    for (int i = 0; i < o->nkids; i++) {
        const XfmObj *f = named_by(o->kids[i], event, handler);
        if (f)
            return f;
    }
    return NULL;
}

/* the text of a file: its editor's when it is open, else the file's */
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

/* a Sub of that name in the text (Private/Public or neither), case as Basic has it: none */
static const char *find_sub(const char *text, const char *name)
{
    size_t k = strlen(name);
    for (const char *p = text; *p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : p + strlen(p)) {
        const char *s = p;
        while (*s == ' ' || *s == '\t')
            s++;
        if (!_strnicmp(s, "Private ", 8))
            s += 8;
        else if (!_strnicmp(s, "Public ", 7))
            s += 7;
        if (_strnicmp(s, "Sub ", 4))
            continue;
        s += 4;
        while (*s == ' ')
            s++;
        if (!_strnicmp(s, name, k) && (s[k] == '(' || s[k] == ' ' || s[k] == '\r' || s[k] == '\n' || !s[k]))
            return p;
    }
    return NULL;
}

/* a handler's Sub in Form1.frm: made when it has none, shown with the caret in its body */
int bas_add_handler(const char *form_path, const XfmObj *root, const char *event, const char *handler)
{
    char frm[AB_PATH];
    with_ext(form_path, ".frm", frm, sizeof(frm));
    if (!exists(frm) && bas_new_unit(form_path, root->name))
        return -1;
    if (ab_project && project_add(ab_project, frm) >= 0) {
        project_save(ab_project);
        ab_update();
    }
    AxControl *code = editor_open(frm);
    if (!code || ax_kind(code) != AX_CODEEDIT)
        return -1;
    const char *text = ax_text(code);
    int made = 0;
    if (!find_sub(text, handler)) {
        const struct vbev *e = vb_event(event);
        const XfmObj *o = named_by(root, event, handler);
        char base[64], params[200];
        int arr = o && o->parent && array_of(o, base, sizeof(base));
        snprintf(params, sizeof(params), "%s%s%s", arr ? "Index As Integer" : "", arr && e && *e->params ? ", " : "",
                 e ? e->params : "");
        const char *nl = strstr(text, "\r\n") ? "\r\n" : "\n";
        size_t n = strlen(text);
        char stub[600];
        snprintf(stub, sizeof(stub), "%s%sPrivate Sub %s(%s)%s    %sEnd Sub%s", n && text[n - 1] != '\n' ? nl : "", nl,
                 handler, params, nl, nl, nl);
        ax_code_send(code, SCI_APPENDTEXT, strlen(stub), (intptr_t)stub);
        made = 1;
        text = ax_text(code);
    }
    const char *at = find_sub(text, handler);
    int line = 1;
    for (const char *p = text; p < at; p++)
        line += *p == '\n';
    editor_goto(frm, line + 1, 5);
    ab_trace("stub: %s %s in %s, line %d", handler, made ? "made" : "there", path_name(frm), line);
    return 0;
}

/* ---- new files ------------------------------------------------------------------------------------------- */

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

/* Form1.frm for the form in form_path: VB6's head (its name is the file's, as gxBasic finds the .xfm by it) */
int bas_new_unit(const char *form_path, const char *form)
{
    (void)form;
    char frm[AB_PATH], base[128], t[600];
    with_ext(form_path, ".frm", frm, sizeof(frm));
    snprintf(base, sizeof(base), "%s", path_name(form_path));
    *strrchr(base, '.') = 0;
    snprintf(t, sizeof(t), "Attribute VB_Name = \"%s\"\r\nOption Explicit\r\n", base);
    return write_new(frm, t);
}

static const char FORM1_XFM[] =
    "object Form1: TForm1\r\n  Left = 0\r\n  Top = 0\r\n  Caption = '%s'\r\n  ClientHeight = 140\r\n  ClientWidth = 320\r\n"
    "  Position = poScreenCenter\r\n  object Label1: TLabel\r\n    Left = 24\r\n    Top = 24\r\n    Width = 272\r\n"
    "    Height = 20\r\n    AutoSize = False\r\n    Caption = 'Press the button.'\r\n  end\r\n  object Button1: TButton\r\n"
    "    Left = 112\r\n    Top = 80\r\n    Width = 96\r\n    Height = 28\r\n    Caption = '&Hello'\r\n    Default = True\r\n"
    "    TabOrder = 0\r\n    OnClick = Button1_Click\r\n  end\r\nend\r\n";

static const char FORM1_FRM[] =
    "Attribute VB_Name = \"Form1\"\r\nOption Explicit\r\n\r\n"
    "Private Sub Button1_Click()\r\n    Label1.Caption = \"Hello from %s\"\r\nEnd Sub\r\n";

/* a new Basic project in dir: Form1.frm (the first form starts the program), Form1.xfm, Name.axproj */
int bas_new_project(const char *dir, const char *name, char *out, size_t n)
{
    AbProject *p = project_create_empty(dir, name);
    if (!p)
        return -1;
    char path[AB_PATH], t[2048];
    snprintf(path, sizeof(path), "%s" AB_SEP "Form1.frm", p->dir);
    snprintf(t, sizeof(t), FORM1_FRM, name);
    int bad = write_new(path, t);
    snprintf(path, sizeof(path), "%s" AB_SEP "Form1.xfm", p->dir);
    snprintf(t, sizeof(t), FORM1_XFM, name);
    bad |= write_new(path, t);
    project_add(p, "Form1.frm");
    project_add(p, "Form1.xfm");
    bad |= project_save(p);
    snprintf(out, n, "%s", p->path);
    project_free(p);
    return bad ? -1 : 0;
}
