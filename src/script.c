/* AESBuilder: AESB_SCRIPT -- the tests' steps, one every tick, ';' between:
 *   wait:MS          nothing for so long
 *   open:PATH        a project or a file opened
 *   cmd:NAME         a menu item's action (ab_command)
 *   type:TEXT        typed at the caret of the file shown (Scintilla's own insertion)
 *   goto:LINE        the caret to that line of the file shown
 *   waitbuild        until the build has ended
 *   msg:I            the messages' line I opened (as a double click does)
 *   state            the state traced: the project, the pages, the file shown, its caret
 *   quit             the main form closed
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab.h"
#include <Scintilla.h>

static char g_steps[8192];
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

static void Tick(AxControl *s, void *d)
{
    (void)s, (void)d;
    if (!g_at || !*g_at || now_ms() < g_until)
        return;
    char *step = g_at, *end = strchr(step, ';');
    if (end && !strncmp(step, "waitbuild", 9) && build_busy())
        return;
    if (!end && !strncmp(step, "waitbuild", 9) && build_busy())
        return;
    if (end)
        *end = 0;
    g_at = end ? end + 1 : step + strlen(step);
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
    else if (!strncmp(step, "type:", 5)) {
        if (c)
            ax_code_send(c, SCI_REPLACESEL, 0, (intptr_t)(step + 5));
    } else if (!strncmp(step, "replace:", 8)) {     /* replace:OLD|NEW, every one in the file shown */
        char *bar = strchr(step + 8, '|');
        if (c && bar) {
            *bar = 0;
            ab_trace("replaced: %d", ax_code_replace_all(c, step + 8, bar + 1, AX_FIND_CASE));
        }
    } else if (!strncmp(step, "goto:", 5)) {
        if (c)
            editor_goto(editor_path(c), atoi(step + 5), 1);
    } else if (!strncmp(step, "msg:", 4))
        build_open_message(atoi(step + 4));
    else if (!strcmp(step, "state"))
        state();
    else if (!strcmp(step, "quit"))
        ax_close(ab_form);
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
