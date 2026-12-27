/* AESBuilder: the main form -- menus and a tool bar, the project's files on the left, the editor's pages, the
 * build's messages below, a status bar, laid out as C++Builder's.  aesbuilder [project.axproj | file ...]
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/stat.h>
#include <time.h>
#include "ab.h"
#include "aes.h"
#include "designer.h"
#include "intel.h"
#include "icons.h"

AbProject *ab_project;
AxControl *ab_form;

static AxControl *MainMenu1, *ToolBar, *LeftPanel, *RightPanel, *Projects, *Pages, *Messages, *StatusBar1,
                 *Os, *Arch, *Config;
static char g_find[256];
static int g_find_flags = AX_FIND_WRAP;

void ab_trace(const char *fmt, ...)
{
    static int timed = -1;
    if (timed < 0)
        timed = getenv("AESB_TRACE_TIME") != NULL;
    if (timed) {                            /* (milliseconds since the start, for timing a test) */
        static clock_t t0;
        if (!t0)
            t0 = clock();
        printf("[%5ld] ", (long)((clock() - t0) * 1000 / CLOCKS_PER_SEC));
    }
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
    fflush(stdout);
}

void ab_status(const char *s)
{
    ax_set_panel_text(StatusBar1, 2, s ? s : "");
}

static int is_unit(const char *f)
{
    const char *e = strrchr(path_name(f), '.');
    return e && (!_stricmp(e, ".c") || !_stricmp(e, ".cpp") || !_stricmp(e, ".frm") || !_stricmp(e, ".pas") ||
                 !_stricmp(e, ".adb"));
}

static int is_header(const char *f)        /* a unit's other half: Unit1.h, unit1.ads */
{
    const char *e = strrchr(path_name(f), '.');
    return e && (!_stricmp(e, ".h") || !_stricmp(e, ".ads"));
}

static int same_base(const char *a, const char *b)
{
    const char *ea = strrchr(path_name(a), '.'), *eb = strrchr(path_name(b), '.');
    return ea && eb && ea - a == eb - b && !_strnicmp(a, b, (size_t)(ea - a));
}

/* the project's file i (a unit) has a form beside it */
static int unit_has_form(int i)
{
    for (int k = 0; k < ab_project->nfiles; k++) {
        const char *x = ab_project->files[k], *xe = strrchr(path_name(x), '.');
        if (xe && (!_stricmp(xe, ".xfm") || !_stricmp(xe, ".dfm")) && same_base(x, ab_project->files[i]))
            return 1;
    }
    return 0;
}

/* the Projects pane: the project (its program), its build configurations, its target platforms, its files -- a
 * form's unit with its header and form under it, as C++Builder shows Unit1.cpp with Unit1.h and Unit1.dfm.  As
 * C++Builder's, every configuration and every platform is listed (the active one named), a double click makes one
 * active.  A node's data: a file's index + 1; a configuration's -(100 + its index), a platform's -(1 + its index) */
#define NODE_CONFIG(k) (-(100 + (k)))
#define NODE_TARGET(i) (-(1 + (i)))
static AxNode g_cfg_node = -1, g_tgt_node = -1;

static void list_files(void)
{
    int cfg_open = g_cfg_node >= 0 && ax_node_expanded(Projects, g_cfg_node);    /* (kept open as it was) */
    int tgt_open = g_tgt_node >= 0 && ax_node_expanded(Projects, g_tgt_node);
    g_cfg_node = g_tgt_node = -1;
    ax_nodes_clear(Projects);
    if (!ab_project) {
        dock_set_title("Projects", " Projects");
        return;
    }
    char t[300];
    snprintf(t, sizeof(t), " %s - Projects", path_name(ab_project->path));
    dock_set_title("Projects", t);
    AxNode root = ax_node_add(Projects, -1, ab_project->output);
    ax_set_item_image(Projects, root, IC_PROJECT);
    int release = ax_item_index(Config) == 1;
    snprintf(t, sizeof(t), "Build Configurations (%s)", release ? "Release" : "Debug");
    AxNode cn = ax_node_add(Projects, root, t);
    ax_set_item_image(Projects, cn, IC_GEAR);
    for (int k = 0; k < 2; k++) {
        snprintf(t, sizeof(t), "%s%s", k ? "Release" : "Debug", k == release ? " (active)" : "");
        AxNode n = ax_node_add(Projects, cn, t);
        ax_set_item_image(Projects, n, IC_GEAR);
        ax_node_set_data(Projects, n, NODE_CONFIG(k));
    }
    const AbTarget *at = ab_target();
    snprintf(t, sizeof(t), "Target Platforms (%s)", at->title);
    AxNode tn = ax_node_add(Projects, root, t);
    ax_set_item_image(Projects, tn, IC_TARGET);
    for (int i = 0; i < target_count(); i++) {
        const AbTarget *x = target_at(i);
        snprintf(t, sizeof(t), "%s%s%s", x->title, x == at ? " (active)" : "",
                 target_installed(x, NULL, 0) ? "" : " (not installed)");
        AxNode n = ax_node_add(Projects, tn, t);
        ax_set_item_image(Projects, n, IC_TARGET);
        ax_node_set_data(Projects, n, NODE_TARGET(i));
    }
    for (int i = 0; i < ab_project->nfiles; i++) {
        const char *f = ab_project->files[i], *e = strrchr(path_name(f), '.');
        int form = e && (!_stricmp(e, ".xfm") || !_stricmp(e, ".dfm")), header = is_header(f);
        if (form || header) {               /* under its unit, when the project has it (and the unit a form) */
            int unit = -1;
            for (int k = 0; k < ab_project->nfiles && unit < 0; k++)
                if (k != i && is_unit(ab_project->files[k]) && same_base(ab_project->files[k], f) &&
                    (form || unit_has_form(k)))
                    unit = k;
            if (unit >= 0)
                continue;                   /* (added with its unit below) */
        }
        AxNode n = ax_node_add(Projects, root, f);
        ax_set_item_image(Projects, n, form ? IC_FILE_FORM : header ? IC_FILE_H : is_unit(f) ? IC_FILE_C : IC_FILE);
        ax_node_set_data(Projects, n, i + 1);
        if (is_unit(f) && unit_has_form(i)) /* its header, its form (C++Builder's order) */
            for (int pass = 0; pass < 2; pass++)
                for (int k = 0; k < ab_project->nfiles; k++) {
                    const char *x = ab_project->files[k], *xe = strrchr(path_name(x), '.');
                    int xform = xe && (!_stricmp(xe, ".xfm") || !_stricmp(xe, ".dfm"));
                    if (!xe || !same_base(x, f) || (pass ? !xform : !is_header(x)))
                        continue;
                    AxNode fn = ax_node_add(Projects, n, x);
                    ax_set_item_image(Projects, fn, xform ? IC_FILE_FORM : IC_FILE_H);
                    ax_node_set_data(Projects, fn, k + 1);
                }
    }
    ax_node_expand(Projects, root, 1);
    ax_node_expand(Projects, cn, cfg_open);
    ax_node_expand(Projects, tn, tgt_open);
    g_cfg_node = cn, g_tgt_node = tn;
}

/* the Projects tree's chosen file: its index in the project, -1 none */
static int chosen_file(void)
{
    AxNode n = ax_selected_node(Projects);
    int k = n >= 0 ? (int)ax_node_data(Projects, n) : 0;
    return ab_project && k > 0 && k <= ab_project->nfiles ? k - 1 : -1;
}
static void enable(const char *name, int on)
{
    char tn[64];
    snprintf(tn, sizeof(tn), "Tool%s", name);  /* the menu item and its tool button */
    for (int k = 0; k < 2; k++) {
        AxControl *c = ax_find(ab_form, k ? tn : name);
        if (c && ax_enabled(c) != (on != 0))
            ax_set_enabled(c, on);
    }
}

void ab_update(void)
{
    proc_app_icon();                        /* (the first time its window is there) */
    AxControl *c = editor_current();
    Designer *dz = editor_designer();
    const char *page = editor_page_path();
    char t[400];
    if (c) {
        snprintf(t, sizeof(t), "%d: %d", ax_code_line(c), ax_code_column(c));
        ax_set_panel_text(StatusBar1, 0, t);
        ax_set_panel_text(StatusBar1, 1, ax_code_modified(c) ? "Modified" : "");
    } else if (dz) {
        XfmObj *o = designer_sel(dz, 0);
        if (designer_sel_count(dz) == 1 && o && o->parent)
            snprintf(t, sizeof(t), "%d, %d", xfm_int(o, "Left", 0), xfm_int(o, "Top", 0));
        else if (designer_sel_count(dz) == 1)
            snprintf(t, sizeof(t), "%d x %d", xfm_int(o, "ClientWidth", 0), xfm_int(o, "ClientHeight", 0));
        else
            snprintf(t, sizeof(t), "%d selected", designer_sel_count(dz));
        ax_set_panel_text(StatusBar1, 0, t);
        ax_set_panel_text(StatusBar1, 1, designer_modified(dz) ? "Modified" : "");
    } else {
        ax_set_panel_text(StatusBar1, 0, "");
        ax_set_panel_text(StatusBar1, 1, "");
    }
    if (ab_project)
        snprintf(t, sizeof(t), "AESBuilder - %s", ab_project->name);
    else if (*page)
        snprintf(t, sizeof(t), "AESBuilder - %s", path_name(page));
    else
        snprintf(t, sizeof(t), "AESBuilder");
    if (strcmp(ax_caption(ab_form), t))
        ax_set_caption(ab_form, t);
    int busy = build_busy();
    enable("Save", *page != 0);
    enable("SaveAll", editor_count() > 0);
    enable("CloseFile", *page != 0);
    enable("ToggleForm", strstr(page, ".xfm") || strstr(page, ".dfm"));
    enable("NewPage", dz != NULL);
    enable("Delete", dz != NULL);
    enable("CloseProject", ab_project != NULL);
    enable("AddFile", ab_project != NULL);
    enable("RemoveFile", ab_project != NULL);
    enable("Build", !busy && (ab_project || c));
    enable("Run", !busy && (debug_paused() || (!debug_active() && (ab_project || c))));
    enable("BuildAll", !busy && !debug_active() && (ab_project || c));
    enable("RunNoDebug", !busy && !debug_active() && (ab_project || c));
    enable("BuildPlatforms", !busy && !debug_active() && ab_project && ab_project->ntargets);
    enable("Pause", debug_active() && !debug_paused());
    enable("Stop", debug_active() || run_active());
    enable("StepOver", debug_paused());
    enable("TraceInto", debug_paused());
    enable("RunUntilReturn", debug_paused());
    enable("ToggleBreakpoint", c != NULL);
    enable("ToggleUnit", *page != 0);
}

/* ---- the target platforms (B9) ------------------------------------------------------------------------------- */

/* The tool bar's three lists (the user's: one list of 21 was hard to use): the operating system, its CPUs, then
   Debug or Release.  A target's name is os-arch (windows-x64, linux-arm32), the web's has no arch. */
static int g_plat;                          /* the target chosen: its index */
static int g_os_n, g_os_t[64];              /* the systems: a target of each (the first) */
static int g_arch_n, g_arch_t[16];          /* the chosen system's targets, x64 first */
static int g_quiet;                         /* (the lists set from here: no change reported back) */

const AbTarget *ab_target(void)
{
    const AbTarget *t = target_at(g_plat);
    return t ? t : target_at(0);
}

static void t_os(const AbTarget *t, char *out, size_t n)    /* "linux" */
{
    snprintf(out, n, "%s", t->name);
    char *d = strchr(out, '-');
    if (d)
        *d = 0;
}

static const char *t_arch(const AbTarget *t)                /* "arm32"; "" none (the web) */
{
    const char *d = strchr(t->name, '-');
    return d ? d + 1 : "";
}

static void os_title(const AbTarget *t, char *out, size_t n)  /* "Linux", "Windows", "Web (WebAssembly)" */
{
    const char *a = t_arch(t);
    snprintf(out, n, "%s", t->title);
    size_t lt = strlen(out), la = strlen(a);
    if (!*a)
        return;
    if (lt > la + 1 && out[lt - la - 1] == ' ' && !_stricmp(out + lt - la, a))
        out[lt - la - 1] = 0;               /* "GemX x64": its system's name */
    else {
        char *sp = strchr(out, ' ');        /* "Windows 64-bit": its first word */
        if (sp)
            *sp = 0;
    }
}

static int same_os(const AbTarget *x, const AbTarget *y)
{
    char a[64], b[64];
    t_os(x, a, sizeof(a));
    t_os(y, b, sizeof(b));
    return !_stricmp(a, b);
}

static int arch_rank(const char *a)
{
    static const char *order[] = { "x64", "x32", "x86", "arm64", "arm32", "riscv64", "riscv32" };
    for (int i = 0; i < (int)(sizeof(order) / sizeof(order[0])); i++)
        if (!_stricmp(a, order[i]))
            return i;
    return (int)(sizeof(order) / sizeof(order[0]));
}

static int os_of(int ti)                    /* the systems' list: which one target ti is */
{
    for (int i = 0; i < g_os_n; i++)
        if (same_os(target_at(g_os_t[i]), target_at(ti)))
            return i;
    return 0;
}

static void platform_list(void)             /* the systems: Windows (AESBuilder's own) first, then by name */
{
    char items[2048] = "";
    size_t k = 0;
    g_os_n = 0;
    for (int i = 0; i < target_count() && g_os_n < 64; i++) {
        int seen = 0, inst = 0;
        for (int j = 0; j < g_os_n; j++)
            seen |= same_os(target_at(g_os_t[j]), target_at(i));
        if (seen)
            continue;
        for (int j = i; j < target_count(); j++)
            if (same_os(target_at(j), target_at(i)) && target_installed(target_at(j), NULL, 0))
                inst = 1;
        char title[64];
        os_title(target_at(i), title, sizeof(title));
        k += (size_t)snprintf(items + k, sizeof(items) - k, "%s%s%s", g_os_n ? "\n" : "", title,
                              inst ? "" : " (not installed)");
        g_os_t[g_os_n++] = i;
    }
    g_quiet++;
    ax_set_items_text(Os, items);
    ax_set_drop_down_count(Os, g_os_n);
    g_quiet--;
}

static void arch_list(int os)               /* that system's CPUs: x64, x32, arm64, arm32 */
{
    g_arch_n = 0;
    for (int i = 0; i < target_count() && g_arch_n < 16; i++)
        if (same_os(target_at(i), target_at(g_os_t[os]))) {
            int r = arch_rank(t_arch(target_at(i))), at = g_arch_n;
            while (at > 0 && arch_rank(t_arch(target_at(g_arch_t[at - 1]))) > r) {
                g_arch_t[at] = g_arch_t[at - 1];
                at--;
            }
            g_arch_t[at] = i;
            g_arch_n++;
        }
    char items[1024] = "";
    size_t k = 0;
    for (int i = 0; i < g_arch_n; i++) {
        const AbTarget *t = target_at(g_arch_t[i]);
        k += (size_t)snprintf(items + k, sizeof(items) - k, "%s%s%s", i ? "\n" : "",
                              *t_arch(t) ? t_arch(t) : "wasm32",
                              target_installed(t, NULL, 0) ? "" : " (not installed)");
    }
    g_quiet++;
    ax_set_items_text(Arch, items);
    ax_set_drop_down_count(Arch, g_arch_n);
    g_quiet--;
}

static void platform_show(int ti)           /* the lists showing target ti */
{
    g_plat = ti;
    int os = os_of(ti);
    arch_list(os);
    g_quiet++;
    ax_set_item_index(Os, os);
    for (int i = 0; i < g_arch_n; i++)
        if (g_arch_t[i] == ti)
            ax_set_item_index(Arch, i);
    g_quiet--;
}

static void platform_from_project(void)
{
    int at = 0;
    for (int i = 0; ab_project && ab_project->active[0] && i < target_count(); i++)
        if (!_stricmp(target_at(i)->name, ab_project->active))
            at = i;
    platform_show(at);
}

void ab_platforms_changed(void)             /* one installed (packages.c): "(not installed)" gone from the lists */
{
    platform_list();
    platform_show(g_plat);
    list_files();
    ab_update();
}

/* a target chosen: the project's active one (added to it, the project saved) */
int ab_set_platform(const char *name)
{
    for (int i = 0; i < target_count(); i++) {
        const AbTarget *t = target_at(i);
        if (_stricmp(t->name, name))
            continue;
        platform_show(i);
        if (ab_project) {
            if (i)
                project_add_target(ab_project, t->name);
            snprintf(ab_project->active, sizeof(ab_project->active), "%s", i ? t->name : "");
            if (i || ab_project->ntargets)
                project_save(ab_project);
        }
        char missing[AB_PATH];
        int ok = target_installed(t, missing, sizeof(missing));
        ab_trace("platform: %s%s%s", t->name, ok ? "" : ", not installed: ", ok ? "" : missing);
        if (ab_project && intel_running())  /* (the code read as the target's: its headers, its macros) */
            intel_retarget(ab_project);
        list_files();
        ab_update();
        return 0;
    }
    ab_trace("platform: no %s", name);
    return -1;
}

/* a system chosen: its target with the CPU chosen before, else its first installed one, else its first */
static void OsChange(AxControl *s, void *d)
{
    (void)s, (void)d;
    if (g_quiet)
        return;
    int os = ax_item_index(Os);
    if (os < 0 || os >= g_os_n)
        return;
    const char *was = t_arch(ab_target());
    int pick = -1, inst = -1;
    for (int i = 0; i < target_count(); i++) {
        if (!same_os(target_at(i), target_at(g_os_t[os])))
            continue;
        if (!_stricmp(t_arch(target_at(i)), was))
            pick = i;
        if (target_installed(target_at(i), NULL, 0) && (inst < 0 ||
            arch_rank(t_arch(target_at(i))) < arch_rank(t_arch(target_at(inst)))))
            inst = i;
    }
    if (pick < 0 || (!target_installed(target_at(pick), NULL, 0) && inst >= 0))
        pick = inst;
    if (pick < 0) {
        arch_list(os);
        pick = g_arch_t[0];
    }
    ab_set_platform(target_at(pick)->name);
}

static void ArchChange(AxControl *s, void *d)
{
    (void)s, (void)d;
    if (g_quiet)
        return;
    int a = ax_item_index(Arch);
    if (a >= 0 && a < g_arch_n)
        ab_set_platform(target_at(g_arch_t[a])->name);
}

int ab_close_project(void)
{
    if (!editor_close_all(1))
        return 0;
    if (ab_project) {
        ab_trace("project closed: %s", ab_project->name);
        intel_project(NULL);
        project_free(ab_project);
        ab_project = NULL;
    }
    list_files();
    ab_update();
    return 1;
}

int ab_open_project(const char *path)
{
    AbProject *p = project_load(path);
    if (!p) {
        dlg_error("%s could not be read.", path);
        return -1;
    }
    if (!ab_close_project()) {
        project_free(p);
        return -1;
    }
    ab_project = p;
    platform_from_project();
    list_files();
    ab_trace("project: %s, %d files", p->name, p->nfiles);
    intel_project(p);                       /* clangd for it, before its files open */
    char f[AB_PATH];
    for (int i = 0; i < p->nfiles; i++)     /* its first source shown */
        if (strrchr(p->files[i], '.') && _stricmp(strrchr(p->files[i], '.'), ".h")) {
            editor_open(project_file(p, i, f, sizeof(f)));
            break;
        }
    ab_update();
    return 0;
}

static int is_project(const char *path)
{
    const char *e = strrchr(path_name(path), '.');
    return e && !_stricmp(e, ".axproj");
}

static void open_any(const char *path)
{
    if (is_project(path))
        ab_open_project(path);
    else if (!editor_open(path))
        dlg_error("%s could not be opened.", path);
}

static const char *start_dir(void)
{
    static char d[AB_PATH];
    AxControl *c = editor_current();
    if (ab_project)
        return ab_project->dir;
    if (c) {
        snprintf(d, sizeof(d), "%s", editor_path(c));
        char *n = (char *)path_name(d);
        if (n > d)
            n[-1] = 0;
        return d;
    }
    return ".";
}

/* a new project in a folder; lang: 0 C (main.c, Form1.xfm, Form1.c), 1 C++ (Project1.cpp, Unit1.xfm/.cpp/.h) */
int ab_new_project(const char *dir, const char *name, int lang)
{
    char path[AB_PATH];
    if (lang >= 1 && lang <= 4) {
        if ((lang == 1 ? cpp_new_project : lang == 2 ? bas_new_project : lang == 3 ? pas_new_project :
             ada_new_project)(dir, name, path, sizeof(path)))
            return -1;
    } else {
        AbProject *p = project_create(dir, name);
        if (!p)
            return -1;
        snprintf(path, sizeof(path), "%s", p->path);
        project_free(p);
    }
    return ab_open_project(path);
}

static void new_project(int lang)
{
    char dir[AB_PATH], name[128], probe[AB_PATH];
    const char *home = getenv(AB_HOME);
    snprintf(dir, sizeof(dir), "%s" AB_SEP AB_PROJECTS, home ? home : ".");
    struct stat st;
    for (int i = 1;; i++) {                 /* the first ProjectN not there yet (C++Builder's) */
        snprintf(name, sizeof(name), "Project%d", i);
        snprintf(probe, sizeof(probe), "%s" AB_SEP "%s", dir, name);
        if (stat(probe, &st) || i >= 999)
            break;
    }
    if (!dlg_new_project(dir, sizeof(dir), name, sizeof(name)))
        return;
    if (ab_new_project(dir, name, lang))
        dlg_error("The project could not be made in %s.", dir);
}

static void new_file(void)
{
    char name[256] = "Unit1.c", path[AB_PATH];
    if (!dlg_new_file(name, sizeof(name)))
        return;
    snprintf(path, sizeof(path), "%s" AB_SEP "%s", start_dir(), name);
    struct stat st;
    if (stat(path, &st)) {
        FILE *f = fopen(path, "wb");
        if (!f) {
            dlg_error("%s could not be made.", path);
            return;
        }
        fclose(f);
    }
    if (ab_project && project_add(ab_project, path) >= 0) {
        project_save(ab_project);
        list_files();
        intel_files(ab_project);
    }
    editor_open(path);
}

/* a new form: Form<n>.xfm, empty, in the project's folder (B4 makes its C unit) */
static void new_form(void)
{
    char name[256], path[AB_PATH];
    struct stat st;
    int n = 1;
    do {
        snprintf(name, sizeof(name), "Form%d.xfm", n++);
        snprintf(path, sizeof(path), "%s" AB_SEP "%s", start_dir(), name);
    } while (!stat(path, &st));
    if (!dlg_new_file(name, sizeof(name)))
        return;
    if (!strchr(name, '.'))
        strncat(name, ".xfm", sizeof(name) - strlen(name) - 1);
    snprintf(path, sizeof(path), "%s" AB_SEP "%s", start_dir(), name);
    if (stat(path, &st)) {
        char form[128];
        snprintf(form, sizeof(form), "%s", name);
        *strrchr(form, '.') = 0;
        FILE *f = fopen(path, "wb");
        if (!f) {
            dlg_error("%s could not be made.", path);
            return;
        }
        fprintf(f, "object %s: T%s\r\n  Left = 0\r\n  Top = 0\r\n  Caption = '%s'\r\n  ClientHeight = 300\r\n"
                   "  ClientWidth = 400\r\n  Position = poScreenCenter\r\nend\r\n", form, form, form);
        fclose(f);
    }
    char form[128], unit[AB_PATH];
    snprintf(form, sizeof(form), "%s", path_name(path));
    *strrchr(form, '.') = 0;
    int cpp = cpp_unit(path), pas = !cpp && pas_unit(path), ada = !cpp && !pas && ada_unit(path);
    code_new_unit(path, form);              /* its unit: Form<n>.c (C++: Form<n>.cpp and .h; Pascal .pas...) */
    code_unit_path(path, unit, sizeof(unit));
    if (ab_project) {
        if (pas)
            pas_add_form_to_main(path, form);
        if (ada) {
            char ads[AB_PATH];
            ada_unit_path(path, 1, ads, sizeof(ads));
            project_add(ab_project, ads);
            ada_add_form_to_main(path, form);
        }
        if (cpp) {
            char h[AB_PATH];
            snprintf(h, sizeof(h), "%.*s.h", (int)(strrchr(unit, '.') - unit), unit);
            project_add(ab_project, h);
            cpp_add_form_to_main(path, form);
        }
        project_add(ab_project, path);
        project_add(ab_project, unit);
        project_save(ab_project);
        list_files();
        intel_files(ab_project);
    }
    editor_open(path);
}

static void add_file(void){
    char path[AB_PATH];
    if (!ab_project || !dlg_pick("Add to Project", "*.c", ab_project->dir, path, sizeof(path)))
        return;
    if (project_add(ab_project, path) >= 0) {
        project_save(ab_project);
        list_files();
        intel_files(ab_project);
        ab_trace("added: %s", path_name(path));
    }
    editor_open(path);
}

static void remove_file(void)
{
    int i = chosen_file();
    if (!ab_project || i < 0)
        return;
    ab_trace("removed: %s", ab_project->files[i]);
    project_remove(ab_project, i);
    project_save(ab_project);
    list_files();
    intel_files(ab_project);
    ab_update();
}
static void find(int again)
{
    AxControl *c = editor_current();
    if (!c)
        return;
    if (!again || !g_find[0]) {
        if (!dlg_find(g_find, sizeof(g_find), &g_find_flags))
            return;
    }
    int found = ax_code_find(c, g_find, g_find_flags);
    ab_trace("find: \"%s\" %s at %d:%d", g_find, found ? "found" : "not found", ax_code_line(c), ax_code_column(c));
    if (!found) {
        char t[300];
        snprintf(t, sizeof(t), "\"%s\" not found", g_find);
        ab_status(t);
    }
    ax_set_focus(c);
}

static void command_held(const char *n);

void ab_command(const char *n)
{
    ax_begin_update(ab_form);               /* what it changes painted once */
    command_held(n);
    ax_end_update(ab_form);
}

static void command_held(const char *n)
{
    AxControl *c = editor_current();
    Designer *dz = editor_designer();
    AxControl *a = ax_active_control(ab_form);
    int field = a && (ax_kind(a) == AX_EDIT || ax_kind(a) == AX_COMBOBOX || ax_kind(a) == AX_MEMO);
    ab_trace("command: %s", n);
    /* the Edit menu's in a field of the IDE's own (the Inspector's value): the field's */
    if (field && (!strcmp(n, "Cut") || !strcmp(n, "Copy") || !strcmp(n, "Paste") || !strcmp(n, "SelectAll"))) {
        if (!strcmp(n, "Cut"))
            ax_cut_to_clipboard(a);
        else if (!strcmp(n, "Copy"))
            ax_copy_to_clipboard(a);
        else if (!strcmp(n, "Paste"))
            ax_paste_from_clipboard(a);
        else
            ax_select_all(a);
        return;
    }
    if (dz && !field) {                     /* the form designer's */
        int done = 1;
        if (!strcmp(n, "Undo"))
            designer_undo(dz);
        else if (!strcmp(n, "Redo"))
            designer_redo(dz);
        else if (!strcmp(n, "Cut"))
            designer_cut(dz);
        else if (!strcmp(n, "Copy"))
            designer_copy(dz);
        else if (!strcmp(n, "Paste"))
            designer_paste(dz);
        else if (!strcmp(n, "SelectAll"))
            designer_select_all(dz);
        else
            done = 0;
        if (done) {
            ab_update();
            return;
        }
    }
    if (!strncmp(n, "NewProject", 10) && strlen(n) <= 16)
        new_project(!strcmp(n, "NewProjectCpp") ? 1 : !strcmp(n, "NewProjectBasic") ? 2 :
                    !strcmp(n, "NewProjectPascal") ? 3 : !strcmp(n, "NewProjectAda") ? 4 : 0);
    else if (!strcmp(n, "OpenProject")) {
        char path[AB_PATH];
        if (dlg_pick("Open Project", "*.axproj", start_dir(), path, sizeof(path)))
            ab_open_project(path);
    } else if (!strncmp(n, "View", 4) && strcmp(n, "ViewMenu")) {
        static const char *const panes[][2] = { { "ViewInspector", "Inspector" }, { "ViewStructure", "Structure" },
                                                { "ViewProjects", "Projects" }, { "ViewPalette", "Palette" },
                                                { "ViewMessages", "Messages" } };
        for (size_t i = 0; i < sizeof(panes) / sizeof(panes[0]); i++)
            if (!strcmp(n, panes[i][0]))
                dock_show(panes[i][1], 1);
    } else if (!strcmp(n, "ToggleUnit")) {
        editor_toggle_unit();
    } else if (!strcmp(n, "NextTab") || !strcmp(n, "PrevTab")) {
        int k = ax_page_count(Pages), i = ax_tab_index(Pages);
        if (k > 1)
            ax_set_tab_index(Pages, (i + (n[0] == 'N' ? 1 : k - 1)) % k);
    }
    else if (!strcmp(n, "Open")) {
        char path[AB_PATH];
        if (dlg_pick("Open", "*.*", start_dir(), path, sizeof(path)))
            open_any(path);
    } else if (!strcmp(n, "NewFile"))
        new_file();
    else if (!strcmp(n, "NewForm"))
        new_form();
    else if (!strcmp(n, "Save"))
        editor_save(NULL);
    else if (!strcmp(n, "SaveAll"))
        editor_save_all();
    else if (!strcmp(n, "CloseFile"))
        editor_close(NULL, 1);
    else if (!strcmp(n, "ToggleForm"))
        editor_toggle_text();
    else if (!strcmp(n, "Delete")) {
        if (dz)
            designer_delete(dz);
    } else if (!strcmp(n, "NewPage")) {
        if (dz)
            designer_new_page(dz);
    } else if (!strcmp(n, "CloseProject"))
        ab_close_project();
    else if (!strcmp(n, "Exit"))
        ax_close(ab_form);
    else if (!strcmp(n, "Undo")) {
        if (c) ax_code_undo(c);
    } else if (!strcmp(n, "Redo")) {
        if (c) ax_code_redo(c);
    } else if (!strcmp(n, "Cut")) {
        if (c) ax_code_cut(c);
    } else if (!strcmp(n, "Copy")) {
        if (c) ax_code_copy(c);
    } else if (!strcmp(n, "Paste")) {
        if (c) ax_code_paste(c);
    } else if (!strcmp(n, "SelectAll")) {
        if (c) ax_code_select_all(c);
    } else if (!strcmp(n, "Find"))
        find(0);
    else if (!strcmp(n, "FindNext"))
        find(1);
    else if (!strcmp(n, "Complete"))
        intel_complete();
    else if (!strcmp(n, "Parameters"))
        intel_signature();
    else if (!strcmp(n, "FindDeclaration"))
        intel_definition();
    else if (!strcmp(n, "FormatSource"))
        intel_format();
    else if (!strcmp(n, "GotoLine")) {
        int line = c ? ax_code_line(c) : 1;
        if (c && dlg_goto(&line))
            editor_goto(editor_path(c), line, 1);
    } else if (!strcmp(n, "AddFile"))
        add_file();
    else if (!strcmp(n, "RemoveFile"))
        remove_file();
    else if (!strcmp(n, "EditProject")) {
        if (ab_project)
            editor_open(ab_project->path);
    } else if (!strcmp(n, "Build") || !strcmp(n, "BuildAll"))
        build_start(0);
    else if (!strcmp(n, "BuildPlatforms"))
        build_platforms();
    else if (!strcmp(n, "Run")) {
        if (debug_paused())
            debug_continue();               /* (F9 while stopped: on) */
        else if (!debug_active())
            build_run(1);
    } else if (!strcmp(n, "RunNoDebug"))
        build_run(0);
    else if (!strcmp(n, "StepOver"))
        debug_step(0);
    else if (!strcmp(n, "TraceInto"))
        debug_step(1);
    else if (!strcmp(n, "RunUntilReturn"))
        debug_step(2);
    else if (!strcmp(n, "Pause"))
        debug_pause();
    else if (!strcmp(n, "Stop")) {
        if (run_active())
            run_stop();                     /* (a program on a target's machine) */
        else
            debug_reset();
    }
    else if (!strcmp(n, "ToggleBreakpoint"))
        debug_toggle_breakpoint();
    else if (!strcmp(n, "ViewLocals") || !strcmp(n, "ViewStack") || !strcmp(n, "ViewBreaks"))
        debug_show(n[4] == 'L' ? 0 : n[4] == 'S' ? 1 : 2);
    else if (!strcmp(n, "Options")) {
        if (dlg_options()) {
            editor_restyle();
            ab_trace("options: font %s %d, colors %s%s", ab_settings.font[0] ? ab_settings.font : "-", ab_settings.size,
                     ab_settings.colors[0] ? ab_settings.colors : "-", ab_settings.system ? ", the system's" : "");
        } else
            ab_trace("options: cancelled");
    } else if (!strcmp(n, "Compilers"))     /* (Options' button; the tests) */
        dlg_packages();
    else if (!strcmp(n, "About"))
        form_alert(1, "[1][AESBuilder|An IDE for AESXCL programs:|VCL-style components on the AES,|"
                      "in each system's own look.][  OK  ]");
    ab_update();
}

/* a new handler's name: VB6's for a Basic form (Button1_Click), else the designer's Delphi one */
static int HandlerName(Designer *dz, const XfmObj *o, const char *event, char *out, size_t n)
{
    if (bas_unit(designer_path(dz)))
        return bas_handler_name(o, event, out, n);
    if (ada_unit(designer_path(dz)))
        return ada_handler_name(o, event, out, n);
    return pas_unit(designer_path(dz)) && pas_handler_name(o, event, out, n);
}

static void HandlerNamed(Designer *dz, const char *event, const char *handler)
{
    if (cpp_unit(designer_path(dz)))
        cpp_add_handler(designer_path(dz), designer_root(dz), event, handler);
    else if (bas_unit(designer_path(dz)))
        bas_add_handler(designer_path(dz), designer_root(dz), event, handler);
    else if (pas_unit(designer_path(dz)))
        pas_add_handler(designer_path(dz), designer_root(dz), event, handler);
    else if (ada_unit(designer_path(dz)))
        ada_add_handler(designer_path(dz), designer_root(dz), event, handler);
    else
        code_add_handler(designer_path(dz), designer_root(dz)->name, event, handler);
}

static void Command(AxControl *s, void *d)
{
    (void)d;
    const char *n = ax_name(s);
    ab_command(!strncmp(n, "Tool", 4) && n[4] ? n + 4 : n);    /* (a tool button: its menu item's command) */
}

static AxControl *item(AxControl *menu, const char *name, const char *caption, const char *keys)
{
    AxControl *c = ax_create(AX_MENUITEM, menu, name);
    ax_set_caption(c, caption);
    if (keys)
        ax_set_short_cut(c, keys);
    if (strcmp(caption, "-"))
        ax_on_click(c, Command, NULL);
    return c;
}

static AxControl *menu(AxControl *parent, const char *name, const char *caption)
{
    AxControl *m = ax_create(AX_MENUITEM, parent, name);
    ax_set_caption(m, caption);
    return m;
}

static void menus(void)
{
    MainMenu1 = ax_create(AX_MAINMENU, ab_form, "MainMenu1");
    ax_set_images(MainMenu1, icons_list(ab_form));
    AxControl *m, *s;
    m = menu(MainMenu1, "FileMenu", "&File");
    s = menu(m, "NewMenu", "&New");
    ax_set_image_index(item(s, "NewProject", "&Forms Application - C...", NULL), IC_PROJECT);
    ax_set_image_index(item(s, "NewProjectCpp", "Forms Application - C&++...", NULL), IC_PROJECT);
    ax_set_image_index(item(s, "NewProjectPascal", "Forms Application - &Pascal...", NULL), IC_PROJECT);
    ax_set_image_index(item(s, "NewProjectBasic", "Forms Application - &Basic...", NULL), IC_PROJECT);
    if (build_has_ada())                    /* (GemX and the Atari have no gxAda) */
        ax_set_image_index(item(s, "NewProjectAda", "Forms Application - &Ada...", NULL), IC_PROJECT);
    ax_set_image_index(item(s, "NewForm", "F&orm...", NULL), IC_NEWFORM);
    ax_set_image_index(item(s, "NewFile", "&Unit...", "Ctrl+N"), IC_NEW);
    ax_set_image_index(item(m, "Open", "&Open...", "Ctrl+O"), IC_OPEN);
    item(m, "OpenProject", "Open &Project...", "Ctrl+F11");
    item(m, "Sep1", "-", NULL);
    ax_set_image_index(item(m, "Save", "&Save", "Ctrl+S"), IC_SAVE);
    ax_set_image_index(item(m, "SaveAll", "Save A&ll", "Shift+Ctrl+S"), IC_SAVEALL);
    item(m, "Sep2", "-", NULL);
    item(m, "CloseFile", "&Close", "Ctrl+F4");
    item(m, "CloseProject", "Close A&ll", NULL);
    item(m, "Sep3", "-", NULL);
    item(m, "Exit", "E&xit", NULL);
    m = menu(MainMenu1, "EditMenu", "&Edit");
    item(m, "Undo", "&Undo", "Ctrl+Z");
    item(m, "Redo", "&Redo", "Shift+Ctrl+Z");
    item(m, "Sep4", "-", NULL);
    item(m, "Cut", "Cu&t", "Ctrl+X");
    item(m, "Copy", "&Copy", "Ctrl+C");
    item(m, "Paste", "&Paste", "Ctrl+V");
    item(m, "Delete", "&Delete", NULL);
    item(m, "SelectAll", "Select &All", "Ctrl+A");
    item(m, "Sep7", "-", NULL);
    item(m, "NewPage", "New Pa&ge", NULL);
    m = menu(MainMenu1, "SearchMenu", "&Search");
    item(m, "Find", "&Find...", "Ctrl+F");
    item(m, "FindNext", "Search &Again", "F3");
    item(m, "Sep5", "-", NULL);
    item(m, "FindDeclaration", "Find &Declaration", "Alt+Up");
    item(m, "GotoLine", "&Go to Line Number...", "Alt+G");
    item(m, "Sep8", "-", NULL);
    item(m, "Complete", "Code &Completion", "Ctrl+Space");
    item(m, "Parameters", "Code &Parameters", "Shift+Ctrl+Space");
    item(m, "FormatSource", "F&ormat Source", "Ctrl+D");
    m = menu(MainMenu1, "ViewMenu", "&View");
    item(m, "ViewInspector", "&Object Inspector", "F11");
    item(m, "ViewStructure", "&Structure", "Shift+Alt+F11");
    item(m, "ViewProjects", "&Projects", "Ctrl+Alt+F11");
    item(m, "ViewPalette", "P&alette", "Ctrl+Alt+P");
    item(m, "ViewMessages", "&Messages", NULL);
    s = menu(m, "DebugWindows", "&Debug Windows");
    item(s, "ViewLocals", "&Local Variables", "Ctrl+Alt+L");
    item(s, "ViewStack", "&Call Stack", "Ctrl+Alt+S");
    item(s, "ViewBreaks", "&Breakpoints", "Ctrl+Alt+B");
    item(m, "Sep9", "-", NULL);
    ax_set_image_index(item(m, "ToggleUnit", "&Toggle Form/Unit", "F12"), IC_TOGGLE);
    item(m, "ToggleForm", "View as Te&xt", "Alt+F12");
    m = menu(MainMenu1, "ProjectMenu", "&Project");
    ax_set_image_index(item(m, "AddFile", "&Add to Project...", "Shift+F11"), IC_ADDFILE);
    ax_set_image_index(item(m, "RemoveFile", "&Remove from Project", NULL), IC_REMOVEFILE);
    item(m, "Sep6", "-", NULL);
    item(m, "EditProject", "&View Source", NULL);
    item(m, "Sep10", "-", NULL);
    ax_set_image_index(item(m, "Build", "&Make", "Ctrl+F9"), IC_BUILD);
    item(m, "BuildAll", "&Build", "Shift+F9");
    item(m, "BuildPlatforms", "Build All &Platforms", NULL);
    m = menu(MainMenu1, "RunMenu", "&Run");
    ax_set_image_index(item(m, "Run", "&Run", "F9"), IC_RUN);
    item(m, "RunNoDebug", "Run &Without Debugging", "Shift+Ctrl+F9");
    item(m, "Sep11", "-", NULL);
    ax_set_image_index(item(m, "StepOver", "&Step Over", "F8"), IC_STEPOVER);
    ax_set_image_index(item(m, "TraceInto", "&Trace Into", "F7"), IC_STEPIN);
    ax_set_image_index(item(m, "RunUntilReturn", "Run &Until Return", "Shift+F8"), IC_STEPOUT);
    item(m, "Sep12", "-", NULL);
    ax_set_image_index(item(m, "Pause", "Program &Pause", NULL), IC_PAUSE);
    ax_set_image_index(item(m, "Stop", "Program R&eset", "Ctrl+F2"), IC_STOP);
    item(m, "Sep13", "-", NULL);
    ax_set_image_index(item(m, "ToggleBreakpoint", "Toggle &Breakpoint", "F5"), IC_BREAKPOINT);
    m = menu(MainMenu1, "ToolsMenu", "&Tools");
    item(m, "Options", "&Options...", NULL);
    m = menu(MainMenu1, "TabsMenu", "Ta&bs");
    item(m, "NextTab", "&Next Tab", "Ctrl+Tab");
    item(m, "PrevTab", "&Previous Tab", "Shift+Ctrl+Tab");
    m = menu(MainMenu1, "HelpMenu", "&Help");
    item(m, "About", "&About AESBuilder...", NULL);
    ax_set_menu(ab_form, MainMenu1);
}

static void tool(const char *name, int image)
{
    char n[64];
    snprintf(n, sizeof(n), "Tool%s", name);    /* (its menu item's command, its own name) */
    AxControl *b = ax_create(AX_TOOLBUTTON, ToolBar, n);
    ax_set_caption(b, name);
    ax_set_image_index(b, image);
    ax_set_button_style(b, image < 0 ? AX_TBSSEPARATOR : AX_TBSBUTTON);
    if (image >= 0)
        ax_on_click(b, Command, NULL);
}

static void ProjectDblClick(AxControl *s, void *d)
{
    (void)s, (void)d;
    AxNode sel = ax_selected_node(Projects);
    intptr_t v = sel >= 0 ? ax_node_data(Projects, sel) : 0;
    if (ab_project && v <= NODE_CONFIG(0) && v >= NODE_CONFIG(1)) {     /* a configuration made active */
        ax_set_item_index(Config, (int)(NODE_CONFIG(0) - v));
        ab_trace("configuration: %s", ax_text(Config));
        list_files();
        ab_update();
        return;
    }
    if (ab_project && v < 0 && v >= NODE_TARGET(target_count() - 1)) { /* a platform made active */
        ab_set_platform(target_at((int)(NODE_TARGET(0) - v))->name);
        return;
    }
    int i = chosen_file();
    char f[AB_PATH];
    if (i >= 0)
        editor_open(project_file(ab_project, i, f, sizeof(f)));
}

static void ConfigChange(AxControl *s, void *d)
{
    (void)s, (void)d;
    ab_trace("configuration: %s", ax_text(Config));
    list_files();
}

int ab_debug_config(void)
{
    return ax_item_index(Config) != 1;
}
static void CloseQuery(AxControl *s, int *can, void *d)
{
    (void)s, (void)d;
    *can = editor_close_all(1);
    if (*can)
        packages_stop();
    ab_trace("close query: %d", *can);
}

/* a screen smaller than the 1200 pixels the form asks for (an Atari's 640 x 480): the side panes narrower, in step, so
 * the editor keeps the most of it -- once, when the form is first shown at the size the AES gave it */
static void MainShow(AxControl *s, void *d)
{
    static int done;
    (void)d;
    int cw = ax_client_width(s);
    if (done++ || cw <= 0 || cw >= 1200)
        return;
    int w = cw * 290 / 1200, left = w < 190 ? 190 : w;  /* (the Inspector's tabs and its search want 190) */
    if (w < 140)
        w = 140;
    ax_set_width(LeftPanel, left);
    ax_set_width(RightPanel, w);
    ab_trace("layout: %d wide, the side panes %d and %d", cw, left, w);
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 4096);
    if (ax_init(argc, argv))
        return 1;
    settings_load();                        /* (B14c: the editor's font and colours, before any editor) */
    ab_form = ax_create(AX_FORM, NULL, "MainForm");
    ax_set_caption(ab_form, "AESBuilder");
    ax_set_client_size(ab_form, 1200, 720);
    ax_set_form_position(ab_form, AX_POSCREENCENTER);
    ax_on_close_query(ab_form, CloseQuery, NULL);
    ax_on_show(ab_form, MainShow, NULL);
    menus();

    /* the tool bar: C++Builder's first buttons, the platform and the build configuration */
    ToolBar = ax_create(AX_TOOLBAR, ab_form, "ToolBar");
    ax_set_images(ToolBar, icons_list(ab_form));
    tool("NewForm", IC_NEWFORM);
    tool("Open", IC_OPEN);
    tool("Save", IC_SAVE);
    tool("SaveAll", IC_SAVEALL);
    tool("TSep1", -1);
    tool("AddFile", IC_ADDFILE);
    tool("RemoveFile", IC_REMOVEFILE);
    tool("ToggleUnit", IC_TOGGLE);
    tool("TSep2", -1);
    tool("Run", IC_RUN);
    tool("Build", IC_BUILD);
    tool("Pause", IC_PAUSE);
    tool("Stop", IC_STOP);
    tool("StepOver", IC_STEPOVER);
    tool("TraceInto", IC_STEPIN);
    tool("RunUntilReturn", IC_STEPOUT);
    tool("TSep3", -1);
    Os = ax_create(AX_COMBOBOX, ToolBar, "Os");              /* the operating system */
    ax_set_style(Os, AX_CSDROPDOWNLIST);
    ax_set_width(Os, 170);
    platform_list();
    Arch = ax_create(AX_COMBOBOX, ToolBar, "Arch");          /* its CPU */
    ax_set_style(Arch, AX_CSDROPDOWNLIST);
    ax_set_width(Arch, 150);
    platform_show(0);
    ax_on_change(Os, OsChange, NULL);
    ax_on_change(Arch, ArchChange, NULL);
    Config = ax_create(AX_COMBOBOX, ToolBar, "Config");
    ax_set_style(Config, AX_CSDROPDOWNLIST);
    ax_set_width(Config, 100);
    ax_set_items_text(Config, "Debug\nRelease");
    ax_set_item_index(Config, 0);
    ax_on_change(Config, ConfigChange, NULL);
    ax_set_tab_stop(Os, 0);
    ax_set_tab_stop(Arch, 0);           /* (not the focus at the start: C++Builder's are not either) */
    ax_set_tab_stop(Config, 0);


    /* (bottom ones: the greater top the lower) */
    StatusBar1 = ax_create(AX_STATUSBAR, ab_form, "StatusBar1");
    ax_set_align(StatusBar1, AX_ALBOTTOM);
    ax_set_top(StatusBar1, 30000);
    ax_panels_add(StatusBar1, 90);
    ax_panels_add(StatusBar1, 90);
    ax_panels_add(StatusBar1, 200);
    dock_set_floor(StatusBar1);
    AxControl *dbg = dock_pane(ab_form, "Debug", " Debug", AX_ALBOTTOM, 170, 1);
    debug_init(dbg);
    AxControl *msg = dock_pane(ab_form, "Messages", " Messages", AX_ALBOTTOM, 150, 1);
    Messages = ax_create(AX_LISTBOX, msg, "MessageList");
    ax_set_align(Messages, AX_ALCLIENT);

    /* the left: the Structure over the Object Inspector; the right: the Projects over the Palette */
    LeftPanel = ax_create(AX_PANEL, ab_form, "LeftPanel");
    ax_set_bounds(LeftPanel, 0, 0, 290, 100);
    ax_set_align(LeftPanel, AX_ALLEFT);
    ax_set_bevel_outer(LeftPanel, AX_BVNONE);
    AxControl *sp = ax_create(AX_SPLITTER, ab_form, "LeftSplitter");
    ax_set_bounds(sp, 290, 0, 5, 100);
    ax_set_align(sp, AX_ALLEFT);
    RightPanel = ax_create(AX_PANEL, ab_form, "RightPanel");
    ax_set_bounds(RightPanel, 10000, 0, 290, 100);
    ax_set_align(RightPanel, AX_ALRIGHT);
    ax_set_bevel_outer(RightPanel, AX_BVNONE);
    sp = ax_create(AX_SPLITTER, ab_form, "RightSplitter");
    ax_set_bounds(sp, 9990, 0, 5, 100);
    ax_set_align(sp, AX_ALRIGHT);
    AxControl *structure = dock_pane(LeftPanel, "Structure", " Structure", AX_ALTOP, 230, 1);
    AxControl *inspector = dock_pane(LeftPanel, "Inspector", " Object Inspector", AX_ALCLIENT, 290, 0);
    AxControl *projects = dock_pane(RightPanel, "Projects", " Projects", AX_ALTOP, 260, 1);
    AxControl *palette = dock_pane(RightPanel, "Palette", " Palette", AX_ALCLIENT, 290, 0);
    Projects = ax_create(AX_TREEVIEW, projects, "ProjectTree");
    ax_set_align(Projects, AX_ALCLIENT);
    ax_set_images(Projects, icons_list(ab_form));
    ax_on_dbl_click(Projects, ProjectDblClick, NULL);
    panes_init(structure, inspector, palette);

    Pages = ax_create(AX_PAGECONTROL, ab_form, "Pages");
    ax_set_align(Pages, AX_ALCLIENT);
    editor_init(Pages);
    designer_on_handler(HandlerNamed);
    designer_on_name(HandlerName);
    build_init(Messages);
    dock_show("Messages", 0);              /* (shown when a build starts, as C++Builder's) */
    dock_show("Debug", 0);                 /* (shown when debugging starts) */
    list_files();
    for (int i = 1; i < argc; i++) {
        char full[AB_PATH];
        path_full(argv[i], full, sizeof(full));
        open_any(full);
    }
    /* the tools AESBuilder starts (the SDK's wrappers among them) use its llvm-mingw: the bundle's own beside it */
    if (!getenv("AESXCL_LLVM") && *ab_llvm())
        _putenv_s("AESXCL_LLVM", ab_llvm());
    ab_trace("ready: build SDK %s, llvm %s", build_sdk(), ab_llvm());
    ab_trace("targets: %s, remotes %s", target_dir(), remote_dir());
    ab_update();
    script_init();
    ax_run();
    debug_quit();
    run_quit();
    intel_project(NULL);
    ab_trace("ended");
    ax_done();
    return 0;
}
