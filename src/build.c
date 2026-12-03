/* AESBuilder: Build and Run -- the SDK's aesxcl-cc on the project's sources (or the file shown, when no project
 * is open), its output in the messages as it comes, the compiler's messages that point at a line kept so a
 * double click opens the file there; the errors marked in the editor.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include <time.h>
#include <direct.h>
#include "ab.h"
#include "xfmgen.h"

#ifndef AESB_SDK
#define AESB_SDK ""
#endif

/* a message line that points at a file's line */
struct where {
    char *file;                     /* NULL: none */
    int line, column, kind;         /* kind: AX_MARK_ERROR, AX_MARK_WARNING, -1 a note */
};

static AxControl *g_list, *g_timer;
static struct where *W;
static int nw, capw;
static AbProc *g_proc;
static int g_then_run, g_errors, g_warnings, g_first_error;
static char g_dir[AB_PATH], g_output[AB_PATH], g_part[4096];
static size_t g_npart;
static clock_t g_t0;

static int exists(const char *p)
{
    struct stat st;
    return !stat(p, &st);
}

const char *build_sdk(void)
{
    static char sdk[AB_PATH];
    char t[AB_PATH];
    const char *e = getenv("AESXCL_SDK");
    if (e && *e) {
        snprintf(sdk, sizeof(sdk), "%s", e);
        return sdk;
    }
    snprintf(sdk, sizeof(sdk), "%s\\sdk", proc_exe_dir());   /* the bundle: the SDK beside AESBuilder */
    snprintf(t, sizeof(t), "%s\\bin\\aesxcl-cc.cmd", sdk);
    if (exists(t))
        return sdk;
    snprintf(sdk, sizeof(sdk), "%s", AESB_SDK);           /* the one AESBuilder was built with */
    return sdk;
}

static void clear(void)
{
    for (int i = 0; i < nw; i++)
        free(W[i].file);
    nw = 0;
    ax_items_clear(g_list);
}

static int add(const char *line, const char *file, int ln, int col, int kind)
{
    if (nw == capw) {
        capw = capw ? capw * 2 : 64;
        W = realloc(W, (size_t)capw * sizeof(*W));
    }
    struct where *w = &W[nw++];
    w->file = file ? _strdup(file) : NULL;
    w->line = ln, w->column = col, w->kind = kind;
    int i = ax_items_add(g_list, line);
    ax_set_top_index(g_list, i);
    return i;
}

/* "file:line:column: error: text" (the file may start with a drive's "C:") */
static void parse(const char *s)
{
    char file[AB_PATH];
    int ln = 0, col = 0, kind = -2;
    const char *p = s + (isalpha((unsigned char)s[0]) && s[1] == ':' ? 2 : 0);
    for (; (p = strchr(p, ':')) != NULL; p++) {
        if (!isdigit((unsigned char)p[1]))
            continue;
        char *e;
        ln = (int)strtol(p + 1, &e, 10);
        if (*e == ':' && isdigit((unsigned char)e[1]))
            col = (int)strtol(e + 1, &e, 10);
        if (*e != ':' || e[1] != ' ')
            continue;
        snprintf(file, sizeof(file), "%.*s", (int)(p - s), s);
        e += 2;
        kind = !strncmp(e, "error", 5) || !strncmp(e, "fatal error", 11) ? AX_MARK_ERROR
             : !strncmp(e, "warning", 7) ? AX_MARK_WARNING : -1;
        break;
    }
    if (kind == -2) {                       /* the linker's: "ld.lld: error: ..." */
        if (strstr(s, ": error: ") || !strncmp(s, "error: ", 7))
            g_errors++;
        add(s, NULL, 0, 0, -1);
        return;
    }
    char full[AB_PATH];
    if (!(isalpha((unsigned char)file[0]) && file[1] == ':')) {
        char t[AB_PATH];
        snprintf(t, sizeof(t), "%s\\%s", g_dir, file);
        path_full(t, full, sizeof(full));
    } else {
        path_full(file, full, sizeof(full));
    }
    int i = add(s, full, ln, col, kind);
    if (kind == AX_MARK_ERROR) {
        if (!g_errors++)
            g_first_error = i;
    } else if (kind == AX_MARK_WARNING) {
        g_warnings++;
    }
    AxControl *code = editor_find(full);
    if (code && kind >= 0)
        ax_code_mark(code, ln, kind);
}

static void lines(const char *buf, int n)
{
    for (int i = 0; i < n; i++) {
        char ch = buf[i];
        if (ch == '\r')
            continue;
        if (ch == '\n' || g_npart == sizeof(g_part) - 1) {
            g_part[g_npart] = 0;
            parse(g_part);
            g_npart = 0;
            if (ch == '\n')
                continue;
        }
        g_part[g_npart++] = ch;
    }
}

void build_message(const char *line)
{
    add(line, NULL, 0, 0, -1);
}

static void run_program(void)
{
    char cmd[AB_PATH * 2], exe[AB_PATH];
    snprintf(exe, sizeof(exe), "%s\\%s", g_dir, g_output);
    snprintf(cmd, sizeof(cmd), "\"%s\"", exe);
    AbProc *p = proc_start(cmd, g_dir, 0);
    if (!p) {
        dlg_error("%s could not be started.", exe);
        return;
    }
    proc_free(p);                           /* (it runs on its own) */
    ab_trace("run: %s", g_output);
    ab_status("Running");
}

static void finished(int code)
{
    if (g_npart) {
        g_part[g_npart] = 0;
        parse(g_part);
        g_npart = 0;
    }
    proc_free(g_proc);
    g_proc = NULL;
    ax_set_enabled(g_timer, 0);
    double secs = (double)(clock() - g_t0) / CLOCKS_PER_SEC;
    char t[512];
    if (code == 0 && !g_errors) {
        snprintf(t, sizeof(t), "Build succeeded: %s (%d warnings, %.1f s)", g_output, g_warnings, secs);
        add(t, NULL, 0, 0, -1);
        ab_trace("build: ok, %d warnings", g_warnings);
        ab_status("Built");
        if (g_then_run == 2) {
            char exe[AB_PATH];
            snprintf(exe, sizeof(exe), "%s\\%s", g_dir, g_output);
            debug_launch(exe, g_dir);
        } else if (g_then_run) {
            run_program();
        }
    } else {
        snprintf(t, sizeof(t), "Build failed: %d errors, %d warnings", g_errors ? g_errors : 1, g_warnings);
        add(t, NULL, 0, 0, -1);
        ab_trace("build: failed, %d errors, %d warnings", g_errors, g_warnings);
        ab_status("Build failed");
        if (g_first_error >= 0) {           /* the first error shown, as C++Builder does */
            ax_set_item_index(g_list, g_first_error);
            build_open_message(g_first_error);
        }
    }
    ab_update();
}

static void Tick(AxControl *s, void *d)
{
    (void)s, (void)d;
    if (!g_proc)
        return;
    char buf[4096];
    int n;
    for (int k = 0; k < 16 && (n = proc_read(g_proc, buf, sizeof(buf))) > 0; k++)
        lines(buf, n);
    int code;
    if (proc_done(g_proc, &code))
        finished(code);
}

static void ListDblClick(AxControl *s, void *d)
{
    (void)d;
    build_open_message(ax_item_index(s));
}

void build_init(AxControl *messages)
{
    g_list = messages;
    ax_on_dbl_click(messages, ListDblClick, NULL);
    g_timer = ax_create(AX_TIMER, ax_form_of(messages), "BuildTimer");
    ax_set_interval(g_timer, 40);
    ax_on_timer(g_timer, Tick, NULL);
    ax_set_enabled(g_timer, 0);
}

int build_busy(void)
{
    return g_proc != NULL;
}

static int is_source(const char *p)
{
    const char *e = strrchr(path_name(p), '.');
    return e && (!_stricmp(e, ".c") || !_stricmp(e, ".cpp") || !_stricmp(e, ".cc") || !_stricmp(e, ".cxx"));
}

/* a file written only when its text is new (so the compiler's times stay right) */
static int write_if_changed(const char *path, const char *text)
{
    FILE *f = fopen(path, "rb");
    if (f) {
        size_t n = strlen(text);
        char *have = malloc(n + 2);
        size_t got = fread(have, 1, n + 1, f);
        fclose(f);
        int same = got == n && !memcmp(have, text, n);
        free(have);
        if (same)
            return 0;
    }
    f = fopen(path, "wb");
    if (!f)
        return -1;
    fputs(text, f);
    return fclose(f) ? -1 : 0;
}

static int is_form_file(const char *p)
{
    const char *e = strrchr(path_name(p), '.');
    return e && (!_stricmp(e, ".xfm") || !_stricmp(e, ".dfm"));
}

/* the project's forms as C in its gen folder: their sources added to cmd; -1 a form could not be (its message
 * shown, at its line) */
static int gen_forms(char *cmd, size_t *k, size_t cap)
{
    char gen[AB_PATH], file[AB_PATH], out[AB_PATH], err[300];
    char *bases[64], *forms[64];
    int n = 0, bad = 0;
    snprintf(gen, sizeof(gen), "%s\\gen", ab_project->dir);
    for (int i = 0; i < ab_project->nfiles && n < 64; i++) {
        project_file(ab_project, i, file, sizeof(file));
        if (!is_form_file(file))
            continue;
        _mkdir(gen);
        XfmObj *root = xfm_load(file, err, sizeof(err));
        char *h = NULL, *c = NULL, base[128];
        snprintf(base, sizeof(base), "%s", path_name(file));
        *strrchr(base, '.') = 0;
        if (!root || xfmgen(root, base, &h, &c, err, sizeof(err))) {
            char t[AB_PATH + 400];
            int line = !strncmp(err, "line ", 5) ? atoi(err + 5) : 1;
            snprintf(t, sizeof(t), "%s:%d:1: error: %s", file, line, err);
            parse(t);
            xfm_free(root);
            bad = 1;
            continue;
        }
        snprintf(out, sizeof(out), "%s\\%s.h", gen, base);
        int w = write_if_changed(out, h);
        snprintf(out, sizeof(out), "%s\\%s_xfm.c", gen, base);
        w |= write_if_changed(out, c);
        free(h), free(c);
        if (w) {
            parse("AESBuilder: error: the gen folder could not be written");
            bad = 1;
        }
        if (cmd)
            *k += (size_t)snprintf(cmd + *k, cap - *k, " \"%s\"", out);
        bases[n] = _strdup(base);
        forms[n] = _strdup(root->name);
        n++;
        xfm_free(root);
    }
    if (n && !bad) {
        char *h, *c;
        xfmgen_forms(bases, forms, n, &h, &c);
        snprintf(out, sizeof(out), "%s\\forms.h", gen);
        write_if_changed(out, h);
        snprintf(out, sizeof(out), "%s\\forms_xfm.c", gen);
        write_if_changed(out, c);
        free(h), free(c);
        if (cmd)
            *k += (size_t)snprintf(cmd + *k, cap - *k, " \"%s\" -I\"%s\"", out, gen);
        ab_trace("forms: %d made as C in gen", n);
    }
    for (int i = 0; i < n; i++)
        free(bases[i]), free(forms[i]);
    return bad ? -1 : n;
}

/* the project's forms as C (their headers too), without building: for clangd */
int build_gen(void)
{
    return ab_project && !project_is_cpp(ab_project) && !project_is_basic(ab_project) && !project_is_pascal(ab_project)
               ? gen_forms(NULL, NULL, 0) : 0;
}

/* llvm-mingw's folder: AESXCL_LLVM, else llvm beside AESBuilder (the bundle), else the one the SDK's aesxcl-cc
 * was made with */
const char *ab_llvm(void)
{
    static char llvm[AB_PATH];
    const char *e = getenv("AESXCL_LLVM");
    char t[AB_PATH];
    if (e && *e) {
        snprintf(llvm, sizeof(llvm), "%s", e);
        return llvm;
    }
    snprintf(llvm, sizeof(llvm), "%s\\llvm", proc_exe_dir());
    snprintf(t, sizeof(t), "%s\\bin\\clang.exe", llvm);
    if (exists(t))
        return llvm;
    llvm[0] = 0;
    snprintf(t, sizeof(t), "%s\\bin\\aesxcl-cc.cmd", build_sdk());
    FILE *f = fopen(t, "rb");
    char line[AB_PATH + 64];
    while (f && fgets(line, sizeof(line), f)) {
        char *s = strstr(line, "set \"AESXCL_LLVM=");
        if (s) {
            s += 17;
            char *q = strchr(s, '"');
            if (q)
                *q = 0;
            snprintf(llvm, sizeof(llvm), "%s", s);
            break;
        }
    }
    if (f)
        fclose(f);
    return llvm;
}

/* a Basic project's build: gxbasic (its .frm and .bas files as C in gen\basic, each form's .xfm carried in), then
 * clang with gxBasic's run time (gx) and AESXCL -- written as gen\build-basic.cmd, its command line put in cmd.
 * Until the SDK has gxbasic.cmd (A5e) the tools are the AES Everywhere tree's: its spike\out\lang, spike\out\gx and
 * lang\src beside the SDK.  -1: no gxBasic (its message shown) */
/* gxBasic's and gxPascal's tools: the AES Everywhere tree's beside the SDK (spike\out\lang, spike\out\gx, lang\src,
 * lang\rtl); 0 there (compiler: lang\bin\<exe>), -1 not (its message shown) */
struct langtools {
    char sdk[AB_PATH], compiler[AB_PATH], gx[AB_PATH], langlib[AB_PATH], langsrc[AB_PATH], rtl[AB_PATH];
};

static int lang_tools(struct langtools *t, const char *exe, const char *what)
{
    char out[AB_PATH], f[AB_PATH];
    path_full(build_sdk(), t->sdk, sizeof(t->sdk));
    snprintf(f, sizeof(f), "%s\\..", t->sdk);
    path_full(f, out, sizeof(out));
    snprintf(t->compiler, sizeof(t->compiler), "%s\\lang\\bin\\%s", out, exe);
    snprintf(t->gx, sizeof(t->gx), "%s\\gx", out);
    snprintf(t->langlib, sizeof(t->langlib), "%s\\lang\\lib", out);
    snprintf(f, sizeof(f), "%s\\..\\..\\lang\\src", out);
    path_full(f, t->langsrc, sizeof(t->langsrc));
    snprintf(f, sizeof(f), "%s\\..\\..\\lang\\rtl", out);
    path_full(f, t->rtl, sizeof(t->rtl));
    if (exists(t->compiler) && exists(t->gx))
        return 0;
    char m[300];
    snprintf(m, sizeof(m), "No %s: it is built in the AES Everywhere tree beside the SDK (spike\\out\\lang, spike\\out\\gx).",
             what);
    add(m, NULL, 0, 0, -1);
    ab_trace("build: no %s", what);
    return -1;
}

/* a Pascal project's build: gxpascal on its program (the .dpr; its units found beside it, each form's .xfm carried
 * in) into gen\pascal, then clang with gxPascal's run time (gx's libgxpgui, lang's libnprt) and AESXCL -- written as
 * gen\build-pascal.cmd, its command line put in cmd */
static int pascal_command(char *cmd, size_t n)
{
    struct langtools t;
    char gen[AB_PATH], script[AB_PATH], dpr[AB_PATH] = "";
    if (lang_tools(&t, "gxpascal.exe", "gxPascal"))
        return -1;
    for (int i = 0; i < ab_project->nfiles && !dpr[0]; i++) {
        const char *e = strrchr(path_name(ab_project->files[i]), '.');
        if (e && !_stricmp(e, ".dpr"))
            project_file(ab_project, i, dpr, sizeof(dpr));
    }
    if (!dpr[0]) {
        add("Nothing to build: the project has no program (.dpr).", NULL, 0, 0, -1);
        ab_trace("build: no program");
        return -1;
    }
    snprintf(gen, sizeof(gen), "%s\\gen", ab_project->dir);
    _mkdir(gen);
    snprintf(script, sizeof(script), "%s\\build-pascal.cmd", gen);
    FILE *f = fopen(script, "wb");
    if (!f) {
        add("The build's script could not be written in the gen folder.", NULL, 0, 0, -1);
        return -1;
    }
    fprintf(f, "@echo off\r\nrem AESBuilder: the Pascal project's build (made at each build)\r\nsetlocal enabledelayedexpansion\r\n"
               "if not exist \"%s\\pascal\" mkdir \"%s\\pascal\"\r\ndel /q \"%s\\pascal\\*.c\" \"%s\\pascal\\*.h\" 2>nul\r\n"
               "\"%s\" -o \"%s\\pascal\" -I \"%s\" -D WINDOWS -D MSWINDOWS -D CPU64 -T x64 \"%s\" || exit /b 1\r\n"
               "set \"SRC=\"\r\nfor %%%%F in (\"%s\\pascal\\*.c\") do set SRC=!SRC! \"%%%%F\"\r\n"
               "\"%s\\bin\\clang.exe\" --target=x86_64-w64-mingw32 -std=gnu11 -fwrapv -fno-color-diagnostics %s -w "
               "-I\"%s\" -I\"%s\\pascal\" !SRC! -o \"%s\" -L\"%s\" -lgxpgui -lgxbasic -lgx -L\"%s\" -lnprt -lgxrt -L\"%s\\lib\" "
               "-laesxcl -llexilla -lscintilla -lc++ -static -limm32 -lmsimg32 -lpthread -luxtheme -ldwmapi -lshlwapi "
               "-lcomctl32 -lole32 -loleaut32 -luuid -lcomdlg32 -lshell32 -lgdi32 -luser32 -lwinmm -mwindows%s || exit /b 1\r\n"
               "if not exist fonts mkdir fonts\r\ncopy /y \"%s\\fonts\\UNIFONT.OTF\" fonts\\UNIFONT.OTF >nul\r\n",
            gen, gen, gen, gen, t.compiler, gen, t.rtl, dpr, gen, ab_llvm(), ab_debug_config() ? "-O0 -g" : "-O1",
            t.langsrc, gen, ab_project->output, t.gx, t.langlib, t.sdk, ab_project->gui ? "" : " -mconsole", t.sdk);
    fclose(f);
    snprintf(g_dir, sizeof(g_dir), "%s", ab_project->dir);
    snprintf(g_output, sizeof(g_output), "%s", ab_project->output);
    snprintf(cmd, n, "cmd.exe /d /s /c \"\"%s\"\"", script);
    return 0;
}

static int basic_command(char *cmd, size_t n)
{
    struct langtools lt;
    char gen[AB_PATH], script[AB_PATH], file[AB_PATH];
    if (lang_tools(&lt, "gxbasic.exe", "gxBasic"))
        return -1;
    const char *gxbasic = lt.compiler, *gx = lt.gx, *langlib = lt.langlib, *langsrc = lt.langsrc, *sdk = lt.sdk;
    snprintf(gen, sizeof(gen), "%s\\gen", ab_project->dir);
    _mkdir(gen);
    snprintf(script, sizeof(script), "%s\\build-basic.cmd", gen);
    FILE *f = fopen(script, "wb");
    if (!f) {
        add("The build's script could not be written in the gen folder.", NULL, 0, 0, -1);
        return -1;
    }
    fprintf(f, "@echo off\r\nrem AESBuilder: the Basic project's build (made at each build)\r\nsetlocal enabledelayedexpansion\r\n"
               "if not exist \"%s\\basic\" mkdir \"%s\\basic\"\r\ndel /q \"%s\\basic\\*.c\" \"%s\\basic\\*.h\" 2>nul\r\n\"%s\" -o \"%s\\basic\"",
            gen, gen, gen, gen, gxbasic, gen);
    for (int i = 0; i < ab_project->nfiles; i++) {     /* (the forms' code first: the first form starts it) */
        project_file(ab_project, i, file, sizeof(file));
        const char *e = strrchr(path_name(file), '.');
        if (e && (!_stricmp(e, ".frm") || !_stricmp(e, ".bas") || !_stricmp(e, ".cls")))
            fprintf(f, " \"%s\"", file);
    }
    int dbg = ab_debug_config();
    fprintf(f, " || exit /b 1\r\nset \"SRC=\"\r\nfor %%%%F in (\"%s\\basic\\*.c\") do set SRC=!SRC! \"%%%%F\"\r\n"
               "\"%s\\bin\\clang.exe\" --target=x86_64-w64-mingw32 -std=gnu11 -fno-color-diagnostics %s -w -I\"%s\\basic\" "
               "-I\"%s\\include\" -I\"%s\\include\" -I\"%s\" !SRC! -o \"%s\" -L\"%s\" -lgxbasic -lgx -L\"%s\" -lgxrt -L\"%s\\lib\" "
               "-laesxcl -llexilla -lscintilla -lc++ -static -limm32 -lole32 -loleaut32 -luuid -lmsimg32 -lpthread -lgdi32 "
               "-luser32 -lcomdlg32 -luxtheme -ldwmapi -lshell32 -lshlwapi -lwinmm -mwindows%s || exit /b 1\r\n"
               "if not exist fonts mkdir fonts\r\ncopy /y \"%s\\fonts\\UNIFONT.OTF\" fonts\\UNIFONT.OTF >nul\r\n",
            gen, ab_llvm(), dbg ? "-O0 -g" : "-O1", gen, gx, sdk, langsrc, ab_project->output, gx, langlib, sdk,
            ab_project->gui ? "" : " -mconsole", sdk);
    fclose(f);
    snprintf(g_dir, sizeof(g_dir), "%s", ab_project->dir);
    snprintf(g_output, sizeof(g_output), "%s", ab_project->output);
    snprintf(cmd, n, "cmd.exe /d /s /c \"\"%s\"\"", script);
    return 0;
}

void build_start(int then_run)
{
    if (g_proc)
        return;
    if (editor_save_all())
        return;
    clear();
    editor_mark_clear();
    g_errors = g_warnings = 0;
    g_first_error = -1;
    g_then_run = then_run;
    char cmd[16384], file[AB_PATH], cc[AB_PATH];
    const char *flags = "-O1 -Wall";
    int gui = 1, cpp = project_is_cpp(ab_project);
    snprintf(cc, sizeof(cc), "%s\\bin\\%s", build_sdk(), cpp ? "aesxcl-c++.cmd" : "aesxcl-cc.cmd");
    if (!exists(cc)) {
        add("No AESXCL SDK: set AESXCL_SDK to its folder (with bin\\aesxcl-cc.cmd).", NULL, 0, 0, -1);
        ab_trace("build: no SDK");
        return;
    }
    if (ab_project && (project_is_basic(ab_project) || project_is_pascal(ab_project))) {
        if ((project_is_basic(ab_project) ? basic_command : pascal_command)(cmd, sizeof(cmd)))
            return;
        goto start;
    }
    size_t k = (size_t)snprintf(cmd, sizeof(cmd), "cmd.exe /d /s /c \"\"%s\" -fno-color-diagnostics", cc);
    int nsrc = 0;
    if (ab_project) {
        snprintf(g_dir, sizeof(g_dir), "%s", ab_project->dir);
        snprintf(g_output, sizeof(g_output), "%s", ab_project->output);
        flags = ab_project->cflags;
        gui = ab_project->gui;
        k += (size_t)snprintf(cmd + k, sizeof(cmd) - k, " %s%s%s%s", flags, gui ? " -mwindows" : " -mconsole",
                              ab_debug_config() ? " -O0 -g" : "",      /* (Debug: after the project's, so it wins) */
                              cpp ? " -Wno-unknown-pragmas" : "");     /* (C++Builder's #pragma hdrstop, package...) */
        int nf = cpp ? 0 : gen_forms(cmd, &k, sizeof(cmd));    /* (C++: LoadForm reads the forms at run time) */
        if (nf < 0) {
            add("Build failed: a form could not be made as C", NULL, 0, 0, -1);
            ab_trace("build: failed, a form");
            ab_status("Build failed");
            if (g_first_error >= 0)
                build_open_message(g_first_error);
            return;
        }
        nsrc += nf;
        for (int i = 0; i < ab_project->nfiles && k < sizeof(cmd); i++) {
            project_file(ab_project, i, file, sizeof(file));
            if (is_source(file)) {
                k += (size_t)snprintf(cmd + k, sizeof(cmd) - k, " \"%s\"", file);
                nsrc++;
            }
        }
    } else {
        AxControl *c = editor_current();
        if (c && is_source(editor_path(c))) {
            snprintf(g_dir, sizeof(g_dir), "%s", editor_path(c));
            char *n = (char *)path_name(g_dir);
            snprintf(g_output, sizeof(g_output), "%s", n);
            char *dot = strrchr(g_output, '.');
            snprintf(dot, sizeof(g_output) - (size_t)(dot - g_output), ".exe");
            if (n > g_dir)
                n[-1] = 0;
            k += (size_t)snprintf(cmd + k, sizeof(cmd) - k, " %s -mwindows \"%s\"", flags, editor_path(c));
            nsrc++;
        }
    }
    if (!nsrc) {
        add("Nothing to build: no C or C++ source in the project (or shown).", NULL, 0, 0, -1);
        ab_trace("build: nothing");
        return;
    }
    snprintf(cmd + k, sizeof(cmd) - k, " -o \"%s\"\"", g_output);
start:;
    char t[600];
    snprintf(t, sizeof(t), "Building %s ...", g_output);
    add(t, NULL, 0, 0, -1);
    g_t0 = clock();
    g_npart = 0;
    g_proc = proc_start(cmd, g_dir, 1);
    if (!g_proc) {
        add("The compiler could not be started.", NULL, 0, 0, -1);
        ab_trace("build: could not start");
        return;
    }
    ab_trace("build: started %s", g_output);
    dock_show("Messages", 1);               /* (C++Builder's: the messages come up with a build) */
    ab_status("Building");
    ax_set_enabled(g_timer, 1);
    ab_update();
}

void build_run(int debug)
{
    build_start(debug ? 2 : 1);
}

void build_open_message(int i)
{
    if (i < 0 || i >= nw || !W[i].file)
        return;
    editor_goto(W[i].file, W[i].line, W[i].column);
}
