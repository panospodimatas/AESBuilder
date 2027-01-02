/* AESBuilder: C++ forms, as C++Builder keeps them -- Unit1.xfm's unit is Unit1.cpp and Unit1.h: the header's
 * __published section (a field a component, the handlers' declarations) and its AX_PUBLISHED list (what C++Builder's
 * RTTI would say: AESXCL's LoadForm reads the form file at run time by it) are the IDE's, made again from the form
 * when it is saved or a handler is named; the handlers' bodies are the program's, in Unit1.cpp.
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

/* a form's unit is C++ when its .cpp is there, or the project's sources are */
int cpp_unit(const char *form_path)
{
    char cpp[AB_PATH];
    with_ext(form_path, ".cpp", cpp, sizeof(cpp));
    char c[AB_PATH];
    with_ext(form_path, ".c", c, sizeof(c));
    if (exists(cpp))
        return 1;
    return !exists(c) && project_is_cpp(ab_project);
}

/* an event's parameters, as C++Builder declares its handlers */
const char *cpp_params(const char *event)
{
    if (!strcmp(event, "OnKeyPress"))
        return "(TObject *Sender, WideChar &Key)";
    if (!strcmp(event, "OnKeyDown") || !strcmp(event, "OnKeyUp"))
        return "(TObject *Sender, Word &Key, TShiftState Shift)";
    if (!strcmp(event, "OnClose"))
        return "(TObject *Sender, TCloseAction &Action)";
    if (!strcmp(event, "OnCloseQuery"))
        return "(TObject *Sender, bool &CanClose)";
    if (!strcmp(event, "OnMouseDown") || !strcmp(event, "OnMouseUp"))
        return "(TObject *Sender, TMouseButton Button, TShiftState Shift, int X, int Y)";
    if (!strcmp(event, "OnMouseMove"))
        return "(TObject *Sender, TShiftState Shift, int X, int Y)";
    return "(TObject *Sender)";
}

/* ---- the text of a unit's file: its editor's when it is open, else the file's ---------------------------- */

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

/* ---- what the form has: its components (in order), its handlers (each once, its first event's kind) ------- */

struct handler {
    char name[128];
    const char *event;
};

static void handlers(const XfmObj *o, struct handler *h, int *n)
{
    for (int i = 0; i < o->nprops; i++) {
        const char *ev = o->props[i].name, *v = o->props[i].value;
        if (strncmp(ev, "On", 2) || !isupper((unsigned char)ev[2]) || !v || !isalpha((unsigned char)*v))
            continue;
        int seen = 0;
        for (int k = 0; k < *n; k++)
            seen |= !strcmp(h[k].name, v);
        if (!seen && *n < 256) {
            snprintf(h[*n].name, sizeof(h[*n].name), "%s", v);
            h[(*n)++].event = ev;
        }
    }
    for (int i = 0; i < o->nkids; i++)
        handlers(o->kids[i], h, n);
}

static void fields(const XfmObj *o, struct buf *b, int published_list)
{
    for (int i = 0; i < o->nkids; i++) {
        char t[200];
        if (published_list)
            snprintf(t, sizeof(t), " AX_FIELD(%s)", o->kids[i]->name);
        else
            snprintf(t, sizeof(t), "    %s *%s;\r\n", o->kids[i]->cls, o->kids[i]->name);
        puts_(b, t);
        fields(o->kids[i], b, published_list);
    }
}

/* ---- the header made again: its __published section and its AX_PUBLISHED list --------------------------- */

static const char *line_end(const char *p)
{
    const char *e = strchr(p, '\n');
    return e ? e + 1 : p + strlen(p);
}

/* the next line from p that starts (its first word) with "private:", "public:" or "protected:" */
static const char *next_access(const char *p)
{
    for (; *p; p = line_end(p)) {
        const char *s = p;
        while (*s == ' ' || *s == '\t')
            s++;
        if (!strncmp(s, "private:", 8) || !strncmp(s, "public:", 7) || !strncmp(s, "protected:", 10))
            return p;
    }
    return NULL;
}

/* where name is in from..to with a parameter list after it: the list, its length to n; NULL none */
static const char *param_list(const char *from, const char *to, const char *name, size_t *n)
{
    size_t k = strlen(name);
    for (const char *p = from; (p = strstr(p, name)) != NULL && p < to; p += k) {
        const char *s = p + k;
        if (p > from && (isalnum((unsigned char)p[-1]) || p[-1] == '_'))
            continue;
        while (isspace((unsigned char)*s))
            s++;
        int depth = 0;
        for (const char *e = s; *s == '(' && e < to; e++) {
            depth += (*e == '(') - (*e == ')');
            if (!depth) {
                *n = (size_t)(e + 1 - s);
                return s;
            }
        }
    }
    return NULL;
}

/* a handler's declaration.  One that has more than its Sender stays as it is written (from..to: the __published section); an
 * event this file does not know (cpp_params) has the parameters of the handler's body in code: the program does not build
 * with others */
static void declare(struct buf *b, const char *from, const char *to, const char *code, const char *cls, const char *name,
                    const char *params)
{
    static const char was[] = "(TObject *Sender)";
    char full[300];
    size_t n = 0, nb = 0;
    const char *have = param_list(from, to, name, &n), *end = have ? strchr(have + n, ';') : NULL;
    if (have && end && end < to && !(n == sizeof(was) - 1 && !strncmp(have, was, n))) {
        const char *l = have;
        while (l > from && l[-1] != '\n')
            l--;
        end = line_end(end);
        put(b, l, (size_t)(end - l));
        return;
    }
    snprintf(full, sizeof(full), "%s::%s", cls, name);
    const char *body = code ? param_list(code, code + strlen(code), full, &nb) : NULL;
    puts_(b, "    void __fastcall ");
    puts_(b, name);
    if (body)
        put(b, body, nb);
    else
        puts_(b, params);
    puts_(b, ";\r\n");
}

int cpp_sync_header(const char *form_path, const XfmObj *root)
{
    char h_path[AB_PATH];
    with_ext(form_path, ".h", h_path, sizeof(h_path));
    char *text = read_text(h_path);
    if (!text)
        return -1;
    struct handler hs[256];
    int nh = 0;
    handlers(root, hs, &nh);
    struct buf b = { 0 };
    /* __published: the IDE's components and handlers */
    const char *pub = strstr(text, "__published:");
    const char *after = pub ? line_end(pub) : NULL, *to = after ? next_access(after) : NULL;
    if (pub && to) {
        put(&b, text, (size_t)(after - text));
        fields(root, &b, 0);
        char cpp[AB_PATH];
        with_ext(form_path, ".cpp", cpp, sizeof(cpp));
        char *code = read_text(cpp);
        for (int i = 0; i < nh; i++)
            declare(&b, after, to, code, root->cls, hs[i].name, cpp_params(hs[i].event));
        free(code);
        puts_(&b, to);
    } else {
        puts_(&b, text);
    }
    free(text);
    text = b.s;
    b.s = NULL, b.n = b.cap = 0;
    /* AX_PUBLISHED(TForm1, ...): what the run time knows of the class */
    struct buf list = { 0 };
    char head[200];
    snprintf(head, sizeof(head), "AX_PUBLISHED(%s,", root->cls);
    puts_(&list, head);
    fields(root, &list, 1);
    for (int i = 0; i < nh; i++) {
        char t[160];
        snprintf(t, sizeof(t), " AX_HANDLER(%s)", hs[i].name);
        puts_(&list, t);
    }
    puts_(&list, ")");
    const char *ax = strstr(text, "AX_PUBLISHED(");
    if (ax) {
        int depth = 0;
        const char *e = ax;
        for (; *e; e++) {
            if (*e == '(')
                depth++;
            else if (*e == ')' && --depth == 0)
                break;
        }
        if (*e) {
            put(&b, text, (size_t)(ax - text));
            puts_(&b, list.s);
            puts_(&b, e + 1);
        }
    } else {                                /* (none yet: after "public:") */
        const char *pubs = strstr(text, "public:");
        if (pubs) {
            const char *le = line_end(pubs);
            put(&b, text, (size_t)(le - text));
            puts_(&b, "    // what C++Builder's RTTI says of the class (AESBuilder keeps it): its components and handlers\r\n    ");
            puts_(&b, list.s);
            puts_(&b, "\r\n");
            puts_(&b, le);
        }
    }
    free(list.s);
    int r = write_text(h_path, b.s ? b.s : text);
    ab_trace("header: %s, %d handlers", path_name(h_path), nh);
    free(b.s);
    free(text);
    return r;
}

/* ---- a handler's stub in Unit1.cpp ------------------------------------------------------------------------ */

int cpp_add_handler(const char *form_path, const XfmObj *root, const char *event, const char *handler)
{
    char cpp[AB_PATH], want[300];
    with_ext(form_path, ".cpp", cpp, sizeof(cpp));
    cpp_sync_header(form_path, root);
    AxControl *code = editor_open(cpp);
    if (!code || ax_kind(code) != AX_CODEEDIT)
        return -1;
    snprintf(want, sizeof(want), "%s::%s(", root->cls, handler);
    const char *text = ax_text(code);
    int made = 0;
    if (!strstr(text, want)) {
        const char *nl = strstr(text, "\r\n") ? "\r\n" : "\n";
        size_t n = strlen(text);
        char stub[800];
        snprintf(stub, sizeof(stub), "%svoid __fastcall %s::%s%s%s{%s    %s}%s//-----------------------------------"
                 "----"
                 "------------------------------------%s", n && text[n - 1] != '\n' ? nl : "", root->cls, handler,
                 cpp_params(event), nl, nl, nl, nl, nl);
        ax_code_send(code, SCI_APPENDTEXT, strlen(stub), (intptr_t)stub);
        made = 1;
        text = ax_text(code);
    }
    const char *at = strstr(text, want);
    int line = 1;
    for (const char *p = text; p < at; p++)
        line += *p == '\n';
    editor_goto(cpp, line + 2, 5);
    ab_trace("stub: %s::%s %s in %s, line %d", root->cls, handler, made ? "made" : "there", path_name(cpp), line);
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

/* Unit1.h and Unit1.cpp for the form in form_path (its name form, its class T+form) */
int cpp_new_unit(const char *form_path, const char *form)
{
    char h[AB_PATH], cpp[AB_PATH], base[128], t[4096];
    with_ext(form_path, ".h", h, sizeof(h));
    with_ext(form_path, ".cpp", cpp, sizeof(cpp));
    snprintf(base, sizeof(base), "%s", path_name(form_path));
    *strrchr(base, '.') = 0;
    snprintf(t, sizeof(t),
             "//---------------------------------------------------------------------------\r\n"
             "#ifndef %sH\r\n#define %sH\r\n"
             "//---------------------------------------------------------------------------\r\n"
             "#include <vcl.h>\r\n"
             "//---------------------------------------------------------------------------\r\n"
             "class T%s : public TForm\r\n{\r\n"
             "__published:\t// IDE-managed Components\r\n"
             "private:\t// User declarations\r\n"
             "public:\t\t// User declarations\r\n"
             "    __fastcall T%s(TComponent* Owner);\r\n"
             "    // what C++Builder's RTTI says of the class (AESBuilder keeps it): its components and handlers\r\n"
             "    AX_PUBLISHED(T%s,)\r\n"
             "};\r\n"
             "//---------------------------------------------------------------------------\r\n"
             "extern PACKAGE T%s *%s;\r\n"
             "//---------------------------------------------------------------------------\r\n"
             "#endif\r\n", base, base, form, form, form, form, form);
    if (write_new(h, t))
        return -1;
    snprintf(t, sizeof(t),
             "//---------------------------------------------------------------------------\r\n"
             "#include <vcl.h>\r\n#pragma hdrstop\r\n\r\n#include \"%s.h\"\r\n"
             "//---------------------------------------------------------------------------\r\n"
             "#pragma package(smart_init)\r\n#pragma resource \"*.xfm\"\r\nT%s *%s;\r\n"
             "//---------------------------------------------------------------------------\r\n"
             "__fastcall T%s::T%s(TComponent* Owner)\r\n    : TForm(Owner)\r\n{\r\n"
             "    LoadForm(this, \"%s\");            // (AESBuilder's: the form read from its file)\r\n}\r\n"
             "//---------------------------------------------------------------------------\r\n",
             base, form, form, form, form, path_name(form_path));
    return write_new(cpp, t);
}

/* a new form in a C++ project: its unit, and the project's main file makes it (USEFORM, CreateForm) */
void cpp_add_form_to_main(const char *form_path, const char *form)
{
    if (!ab_project)
        return;
    char base[128], main_path[AB_PATH] = "";
    snprintf(base, sizeof(base), "%s", path_name(form_path));
    *strrchr(base, '.') = 0;
    for (int i = 0; i < ab_project->nfiles && !main_path[0]; i++) {
        char f[AB_PATH];
        project_file(ab_project, i, f, sizeof(f));
        char *t = read_text(f);
        if (t && strstr(t, "_tWinMain"))
            snprintf(main_path, sizeof(main_path), "%s", f);
        free(t);
    }
    char *text = main_path[0] ? read_text(main_path) : NULL;
    if (!text)
        return;
    struct buf b = { 0 };
    const char *p = text, *last_use = NULL, *last_create = NULL, *last_inc = NULL;
    for (; *p; p = line_end(p)) {
        if (!strncmp(p, "USEFORM(", 8))
            last_use = p;
        if (!strncmp(p, "#include \"", 10))
            last_inc = p;
        if (strstr(p, "Application->CreateForm(") && strstr(p, "Application->CreateForm(") < line_end(p))
            last_create = p;
    }
    char use[300], create[300], inc[300];
    snprintf(use, sizeof(use), "USEFORM(\"%s.cpp\", %s);\r\n", base, form);
    snprintf(create, sizeof(create), "        Application->CreateForm(__classid(T%s), &%s);\r\n", form, form);
    snprintf(inc, sizeof(inc), "#include \"%s.h\"\r\n", base);
    const char *marks[3] = { last_inc, last_use, last_create }, *adds[3] = { inc, use, create };
    p = text;
    for (int k = 0; k < 3; k++) {           /* each after its kind's last line (they come in that order) */
        if (!marks[k])
            continue;
        const char *e = line_end(marks[k]);
        put(&b, p, (size_t)(e - p));
        puts_(&b, adds[k]);
        p = e;
    }
    puts_(&b, p);
    write_text(main_path, b.s);
    free(b.s);
    free(text);
    ab_trace("main: %s makes %s", path_name(main_path), form);
}

static const char FORM1_XFM[] =
    "object Form1: TForm1\r\n  Left = 0\r\n  Top = 0\r\n  Caption = '%s'\r\n  ClientHeight = 140\r\n  ClientWidth = 320\r\n"
    "  Position = poScreenCenter\r\n  object Label1: TLabel\r\n    Left = 24\r\n    Top = 24\r\n    Width = 272\r\n"
    "    Height = 20\r\n    AutoSize = False\r\n    Caption = 'Press the button.'\r\n  end\r\n  object Button1: TButton\r\n"
    "    Left = 112\r\n    Top = 80\r\n    Width = 96\r\n    Height = 28\r\n    Caption = '&Hello'\r\n    Default = True\r\n"
    "    TabOrder = 0\r\n    OnClick = Button1Click\r\n  end\r\nend\r\n";

static const char PROJECT_CPP[] =
    "//---------------------------------------------------------------------------\r\n"
    "// %s: a C++Builder-style forms program on AESXCL\r\n"
    "#include <vcl.h>\r\n#pragma hdrstop\r\n#include <tchar.h>\r\n#include \"Unit1.h\"\r\n"
    "//---------------------------------------------------------------------------\r\n"
    "USEFORM(\"Unit1.cpp\", Form1);\r\n"
    "//---------------------------------------------------------------------------\r\n"
    "int WINAPI _tWinMain(HINSTANCE, HINSTANCE, LPTSTR, int)\r\n{\r\n    try\r\n    {\r\n"
    "        Application->Initialize();\r\n        Application->MainFormOnTaskBar = true;\r\n"
    "        Application->CreateForm(__classid(TForm1), &Form1);\r\n        Application->Run();\r\n    }\r\n"
    "    catch (Exception &exception)\r\n    {\r\n        Application->ShowException(&exception);\r\n    }\r\n"
    "    return 0;\r\n}\r\n"
    "//---------------------------------------------------------------------------\r\n";

/* a new C++ project in dir: Name.cpp (the main file), Unit1.cpp, Unit1.h, Unit1.xfm (Form1: a label, a button and
 * its OnClick) and Name.axproj; its path written to out */
int cpp_new_project(const char *dir, const char *name, char *out, size_t n)
{
    AbProject *p = project_create_empty(dir, name);
    if (!p)
        return -1;
    char path[AB_PATH], t[4096];
    snprintf(path, sizeof(path), "%s" AB_SEP "%s.cpp", p->dir, name);
    snprintf(t, sizeof(t), PROJECT_CPP, name);
    int bad = write_new(path, t);
    snprintf(path, sizeof(path), "%s" AB_SEP "Unit1.xfm", p->dir);
    snprintf(t, sizeof(t), FORM1_XFM, name);
    bad |= write_new(path, t);
    bad |= cpp_new_unit(path, "Form1");
    char cpp[AB_PATH];
    snprintf(cpp, sizeof(cpp), "%s" AB_SEP "Unit1.cpp", p->dir);
    char *u = read_text(cpp);               /* the button's handler, ready */
    if (u && !strstr(u, "Button1Click")) {
        char add[600];
        snprintf(add, sizeof(add), "void __fastcall TForm1::Button1Click(TObject *Sender)\r\n{\r\n"
                 "    Label1->Caption = \"Hello from %s\";\r\n}\r\n"
                 "//---------------------------------------------------------------------------\r\n", name);
        size_t k = strlen(u);
        u = realloc(u, k + strlen(add) + 1);
        strcpy(u + k, add);
        write_text(cpp, u);
    }
    free(u);
    char main_cpp[160];
    snprintf(main_cpp, sizeof(main_cpp), "%s.cpp", name);
    project_add(p, main_cpp);
    project_add(p, "Unit1.cpp");
    project_add(p, "Unit1.h");
    project_add(p, "Unit1.xfm");
    bad |= project_save(p);
    XfmObj *root = xfm_load(path, t, sizeof(t));
    if (root) {
        cpp_sync_header(path, root);        /* (its components and handler in the header) */
        xfm_free(root);
    }
    snprintf(out, n, "%s", p->path);
    project_free(p);
    return bad ? -1 : 0;
}
