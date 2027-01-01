/* AESBuilder: AESB_SCRIPT -- the tests' steps, one every tick, ';' between:
 *   wait:MS          nothing for so long
 *   open:PATH        a project or a file opened
 *   cmd:NAME         a menu item's action (ab_command)
 *   menu:NAME        whether the menus have that item
 *   type:TEXT        typed at the caret of the file shown (Scintilla's own insertion)
 *   goto:LINE[,COL]  the caret to that line (and column) of the file shown
 *   waitbuild        until the build has ended
 *   waitpackages     until packages.c's work has (packages:list, packages:NAME, packages:stop)
 *   msg:I            the messages' line I opened (as a double click does)
 *   state            the state traced: the project, the pages, the file shown, its caret
 *   quit             the main form closed
 *   newproject:DIR|NAME[|c++|basic|pascal]  a new project made there (as File > New Project does) and opened
 *   waitintel        until clangd has answered (ready, the changes' diagnostics, the requests), 30 s at most
 *   waitstop         until the debugged program stops (or its session ends);  waitend  until the session ends
 *   waitrun          until the program run on a target has ended (its machine's start too), 240 s at most
 *   autocomplete     the completion list's chosen word put in (as Return does);  line  the caret's line traced
 * the form designer's (the page shown):
 *   tool:CLASS       the Palette's class clicked (paldbl:CLASS double clicked: dropped)
 *   dz:down:X,Y[,SHIFT] dz:move:X,Y dz:up:X,Y dz:click:X,Y[,SHIFT]   the mouse, in the form's client
 *   dz:dbl           a double click on the selection;  dz:key:SCAN[,SHIFT]  a key (hex scan code)
 *   sel:NAME         a component chosen;  prop:NAME=VALUE  the Inspector: a property, a value typed
 *   insp:NAME        the Inspector's line traced;  obj:NAME  a component's place traced;  xfm  the text traced
 *   leftpane:W       the left panes W wide, as their splitter makes them;  insptabs  whether both the Inspector's tabs show
 *   selected         the selection traced;  live:NAME  its control on the surface: place, size, shown, parent
 * a step's own ';' is written "\;"
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab.h"
#include <Scintilla.h>
#include "designer.h"
#include "intel.h"

static char g_steps[8192];

/* a component by name; FRAME.NAME: a frame's */
static XfmObj *object(XfmObj *root, const char *name)
{
    const char *dot = strchr(name, '.');
    char first[64];
    if (!dot)
        return xfm_find(root, name);
    snprintf(first, sizeof(first), "%.*s", (int)(dot - name), name);
    XfmObj *f = xfm_find(root, first);
    return f ? xfm_find(f, dot + 1) : NULL;
}
static char *g_at;
static long long g_until;
static AxControl *g_timer;

#include <time.h>
static long long now_ms(void)
{
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void state(void)
{
    AxControl *c = editor_current();
    ab_trace("state: project %s, %d files, %d pages, shown %s %d:%d%s, modified %d", ab_project ? ab_project->name : "-",
             ab_project ? ab_project->nfiles : 0, editor_count(), c ? path_name(editor_path(c)) : "-",
             c ? ax_code_line(c) : 0, c ? ax_code_column(c) : 0, c && ax_code_modified(c) ? " *" : "",
             editor_modified_count());
}

static void step_held(void);

static void Tick(AxControl *s, void *d)
{
    (void)s, (void)d;
    ax_begin_update(ab_form);
    step_held();
    ax_end_update(ab_form);
}

static void step_held(void)
{
    if (!g_at || !*g_at || now_ms() < g_until)
        return;
    char *step = g_at, *end = strchr(step, ';');
    while (end && end > step && end[-1] == '\\')    /* "\;": a ';' of the step's own (C++'s, in type: and replace:) */
        end = strchr(end + 1, ';');
    if (end && !strncmp(step, "waitbuild", 9) && build_busy())
        return;
    if (!end && !strncmp(step, "waitbuild", 9) && build_busy())
        return;
    if (!strncmp(step, "waitpackages", 12) && packages_busy())
        return;
    static long long debug_since;
    int stop_wait = !strncmp(step, "waitstop", 8) && debug_active() && !debug_paused();
    int end_wait = !strncmp(step, "waitend", 7) && debug_active();
    if (stop_wait || end_wait) {
        if (!debug_since)
            debug_since = now_ms();
        if (now_ms() - debug_since < 40000)
            return;
        ab_trace("%s: gave up", stop_wait ? "waitstop" : "waitend");
    }
    debug_since = 0;
    static long long run_since;             /* waitrun: a program on a target (B9f) ended, its machine's start too */
    if (!strncmp(step, "waitrun", 7) && run_active()) {
        if (!run_since)
            run_since = now_ms();
        if (now_ms() - run_since < 240000)
            return;
        ab_trace("waitrun: gave up");
    }
    run_since = 0;
    static long long intel_since;
    if (!strncmp(step, "waitintel", 9) && intel_busy()) {
        if (!intel_since)
            intel_since = now_ms();
        if (now_ms() - intel_since < 30000)
            return;
        ab_trace("waitintel: gave up");
    }
    intel_since = 0;
    if (end)
        *end = 0;
    g_at = end ? end + 1 : step + strlen(step);
    for (char *r = step, *w = step;; r++) {         /* the "\;" made ';' */
        if (r[0] == '\\' && r[1] == ';')
            r++;
        if (!(*w++ = *r))
            break;
    }
    AxControl *c = editor_current();
    if (!strncmp(step, "wait:", 5))
        g_until = now_ms() + atoi(step + 5);
    else if (!strncmp(step, "open:", 5)) {
        char full[AB_PATH];
        path_full(step + 5, full, sizeof(full));
        if (strstr(full, ".axproj"))
            ab_open_project(full);
        else
            editor_open(full);
    } else if (!strncmp(step, "cmd:", 4))
        ab_command(step + 4);
    else if (!strncmp(step, "menu:", 5))
        ab_trace("menu: %s %s", step + 5, ax_find(ab_form, step + 5) ? "is there" : "is not there");
    else if (!strncmp(step, "packages:", 9)) {
        if (!strcmp(step + 9, "list"))
            packages_list();
        else if (!strcmp(step + 9, "stop"))
            packages_stop();
        else
            packages_install(step + 9);
    } else if (!strncmp(step, "type:", 5)) {
        if (c)
            ax_code_send(c, SCI_REPLACESEL, 0, (intptr_t)(step + 5));
    } else if (!strncmp(step, "replace:", 8)) {     /* replace:OLD|NEW, every one in the file shown */
        char *bar = strchr(step + 8, '|');
        if (c && bar) {
            *bar = 0;
            ab_trace("replaced: %d", ax_code_replace_all(c, step + 8, bar + 1, AX_FIND_CASE));
        }
    } else if (!strncmp(step, "goto:", 5)) {
        if (c) {
            const char *comma = strchr(step + 5, ',');
            editor_goto(editor_path(c), atoi(step + 5), comma ? atoi(comma + 1) : 1);
        }
    } else if (!strncmp(step, "platform:", 9))     /* the tool bar's target platform chosen (B9) */
        ab_set_platform(step + 9);
    else if (!strncmp(step, "ctl:", 4)) {          /* ctl:NAME -- one of AESBuilder's own controls: where, shown, its kind */
        AxControl *k = ax_find(ab_form, step + 4);
        if (k)
            ab_trace("ctl: %s at %d,%d size %dx%d, visible %d, in %s", step + 4, ax_left(k), ax_top(k), ax_width(k),
                     ax_height(k), ax_visible(k), ax_parent(k) ? ax_name(ax_parent(k)) : "-");
        else
            ab_trace("ctl: no %s", step + 4);
    } else if (!strncmp(step, "leftpane:", 9)) {
        ax_set_width(ax_find(ab_form, "LeftPanel"), atoi(step + 9));
        inspector_width(atoi(step + 9));
    } else if (!strcmp(step, "insptabs"))
        inspector_trace_tabs();
    else if (!strncmp(step, "target:", 7)) {       /* target:NAME:KEY -- a target's value (its .ini's, a .remote's over it) */
        char name[64], v[1024];
        const char *k = strchr(step + 7, ':');
        snprintf(name, sizeof(name), "%.*s", k ? (int)(k - step - 7) : 0, step + 7);
        const AbTarget *t = k ? target_find(name) : NULL;
        ab_trace("target: %s %s = %s", name, k ? k + 1 : "?", t ? target_get(t, k + 1, v, sizeof(v)) : "(none)");
    } else if (!strncmp(step, "msg:", 4))
        build_open_message(atoi(step + 4));
    else if (!strncmp(step, "setting:", 8)) {     /* setting:KEY=VALUE -- AESBuilder's (B14c), every editor restyled */
        char kv[256], *eq;
        snprintf(kv, sizeof(kv), "%s", step + 8);
        if ((eq = strchr(kv, '=')) != NULL) {
            *eq = 0;
            ab_trace("setting: %s %s", kv, settings_set(&ab_settings, kv, eq + 1) ? "unknown" : "set");
            editor_restyle();
        }
    } else if (!strcmp(step, "savesettings"))
        ab_trace("settings: %s", settings_save() ? "not kept" : "kept");
    else if (!strcmp(step, "codefont")) {           /* the shown editor's Font, and the settings' scheme */
        AxControl *c = editor_current();
        if (c)
#ifdef AX_FDFIXEDPITCHONLY                  /* (AES-X B14a: what the TCodeEdit has) */
            ab_trace("codefont: %s %d, colors %s", ax_font_name(c) && *ax_font_name(c) ? ax_font_name(c) : "-",
                     ax_font_size(c), *ax_code_colors(c) ? ax_code_colors(c) : "-");
#else
            ab_trace("codefont: %s %d, colors %s", ax_font_name(c) ? ax_font_name(c) : "-", ax_font_size(c),
                     settings_colors() ? settings_colors() : "-");
#endif
    } else if (!strcmp(step, "state"))
        state();
    else if (!strncmp(step, "expand:", 7))
        debug_expand(step + 7);
    else if (!strcmp(step, "autocomplete")) {
        if (c && ax_code_send(c, SCI_AUTOCACTIVE, 0, 0))
            ax_code_send(c, SCI_AUTOCCOMPLETE, 0, 0);
        else
            ab_trace("autocomplete: no list");
    } else if (!strncmp(step, "complist:", 9)) {   /* the completion list shown, its words a,b,c (as intel.c shows it) */
        if (c) {
            ax_code_send(c, SCI_AUTOCSETSEPARATOR, ',', 0);
            ax_code_send(c, SCI_AUTOCSETMAXHEIGHT, 12, 0);
            ax_code_send(c, SCI_AUTOCSHOW, 0, (intptr_t)(step + 9));
        }
    } else if (!strncmp(step, "calltip:", 8)) {    /* a call tip at the caret, its first word lit */
        if (c) {
            intptr_t pos = ax_code_send(c, SCI_GETCURRENTPOS, 0, 0);
            ax_code_send(c, SCI_CALLTIPSHOW, (uintptr_t)pos, (intptr_t)(step + 8));
            ax_code_send(c, SCI_CALLTIPSETHLT, 0, (intptr_t)strcspn(step + 8, " ("));
        }
    } else if (!strncmp(step, "sci:", 4)) {        /* a Scintilla command (SCI_LINEDOWN 2300 ...), as its key sends it */
        if (c)
            ax_code_send(c, (unsigned)atoi(step + 4), 0, 0);
    } else if (!strcmp(step, "autoc")) {           /* the completion list's and the call tip's state */
        if (c)
            ab_trace("autoc: list %d, row %d, tip %d", (int)ax_code_send(c, SCI_AUTOCACTIVE, 0, 0),
                     (int)ax_code_send(c, SCI_AUTOCGETCURRENT, 0, 0), (int)ax_code_send(c, SCI_CALLTIPACTIVE, 0, 0));
    } else if (!strcmp(step, "style")) {           /* the colouring's style at the caret (the language's lexer) */
        if (c) {
            ax_code_send(c, SCI_COLOURISE, 0, -1);
            ab_trace("style: %d", (int)ax_code_send(c, SCI_GETSTYLEAT,
                     (uintptr_t)ax_code_send(c, SCI_GETCURRENTPOS, 0, 0), 0));
        }
    } else if (!strcmp(step, "line")) {
        if (c) {
            intptr_t line = ax_code_send(c, SCI_LINEFROMPOSITION, (uintptr_t)ax_code_send(c, SCI_GETCURRENTPOS, 0, 0), 0);
            char buf[512] = "";
            intptr_t n = ax_code_send(c, SCI_LINELENGTH, (uintptr_t)line, 0);
            if (n < (intptr_t)sizeof(buf)) {
                ax_code_send(c, SCI_GETLINE, (uintptr_t)line, (intptr_t)buf);
                buf[n] = 0;
            }
            buf[strcspn(buf, "\r\n")] = 0;
            ab_trace("line: %d [%s]", (int)line + 1, buf);
        }
    }
    else if (!strcmp(step, "quit"))
        ax_close(ab_form);
    else if (!strncmp(step, "newproject:", 11)) {
        char *bar = strchr(step + 11, '|');
        if (bar) {
            *bar = 0;
            char *lang = strchr(bar + 1, '|');      /* DIR|NAME|c++ */
            if (lang)
                *lang++ = 0;
            if (ab_new_project(step + 11, bar + 1, !lang ? 0 : !strcmp(lang, "c++") ? 1 : !strcmp(lang, "basic") ? 2 : !strcmp(lang, "pascal") ? 3 : 0))
                ab_trace("newproject: could not");
        }
    } else if (!strncmp(step, "tool:", 5)) {
        if (panes_palette(step + 5, 0))
            ab_trace("palette: no %s", step + 5);
    }
    else if (!strncmp(step, "paldbl:", 7))
        panes_palette(step + 7, 1);
    else if (!strncmp(step, "prop:", 5)) {
        char *eq = strchr(step + 5, '=');
        if (eq) {
            *eq = 0;
            if (panes_inspect(step + 5, eq + 1))
                ab_trace("inspector: no %s", step + 5);
        }
    } else if (!strncmp(step, "insp:", 5))
        ab_trace("insp: %s", panes_inspector_line(step + 5));
    else if (editor_designer()) {
        Designer *dz = editor_designer();
        int x = 0, y = 0;
        unsigned sh = 0;
        if (!strncmp(step, "dz:down:", 8) || !strncmp(step, "dz:click:", 9)) {
            sscanf(strchr(step + 3, ':') + 1, "%d,%d,%u", &x, &y, &sh);
            designer_mouse(dz, DZM_DOWN, x, y, sh);
            if (step[3] == 'c')
                designer_mouse(dz, DZM_UP, x, y, sh);
        } else if (!strncmp(step, "dz:move:", 8)) {
            sscanf(step + 8, "%d,%d", &x, &y);
            designer_mouse(dz, DZM_MOVE, x, y, 0);
        } else if (!strncmp(step, "dz:up:", 6)) {
            sscanf(step + 6, "%d,%d", &x, &y);
            designer_mouse(dz, DZM_UP, x, y, 0);
        } else if (!strcmp(step, "dz:dbl")) {
            designer_dbl_click(dz);
        } else if (!strncmp(step, "dz:key:", 7)) {
            unsigned scan = 0;
            sscanf(step + 7, "%x,%u", &scan, &sh);
            designer_key(dz, scan, sh);
        } else if (!strncmp(step, "sel:", 4)) {
            designer_select(dz, object(designer_root(dz), step + 4), 0);
        } else if (!strncmp(step, "obj:", 4)) {
            XfmObj *o = xfm_find(designer_root(dz), step + 4);
            int e[4];
            if (o && designer_line_ends(o, e))
                ab_trace("obj: %s %s in %s from %d,%d to %d,%d", o->name, o->cls, o->parent->name, e[0], e[1], e[2], e[3]);
            else if (o)
                ab_trace("obj: %s %s in %s at %d,%d size %dx%d", o->name, o->cls, o->parent ? o->parent->name : "-",
                         xfm_int(o, "Left", 0), xfm_int(o, "Top", 0), xfm_int(o, "Width", 0), xfm_int(o, "Height", 0));
            else
                ab_trace("obj: no %s", step + 4);
        } else if (!strncmp(step, "live:", 5)) {      /* the control on the surface: where, shown, its parent */
            XfmObj *o = xfm_find(designer_root(dz), step + 5);
            AxControl *c = o ? designer_live(dz, o) : NULL;
            if (c)
                ab_trace("live: %s at %d,%d size %dx%d, visible %d, in %s, caption [%s]%s", o->name, ax_left(c),
                         ax_top(c), ax_width(c), ax_height(c), ax_visible(c),
                         ax_parent(c) ? ax_name(ax_parent(c)) : "-", ax_caption(c),
                         ax_state(c) == AX_CBCHECKED ? " checked" : ax_state(c) == AX_CBGRAYED ? " grayed" : "");
            else
                ab_trace("live: no %s", step + 5);
        } else if (!strcmp(step, "xfm")) {
            char *t = designer_text(dz), *save = NULL;
            for (char *l = strtok_s(t, "\r\n", &save); l; l = strtok_s(NULL, "\r\n", &save))
                ab_trace("xfm: %s", l);
            free(t);
        } else if (!strcmp(step, "selected")) {
            ab_trace("selected: %d, first %s", designer_sel_count(dz), designer_sel(dz, 0)->name);
        }
    }
}

void script_init(void)
{
    const char *e = getenv("AESB_SCRIPT");
    if (!e || !*e)
        return;
    snprintf(g_steps, sizeof(g_steps), "%s", e);
    g_at = g_steps;
    g_until = now_ms() + 800;
    g_timer = ax_create(AX_TIMER, ab_form, "ScriptTimer");
    ax_set_interval(g_timer, 100);
    ax_on_timer(g_timer, Tick, NULL);
}
