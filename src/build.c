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
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#else
#include <dirent.h>
#endif
#include "ab.h"
#include "xfmgen.h"

#ifndef AESB_SDK
#define AESB_SDK ""
#endif
#ifndef AESB_GXADA
#define AESB_GXADA ""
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
static int uses_aesxcl(void);
static int is_form_file(const char *p);
static const AbTarget *g_target;            /* the build's target (B9); Windows 64-bit's kind is "windows" */
static char g_queue[33][64];                /* Build All Platforms: the targets still to build */
static int g_nq, g_iq, g_qfailed;
static void start(const AbTarget *t, int then_run);
static int launch(const char *cmd, const char *msg, int first);
static int lang_link(char *cmd, size_t n);
static int g_lang;                          /* B11 (lang_cross): 1 gxbasic or gxpascal running, 2 the target's compiler */
static char g_gen[AB_PATH];                 /* its C's folder */
static char g_dir[AB_PATH], g_output[AB_PATH], g_part[4096];
static char g_send[AB_PATH * 8];            /* what Run sends with a forms program (beside()): quoted paths */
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
    snprintf(sdk, sizeof(sdk), "%s" AB_SEP "sdk", proc_exe_dir());   /* the bundle: the SDK beside AESBuilder */
    snprintf(t, sizeof(t), "%s" AB_SEP "bin" AB_SEP "aesxcl-cc" AB_CMD, sdk);
    if (exists(t))
        return sdk;
#ifdef __MINT__
    snprintf(sdk, sizeof(sdk), "%s" AB_SEP "usr", proc_exe_dir());   /* the Atari zip's: usr beside AESBUILD.PRG */
    snprintf(t, sizeof(t), "%s" AB_SEP "bin" AB_SEP "aesxcl-cc", sdk);
    if (exists(t))
        return sdk;
#endif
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
    static int traced = -1;                 /* (AESB_TRACE_CMD: the commands and the Messages' lines, for tests) */
    if (traced < 0)
        traced = getenv("AESB_TRACE_CMD") != NULL;
    if (traced)
        ab_trace("message: %s", line);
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
    if (file[0] != '/' && !(isalpha((unsigned char)file[0]) && file[1] == ':')) {  /* (POSIX's /...: as it is) */
        char t[AB_PATH];
        snprintf(t, sizeof(t), "%s" AB_SEP "%s", g_dir, file);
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
    snprintf(exe, sizeof(exe), "%s" AB_SEP "%s", g_dir, g_output);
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

/* a forms program built for another platform: what it needs on the machine copied beside it -- the target's
 * guifiles (Linux's and FreeBSD's AESXCL, libaesxcl.so found by rpath $ORIGIN, and fonts\, which AESXCL reads from
 * the working folder) and, for C++, the project's forms (LoadForm reads them at run time); g_send: those, for Run */
static int beside_one(const char *src, const char *dir, size_t *k)
{
    char m[AB_PATH + 64];
    if (run_copy_into(src, dir)) {
        snprintf(m, sizeof(m), "%s could not be copied beside the program", src);
        add(m, NULL, 0, 0, -1);
    }
    *k += (size_t)snprintf(g_send + *k, sizeof(g_send) - *k, " \"%s" AB_SEP "%s\"", dir, path_name(src));
    return 1;
}

static void beside(void)
{
    char files[AB_PATH * 4], dir[AB_PATH], file[AB_PATH];
    size_t k = 0;
    int n = 0;
    g_send[0] = 0;
    snprintf(dir, sizeof(dir), "%s" AB_SEP "%s", g_dir, g_output);
    *(char *)path_name(dir) = 0;
    dir[strlen(dir) - 1] = 0;               /* (the program's folder) */
    if (project_is_ada(ab_project)) {       /* (gxada has put its own there: its aesxcl\NAME\run) */
        static const char *const RUN[] = { "libaesxcl.so", "aesxcl.dll", "fonts" };
        for (int i = 0; i < 3; i++) {
            snprintf(file, sizeof(file), "%s" AB_SEP "aesxcl" AB_SEP "%s" AB_SEP "run" AB_SEP "%s", build_gxada(),
                     g_target->name, RUN[i]);
            if (exists(file))
                n += beside_one(file, dir, &k);
        }
        ab_trace("build: %d beside the program", n);
        return;
    }
    target_get(g_target, "guifiles", files, sizeof(files));
    for (char *p = strtok(files, ";"); p; p = strtok(NULL, ";")) {      /* ("a; b") */
        while (*p == ' ')
            p++;
        for (char *e = p + strlen(p); e > p && e[-1] == ' ';)
            *--e = 0;
        if (*p)
            n += beside_one(p, dir, &k);
    }
    if (project_is_cpp(ab_project))
        for (int i = 0; i < ab_project->nfiles; i++) {
            project_file(ab_project, i, file, sizeof(file));
            if (is_form_file(file))
                n += beside_one(file, dir, &k);
        }
    ab_trace("build: %d beside the program", n);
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
    int cross = g_target && strcmp(g_target->kind, "windows");
    char rh[8];                             /* (runhere = 1: built as another platform, run on this PC -- Windows x86 on
                                             * x64 Windows: Run and Debug as for Windows x64) */
    int here = cross && !strcmp(target_get(g_target, "runhere", rh, sizeof(rh)), "1");
    if (g_lang == 1 && code == 0 && !g_errors) {   /* (B11: gx's C made; now the target's compiler on it) */
        static char cmd[16384];
        snprintf(t, sizeof(t), "Compiling its C for %s ...", g_target->title);
        if (!lang_link(cmd, sizeof(cmd)) && !launch(cmd, t, 0))
            return;
        code = 1;
    }
    g_lang = 0;
    if (code == 0 && !g_errors) {
        snprintf(t, sizeof(t), "Build succeeded: %s (%d warnings, %.1f s)", g_output, g_warnings, secs);
        add(t, NULL, 0, 0, -1);
        ab_trace("build: ok, %d warnings", g_warnings);
        if (cross && strcmp(g_target->kind, "web") && uses_aesxcl())
            beside();
        ab_status("Built");
        if (g_then_run && cross && !here) { /* (B9f: on the target's machine over SSH, or the web page served) */
            char prog[AB_PATH];
            snprintf(prog, sizeof(prog), "%s" AB_SEP "%s", g_dir, g_output);
            if (g_then_run == 2) {
                snprintf(t, sizeof(t), "Debugging on %s comes later: the program runs without the debugger",
                         g_target->title);
                add(t, NULL, 0, 0, -1);
                ab_trace("run: no debugger on %s yet", g_target->name);
            }
            if (!strcmp(g_target->kind, "web")) {
                char *s = strrchr(prog, AB_SEPC);
                if (s)
                    *s = 0;                 /* (index.html's folder) */
                run_web(g_target, prog);
            } else if (*target_get(g_target, "runlocal", rh, sizeof(rh))) {
                run_local(g_target, prog, uses_aesxcl());   /* (Atari TOS: Hatari on this PC) */
            } else {
                run_remote(g_target, prog, uses_aesxcl(), g_send);
            }
        } else if (g_then_run == 2 && here && strcmp(target_get(g_target, "debug", rh, sizeof(rh)), "1")) {
            snprintf(t, sizeof(t), "Debugging on %s comes later: the program runs without the debugger",
                     g_target->title);      /* (Windows x86: llvm-mingw's LLDB is 64-bit, it stops in WOW64's own code) */
            add(t, NULL, 0, 0, -1);
            ab_trace("run: no debugger on %s yet", g_target->name);
            run_program();
        } else if (g_then_run == 2 && !debug_have()) {   /* (GemX: no lldb-dap in the system yet) */
            add("No debugger (lldb-dap): the program runs without it", NULL, 0, 0, -1);
            ab_trace("run: no debugger");
            run_program();
        } else if (g_then_run == 2) {
            char exe[AB_PATH];
            snprintf(exe, sizeof(exe), "%s" AB_SEP "%s", g_dir, g_output);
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
        if (g_nq)
            g_qfailed++;
    }
    ab_update();
    if (g_nq) {                             /* Build All Platforms: the next one */
        if (g_iq < g_nq) {
            start(target_find(g_queue[g_iq++]), 0);
            if (!g_proc && g_iq <= g_nq)    /* (one that could not start counts as failed) */
                finished(1);
        } else {
            ab_trace("platforms: done, %d of %d failed", g_qfailed, g_nq);
            g_nq = g_iq = 0;
        }
    }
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

/* a forms program on another platform: AESXCL linked, run under the target's GEM (guirun) -- gui = 1, or forms in
 * the project (gui = 0 is Windows's console subsystem: a forms program that writes to its console, as the tests') */
/* the compiler's "no colours" (nocolor = in targets\NAME.ini: GCC's is -fdiagnostics-color=never; clang's the default) */
static const char *nocolor(const AbTarget *t, char *v, size_t n)
{
    if (!*target_get(t, "nocolor", v, n))
        snprintf(v, n, "-fno-color-diagnostics");
    return v;
}

/* the program's suffix for target <t>: a console one's consolesuffix if it has one (Atari TOS's .TOS), else suffix
 * (a Basic or Pascal one's: gxsuffix if the target has one -- TOS's .PRG, gx's run times being GEM programs') */
static const char *suffix(const AbTarget *t, int gui, char *v, size_t n)
{
    if (gui || !*target_get(t, "consolesuffix", v, n))
        target_get(t, "suffix", v, n);
    return v;
}

static int uses_aesxcl(void)
{
    char file[AB_PATH];
    if (!ab_project)
        return 0;
    if (ab_project->gui)
        return 1;
    for (int i = 0; i < ab_project->nfiles; i++) {
        project_file(ab_project, i, file, sizeof(file));
        if (is_form_file(file))
            return 1;
    }
    return 0;
}

/* the project's forms as C in its gen folder: their sources added to cmd; -1 a form could not be (its message
 * shown, at its line) */
static int gen_forms(char *cmd, size_t *k, size_t cap)
{
    char gen[AB_PATH], file[AB_PATH], out[AB_PATH], err[300];
    char *bases[64], *forms[64];
    int n = 0, bad = 0;
    snprintf(gen, sizeof(gen), "%s" AB_SEP "gen", ab_project->dir);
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
        snprintf(out, sizeof(out), "%s" AB_SEP "%s.h", gen, base);
        int w = write_if_changed(out, h);
        snprintf(out, sizeof(out), "%s" AB_SEP "%s_xfm.c", gen, base);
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
        snprintf(out, sizeof(out), "%s" AB_SEP "forms.h", gen);
        write_if_changed(out, h);
        snprintf(out, sizeof(out), "%s" AB_SEP "forms_xfm.c", gen);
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
    return ab_project && !project_is_cpp(ab_project) && !project_is_basic(ab_project) && !project_is_pascal(ab_project) &&
           !project_is_ada(ab_project)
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
    snprintf(llvm, sizeof(llvm), "%s" AB_SEP "llvm", proc_exe_dir());
    snprintf(t, sizeof(t), "%s" AB_SEP "bin" AB_SEP "clang" AB_EXE, llvm);
    if (exists(t))
        return llvm;
    snprintf(t, sizeof(t), "%s" AB_SEP "bin" AB_SEP "clang" AB_EXE, build_sdk());
    if (exists(t)) {                        /* (GemX's: clang in the system's /System/bin, the SDK's folder) */
        snprintf(llvm, sizeof(llvm), "%s", build_sdk());
        return llvm;
    }
    llvm[0] = 0;
    snprintf(t, sizeof(t), "%s" AB_SEP "bin" AB_SEP "aesxcl-cc" AB_CMD, build_sdk());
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

/* a Basic or Pascal project's build: the SDK's gxbasic.cmd (the project's .frm, .bas and .cls files: the forms'
 * code first, as the first form starts the program) or gxpascal.cmd (its program, the .dpr; its units are found
 * beside it), each form's .xfm carried in; the C in gen\basic or gen\pascal; -g for Debug, -console for a program
 * without a window.  The wrapper's messages are file:line:col: error: ... (the .frm, .pas or .xfm line); it puts
 * fonts\UNIFONT.OTF beside the program.  -1: no wrapper in the SDK, or nothing to build (its message shown) */
/* g_output: the project's program, named as this system names it -- a project made on Windows says Hello.exe, which
 * is Hello here; on TOS a .PRG (gui: a GEM program) or a .TOS (AB_NATIVE_SUFFIX), when it has no suffix */
static void native_output(int gui)
{
    snprintf(g_output, sizeof(g_output), "%s", ab_project->output);
#ifndef _WIN32
    char *dx = strrchr(g_output, '.');
    if (dx && !_stricmp(dx, ".exe"))
        *dx = 0;
    if (*AB_NATIVE_SUFFIX(gui) && !strrchr(path_name(g_output), '.'))
        snprintf(g_output + strlen(g_output), sizeof(g_output) - strlen(g_output), "%s", AB_NATIVE_SUFFIX(gui));
#else
    (void)gui;
#endif
}

static int lang_command(int pascal, char *cmd, size_t n)
{
    char tool[AB_PATH], file[AB_PATH];
    snprintf(tool, sizeof(tool), "%s" AB_SEP "bin" AB_SEP "%s", build_sdk(), pascal ? "gxpascal" AB_CMD : "gxbasic" AB_CMD);
    if (!exists(tool)) {
        add(pascal ? "No gxPascal: the SDK has no bin\\gxpascal.cmd." : "No gxBasic: the SDK has no bin\\gxbasic.cmd.",
            NULL, 0, 0, -1);
        ab_trace("build: no %s", pascal ? "gxPascal" : "gxBasic");
        return -1;
    }
    size_t k = (size_t)snprintf(cmd, n, AB_SH_BEGIN "\"%s\"%s %s -gen \"%s" AB_SEP "gen" AB_SEP "%s\"", tool,
                                ab_debug_config() ? " -g" : "", ab_project->gui ? "-windows" : "-console",
                                ab_project->dir, pascal ? "pascal" : "basic");
    int nsrc = 0;
    for (int i = 0; i < ab_project->nfiles && k < n; i++) {
        project_file(ab_project, i, file, sizeof(file));
        const char *e = strrchr(path_name(file), '.');
        int take = e && (pascal ? !_stricmp(e, ".dpr") && !nsrc
                                : !_stricmp(e, ".frm") || !_stricmp(e, ".bas") || !_stricmp(e, ".cls"));
        if (take) {
            k += (size_t)snprintf(cmd + k, n - k, " \"%s\"", file);
            nsrc++;
        }
    }
    if (!nsrc) {
        add(pascal ? "Nothing to build: the project has no program (.dpr)." :
                     "Nothing to build: the project has no Basic code (.frm, .bas).", NULL, 0, 0, -1);
        ab_trace("build: nothing");
        return -1;
    }
    snprintf(g_dir, sizeof(g_dir), "%s", ab_project->dir);
#ifdef __MINT__
    native_output(1);                       /* (TOS: a Basic or Pascal program is a GEM one, a .PRG) */
#else
    snprintf(g_output, sizeof(g_output), "%s", ab_project->output);   /* (GemX: as the project says) */
#endif
    snprintf(cmd + k, n - k, " -o \"%s" AB_SEP "%s\"" AB_SH_END, ab_project->dir, g_output);
    return 0;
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

/* a target's environment (env = NAME=value; NAME=value): set in AESBuilder's own, which its compiler inherits */
static void target_env(const AbTarget *t)
{
    char env[AB_PATH * 4];
    target_get(t, "env", env, sizeof(env));
    char *save = NULL;
    for (char *s = strtok_s(env, ";", &save); s; s = strtok_s(NULL, ";", &save)) {
        while (*s == ' ')
            s++;
        char *eq = strchr(s, '=');
        if (eq) {
            *eq = 0;
            _putenv_s(s, eq + 1);
        }
    }
}

/* gxAda (AES-X's Ada: its own compiler, run-time libraries and AESXCL units, for every target it has): GXADA_HOME,
 * else sdk\ada beside AESBuilder (the bundle), else the one AESBuilder was built with */
const char *build_gxada(void)
{
    static char home[AB_PATH];
    char t[AB_PATH];
    const char *e = getenv("GXADA_HOME");
    if (e && *e) {
        snprintf(home, sizeof(home), "%s", e);
        return home;
    }
    snprintf(home, sizeof(home), "%s" AB_SEP "ada", build_sdk());
    snprintf(t, sizeof(t), "%s" AB_SEP "bin" AB_SEP "gxada" AB_EXE, home);
    if (!exists(t))
        snprintf(home, sizeof(home), "%s", AESB_GXADA);
    return home;
}

int build_has_ada(void)
{
    char t[AB_PATH];
    const char *home = build_gxada();
    snprintf(t, sizeof(t), "%s" AB_SEP "bin" AB_SEP "gxada" AB_EXE, home);
    return *home && exists(t);
}

int build_gen_dir(char *out, size_t n)
{
    snprintf(out, n, "%s" AB_SEP "gen" AB_SEP "ada", ab_project->dir);
    mkdirs(out);
    return exists(out) ? 0 : -1;
}

/* an Ada project's build, for any target: the forms' Layout packages made in gen\ada (adaunit.c), then gxada on the
 * program (its units are found from it), with the project's options and its C files.  gxada compiles, binds, links and
 * puts AESXCL's library and fonts beside the program */
static int ada_command(const AbTarget *t, char *cmd, size_t n)
{
    char tool[AB_PATH], file[AB_PATH], gen[AB_PATH], v[AB_PATH * 2];
    const char *home = build_gxada(), *config = ab_debug_config() ? "Debug" : "Release";
    int native = !strcmp(t->kind, "windows"), bad = 0, forms = 0;
    snprintf(g_dir, sizeof(g_dir), "%s", ab_project->dir);
    snprintf(tool, sizeof(tool), "%s" AB_SEP "bin" AB_SEP "gxada" AB_EXE, home);
    if (!*home || !exists(tool)) {
        add("No gxAda: set GXADA_HOME to its folder (with bin\\gxada.exe).", NULL, 0, 0, -1);
        ab_trace("build: no gxAda");
        return -1;
    }
    snprintf(v, sizeof(v), "%s" AB_SEP "targets" AB_SEP "%s.cfg", home, t->name);
    snprintf(file, sizeof(file), "%s" AB_SEP "rts" AB_SEP "%s", home, t->name);
    if (!exists(v) || !exists(file)) {
        snprintf(v, sizeof(v), "gxAda has no %s.", t->title);
        add(v, NULL, 0, 0, -1);
        ab_trace("build: gxAda has no %s", t->name);
        return -1;
    }
    if (build_gen_dir(gen, sizeof(gen))) {
        add("Build failed: the gen folder could not be made", NULL, 0, 0, -1);
        ab_trace("build: failed, no gen folder");
        return -1;
    }
    for (int i = 0; i < ab_project->nfiles; i++) {
        project_file(ab_project, i, file, sizeof(file));
        if (!is_form_file(file))
            continue;
        char *log;
        bad |= ada_layout(file, gen, &log);
        for (char *save = NULL, *s = log ? strtok_s(log, "\n", &save) : NULL; s; s = strtok_s(NULL, "\n", &save))
            parse(s);
        free(log);
        forms++;
    }
    if (bad) {
        add("Build failed: a form could not be made as Ada", NULL, 0, 0, -1);
        ab_trace("build: failed, a form");
        ab_status("Build failed");
        if (g_first_error >= 0)
            build_open_message(g_first_error);
        return -1;
    }
    if (forms)
        ab_trace("forms: %d made as Ada in gen\\ada", forms);
    if (!ada_main(ab_project, file, sizeof(file))) {
        add("Nothing to build: the project has no program (an .adb without its .ads).", NULL, 0, 0, -1);
        ab_trace("build: nothing");
        return -1;
    }
    if (native) {
        native_output(ab_project->gui);
    } else {
        char stem[256];
        snprintf(stem, sizeof(stem), "%s", ab_project->output);
        char *dot = strrchr(stem, '.');
        if (dot && !_stricmp(dot, ".exe"))
            *dot = 0;
        snprintf(g_output, sizeof(g_output), "%s" AB_SEP "%s", t->name, config);
        snprintf(v, sizeof(v), "%s" AB_SEP "%s", ab_project->dir, g_output);
        mkdirs(v);
        snprintf(g_output, sizeof(g_output), "%s" AB_SEP "%s" AB_SEP "%s%s", t->name, config, stem,
                 suffix(t, uses_aesxcl(), v, sizeof(v)));
    }
    size_t k = (size_t)snprintf(cmd, n, "\"%s\" -T %s %s%s %s -I \"%s\" -gen \"%s" AB_SEP "%s-%s\" \"%s\"", tool, t->name,
                                ab_project->cflags, ab_debug_config() ? " -g" : "", ab_project->gui ? "-windows" : "-console",
                                gen, gen, t->name, config, file);
    for (int i = 0; i < ab_project->nfiles && k < n; i++) {
        project_file(ab_project, i, file, sizeof(file));
        const char *e = strrchr(path_name(file), '.');
        if (e && !_stricmp(e, ".c"))
            k += (size_t)snprintf(cmd + k, n - k, " \"%s\"", file);
    }
    if (k < n)
        k += (size_t)snprintf(cmd + k, n - k, " -o \"%s" AB_SEP "%s\"", ab_project->dir, g_output);
    return k < n ? 0 : -1;
}

/* B11: a Basic or Pascal program for a target other than Windows 64-bit, in two steps.  First the SDK's gxbasic or
 * gxpascal with -T NAME (the target's #If and {$IFDEF} names, its sizes) writes its C into NAME\Debug\gen (or
 * Release); then, when that has no errors (finished(), lang_link), the target's compiler builds that C with gx's run
 * times made for the target: its kit's lib\libgx*.a, libnprt.a, libbgi.a and include\gxrt ... (AES-X's
 * linux\cross.py; gxneeds in targets\NAME.ini), the web's through aesxcl-cc.py --gx (web\build.py gx).  Errors of
 * either step are at their .frm, .bas or .pas lines */
static size_t gen_files(char *out, size_t n, int del);
static void clear_gen(void);

static int lang_cross(const AbTarget *t, char *cmd, size_t n)
{
    char tool[AB_PATH], file[AB_PATH], missing[AB_PATH], v[AB_PATH * 2];
    const char *sdk = build_sdk();
    int pascal = project_is_pascal(ab_project), web = !strcmp(t->kind, "web");
    snprintf(tool, sizeof(tool), "%s" AB_SEP "bin" AB_SEP "%s", sdk, pascal ? "gxpascal" AB_EXE : "gxbasic" AB_EXE);
    if (!exists(tool)) {
        add(pascal ? "No gxPascal: the SDK has no bin\\gxpascal.exe." : "No gxBasic: the SDK has no bin\\gxbasic.exe.",
            NULL, 0, 0, -1);
        ab_trace("build: no %s", pascal ? "gxPascal" : "gxBasic");
        return -1;
    }
    if (!target_has(t, "gxneeds", missing, sizeof(missing))) {
        snprintf(v, sizeof(v), "gx%s's run time is not there for %s yet (%s).", pascal ? "Pascal" : "Basic", t->title,
                 missing);
        add(v, NULL, 0, 0, -1);
        ab_trace("build: no gx run time for %s", t->name);
        return -1;
    }
    if (uses_aesxcl() && !web && !target_has(t, "guineeds", missing, sizeof(missing))) {
        snprintf(v, sizeof(v), "AESXCL is not there for %s yet (%s): only console programs are built for it.",
                 t->title, missing);
        add(v, NULL, 0, 0, -1);
        ab_trace("build: no AESXCL for %s", t->name);
        return -1;
    }
    const char *config = ab_debug_config() ? "Debug" : "Release";
    char stem[256];
    snprintf(stem, sizeof(stem), "%s", ab_project->output);
    char *dot = strrchr(stem, '.');
    if (dot && !_stricmp(dot, ".exe"))
        *dot = 0;
    snprintf(g_dir, sizeof(g_dir), "%s", ab_project->dir);
    if (web)
        snprintf(g_output, sizeof(g_output), "%s" AB_SEP "%s" AB_SEP "index.html", t->name, config);
    else
        snprintf(g_output, sizeof(g_output), "%s" AB_SEP "%s" AB_SEP "%s%s", t->name, config, stem,
                 *target_get(t, "gxsuffix", v, sizeof(v)) ? v : suffix(t, uses_aesxcl(), v, sizeof(v)));
    snprintf(g_gen, sizeof(g_gen), "%s" AB_SEP "%s" AB_SEP "%s" AB_SEP "gen", ab_project->dir, t->name, config);
    mkdirs(g_gen);
    clear_gen();
    size_t k = (size_t)snprintf(cmd, n, "\"%s\" -o \"%s\" -T %s", tool, g_gen, t->name);
    if (pascal)
        k += (size_t)snprintf(cmd + k, n - k, " -I \"%s" AB_SEP "pascal" AB_SEP "rtl\" -F \"%s" AB_SEP "pascal" AB_SEP "fpc"
                              AB_SEP "objects\" -F \"%s" AB_SEP "pascal" AB_SEP "fpc" AB_SEP "fv\" -I \"%s" AB_SEP "pascal"
                              AB_SEP "fpc" AB_SEP "rtl-console\"", sdk, sdk, sdk, sdk);
    int nsrc = 0;
    for (int i = 0; i < ab_project->nfiles && k < n; i++) {
        project_file(ab_project, i, file, sizeof(file));
        const char *e = strrchr(path_name(file), '.');
        int take = e && (pascal ? !_stricmp(e, ".dpr") && !nsrc
                                : !_stricmp(e, ".frm") || !_stricmp(e, ".bas") || !_stricmp(e, ".cls"));
        if (take) {
            k += (size_t)snprintf(cmd + k, n - k, " \"%s\"", file);
            nsrc++;
        }
    }
    if (!nsrc) {
        add(pascal ? "Nothing to build: the project has no program (.dpr)." :
                     "Nothing to build: the project has no Basic code (.frm, .bas).", NULL, 0, 0, -1);
        ab_trace("build: nothing");
        return -1;
    }
    target_env(t);
    g_lang = 1;
    return k < n ? 0 : -1;
}

/* the gen folder's .c files, each " \"path\"" (or, with del, its .c and .h files deleted: a build's C anew) */
static size_t gen_files(char *out, size_t n, int del)
{
    size_t k = 0;
    if (n)
        out[0] = 0;
#ifdef _WIN32
    char pat[AB_PATH], f[AB_PATH];
    snprintf(pat, sizeof(pat), "%s" AB_SEP "*", g_gen);
    struct _finddata_t fd;
    intptr_t h = _findfirst(pat, &fd);
    for (int ok = h != -1; ok; ok = !_findnext(h, &fd)) {
        const char *name = fd.name;
#else
    char f[AB_PATH];
    DIR *d = opendir(g_gen);
    for (struct dirent *e; d && (e = readdir(d)) != NULL;) {
        const char *name = e->d_name;
#endif
        const char *dot = strrchr(name, '.');
        if (!dot || (_stricmp(dot, ".c") && (!del || _stricmp(dot, ".h"))))
            continue;
        snprintf(f, sizeof(f), "%s" AB_SEP "%s", g_gen, name);
        if (del)
            remove(f);
        else if (k < n)
            k += (size_t)snprintf(out + k, n - k, " \"%s\"", f);
    }
#ifdef _WIN32
    if (h != -1)
        _findclose(h);
#else
    if (d)
        closedir(d);
#endif
    return k;
}

static void clear_gen(void)
{
    gen_files(NULL, 0, 1);
}

/* the second step: the target's compiler on gen's C (the web: aesxcl-cc.py, gen the page's sources) */
static int lang_link(char *cmd, size_t n)
{
    const AbTarget *t = g_target;
    int pascal = project_is_pascal(ab_project), gui = uses_aesxcl();
    char v[AB_PATH * 4], w[AB_PATH * 4], files[12288];
    g_lang = 2;
    if (!strcmp(t->kind, "web")) {
        char out[AB_PATH], stem[256];
        snprintf(out, sizeof(out), "%s" AB_SEP "%s", g_dir, g_output);
        *(char *)path_name(out) = 0;
        out[strlen(out) - 1] = 0;           /* (the page's folder) */
        snprintf(stem, sizeof(stem), "%s", ab_project->output);
        char *dot = strrchr(stem, '.');
        if (dot && !_stricmp(dot, ".exe"))
            *dot = 0;
        return (size_t)snprintf(cmd, n, "%s -o \"%s\" -n \"%s\" --gx %s \"%s\"", target_get(t, "run", v, sizeof(v)),
                                out, stem, pascal ? "pascal" : "basic", g_gen) < n ? 0 : -1;
    }
    if (!gen_files(files, sizeof(files), 0)) {
        add("Build failed: no C was made", NULL, 0, 0, -1);
        return -1;
    }
    /* (as the SDK's gxbasic.cmd and gxpascal.cmd compile it: gnu11, wrapping integers, no warnings of the made C's;
     * no fused a*b+c either -- ARM64's -- so reals and the BGI's pictures come out as on x64) */
    char nc[64];
    size_t k = (size_t)snprintf(cmd, n, "%s %s %s -std=gnu11 -fwrapv -ffp-contract=off -w %s",
                                target_get(t, "cc", v, sizeof(v)), nocolor(t, nc, sizeof(nc)),
                                target_get(t, "cflags", w, sizeof(w)),
                                ab_debug_config() ? "-O0 -g" : "-O1");
    if (gui)
        k += (size_t)snprintf(cmd + k, n - k, " %s", target_get(t, "guicflags", v, sizeof(v)));
    k += (size_t)snprintf(cmd + k, n - k, " %s -I\"%s\"%s %s", target_get(t, "gxflags", v, sizeof(v)), g_gen, files,
                          target_get(t, "ldflags", w, sizeof(w)));
    k += (size_t)snprintf(cmd + k, n - k, " %s", gui ? (pascal ? "-lgxpgui -lgxbasic -lgx -lnprt -lgxrt -lbgi"
                                                               : "-lgxbasic -lgx -lgxrt")
                                                     : (pascal ? "-lnprt -lgxrt -lbgi" : "-lgxrt"));
    k += (size_t)snprintf(cmd + k, n - k, " %s", target_get(t, "gxlibs", v, sizeof(v)));   /* (GemX's: its AES, VDI, TOS) */
    if (gui)
        k += (size_t)snprintf(cmd + k, n - k, " %s", target_get(t, "guilibs", v, sizeof(v)));
    k += (size_t)snprintf(cmd + k, n - k, " %s -o \"%s" AB_SEP "%s\"", target_get(t, "libs", v, sizeof(v)), g_dir,
                          g_output);
    return k < n ? 0 : -1;
}

/* the command for a target other than Windows 64-bit (B9): its compiler from targets\NAME.ini, the program in
 * the project's NAME\Debug (or Release) folder.  kind elf: clang with the target's flags, as aesxcl-cc does for
 * Windows; kind web: AES-X's web\aesxcl-cc.py, a page (index.html, .js, .wasm) in that folder.  -1 it cannot
 * (its message shown) */
static int cross_command(const AbTarget *t, char *cmd, size_t n)
{
    char missing[AB_PATH], v[AB_PATH * 4], out[AB_PATH], file[AB_PATH];
    if (!ab_project) {
        add("Only a project is built for another platform: open or make one.", NULL, 0, 0, -1);
        ab_trace("build: no project for %s", t->name);
        return -1;
    }
    if (!target_installed(t, missing, sizeof(missing))) {
        snprintf(v, sizeof(v), "%s is not installed: %s is missing.", t->title, missing);
        add(v, NULL, 0, 0, -1);
#ifdef _WIN32
        add("Tools > Options > Compilers downloads and installs it.", NULL, 0, 0, -1);
#endif
        ab_trace("build: %s not installed", t->name);
        return -1;
    }
    int cpp = project_is_cpp(ab_project), web = !strcmp(t->kind, "web");
    if (project_is_pascal(ab_project) || project_is_basic(ab_project))
        return lang_cross(t, cmd, n);
    int gui = uses_aesxcl();                /* (a forms program: AESXCL for the target, guineeds; a console one: the
                                             * target's compiler and sysroot alone) */
    if (gui && !web && !target_has(t, "guineeds", missing, sizeof(missing))) {
        snprintf(v, sizeof(v), "AESXCL is not there for %s yet (%s): only console programs are built for it.",
                 t->title, missing);
        add(v, NULL, 0, 0, -1);
        ab_trace("build: no AESXCL for %s", t->name);
        return -1;
    }
    if (cpp && !web && !*target_get(t, "cxx", v, sizeof(v))) {    /* (Atari TOS: GCC, which AESXCL's C++ cannot use) */
        snprintf(v, sizeof(v), "C++ is not there for %s yet: only C projects are built for it.", t->title);
        add(v, NULL, 0, 0, -1);
        ab_trace("build: no C++ for %s", t->name);
        return -1;
    }
    const char *config = ab_debug_config() ? "Debug" : "Release";
    char rel[AB_PATH], stem[256];
    snprintf(stem, sizeof(stem), "%s", ab_project->output);
    char *dot = strrchr(stem, '.');
    if (dot && !_stricmp(dot, ".exe"))
        *dot = 0;
    snprintf(rel, sizeof(rel), "%s" AB_SEP "%s", t->name, config);
    snprintf(out, sizeof(out), "%s" AB_SEP "%s", ab_project->dir, rel);
    mkdirs(out);
    snprintf(g_dir, sizeof(g_dir), "%s", ab_project->dir);
    target_env(t);
    size_t k;
    if (web) {
        snprintf(g_output, sizeof(g_output), "%s" AB_SEP "index.html", rel);
        k = (size_t)snprintf(cmd, n, "%s -o \"%s\" -n \"%s\"", target_get(t, "run", v, sizeof(v)), out, stem);
    } else {
        suffix(t, gui, v, sizeof(v));
        snprintf(g_output, sizeof(g_output), "%s" AB_SEP "%s%s", rel, stem, v);
        char nc[64];
        k = (size_t)snprintf(cmd, n, "%s %s %s", target_get(t, cpp ? "cxx" : "cc", v, sizeof(v)),
                             nocolor(t, nc, sizeof(nc)), target_get(t, "cflags", missing, sizeof(missing)));
        if (cpp)
            k += (size_t)snprintf(cmd + k, n - k, " %s", target_get(t, "cxxflags", v, sizeof(v)));
        if (gui)
            k += (size_t)snprintf(cmd + k, n - k, " %s", target_get(t, "guicflags", v, sizeof(v)));
        k += (size_t)snprintf(cmd + k, n - k, " %s%s%s", ab_project->cflags, ab_debug_config() ? " -O0 -g" : "",
                              cpp ? " -Wno-unknown-pragmas" : "");  /* (after the project's -Wall: C++Builder's
                                                                     * #pragma hdrstop, package..., as for Windows) */
    }
    int nsrc = 0;
    if (!cpp) {
        char gen[8192];                     /* (the forms' C, then -I gen: the web's compiler wants its options
                                             * before its sources, so there the -I goes first) */
        size_t g = 0;
        gen[0] = 0;
        int nf = gen_forms(gen, &g, sizeof(gen));
        if (nf < 0) {
            add("Build failed: a form could not be made as C", NULL, 0, 0, -1);
            ab_trace("build: failed, a form");
            return -1;
        }
        char *inc = web ? strstr(gen, " -I\"") : NULL;
        if (inc) {
            k += (size_t)snprintf(cmd + k, n - k, "%s", inc);
            *inc = 0;
        }
        k += (size_t)snprintf(cmd + k, n - k, "%s", gen);
        nsrc += nf;
    }
    for (int i = 0; i < ab_project->nfiles && k < n; i++) {
        project_file(ab_project, i, file, sizeof(file));
        if (is_source(file)) {
            k += (size_t)snprintf(cmd + k, n - k, " \"%s\"", file);
            nsrc++;
        } else if (web && cpp && is_form_file(file)) {     /* (C++: LoadForm reads it at run time, in the page) */
            k += (size_t)snprintf(cmd + k, n - k, " -f \"%s@/home/web_user/%s\"", file, path_name(file));
        }
    }
    if (!nsrc) {
        add("Nothing to build: no C or C++ source in the project.", NULL, 0, 0, -1);
        ab_trace("build: nothing");
        return -1;
    }
    if (!web) {
        k += (size_t)snprintf(cmd + k, n - k, " %s", target_get(t, "ldflags", v, sizeof(v)));
        if (gui)
            k += (size_t)snprintf(cmd + k, n - k, " %s", target_get(t, "guilibs", v, sizeof(v)));
        k += (size_t)snprintf(cmd + k, n - k, " %s", target_get(t, "libs", v, sizeof(v)));
        if (cpp)
            k += (size_t)snprintf(cmd + k, n - k, " %s", target_get(t, "cxxlibs", v, sizeof(v)));
        snprintf(cmd + k, n - k, " -o \"%s" AB_SEP "%s\"", g_dir, g_output);
    }
    return k < n ? 0 : -1;
}

void build_start(int then_run)
{
    start(ab_project ? ab_target() : target_at(0), then_run);
}

/* Build All Platforms: Windows 64-bit, then each target the project has, one after another */
void build_platforms(void)
{
    if (g_proc || !ab_project)
        return;
    g_nq = g_iq = g_qfailed = 0;
    snprintf(g_queue[g_nq++], sizeof(g_queue[0]), "%s", AB_NATIVE_NAME);
    for (int i = 0; i < ab_project->ntargets && g_nq < (int)(sizeof(g_queue) / sizeof(g_queue[0])); i++)
        if (_stricmp(ab_project->targets[i], AB_NATIVE_NAME))
            snprintf(g_queue[g_nq++], sizeof(g_queue[0]), "%s", ab_project->targets[i]);
    ab_trace("platforms: %d", g_nq);
    start(target_find(g_queue[g_iq++]), 0);
    if (!g_proc)
        finished(1);
}

static void start(const AbTarget *t, int then_run)
{
    if (g_proc)
        return;
    if (editor_save_all())
        return;
    if (!g_nq || g_iq <= 1)
        clear();
    editor_mark_clear();
    g_errors = g_warnings = 0;
    g_first_error = -1;
    g_then_run = then_run;
    g_target = t;
    g_lang = 0;
    g_send[0] = 0;
    char cmd[16384], file[AB_PATH], cc[AB_PATH];
    if (!t) {
        add("No such target platform.", NULL, 0, 0, -1);
        ab_trace("build: no target");
        return;
    }
    if (ab_project && project_is_ada(ab_project)) {
        if (ada_command(t, cmd, sizeof(cmd)))
            return;
        goto start;
    }
    if (strcmp(t->kind, "windows")) {
        if (cross_command(t, cmd, sizeof(cmd)))
            return;
        goto start;
    }
    const char *flags = "-O1 -Wall";
    int gui = 1, cpp = project_is_cpp(ab_project);
    snprintf(cc, sizeof(cc), "%s" AB_SEP "bin" AB_SEP "%s", build_sdk(), cpp ? "aesxcl-c++" AB_CMD : "aesxcl-cc" AB_CMD);
    if (!exists(cc)) {
        add("No AESXCL SDK: set AESXCL_SDK to its folder (with bin\\aesxcl-cc.cmd).", NULL, 0, 0, -1);
        ab_trace("build: no SDK");
        return;
    }
    if (ab_project && (project_is_basic(ab_project) || project_is_pascal(ab_project))) {
        if (lang_command(!project_is_basic(ab_project), cmd, sizeof(cmd)))
            return;
        goto start;
    }
    size_t k = (size_t)snprintf(cmd, sizeof(cmd), AB_SH_BEGIN "\"%s\" " AB_NOCOLOR, cc);
    int nsrc = 0;
    if (ab_project) {
        snprintf(g_dir, sizeof(g_dir), "%s", ab_project->dir);
        native_output(ab_project->gui || uses_aesxcl());    /* (TOS: .PRG for a GEM program, its forms or gui = 1) */
        flags = ab_project->cflags;
        gui = ab_project->gui;
        k += (size_t)snprintf(cmd + k, sizeof(cmd) - k, " %s%s%s%s", flags, AB_NATIVE_GUI(gui),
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
            snprintf(dot, sizeof(g_output) - (size_t)(dot - g_output), "%s", *AB_NATIVE_SUFFIX(1) ? AB_NATIVE_SUFFIX(1) : AB_EXE);
            if (n > g_dir)
                n[-1] = 0;
            k += (size_t)snprintf(cmd + k, sizeof(cmd) - k, " %s%s \"%s\"", flags, AB_NATIVE_GUI(1), editor_path(c));
            nsrc++;
        }
    }
    if (!nsrc) {
        add("Nothing to build: no C or C++ source in the project (or shown).", NULL, 0, 0, -1);
        ab_trace("build: nothing");
        return;
    }
    snprintf(cmd + k, sizeof(cmd) - k, " -o \"%s\"" AB_SH_END, g_output);
start:;
    char msg[600];
    if (strcmp(t->kind, "windows"))
        snprintf(msg, sizeof(msg), "Building %s for %s ...", g_output, t->title);
    else
        snprintf(msg, sizeof(msg), "Building %s ...", g_output);
    launch(cmd, msg, 1);
}

/* the compiler started on cmd, its messages coming (first: a build's first step, its time counted from here).
 * -1 it could not be (said) */
static int launch(const char *cmd, const char *msg, int first)
{
    add(msg, NULL, 0, 0, -1);
    if (getenv("AESB_TRACE_CMD"))           /* (the command, for a target's tests) */
        ab_trace("command: %s", cmd);
    if (first)
        g_t0 = clock();
    g_npart = 0;
    g_proc = proc_start(cmd, g_dir, 1);
    if (!g_proc) {
        add("The compiler could not be started.", NULL, 0, 0, -1);
        ab_trace("build: could not start");
        g_lang = 0;
        return -1;
    }
    ab_trace("build: started %s", g_output);
    dock_show("Messages", 1);               /* (C++Builder's: the messages come up with a build) */
    ab_status("Building");
    ax_set_enabled(g_timer, 1);
    ab_update();
    return 0;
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
