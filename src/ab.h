/* AESBuilder: what its parts share.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef AB_H
#define AB_H

#include <stddef.h>
#include "aesxcl.h"
#include "axcode.h"
#include "port.h"

#define AB_PATH 1024

/* a project (.axproj): its files are relative to its folder */
typedef struct AbProject {
    char path[AB_PATH];             /* the .axproj */
    char dir[AB_PATH];              /* its folder */
    char name[128];
    char output[256];               /* the program, in the folder: name.exe */
    char cflags[512];
    int gui;                        /* a GUI program: no console window (-mwindows) */
    char **files;
    int nfiles;
    char targets[32][64];           /* the target platforms added (B9): "target = gemx-x64" lines */
    int ntargets;
    char active[64];                /* the one built: "active = ..."; "" Windows 64-bit */
} AbProject;

/* target.c: the target platforms (B9) -- Windows 64-bit, then each targets\NAME.ini beside aesbuilder.exe */
typedef struct AbTarget {
    char name[64];                  /* windows-x64, gemx-x64, web ... */
    char title[64];                 /* Windows 64-bit, GemX x64 ... */
    char kind[16];                  /* windows, elf, web */
} AbTarget;
int target_count(void);
const AbTarget *target_at(int i);           /* 0 Windows 64-bit */
const AbTarget *target_find(const char *name);
const char *target_get(const AbTarget *t, const char *key, char *out, size_t n);    /* its value, ${...} made */
int target_installed(const AbTarget *t, char *missing, size_t n);  /* 1 its parts are there; else what is missing */
int target_has(const AbTarget *t, const char *key, char *missing, size_t n); /* 1 every file of a needs-like key is there */
const char *target_dir(void);               /* the targets folder */
const char *remote_dir(void);               /* where NAME.remote files are (GemX: ~/Developer/Targets) */
const AbTarget *ab_target(void);            /* main.c: the one chosen (the project's active one) */
int ab_set_platform(const char *name);      /* main.c: chosen (and the project's active one); 0 done */
void build_platforms(void);                 /* build.c: the project built for each of its targets in turn */
void project_add_target(AbProject *p, const char *name);   /* project.c: added (once) */

extern AbProject *ab_project;       /* the open one; NULL none */
extern AxControl *ab_form;          /* the main form */

/* main.c */
void ab_trace(const char *fmt, ...);        /* what happens, on stdout (the tests read it) */
void ab_status(const char *s);              /* the status bar's message */
void ab_update(void);                       /* the caption, the project list, the menus' states */
int ab_open_project(const char *path);      /* 0 done */
int ab_new_project(const char *dir, const char *name, int lang);   /* made and opened (lang 0 C, 1 C++, 2 Basic, 3 Pascal, 4 Ada); 0 done */
int ab_close_project(void);                 /* 0 cancelled (a file kept unsaved) */
void ab_command(const char *name);          /* a menu item's action, by its name */

/* project.c */
AbProject *project_load(const char *path);
AbProject *project_create(const char *dir, const char *name);   /* the folder, main.c and the .axproj */
AbProject *project_create_empty(const char *dir, const char *name);     /* the folder and the project, no files */
int project_is_cpp(const AbProject *p);     /* its sources are C++ (a .cpp among them) */
int project_is_basic(const AbProject *p);   /* its sources are Basic (a .frm or .bas among them) */
int project_is_pascal(const AbProject *p);  /* its sources are Pascal (a .dpr or .pas among them) */
int project_is_ada(const AbProject *p);     /* its sources are Ada (an .adb or .ads among them) */
int project_save(AbProject *p);
void project_free(AbProject *p);
int project_add(AbProject *p, const char *path);    /* a file (relative or full); its index, -1 already there */
void project_remove(AbProject *p, int i);
const char *project_file(const AbProject *p, int i, char *out, size_t n);   /* the full path */
const char *path_name(const char *path);    /* the name after the last slash */
int path_same(const char *a, const char *b);
void path_full(const char *path, char *out, size_t n);

/* editor.c: the editor's pages, one file each */
void editor_init(AxControl *pages);
AxControl *editor_open(const char *path);   /* shown (opened if not yet); NULL could not */
AxControl *editor_current(void);            /* the shown page's TCodeEdit; NULL none */
AxControl *editor_find(const char *path);
const char *editor_path(const AxControl *code);
int editor_count(void);
AxControl *editor_code(int i);
int editor_save(AxControl *code);           /* 0 done */
int editor_save_all(void);                  /* 0 every one saved */
int editor_close(AxControl *code, int ask);         /* 0 cancelled */
int editor_close_all(int ask);
int editor_modified_count(void);
void editor_goto(const char *path, int line, int column);
void editor_mark_clear(void);

/* build.c */
void build_init(AxControl *messages);
void build_start(int then_run);             /* save all, compile; then_run: the program started when it built */
void build_run(int debug);                  /* the program built, then run (debug: under the debugger) */
int build_busy(void);
int build_gen(void);                        /* the project's forms as C, not built (for clangd) */
void build_open_message(int i);             /* the file at the message's line */
const char *build_sdk(void);                /* the SDK's folder */
const char *build_gxada(void);              /* gxAda's folder; "" none */
int build_has_ada(void);                    /* its compiler is there: Ada projects can be built */
int build_gen_dir(char *out, size_t n);     /* the project's gen\ada, made */

/* proc_win.c: a program started, its output read as it comes */
typedef struct AbProc AbProc;
AbProc *proc_start(const char *cmdline, const char *dir, int capture);
int proc_read(AbProc *p, char *buf, int n);         /* bytes now (0 none yet), -1 the end */
int proc_done(AbProc *p, int *code);                /* 1 ended (and all read) */
void proc_kill(AbProc *p);                         /* a captured one ended, with what it started */
void proc_free(AbProc *p);
const char *proc_exe_dir(void);
void proc_app_icon(void);                   /* AESBuilder's windows given its icon (the space bee): on Windows */
typedef struct AbProcIo AbProcIo;
AbProcIo *proc_start_io(const char *cmdline, const char *dir);  /* its input written, its output read */
int proc_io_write(AbProcIo *p, const char *buf, size_t n);
int proc_io_read(AbProcIo *p, char *buf, int n);                /* bytes now (0 none yet), -1 ended */
void proc_io_free(AbProcIo *p, int kill);                       /* its input closed; kill: ended if it lingers */
const char *ab_llvm(void);                  /* llvm-mingw's folder (clang, clangd) */

long long proc_disk_free(const char *dir);  /* bytes; -1 not known (Windows) */

/* packages.c: other systems' compilers, downloaded and installed (Windows) */
void dlg_packages(void);                    /* its window: Tools > Options > Compilers */
void packages_list(void);                   /* the list read; it and an install go on by a timer */
void packages_install(const char *name);
void packages_stop(void);
int packages_busy(void);
void ab_platforms_changed(void);            /* main.c: a target installed: the lists made again */

/* dialogs.c */
int dlg_find(char *what, size_t n, int *flags);     /* 1 OK */
int dlg_goto(int *line);
int dlg_new_project(char *dir, size_t ndir, char *name, size_t nname);
int dlg_new_file(char *name, size_t n);
int dlg_ask_save(const char *name);         /* 1 save, 2 do not, 0 cancel */
void dlg_error(const char *fmt, ...);
int dlg_pick(const char *label, const char *pattern, const char *dir, char *out, size_t n);   /* 1 picked */

char *dlg_strings(const char *title, const char *lines);     /* the edited lines (malloc'd); NULL cancelled */

/* settings.c: AESBuilder's settings, AESBUILD.INF (B14c) */
typedef struct AbSettings {
    int system;                             /* GemX: the system's editor font and colours */
    char font[64];                          /* the editor's font family; "" the theme's */
    int size;                               /* its points; 0 the theme's */
    char colors[64];                        /* its colour scheme; "" the theme's */
} AbSettings;
extern AbSettings ab_settings;
const char *settings_path(void);
void settings_defaults(AbSettings *s);
int settings_set(AbSettings *s, const char *key, const char *value);   /* 0 known */
void settings_load(void);
int settings_save(void);                    /* 0 done */
const char *settings_font(int *size);       /* the editor's font as chosen; NULL (and 0) the theme's */
const char *settings_colors(void);          /* the editor's scheme as chosen; NULL the theme's */
int dlg_options(void);                      /* dialogs.c: Tools > Options; 1 OK (ab_settings changed and saved) */
void editor_style(AxControl *code);         /* editor.c: a TCodeEdit given the settings' font and colours */
void editor_restyle(void);                  /* every open one */

/* panes.c: the Structure view, the Object Inspector, the Tool Palette */
struct Designer;
void panes_init(AxControl *structure, AxControl *inspector, AxControl *palette);   /* the panes' clients */
void panes_show(struct Designer *dz, int what);     /* NULL: no form shown */
void panes_tool_changed(void);
int panes_inspect(const char *prop, const char *value);     /* (tests) the Inspector: a property, a value typed */
int panes_palette(const char *cls, int dbl);                /* (tests) the Palette clicked, or double clicked */
const char *panes_inspector_line(const char *prop);
void inspector_init(AxControl *client);    /* inspector.c: the Object Inspector */
void search_glyph(AxControl *parent, const char *name);
void inspector_show(struct Designer *dz, int what);
int inspector_set(const char *prop, const char *value);
const char *inspector_line(const char *prop);

/* editor.c: a form's page */
struct Designer *editor_designer(void);     /* the shown page's form designer; NULL none */
const char *editor_page_path(void);         /* the shown page's file; "" none */
int editor_toggle_text(void);               /* a form shown as its text, or its text as the form (Alt+F12) */

/* code.c: a form's unit (Form1.c beside Form1.xfm) */
void code_unit_path(const char *xfm, char *out, size_t n);
int code_new_unit(const char *xfm, const char *form);      /* 0 made or there */
int code_add_handler(const char *xfm, const char *form, const char *event, const char *handler);

/* cppunit.c: C++ forms, as C++Builder keeps them (Unit1.cpp, Unit1.h beside Unit1.xfm) */
struct XfmObj;
int cpp_unit(const char *form_path);        /* the form's unit is C++ */
const char *cpp_params(const char *event);
int cpp_sync_header(const char *form_path, const struct XfmObj *root);  /* __published and AX_PUBLISHED made again */
int cpp_add_handler(const char *form_path, const struct XfmObj *root, const char *event, const char *handler);
int cpp_new_unit(const char *form_path, const char *form);
void cpp_add_form_to_main(const char *form_path, const char *form);
int cpp_new_project(const char *dir, const char *name, char *out, size_t n);    /* 0 made: the .axproj in out */

/* basunit.c: Basic forms, as VB6 keeps them (Form1.frm, its code, beside Form1.xfm) */
int bas_unit(const char *form_path);        /* the form's code is Basic */
int bas_handler_name(const struct XfmObj *o, const char *event, char *out, size_t n);  /* Button1_Click, Form_Load */
int bas_add_handler(const char *form_path, const struct XfmObj *root, const char *event, const char *handler);
int bas_new_unit(const char *form_path, const char *form);
int bas_new_project(const char *dir, const char *name, char *out, size_t n);    /* 0 made: the .axproj in out */

/* pasunit.c: Pascal forms, as Delphi keeps them (Unit1.pas beside Unit1.xfm, the program Project1.dpr) */
int pas_unit(const char *form_path);        /* the form's unit is Pascal */
const char *pas_params(const char *event);
int pas_handler_name(const struct XfmObj *o, const char *event, char *out, size_t n);  /* a control array's: optClick */
int pas_sync_unit(const char *form_path, const struct XfmObj *root);    /* the class's published part, the uses */
int pas_add_handler(const char *form_path, const struct XfmObj *root, const char *event, const char *handler);
int pas_new_unit(const char *form_path, const char *form);
void pas_add_form_to_main(const char *form_path, const char *form);
int pas_new_project(const char *dir, const char *name, char *out, size_t n);    /* 0 made: the .axproj in out */

/* adaunit.c: Ada forms (the package Unit1, unit1.ads and unit1.adb, beside Unit1.xfm; the program hello.adb) */
int ada_unit(const char *form_path);        /* the form's unit is Ada */
void ada_name(const char *name, char *out, size_t n);   /* a name as Ada takes it (Exit: Exit_Item) */
void ada_unit_path(const char *form_path, int spec, char *out, size_t n);   /* its unit1.adb, or unit1.ads */
int ada_form_of(const char *unit, char *out, size_t n);     /* the form of a unit's .adb or .ads; 0 none */
const char *ada_params(const char *event);
const char *ada_events(const char *events); /* a class's events in the Object Inspector: with those only Ada's forms have */
int ada_handler_name(const struct XfmObj *o, const char *event, char *out, size_t n);  /* Button1_Click, Form_Create */
int ada_sync_unit(const char *form_path, const struct XfmObj *root);    /* unit1.ads: the form's part, the withs */
int ada_add_handler(const char *form_path, const struct XfmObj *root, const char *event, const char *handler);
int ada_new_unit(const char *form_path, const char *form);
int ada_main(const AbProject *p, char *out, size_t n);      /* the program's .adb; 0 none */
void ada_add_form_to_main(const char *form_path, const char *form);
int ada_new_project(const char *dir, const char *name, char *out, size_t n);    /* 0 made: the .axproj in out */
int ada_layout(const char *form_path, const char *gen, char **log);     /* at a build: gen's unit1-layout.ads, .adb */

/* dock.c: the IDE's panes (Structure, Inspector, Projects, Palette, Messages) */
AxControl *dock_pane(AxControl *parent, const char *name, const char *title, int align, int size, int splitter);
void dock_show(const char *name, int on);
int dock_shown(const char *name);
void dock_set_title(const char *name, const char *title);
void dock_set_floor(AxControl *c);         /* bottom panes shown go above it (the status bar) */
int ab_debug_config(void);                  /* the tool bar's configuration: Debug (else Release) */
int editor_toggle_unit(void);               /* F12: a unit's form, or a form's unit */

/* debug.c: the integrated debugger (lldb-dap) */
void debug_init(AxControl *client);
int debug_have(void);
void debug_launch(const char *exe, const char *dir);
int debug_active(void);
int debug_paused(void);
void debug_continue(void);
void debug_step(int kind);                  /* 0 over (F8), 1 into (F7), 2 until return (Shift+F8) */
void debug_pause(void);
void debug_reset(void);
void debug_toggle_breakpoint(void);
void debug_toggle_line(AxControl *code, int line);
void debug_margin_click(AxControl *code, intptr_t pos);
void debug_code_opened(AxControl *code, const char *path);
void debug_code_closed(AxControl *code);
void debug_show(int tab);
void debug_quit(void);
void debug_expand(const char *name);       /* (tests) a local variable opened */
void build_message(const char *line);       /* a line in the Messages */
/* run.c: Run on another platform (B9f) -- over SSH on the target's machine (targets\NAME.remote), the web served */
int run_remote(const AbTarget *t, const char *local, int gui, const char *send);    /* send: more to copy beside it */
int run_copy_into(const char *src, const char *dir);    /* a file or a folder copied into dir (unchanged ones kept) */
int run_web(const AbTarget *t, const char *dir);
int run_local(const AbTarget *t, const char *prog, int gui);    /* runlocal = ... run on this PC with the program: Hatari */
int run_active(void);                       /* a program running on a target's machine */
void run_stop(void);                        /* Program Reset: that one ended */
void run_quit(void);
void intel_notify(AxControl *c, int code, intptr_t a, intptr_t b);

/* script.c: AESB_SCRIPT, the tests' steps */
void script_init(void);

#endif
