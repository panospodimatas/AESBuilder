/* AESBuilder: the main form -- menus and a tool bar, the project's files on the left, the editor's pages, the
 * build's messages below, a status bar.  aesbuilder [project.axproj | file ...]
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

AbProject *ab_project;
AxControl *ab_form;

static AxControl *MainMenu1, *ToolBar, *LeftPanel, *RightPanel, *ProjectLabel, *ProjectList, *Splitter1, *Pages,
                 *Splitter2, *Splitter3, *Messages, *StatusBar1;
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

static void list_files(void)
{
    ax_items_clear(ProjectList);
    if (!ab_project) {
        ax_set_caption(ProjectLabel, " (no project)");
        return;
    }
    char t[200];
    snprintf(t, sizeof(t), " %s", ab_project->name);
    ax_set_caption(ProjectLabel, t);
    for (int i = 0; i < ab_project->nfiles; i++)
        ax_items_add(ProjectList, ab_project->files[i]);
}

static void enable(const char *name, int on)
{
    AxControl *c = ax_find(ab_form, name);
    if (c && ax_enabled(c) != (on != 0))
        ax_set_enabled(c, on);
}

void ab_update(void)
{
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
    enable("Run", !busy && (ab_project || c));
    enable("ToolBuild", !busy && (ab_project || c));
    enable("ToolRun", !busy && (ab_project || c));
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

static void new_project(void)
{
    char dir[AB_PATH], name[128] = "Project1";
    const char *home = getenv("USERPROFILE");
    snprintf(dir, sizeof(dir), "%s\\Documents\\AESBuilder\\Project1", home ? home : ".");
    if (!dlg_new_project(dir, sizeof(dir), name, sizeof(name)))
        return;
    AbProject *p = project_create(dir, name);
    if (!p) {
        dlg_error("The project could not be made in %s.", dir);
        return;
    }
    char path[AB_PATH];
    snprintf(path, sizeof(path), "%s", p->path);
    project_free(p);
    ab_open_project(path);
}

static void new_file(void)
{
    char name[256] = "Unit1.c", path[AB_PATH];
    if (!dlg_new_file(name, sizeof(name)))
        return;
    snprintf(path, sizeof(path), "%s\\%s", start_dir(), name);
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
        snprintf(path, sizeof(path), "%s\\%s", start_dir(), name);
    } while (!stat(path, &st));
    if (!dlg_new_file(name, sizeof(name)))
        return;
    if (!strchr(name, '.'))
        strncat(name, ".xfm", sizeof(name) - strlen(name) - 1);
    snprintf(path, sizeof(path), "%s\\%s", start_dir(), name);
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
    code_new_unit(path, form);              /* its unit: Form<n>.c */
    code_unit_path(path, unit, sizeof(unit));
    if (ab_project) {
        project_add(ab_project, path);
        project_add(ab_project, unit);
        project_save(ab_project);
        list_files();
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
        ab_trace("added: %s", path_name(path));
    }
    editor_open(path);
}

static void remove_file(void)
{
    int i = ax_item_index(ProjectList);
    if (!ab_project || i < 0)
        return;
    ab_trace("removed: %s", ab_project->files[i]);
    project_remove(ab_project, i);
    project_save(ab_project);
    list_files();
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
    if (!strcmp(n, "NewProject"))
        new_project();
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
    } else if (!strcmp(n, "Build") || !strcmp(n, "ToolBuild"))
        build_start(0);
    else if (!strcmp(n, "Run") || !strcmp(n, "ToolRun"))
        build_run();
    else if (!strcmp(n, "About"))
        form_alert(1, "[1][AESBuilder|An IDE for AESXCL programs:|the VCL's components on the AES,|"
                      "in each system's own look.][  OK  ]");
    ab_update();
}

static void HandlerNamed(Designer *dz, const char *event, const char *handler)
{
    code_add_handler(designer_path(dz), designer_root(dz)->name, event, handler);
}

static void Command(AxControl *s, void *d)
{
    (void)d;
    ab_command(ax_name(s));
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

static void menus(void)
{
    MainMenu1 = ax_create(AX_MAINMENU, ab_form, "MainMenu1");
    AxControl *m;
    m = ax_create(AX_MENUITEM, MainMenu1, "FileMenu");
    ax_set_caption(m, "&File");
    item(m, "NewProject", "&New Project...", NULL);
    item(m, "NewForm", "New F&orm...", NULL);
    item(m, "NewFile", "New &File...", "Ctrl+N");
    item(m, "Open", "&Open...", "Ctrl+O");
    item(m, "Sep1", "-", NULL);
    item(m, "Save", "&Save", "Ctrl+S");
    item(m, "SaveAll", "Save A&ll", "Shift+Ctrl+S");
    item(m, "Sep2", "-", NULL);
    item(m, "CloseFile", "&Close", "Ctrl+F4");
    item(m, "CloseProject", "Close &Project", NULL);
    item(m, "Sep3", "-", NULL);
    item(m, "Exit", "E&xit", NULL);
    m = ax_create(AX_MENUITEM, MainMenu1, "EditMenu");
    ax_set_caption(m, "&Edit");
    item(m, "Undo", "&Undo", "Ctrl+Z");
    item(m, "Redo", "&Redo", "Ctrl+Y");
    item(m, "Sep4", "-", NULL);
    item(m, "Cut", "Cu&t", "Ctrl+X");
    item(m, "Copy", "&Copy", "Ctrl+C");
    item(m, "Paste", "&Paste", "Ctrl+V");
    item(m, "SelectAll", "Select &All", "Ctrl+A");
    item(m, "Delete", "&Delete (the form's components)", NULL);
    item(m, "Sep7", "-", NULL);
    item(m, "NewPage", "New Pa&ge (a page control's)", NULL);
    m = ax_create(AX_MENUITEM, MainMenu1, "ViewMenu");
    ax_set_caption(m, "&View");
    item(m, "ToggleForm", "Toggle &Form/Text", "Alt+F12");
    m = ax_create(AX_MENUITEM, MainMenu1, "SearchMenu");
    ax_set_caption(m, "&Search");
    item(m, "Find", "&Find...", "Ctrl+F");
    item(m, "FindNext", "Find &Next", "F3");
    item(m, "Sep5", "-", NULL);
    item(m, "GotoLine", "&Go to Line Number...", "Ctrl+G");
    item(m, "Sep8", "-", NULL);
    item(m, "Complete", "Complete the &Word", "Ctrl+Space");
    item(m, "Parameters", "Show the &Parameters", "Shift+Ctrl+Space");
    item(m, "FindDeclaration", "Find &Declaration", "F12");
    m = ax_create(AX_MENUITEM, MainMenu1, "ProjectMenu");
    ax_set_caption(m, "&Project");
    item(m, "AddFile", "&Add to Project...", "Shift+F11");
    item(m, "RemoveFile", "&Remove from Project", NULL);
    item(m, "Sep6", "-", NULL);
    item(m, "EditProject", "&Edit the Project File", NULL);
    m = ax_create(AX_MENUITEM, MainMenu1, "RunMenu");
    ax_set_caption(m, "&Run");
    item(m, "Build", "&Build", "Ctrl+F9");
    item(m, "Run", "&Run", "F9");
    m = ax_create(AX_MENUITEM, MainMenu1, "HelpMenu");
    ax_set_caption(m, "&Help");
    item(m, "About", "&About AESBuilder...", NULL);
    ax_set_menu(ab_form, MainMenu1);
}

static void tool(const char *name, const char *caption, int *x, int w)
{
    AxControl *b = ax_create(AX_BUTTON, ToolBar, name);
    ax_set_caption(b, caption);
    ax_set_bounds(b, *x, 4, w, 28);
    ax_set_tab_stop(b, 0);
    ax_on_click(b, Command, NULL);
    *x += w + 4;
}

static void ProjectDblClick(AxControl *s, void *d)
{
    (void)d;
    int i = ax_item_index(s);
    char f[AB_PATH];
    if (ab_project && i >= 0 && i < ab_project->nfiles)
        editor_open(project_file(ab_project, i, f, sizeof(f)));
}

static void CloseQuery(AxControl *s, int *can, void *d)
{
    (void)s, (void)d;
    *can = editor_close_all(1);
    ab_trace("close query: %d", *can);
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOLBF, 4096);
    if (ax_init(argc, argv))
        return 1;
    ab_form = ax_create(AX_FORM, NULL, "MainForm");
    ax_set_caption(ab_form, "AESBuilder");
    ax_set_client_size(ab_form, 1200, 720);
    ax_set_form_position(ab_form, AX_POSCREENCENTER);
    ax_on_close_query(ab_form, CloseQuery, NULL);
    menus();

    ToolBar = ax_create(AX_PANEL, ab_form, "ToolBar");
    ax_set_align(ToolBar, AX_ALTOP);
    ax_set_height(ToolBar, 36);
    ax_set_bevel_outer(ToolBar, AX_BVNONE);
    int x = 4;
    tool("Open", "Open", &x, 70);
    tool("Save", "Save", &x, 70);
    tool("SaveAll", "Save All", &x, 80);
    x += 12;
    tool("ToolBuild", "Build", &x, 70);
    tool("ToolRun", "Run", &x, 70);

    /* (bottom ones: the greater top the lower) */
    StatusBar1 = ax_create(AX_STATUSBAR, ab_form, "StatusBar1");
    ax_set_align(StatusBar1, AX_ALBOTTOM);
    ax_set_top(StatusBar1, 30000);
    ax_panels_add(StatusBar1, 90);
    ax_panels_add(StatusBar1, 90);
    ax_panels_add(StatusBar1, 200);
    Messages = ax_create(AX_LISTBOX, ab_form, "Messages");
    ax_set_align(Messages, AX_ALBOTTOM);
    ax_set_bounds(Messages, 0, 20000, 100, 140);
    Splitter2 = ax_create(AX_SPLITTER, ab_form, "Splitter2");
    ax_set_align(Splitter2, AX_ALBOTTOM);
    ax_set_bounds(Splitter2, 0, 19000, 100, 5);

    /* the left: the Structure and the Object Inspector; the right: the project's files and the Tool Palette */
    LeftPanel = ax_create(AX_PANEL, ab_form, "LeftPanel");
    ax_set_align(LeftPanel, AX_ALLEFT);
    ax_set_bounds(LeftPanel, 0, 0, 250, 100);
    ax_set_bevel_outer(LeftPanel, AX_BVNONE);
    Splitter1 = ax_create(AX_SPLITTER, ab_form, "Splitter1");
    ax_set_align(Splitter1, AX_ALLEFT);
    ax_set_bounds(Splitter1, 250, 0, 5, 100);
    RightPanel = ax_create(AX_PANEL, ab_form, "RightPanel");
    ax_set_align(RightPanel, AX_ALRIGHT);
    ax_set_bounds(RightPanel, 10000, 0, 210, 100);
    ax_set_bevel_outer(RightPanel, AX_BVNONE);
    Splitter3 = ax_create(AX_SPLITTER, ab_form, "Splitter3");
    ax_set_align(Splitter3, AX_ALRIGHT);
    ax_set_bounds(Splitter3, 9990, 0, 5, 100);
    ProjectLabel = ax_create(AX_LABEL, RightPanel, "ProjectLabel");
    ax_set_align(ProjectLabel, AX_ALTOP);
    ax_set_auto_size(ProjectLabel, 0);
    ax_set_height(ProjectLabel, 22);
    ProjectList = ax_create(AX_LISTBOX, RightPanel, "ProjectList");
    ax_set_align(ProjectList, AX_ALTOP);
    ax_set_bounds(ProjectList, 0, 30, 100, 170);
    ax_on_dbl_click(ProjectList, ProjectDblClick, NULL);
    AxControl *sp = ax_create(AX_SPLITTER, RightPanel, "ProjectSplitter");
    ax_set_align(sp, AX_ALTOP);
    ax_set_bounds(sp, 0, 210, 100, 5);
    AxControl *pal = ax_create(AX_PANEL, RightPanel, "PalettePanel");
    ax_set_align(pal, AX_ALCLIENT);
    ax_set_bevel_outer(pal, AX_BVNONE);
    panes_init(LeftPanel, pal);

    Pages = ax_create(AX_PAGECONTROL, ab_form, "Pages");
    ax_set_align(Pages, AX_ALCLIENT);

    editor_init(Pages);
    designer_on_handler(HandlerNamed);
    build_init(Messages);
    list_files();
    for (int i = 1; i < argc; i++) {
        char full[AB_PATH];
        path_full(argv[i], full, sizeof(full));
        open_any(full);
    }
    ab_trace("ready: build SDK %s", build_sdk());
    ab_update();
    script_init();
    ax_run();
    intel_project(NULL);
    ab_trace("ended");
    ax_done();
    return 0;
}
