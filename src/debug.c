/* AESBuilder: the integrated debugger, as C++Builder's -- lldb-dap (llvm-mingw's) runs the program built with
 * -O0 -g: breakpoints (F5, a click in the gutter) as a red dot on a red line, the execution point as a blue line
 * with an arrow, Run (F9: run, or go on), Step Over (F8), Trace Into (F7), Run Until Return (Shift+F8), Program
 * Pause, Program Reset (Ctrl+F2); the Debug pane: the Local Variables (a tree: a struct's or a pointer's members
 * when opened), the Call Stack (a double click shows a frame's place), the Breakpoints.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include "ab.h"
#include "dap.h"
#include <Scintilla.h>

/* the markers, beside AXCODE's own (0 error, 1 warning, 2 here) */
#define MK_BP       3               /* a breakpoint's dot, in the margin */
#define MK_BPLINE   4               /* its line's background */
#define MK_HERE     5               /* the execution point's arrow */
#define MK_HERELINE 6               /* its line's background */

struct bp {
    char path[AB_PATH];
    int line;                       /* from 1, as last known */
    AxControl *code;                /* its file open: the marker moves with the text */
    int handle;
};

enum { DS_NONE, DS_RUNNING, DS_PAUSED };

static Dap *g_dap;
static int g_state, g_thread, g_stack_seq, g_scopes_seq, g_vars_seq, g_configured, g_pausing;
static int g_live;                  /* configurationDone answered: the program runs (a pause before it is refused) */
static int g_pause_held, g_pause_ticks, g_pause_tries;  /* a Pause not sent yet: sent when live, ticks from now */
static struct bp *B;
static int nb, capb;
static AxControl *g_timer, *Pages, *Locals, *Stack, *Breaks;
static AxControl *g_here_code;
static struct { int seq; AxNode node; } g_open[16];  /* a tree node's members asked for */
static int g_nopen;
static char g_frame_path[64][AB_PATH];  /* the Call Stack's lines' places */
static int g_frame_line[64], g_nframes;

#define S(c, m, w, l) ax_code_send((c), (m), (uintptr_t)(w), (intptr_t)(l))

int debug_active(void) { return g_dap != NULL; }
int debug_paused(void) { return g_dap && g_state == DS_PAUSED; }

/* ---- the markers ------------------------------------------------------------------------------------------- */

void debug_code_opened(AxControl *code, const char *path)
{
    S(code, SCI_MARKERDEFINE, MK_BP, SC_MARK_CIRCLE);
    S(code, SCI_MARKERSETFORE, MK_BP, 0x1010B0);        /* (BGR) */
    S(code, SCI_MARKERSETBACK, MK_BP, 0x2828E0);
    S(code, SCI_MARKERDEFINE, MK_BPLINE, SC_MARK_BACKGROUND);
    S(code, SCI_MARKERSETBACK, MK_BPLINE, 0xD4D4FF);
    S(code, SCI_MARKERDEFINE, MK_HERE, SC_MARK_SHORTARROW);
    S(code, SCI_MARKERSETFORE, MK_HERE, 0x000000);
    S(code, SCI_MARKERSETBACK, MK_HERE, 0xF0B040);
    S(code, SCI_MARKERDEFINE, MK_HERELINE, SC_MARK_BACKGROUND);
    S(code, SCI_MARKERSETBACK, MK_HERELINE, 0xFFE0B8);
    S(code, SCI_SETMARGINMASKN, 1, S(code, SCI_GETMARGINMASKN, 1, 0) | (1 << MK_BP) | (1 << MK_HERE));
    S(code, SCI_SETMARGINSENSITIVEN, 0, 1);
    S(code, SCI_SETMARGINSENSITIVEN, 1, 1);
    for (int i = 0; i < nb; i++)
        if (path_same(B[i].path, path)) {
            B[i].code = code;
            B[i].handle = (int)S(code, SCI_MARKERADD, B[i].line - 1, MK_BP);
            S(code, SCI_MARKERADD, B[i].line - 1, MK_BPLINE);
        }
}

static int bp_line(struct bp *b)
{
    if (b->code) {
        int l = (int)S(b->code, SCI_MARKERLINEFROMHANDLE, b->handle, 0);
        if (l >= 0)
            b->line = l + 1;
    }
    return b->line;
}

void debug_code_closed(AxControl *code)
{
    for (int i = 0; i < nb; i++)
        if (B[i].code == code) {
            bp_line(&B[i]);
            B[i].code = NULL;
        }
    if (g_here_code == code)
        g_here_code = NULL;
}

static void clear_here(void)
{
    if (g_here_code) {
        S(g_here_code, SCI_MARKERDELETEALL, MK_HERE, 0);
        S(g_here_code, SCI_MARKERDELETEALL, MK_HERELINE, 0);
    }
    g_here_code = NULL;
}

static void list_breaks(void)
{
    ax_items_clear(Breaks);
    for (int i = 0; i < nb; i++) {
        char t[AB_PATH + 16];
        snprintf(t, sizeof(t), "%s: %d", path_name(B[i].path), bp_line(&B[i]));
        ax_items_add(Breaks, t);
    }
}

/* a file's breakpoints, to lldb-dap */
static void send_breaks(const char *path)
{
    if (!g_dap || !g_configured)
        return;
    JBuf b = { 0 };
    jb_add(&b, "{\"source\":{\"path\":");
    jb_str(&b, path);
    jb_add(&b, "},\"breakpoints\":[");
    int first = 1;
    for (int i = 0; i < nb; i++)
        if (path_same(B[i].path, path)) {
            jb_add(&b, "%s{\"line\":%d}", first ? "" : ",", bp_line(&B[i]));
            first = 0;
        }
    jb_add(&b, "]}");
    dap_request(g_dap, "setBreakpoints", b.s);
    jb_free(&b);
}

/* a breakpoint at a line of the file shown (from 1): set, or taken away */
void debug_toggle_line(AxControl *code, int line)
{
    const char *path = editor_path(code);
    if (!*path)
        return;
    for (int i = 0; i < nb; i++)
        if (path_same(B[i].path, path) && bp_line(&B[i]) == line) {
            if (B[i].code) {
                S(B[i].code, SCI_MARKERDELETEHANDLE, B[i].handle, 0);
                S(B[i].code, SCI_MARKERDELETE, line - 1, MK_BPLINE);
            }
            B[i] = B[--nb];
            ab_trace("breakpoint: %s:%d off", path_name(path), line);
            list_breaks();
            send_breaks(path);
            return;
        }
    if (nb == capb) {
        capb = capb ? capb * 2 : 16;
        B = realloc(B, (size_t)capb * sizeof(*B));
    }
    struct bp *b = &B[nb++];
    memset(b, 0, sizeof(*b));
    snprintf(b->path, sizeof(b->path), "%s", path);
    b->line = line;
    b->code = code;
    b->handle = (int)S(code, SCI_MARKERADD, line - 1, MK_BP);
    S(code, SCI_MARKERADD, line - 1, MK_BPLINE);
    ab_trace("breakpoint: %s:%d on", path_name(path), line);
    list_breaks();
    send_breaks(path);
}

void debug_toggle_breakpoint(void)
{
    AxControl *c = editor_current();
    if (c)
        debug_toggle_line(c, ax_code_line(c));
}

/* the gutter clicked: its line's breakpoint */
void debug_margin_click(AxControl *code, intptr_t pos)
{
    debug_toggle_line(code, (int)S(code, SCI_LINEFROMPOSITION, pos, 0) + 1);
}

/* ---- the session ------------------------------------------------------------------------------------------- */

static void end_session(const char *why)
{
    if (!g_dap)
        return;
    dap_stop(g_dap);
    g_dap = NULL;
    g_state = DS_NONE;
    g_configured = 0;
    g_live = g_pausing = g_pause_held = 0;
    clear_here();
    ax_nodes_clear(Locals);
    ax_items_clear(Stack);
    g_nframes = 0;
    ax_set_enabled(g_timer, 0);
    ab_trace("debug: ended%s%s", why ? ", " : "", why ? why : "");
    ab_status("Debugging ended");
    ab_update();
}

static void thread_request(const char *command)
{
    char a[64];
    snprintf(a, sizeof(a), "{\"threadId\":%d}", g_thread);
    dap_request(g_dap, command, a);
}

static void running(void)
{
    g_state = DS_RUNNING;
    clear_here();
    ab_status("Running");
    ab_update();
}

void debug_continue(void)
{
    if (debug_paused()) {
        thread_request("continue");
        running();
    }
}

void debug_step(int kind)
{
    static const char *cmd[3] = { "next", "stepIn", "stepOut" };
    if (debug_paused() && kind >= 0 && kind < 3) {
        thread_request(cmd[kind]);
        running();
    }
}

static void send_pause(void)
{
    g_pause_held = 0;
    g_pausing = 1;                          /* (Windows breaks into the program: its stop says "exception") */
    thread_request("pause");
}

/* Pause: lldb-dap refuses it ("Process is not running.") until the launch is configured, and now and then just
 * after; so it is held until then, and a refused one is asked again a few times (Tick) */
void debug_pause(void)
{
    if (!g_dap || g_state != DS_RUNNING || g_pausing || g_pause_held)
        return;
    g_pause_tries = 0;
    if (g_live)
        send_pause();
    else {
        g_pause_held = 1, g_pause_ticks = 0;
        ab_trace("debug: pause held until the program runs");
    }
}

void debug_reset(void)
{
    if (g_dap) {
        dap_request(g_dap, "disconnect", "{\"terminateDebuggee\":true}");
        ab_trace("debug: reset");
    }
}

/* a variable of the Ada compiler's own, not of the program: its names have capitals (AREC2F, S18b), the program's are in
 * lower case; a String's length is NAME__length0 */
static int ada_own(const char *name)
{
    if (strstr(name, "__length"))
        return 1;
    for (; *name; name++)
        if (isupper((unsigned char)*name))
            return 1;
    return 0;
}

/* the variables come: under node (-1: the Local Variables' top) */
static void add_vars(const Json *body, AxNode parent)
{
    const Json *vars = json_get(body, "variables");
    char trace[600] = "";
    for (int i = 0; i < json_count(vars); i++) {
        const Json *v = json_at(vars, i);
        const char *name = json_str(json_get(v, "name")), *value = json_str(json_get(v, "value"));
        const char *type = json_str(json_get(v, "type"));
        char t[400];
        if (parent < 0 && name && project_is_ada(ab_project) && ada_own(name))
            continue;
        snprintf(t, sizeof(t), "%s = %s%s%s%s", name ? name : "?", value ? value : "", type ? "   (" : "",
                 type ? type : "", type ? ")" : "");
        AxNode n = ax_node_add(Locals, parent, t);
        int ref = (int)json_num(json_get(v, "variablesReference"), 0);
        ax_node_set_data(Locals, n, ref);
        if (ref > 0)
            ax_node_add(Locals, n, "...");  /* (its members, asked for when it opens) */
        if (strlen(trace) + strlen(t) + 4 < sizeof(trace))
            snprintf(trace + strlen(trace), sizeof(trace) - strlen(trace), "%s%s = %s", trace[0] ? ", " : "",
                     name ? name : "?", value ? value : "");
    }
    ab_trace(parent < 0 ? "locals: %s" : "members: %s", trace);
}

static void open_node(AxControl *s, AxNode n);

static void LocalsExpanded(AxControl *s, void *d)
{
    (void)d;
    open_node(s, ax_event_node(s));
}

/* (tests) a local variable opened by its name, as a click on its arrow does */
void debug_expand(const char *name)
{
    size_t k = strlen(name);
    for (int i = 0; i < ax_node_count(Locals, -1); i++) {
        AxNode n = ax_node_child(Locals, -1, i);
        if (!strncmp(ax_node_text(Locals, n), name, k) && ax_node_text(Locals, n)[k] == ' ')
            open_node(Locals, n);
    }
}

static void open_node(AxControl *s, AxNode n)
{
    int ref = (int)ax_node_data(s, n);
    if (!g_dap || ref <= 0 || ax_node_count(s, n) != 1 || strcmp(ax_node_text(s, ax_node_child(s, n, 0)), "..."))
        return;
    char a[64];
    snprintf(a, sizeof(a), "{\"variablesReference\":%d}", ref);
    if (g_nopen < 16) {
        g_open[g_nopen].seq = dap_request(g_dap, "variables", a);
        g_open[g_nopen++].node = n;
    }
}

/* the place of frame i shown: its file at its line, the execution point there when it is the top */
static void show_frame(int i, int top)
{
    if (i < 0 || i >= g_nframes || !g_frame_path[i][0])
        return;
    editor_goto(g_frame_path[i], g_frame_line[i], 1);
    AxControl *c = editor_find(g_frame_path[i]);
    if (!c || !top)
        return;
    clear_here();
    g_here_code = c;
    S(c, SCI_MARKERADD, g_frame_line[i] - 1, MK_HERE);
    S(c, SCI_MARKERADD, g_frame_line[i] - 1, MK_HERELINE);
}

static void on_stack(const Json *body)
{
    const Json *frames = json_get(body, "stackFrames");
    ax_items_clear(Stack);
    g_nframes = 0;
    int top = -1;
    for (int i = 0; i < json_count(frames) && g_nframes < 64; i++) {
        const Json *f = json_at(frames, i);
        const char *name = json_str(json_get(f, "name")), *path = json_str(json_path(f, "source.path"));
        int line = (int)json_num(json_get(f, "line"), 0);
        char t[AB_PATH + 128], dotted[128];
        if (name && project_is_ada(ab_project)) {   /* unit1__button1_click: unit1.button1_click */
            size_t k = 0;
            for (const char *c = name; *c && k + 1 < sizeof(dotted); c++) {
                int two = c[0] == '_' && c[1] == '_' && k;
                dotted[k++] = two ? '.' : *c;
                c += two;
            }
            dotted[k] = 0;
            name = dotted;
        }
        if (path)
            snprintf(t, sizeof(t), "%s (%s:%d)", name ? name : "?", path_name(path), line);
        else
            snprintf(t, sizeof(t), "%s", name ? name : "?");
        ax_items_add(Stack, t);
        struct stat st;                     /* (a file of ours: not lldb's "ntdll.dll`DbgBreakPoint") */
        if (path && !strchr(path, '`') && !stat(path, &st))
            path_full(path, g_frame_path[g_nframes], AB_PATH);
        else
            g_frame_path[g_nframes][0] = 0;
        g_frame_line[g_nframes] = line;
        if (top < 0 && g_frame_path[g_nframes][0])
            top = g_nframes;
        if (i == 0 || (top == g_nframes && i < 4))
            ab_trace("stack: %s", t);
        g_nframes++;
    }
    if (top >= 0) {
        show_frame(top, 1);
        ab_trace("debug: at %s:%d", path_name(g_frame_path[top]), g_frame_line[top]);
        char a[64];
        snprintf(a, sizeof(a), "{\"frameId\":%d}", (int)json_num(json_get(json_at(frames, top), "id"), 0));
        g_scopes_seq = dap_request(g_dap, "scopes", a);
    }
    ab_update();
}

/* the program's output in the Messages, a line at a time: what comes without its newline (an unbuffered stderr's
 * few characters) waits for the rest; flush: what waits shown (a stop, the end) */
static void output(const char *text, int flush)
{
    static char part[1024];
    static size_t np_;
    for (const char *p = text; *p; p++) {
        if (*p != '\n' && np_ < sizeof(part) - 1) {
            if (*p != '\r')
                part[np_++] = *p;
            continue;
        }
        part[np_] = 0;
        if (np_) {
            build_message(part);
            ab_trace("output: %s", part);
        }
        np_ = 0;
        if (*p != '\n')                     /* (a line too long: its rest a line of its own) */
            part[np_++] = *p;
    }
    if (flush && np_) {
        part[np_] = 0;
        build_message(part);
        ab_trace("output: %s", part);
        np_ = 0;
    }
}

static void on_event(const Json *m)
{
    const char *ev = json_str(json_get(m, "event"));
    const Json *body = json_get(m, "body");
    if (!ev)
        return;
    if (!strcmp(ev, "initialized")) {
        g_configured = 1;
        for (int i = 0; i < nb; i++) {          /* each file's breakpoints, once */
            int seen = 0;
            for (int k = 0; k < i; k++)
                seen |= path_same(B[k].path, B[i].path);
            if (!seen)
                send_breaks(B[i].path);
        }
        dap_request(g_dap, "configurationDone", NULL);
    } else if (!strcmp(ev, "stopped")) {
        const char *reason = json_str(json_get(body, "reason"));
        if (g_pausing || g_pause_held)
            reason = "pause";
        g_pausing = g_pause_held = 0;
        g_state = DS_PAUSED;
        output("", 1);
        g_thread = (int)json_num(json_get(body, "threadId"), g_thread);
        ab_trace("debug: stopped, %s", reason ? reason : "?");
        ab_status("Paused");
        char a[96];
        snprintf(a, sizeof(a), "{\"threadId\":%d,\"startFrame\":0,\"levels\":50}", g_thread);
        g_stack_seq = dap_request(g_dap, "stackTrace", a);
        ab_update();
    } else if (!strcmp(ev, "continued")) {
        running();
    } else if (!strcmp(ev, "output")) {
        const char *cat = json_str(json_get(body, "category")), *text = json_str(json_get(body, "output"));
        if (text && (!cat || strcmp(cat, "console")))    /* the program's own, not lldb's talk */
            output(text, 0);
    } else if (!strcmp(ev, "exited")) {
        int code = (int)json_num(json_get(body, "exitCode"), 0);
        output("", 1);
        char t[64];
        snprintf(t, sizeof(t), "The program ended, code %d", code);
        build_message(t);
        ab_trace("debug: exited %d", code);
    } else if (!strcmp(ev, "terminated")) {
        output("", 1);
        end_session(NULL);
    }
}

static void on_response(const Json *m)
{
    int seq = (int)json_num(json_get(m, "request_seq"), 0), ok = json_num(json_get(m, "success"), 0) == 1;
    const char *cmd = json_str(json_get(m, "command"));
    const Json *body = json_get(m, "body");
    if (!ok) {
        if (cmd && !strcmp(cmd, "launch")) {
            const char *msg = json_str(json_get(m, "message"));
            char t[600];
            snprintf(t, sizeof(t), "The debugger could not start the program: %s", msg ? msg : "?");
            build_message(t);
            ab_trace("debug: launch failed: %s", msg ? msg : "?");
            end_session("launch failed");
        } else if (cmd && !strcmp(cmd, "pause") && g_pausing) {
            g_pausing = 0;
            if (g_state == DS_RUNNING && ++g_pause_tries < 10)
                g_pause_held = 1, g_pause_ticks = 7;    /* (again in about 200 ms) */
            else {
                const char *msg = json_str(json_get(m, "message"));
                ab_trace("debug: pause refused: %s", msg ? msg : "?");
            }
        }
        return;
    }
    if (cmd && !strcmp(cmd, "configurationDone"))
        g_live = 1;
    if (cmd && !strcmp(cmd, "disconnect")) {
        end_session("reset");
        return;
    }
    if (seq == g_stack_seq) {
        g_stack_seq = 0;
        on_stack(body);
    } else if (seq == g_scopes_seq) {
        g_scopes_seq = 0;
        int ref = (int)json_num(json_get(json_at(json_get(body, "scopes"), 0), "variablesReference"), 0);
        if (ref > 0) {
            char a[64];
            snprintf(a, sizeof(a), "{\"variablesReference\":%d}", ref);
            g_vars_seq = dap_request(g_dap, "variables", a);
        }
    } else if (seq == g_vars_seq) {
        g_vars_seq = 0;
        ax_begin_update(ab_form);
        ax_nodes_clear(Locals);
        add_vars(body, -1);
        ax_end_update(ab_form);
    } else {
        for (int i = 0; i < g_nopen; i++)
            if (g_open[i].seq == seq) {
                AxNode n = g_open[i].node;
                g_open[i] = g_open[--g_nopen];
                ax_begin_update(ab_form);
                ax_node_delete(Locals, ax_node_child(Locals, n, 0));   /* (the "...") */
                add_vars(body, n);
                ax_node_expand(Locals, n, 1);
                ax_end_update(ab_form);
                break;
            }
    }
}

static void Tick(AxControl *s, void *d)
{
    (void)s, (void)d;
    if (!g_dap)
        return;
    Json *m;
    for (int k = 0; k < 32 && g_dap && (m = dap_next(g_dap)) != NULL; k++) {
        const char *type = json_str(json_get(m, "type"));
        ax_begin_update(ab_form);
        if (type && !strcmp(type, "event"))
            on_event(m);
        else if (type && !strcmp(type, "response"))
            on_response(m);
        ax_end_update(ab_form);
        json_free(m);
    }
    if (g_dap && g_pause_held && g_live && g_state == DS_RUNNING && --g_pause_ticks <= 0)
        send_pause();
    if (g_dap && dap_ended(g_dap))
        end_session("lldb-dap ended");
}

/* lldb-dap there (llvm's bin) */
int debug_have(void)
{
    char dap[AB_PATH];
    snprintf(dap, sizeof(dap), "%s" AB_SEP "bin" AB_SEP "lldb-dap" AB_EXE, ab_llvm());
    struct stat st;
    return !stat(dap, &st);
}

void debug_launch(const char *exe, const char *dir)
{
    if (g_dap)
        return;
    char dap[AB_PATH], cmd[AB_PATH + 16];
    snprintf(dap, sizeof(dap), "%s" AB_SEP "bin" AB_SEP "lldb-dap" AB_EXE, ab_llvm());
    snprintf(cmd, sizeof(cmd), "\"%s\"", dap);
    g_dap = dap_start(cmd, dir);
    if (!g_dap) {
        build_message("The debugger (lldb-dap) could not be started.");
        ab_trace("debug: no lldb-dap at %s", dap);
        return;
    }
    g_state = DS_RUNNING, g_thread = 1, g_configured = 0, g_nopen = 0;
    g_live = g_pausing = g_pause_held = 0;
    dap_request(g_dap, "initialize", "{\"clientID\":\"aesbuilder\",\"adapterID\":\"lldb-dap\",\"linesStartAt1\":true,"
                                     "\"columnsStartAt1\":true,\"pathFormat\":\"path\"}");
    JBuf b = { 0 };
    jb_add(&b, "{\"program\":");
    jb_str(&b, exe);
    jb_add(&b, ",\"cwd\":");
    jb_str(&b, dir);
    if (project_is_ada(ab_project)) {       /* gxAda's script: an Unbounded_String's text, an access String's */
        char script[AB_PATH], line[AB_PATH + 40];
        struct stat st;
        snprintf(script, sizeof(script), "%s/lldb/gxada_lldb.py", build_gxada());
        for (char *c = script; *c; c++)
            if (*c == '\\')
                *c = '/';
        if (!stat(script, &st)) {
            snprintf(line, sizeof(line), "command script import \"%s\"", script);
            jb_add(&b, ",\"initCommands\":[");
            jb_str(&b, line);
            jb_add(&b, "]");
        }
    }
    jb_add(&b, ",\"stopOnEntry\":false}");
    dap_request(g_dap, "launch", b.s);
    jb_free(&b);
    ax_set_enabled(g_timer, 1);
    dock_show("Debug", 1);
    ab_trace("debug: started %s", path_name(exe));
    ab_status("Running (debugging)");
    ab_update();
}

static void StackDbl(AxControl *s, void *d)
{
    (void)d;
    show_frame(ax_item_index(s), 0);
}

static void BreaksDbl(AxControl *s, void *d)
{
    (void)d;
    int i = ax_item_index(s);
    if (i >= 0 && i < nb)
        editor_goto(B[i].path, bp_line(&B[i]), 1);
}

void debug_init(AxControl *client)
{
    Pages = ax_create(AX_PAGECONTROL, client, "DebugPages");
    ax_set_align(Pages, AX_ALCLIENT);
    AxControl *s = ax_create(AX_TABSHEET, Pages, "DebugLocals");
    ax_set_caption(s, "Local Variables");
    Locals = ax_create(AX_TREEVIEW, s, "LocalsTree");
    ax_set_align(Locals, AX_ALCLIENT);
    ax_on_expanded(Locals, LocalsExpanded, NULL);
    s = ax_create(AX_TABSHEET, Pages, "DebugStack");
    ax_set_caption(s, "Call Stack");
    Stack = ax_create(AX_LISTBOX, s, "StackList");
    ax_set_align(Stack, AX_ALCLIENT);
    ax_on_dbl_click(Stack, StackDbl, NULL);
    s = ax_create(AX_TABSHEET, Pages, "DebugBreaks");
    ax_set_caption(s, "Breakpoints");
    Breaks = ax_create(AX_LISTBOX, s, "BreakList");
    ax_set_align(Breaks, AX_ALCLIENT);
    ax_on_dbl_click(Breaks, BreaksDbl, NULL);
    g_timer = ax_create(AX_TIMER, ab_form, "DebugTimer");
    ax_set_interval(g_timer, 30);
    ax_on_timer(g_timer, Tick, NULL);
    ax_set_enabled(g_timer, 0);
}

/* View > Debug Windows: the pane, at that tab */
void debug_show(int tab)
{
    dock_show("Debug", 1);
    ax_set_tab_index(Pages, tab);
}

/* (tests) the program ended or reset: its session gone */
void debug_quit(void)
{
    if (g_dap)
        dap_request(g_dap, "disconnect", "{\"terminateDebuggee\":true}");
    end_session("closing");
}
