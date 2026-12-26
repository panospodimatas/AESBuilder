/* AESBuilder: the project file (.axproj) -- "key = value" lines:
 *     name = Hello
 *     output = Hello.exe
 *     cflags = -O1 -Wall
 *     gui = 1
 *     file = main.c          (one line a file, relative to the project's folder)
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

#ifdef _WIN32
#define strtok_r strtok_s
#endif

const char *path_name(const char *path)
{
    const char *n = path;
    for (const char *p = path; *p; p++)
        if (*p == '/' || *p == '\\')
            n = p + 1;
    return n;
}

static int is_abs(const char *p)
{
    return (isalpha((unsigned char)p[0]) && p[1] == ':') || p[0] == '\\' || p[0] == '/';
}

/* a full path with backslashes, "." and ".." gone */
void path_full(const char *path, char *out, size_t n)
{
    char tmp[AB_PATH];
    if (!is_abs(path)) {
        char cwd[AB_PATH];
        if (!_getcwd(cwd, sizeof(cwd)))
            cwd[0] = 0;
        snprintf(tmp, sizeof(tmp), "%s" AB_SEP "%s", cwd, path);
    } else {
        snprintf(tmp, sizeof(tmp), "%s", path);
    }
    for (char *p = tmp; *p; p++)
        if (*p == '/' || *p == '\\')
            *p = AB_SEPC;
    /* the parts, "." and ".." resolved */
    char *parts[128];
    int np = 0;
    char *save = NULL, *first = strtok_r(tmp, AB_SEP, &save);
    char drive[8] = "";
    if (first && first[1] == ':' && AB_SEPC == '\\')
        snprintf(drive, sizeof(drive), "%s", first);
    else if (first)
        parts[np++] = first;
    for (char *s = strtok_r(NULL, AB_SEP, &save); s && np < 128; s = strtok_r(NULL, AB_SEP, &save)) {
        if (!strcmp(s, "."))
            continue;
        if (!strcmp(s, "..")) {
            if (np)
                np--;
            continue;
        }
        parts[np++] = s;
    }
    size_t k = (size_t)snprintf(out, n, "%s", drive);
    for (int i = 0; i < np && k < n; i++)
        k += (size_t)snprintf(out + k, n - k, AB_SEP "%s", parts[i]);
    if (!np && k < n)
        snprintf(out + k, n - k, AB_SEP);
}

int path_same(const char *a, const char *b)
{
    char fa[AB_PATH], fb[AB_PATH];
    path_full(a, fa, sizeof(fa));
    path_full(b, fb, sizeof(fb));
    return !_stricmp(fa, fb);
}

static char *trim(char *s)
{
    while (isspace((unsigned char)*s))
        s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
        *--e = 0;
    return s;
}

static void set_dir(AbProject *p)
{
    snprintf(p->dir, sizeof(p->dir), "%s", p->path);
    char *n = (char *)path_name(p->dir);
    if (n > p->dir)
        n[-1] = 0;
}

AbProject *project_load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    AbProject *p = calloc(1, sizeof(*p));
    path_full(path, p->path, sizeof(p->path));
    set_dir(p);
    snprintf(p->name, sizeof(p->name), "%s", path_name(p->path));
    char *dot = strrchr(p->name, '.');
    if (dot)
        *dot = 0;
    snprintf(p->output, sizeof(p->output), "%s" AB_EXE, p->name);
    snprintf(p->cflags, sizeof(p->cflags), "-O1 -Wall");
    p->gui = 1;
    char line[2048];
    while (fgets(line, sizeof(line), f)) {
        char *s = trim(line);
        if (!*s || *s == ';' || *s == '#')
            continue;
        char *eq = strchr(s, '=');
        if (!eq)
            continue;
        *eq = 0;
        char *k = trim(s), *v = trim(eq + 1);
        if (!strcmp(k, "name"))
            snprintf(p->name, sizeof(p->name), "%s", v);
        else if (!strcmp(k, "output"))
            snprintf(p->output, sizeof(p->output), "%s", v);
        else if (!strcmp(k, "cflags"))
            snprintf(p->cflags, sizeof(p->cflags), "%s", v);
        else if (!strcmp(k, "gui"))
            p->gui = atoi(v) != 0;
        else if (!strcmp(k, "target") && *v)
            project_add_target(p, v);
        else if (!strcmp(k, "active"))
            snprintf(p->active, sizeof(p->active), "%s", v);
        else if (!strcmp(k, "file") && *v) {
            p->files = realloc(p->files, (size_t)(p->nfiles + 1) * sizeof(char *));
            p->files[p->nfiles++] = _strdup(v);
        }
    }
    fclose(f);
    return p;
}

int project_save(AbProject *p)
{
    FILE *f = fopen(p->path, "wb");
    if (!f)
        return -1;
    fprintf(f, "; AESBuilder project\r\nname = %s\r\noutput = %s\r\ncflags = %s\r\ngui = %d\r\n", p->name, p->output,
            p->cflags, p->gui);
    for (int i = 0; i < p->ntargets; i++)   /* (B9: only when a target other than Windows 64-bit was added) */
        fprintf(f, "target = %s\r\n", p->targets[i]);
    if (p->active[0])
        fprintf(f, "active = %s\r\n", p->active);
    for (int i = 0; i < p->nfiles; i++)
        fprintf(f, "file = %s\r\n", p->files[i]);
    return fclose(f) ? -1 : 0;
}

void project_add_target(AbProject *p, const char *name)
{
    for (int i = 0; i < p->ntargets; i++)
        if (!_stricmp(p->targets[i], name))
            return;
    if (p->ntargets < (int)(sizeof(p->targets) / sizeof(p->targets[0])))
        snprintf(p->targets[p->ntargets++], sizeof(p->targets[0]), "%s", name);
}

void project_free(AbProject *p)
{
    if (!p)
        return;
    for (int i = 0; i < p->nfiles; i++)
        free(p->files[i]);
    free(p->files);
    free(p);
}

const char *project_file(const AbProject *p, int i, char *out, size_t n)
{
    char t[AB_PATH];
    if (is_abs(p->files[i]))
        snprintf(t, sizeof(t), "%s", p->files[i]);
    else
        snprintf(t, sizeof(t), "%s" AB_SEP "%s", p->dir, p->files[i]);
    path_full(t, out, n);
    return out;
}

int project_add(AbProject *p, const char *path)
{
    char full[AB_PATH], have[AB_PATH];
    if (is_abs(path))
        path_full(path, full, sizeof(full));
    else {
        char t[AB_PATH];
        snprintf(t, sizeof(t), "%s" AB_SEP "%s", p->dir, path);
        path_full(t, full, sizeof(full));
    }
    for (int i = 0; i < p->nfiles; i++)
        if (!_stricmp(project_file(p, i, have, sizeof(have)), full))
            return -1;
    /* inside the folder: relative */
    size_t dn = strlen(p->dir);
    const char *rel = full;
    if (!_strnicmp(full, p->dir, dn) && full[dn] == AB_SEPC)
        rel = full + dn + 1;
    p->files = realloc(p->files, (size_t)(p->nfiles + 1) * sizeof(char *));
    p->files[p->nfiles] = _strdup(rel);
    return p->nfiles++;
}

void project_remove(AbProject *p, int i)
{
    if (i < 0 || i >= p->nfiles)
        return;
    free(p->files[i]);
    memmove(p->files + i, p->files + i + 1, (size_t)(p->nfiles - i - 1) * sizeof(char *));
    p->nfiles--;
}

/* a new project: a forms program, as C++Builder's -- main.c makes the forms, Form1.xfm is the first one (a label
 * and a button), Form1.c its code (the button's OnClick) */
static const char MAIN_C[] =
    "/* %s: an AESXCL program -- its forms made (gen\\forms.h, from the project's .xfm files), then run */\r\n"
    "#include \"forms.h\"\r\n"
    "\r\n"
    "int main(int argc, char **argv)\r\n"
    "{\r\n"
    "    if (ax_init(argc, argv))\r\n"
    "        return 1;\r\n"
    "    Application_CreateForms();\r\n"
    "    ax_run();\r\n"
    "    ax_done();\r\n"
    "    return 0;\r\n"
    "}\r\n";

static const char FORM1_XFM[] =
    "object Form1: TForm1\r\n"
    "  Left = 0\r\n"
    "  Top = 0\r\n"
    "  Caption = '%s'\r\n"
    "  ClientHeight = 140\r\n"
    "  ClientWidth = 320\r\n"
    "  Position = poScreenCenter\r\n"
    "  object Label1: TLabel\r\n"
    "    Left = 24\r\n"
    "    Top = 24\r\n"
    "    Width = 272\r\n"
    "    Height = 20\r\n"
    "    AutoSize = False\r\n"
    "    Caption = 'Press the button.'\r\n"
    "  end\r\n"
    "  object Button1: TButton\r\n"
    "    Left = 112\r\n"
    "    Top = 80\r\n"
    "    Width = 96\r\n"
    "    Height = 28\r\n"
    "    Caption = '&Hello'\r\n"
    "    Default = True\r\n"
    "    TabOrder = 0\r\n"
    "    OnClick = Button1Click\r\n"
    "  end\r\n"
    "end\r\n";

static const char FORM1_C[] =
    "/* Form1.c: the form Form1's code -- its event handlers (AESBuilder adds each one the form designer\r\n"
    " * names; Form1.h, made from Form1.xfm at each build, has the form's components: Form1.Button1...) */\r\n"
    "#include \"Form1.h\"\r\n"
    "\r\n"
    "void Form1_Button1Click(AxControl *Sender, void *data)\r\n"
    "{\r\n"
    "    ax_set_caption(Form1.Label1, \"Hello from %s\");\r\n"
    "}\r\n";

static int write_new(const char *dir, const char *file, const char *fmt, const char *name)
{
    char path[AB_PATH];
    struct stat st;
    snprintf(path, sizeof(path), "%s" AB_SEP "%s", dir, file);
    if (!stat(path, &st))
        return 0;                           /* (one there already is kept) */
    FILE *f = fopen(path, "wb");
    if (!f)
        return -1;
    fprintf(f, fmt, name);
    return fclose(f) ? -1 : 0;
}
static void mkdirs(const char *dir)
{
    char t[AB_PATH];
    snprintf(t, sizeof(t), "%s", dir);
    for (char *p = t + (AB_SEPC == '/' ? 1 : 3); *p; p++)     /* (after C:\\ or /) */
        if (*p == AB_SEPC) {
            *p = 0;
            _mkdir(t);
            *p = AB_SEPC;
        }
    _mkdir(t);
}

AbProject *project_create_empty(const char *dir, const char *name)
{
    char full[AB_PATH];
    path_full(dir, full, sizeof(full));
    mkdirs(full);
    struct stat st;
    if (stat(full, &st) || !(st.st_mode & S_IFDIR))
        return NULL;
    AbProject *p = calloc(1, sizeof(*p));
    snprintf(p->path, sizeof(p->path), "%s" AB_SEP "%s.axproj", full, name);
    set_dir(p);
    snprintf(p->name, sizeof(p->name), "%s", name);
    snprintf(p->output, sizeof(p->output), "%s" AB_EXE, name);
    snprintf(p->cflags, sizeof(p->cflags), "-O1 -Wall");
    p->gui = 1;
    return p;
}

int project_is_cpp(const AbProject *p)
{
    for (int i = 0; p && i < p->nfiles; i++) {
        const char *e = strrchr(path_name(p->files[i]), '.');
        if (e && (!_stricmp(e, ".cpp") || !_stricmp(e, ".cc") || !_stricmp(e, ".cxx")))
            return 1;
    }
    return 0;
}

int project_is_basic(const AbProject *p)
{
    for (int i = 0; p && i < p->nfiles; i++) {
        const char *e = strrchr(path_name(p->files[i]), '.');
        if (e && (!_stricmp(e, ".frm") || !_stricmp(e, ".bas")))
            return 1;
    }
    return 0;
}

int project_is_pascal(const AbProject *p)
{
    for (int i = 0; p && i < p->nfiles; i++) {
        const char *e = strrchr(path_name(p->files[i]), '.');
        if (e && (!_stricmp(e, ".dpr") || !_stricmp(e, ".pas")))
            return 1;
    }
    return 0;
}

int project_is_ada(const AbProject *p)
{
    for (int i = 0; p && i < p->nfiles; i++) {
        const char *e = strrchr(path_name(p->files[i]), '.');
        if (e && (!_stricmp(e, ".adb") || !_stricmp(e, ".ads")))
            return 1;
    }
    return 0;
}

AbProject *project_create(const char *dir, const char *name)
{
    AbProject *p = project_create_empty(dir, name);
    if (!p)
        return NULL;
    if (write_new(p->dir, "main.c", MAIN_C, name) || write_new(p->dir, "Form1.xfm", FORM1_XFM, name) ||
        write_new(p->dir, "Form1.c", FORM1_C, name)) {
        project_free(p);
        return NULL;
    }
    project_add(p, "main.c");
    project_add(p, "Form1.xfm");
    project_add(p, "Form1.c");
    if (project_save(p)) {
        project_free(p);
        return NULL;
    }
    return p;
}
